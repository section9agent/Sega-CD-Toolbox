'use strict';
/* plays one FM voice or drum so sound sets can be edited by ear. A small 4-operator model of the YM2612. */
const Voice={ ctx:null, src:null,
  play(f,rate){ const a=this.ctx??=new AudioContext(); try{ this.src?.stop(); }catch{} const b=a.createBuffer(1,f.length,rate); b.copyToChannel(f,0); const s=this.src=a.createBufferSource(),g=a.createGain(); g.gain.value=.5; s.buffer=b; s.connect(g).connect(a.destination); s.start(); },
  drum(d){ const s=atob(d.pcm),o=new Float32Array(s.length); for(let i=0;i<s.length;i++) o[i]=(s.charCodeAt(i)<<24>>24)/127; return o; },
  fm(p){ const R=44100,n=R*1.1|0,off=R*.75|0,out=new Float32Array(n),alg=p.b0&7,fb=p.b0>>3&7,note=Math.max(36,Math.min(84,p.note||60)),hz=440*2**((note-69)/12),kc=Math.max(0,Math.min(31,(note-12)/12*4|0));
    const op=[0,2,1,3].map(s=>{ const r=i=>p.op[i*4+s],m=r(0)&15,ks=kc>>(3-(r(2)>>6)); return {w:hz*(m||.5)/R,tl:(r(1)&127)*.75,rt:[r(2)&31,r(3)&31,r(4)&31].map(x=>x?Math.min(63,x*2+ks):0).concat(Math.min(63,(r(5)&15)*4+2+ks)),sl:(r(5)>>4)===15?93:(r(5)>>4)*3,ph:0,at:96,st:0}; });
    const spd=r=>r<2?0:17756*(4+(r&3))/8*2**((r>>2)-11)/R; /* envelope steps per sample */
    const env=o=>{ const s=spd(o.rt[o.st]); if(o.st===0){ if(o.rt[0]>=62) o.at=0; else o.at-=(o.at+1)*s/16; if(o.at<=.05){ o.at=0; o.st=1; } } else { o.at=Math.min(96,o.at+s*.09375); if(o.st===1&&o.at>=o.sl) o.st=2; } return o.at>=95?0:10**(-(o.at+o.tl)/20); };
    let f1=0,f2=0; const run=(o,m)=>{ o.ph=(o.ph+o.w)%1; return Math.sin((o.ph+m*4)*2*Math.PI)*env(o); };
    for(let i=0;i<n;i++){ if(i===off) for(const o of op) o.st=3; const [A,B,C,D]=op; const a=run(A,fb?(f1+f2)/2*2**(fb-6)/4:0); f2=f1; f1=a; let v,b,c;
      if(alg===0){ b=run(B,a); c=run(C,b); v=run(D,c); } else if(alg===1){ b=run(B,0); c=run(C,a+b); v=run(D,c); } else if(alg===2){ b=run(B,0); c=run(C,b); v=run(D,a+c); } else if(alg===3){ b=run(B,a); c=run(C,0); v=run(D,b+c); } else if(alg===4){ v=run(B,a)+run(D,run(C,0)); } else if(alg===5) v=run(B,a)+run(C,a)+run(D,a); else if(alg===6) v=run(B,a)+run(C,0)+run(D,0); else v=a+run(B,0)+run(C,0)+run(D,0);
      out[i]=v; }
    let pk=.01; for(const x of out) pk=Math.max(pk,Math.abs(x)); for(let i=0;i<n;i++) out[i]=out[i]/pk*.7*Math.min(1,(n-i)/2000); return out; },
  kind(p){ const c=[8,8,8,8,12,14,14,15][p.b0&7]; let ar=0,d=0,sl=0,k=0; for(let i=0;i<4;i++) if(c>>i&1){ k++; ar+=p.op[8+i]&31; d+=p.op[12+i]&31; sl+=p.op[20+i]>>4; } ar/=k; d/=k; sl/=k; return ar<14?'PAD':p.note<45?'BASS':d>9&&sl>3?'PLUCK':'LEAD'; },
  drumKind(d){ return d.z<.06?(d.len>.2?'TOM':'KICK'):d.z<.2?'SNARE':'HAT'; }
};
