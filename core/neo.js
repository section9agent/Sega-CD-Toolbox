'use strict';
/* YM2610 / YM2610B (Neo Geo and some arcade boards) -> what a Genesis + Sega CD can play.
   FM: same chip family as the YM2612, so it stays live on the real chip, retuned for the different clock.
   Square waves: live on the PSG whenever it can hit the note.
   Six drum/voice channels, the variable-speed one, and squares the PSG cannot do (deep or very high notes, noise, envelopes): worked out here and streamed. */
const MD=7670454, PSG=3579545;
const FULL=4084; /* one FM voice at full level, in the YM2610's own output units */
const FMPCM=.603, SQ=.374, FMDB=2.25; /* checked against recordings: sample level of one full FM voice, square against FM, FM trim that puts the PSG in balance */
const AMP=[0,32,78,141,178,222,262,306,369,441,509,585,701,836,965,1112,1334,1595,1853,2146,2576,3081,3576,4135,5000,6006,7023,8155,9963,11976,14132,16382].map(x=>x/16382);
const DB=Array.from({length:16},(_,v)=>v?-20*Math.log10(AMP[v*2+1]):99);
const NMIN=90,NMAX=1023; /* PSG divider range that stays in tune (109 Hz to 1.2 kHz) */
/* w: [t, port, reg, value ...] -> live register writes for the Genesis chips + a list of square-wave changes for the stream */
function live(w,clk,isB){ const ev=[],sq=[]; const k=clk/MD,lat=[0,0],fh=[new Uint8Array(3),new Uint8Array(3)],fl=[new Uint8Array(3),new Uint8Array(3)],f3=new Uint8Array(6); let lat3=0; const R=new Uint8Array(14); R[7]=63; const vol=[15,15,15],div=[-1,-1,-1]; let dirty=false,shape=0; const sound=clk/4;
  const tune=(h,l)=>{ let fn=((h&7)<<8|l)*k,b=h>>3&7; if(fn>2047.4){ if(b<7){ fn/=2; b++; } else fn=2047; } fn=Math.round(fn); return [b<<3|fn>>8,fn&255]; };
  ev.push(0,2,0,0x9F,0,2,0,0xBF,0,2,0,0xDF,0,2,0,0xFF);
  const flush=t=>{ if(!dirty) return; dirty=false; let m=0; for(let c=0;c<3;c++){ const tp=Math.max(1,R[c*2]|(R[c*2+1]&15)<<8),n=Math.round(tp*16*PSG/32/sound),v=R[8+c]&15; const on=!(R[7]>>c&1)&&(R[7]>>(c+3)&1)&&!(R[8+c]&16)&&n>=NMIN&&n<=NMAX; const a=on&&v?Math.max(0,Math.min(15,Math.round(DB[v]/2))):15;
      if(on&&v&&div[c]!==n){ div[c]=n; ev.push(t,2,0,0x80|c<<5|n&15,t,2,0,n>>4); } if(vol[c]!==a){ vol[c]=a; ev.push(t,2,0,0x90|c<<5|a); } if(!on) m|=1<<c; }
    sq.push([t,Uint8Array.from(R),m,shape]); shape=0; };
  let last=-1; for(let i=0;i<w.length;i+=4){ const t=w[i],p=w[i+1],r=w[i+2],v=w[i+3]; if(t!==last){ flush(last); last=t; }
    if(r<0x30){ if(p) continue; if(r<14){ R[r]=v; if(r===13) shape=1; dirty=true; } else if(r===0x22||r===0x27) ev.push(t,0,r,v); else if(r===0x28&&(v&3)<3&&(isB||v&3)) ev.push(t,0,r,v); continue; }
    const c=r&3; if(c===3&&(r<0xA8||r>0xAF)||r>0xB6) continue; if(!isB&&c===0&&!(r>=0xA8&&r<0xB0)) continue;
    if(r>=0xA0&&r<0xA4){ if(lat[p]&256){ fh[p][c]=lat[p]&63; lat[p]=0; } fl[p][c]=v; const [h,l]=tune(fh[p][c],v); ev.push(t,p,0xA4+c,h,t,p,0xA0+c,l); }
    else if(r>=0xA4&&r<0xA8) lat[p]=256|v&63; else if(r>=0xAC&&r<0xAF){ if(!p) lat3=256|v&63; } else if(r>=0xA8&&r<0xAB){ if(p) continue; if(lat3&256){ f3[c]=lat3&63; lat3=0; } const [h,l]=tune(f3[c],v); ev.push(t,0,0xAC+c,h,t,0,0xA8+c,l); }
    else if((r&0xF8)!==0xA8) ev.push(t,p,r,v); }
  flush(last); return {ev,sq}; }
/* ---- samples ---- */
const STEP=[16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552],INC=[-1,-1,-1,-1,2,5,7,9],SCL=[57,57,57,57,77,102,128,153];
const at=(rom,a)=>a<rom.length?rom[a]:0;
/* six fixed-rate channels */
function six(w,rom,total,clk){ const R=clk/432,n=Math.ceil(total/44100*R),L=new Float32Array(n),Q=new Float32Array(n),r=new Uint8Array(48); const ch=Array.from({length:6},()=>({on:false,a:0,nib:0,by:0,acc:0,st:0})); let pos=0;
  const run=end=>{ end=Math.min(n,end); if(end<=pos) return; for(let c=0;c<6;c++){ const q=ch[c]; if(!q.on) continue; const pl=r[8+c],vo=((pl&31)^31)+((r[1]&63)^63),mul=vo>=63?0:15-(vo&7),sh=5+(vo>>3),stop=((r[0x20+c]|r[0x28+c]<<8)+1<<8)&0xfffff; for(let i=pos;i<end;i++){ let d; if(!q.nib){ if((q.a&0xfffff)===stop){ q.on=false; break; } q.by=at(rom,q.a++); d=q.by>>4; q.nib=1; } else { d=q.by&15; q.nib=0; } let e=(2*(d&7)+1)*STEP[q.st]>>3; if(d&8) e=-e; q.acc=q.acc+e&0xfff; q.st=Math.max(0,Math.min(48,q.st+INC[d&7])); if(mul){ const v=(((q.acc<<20>>16)*mul)>>sh)&~3; if(pl&128) L[i]+=v; if(pl&64) Q[i]+=v; } } } pos=end; };
  for(let i=0;i<w.length;i+=4){ if(!w[i+1]||w[i+2]>=0x30) continue; run(Math.round(w[i]/44100*R)); const a=w[i+2],v=w[i+3]; r[a]=v; if(!a) for(let c=0;c<6;c++) if(v>>c&1){ const q=ch[c]; q.on=!(v&128); if(q.on){ q.a=(r[0x10+c]|r[0x18+c]<<8)<<8; q.nib=q.by=q.acc=q.st=0; } } } run(n); return [L,Q,R]; }
/* the variable-rate channel */
function one(w,rom,total,clk){ const R=clk/144,n=Math.ceil(total/44100*R),L=new Float32Array(n),Q=new Float32Array(n),r=new Uint8Array(16); r[12]=r[13]=255; let on=false,a=0,nib=0,by=0,ps=0,acc=0,pv=0,st=127,pos=0; const start=()=>{ on=true; a=(r[2]|r[3]<<8)<<8; nib=by=ps=acc=pv=0; st=127; };
  const run=end=>{ end=Math.min(n,end); if(end<=pos) return; const dn=r[9]|r[10]<<8,lv=r[11],l=r[1]&128,q=r[1]&64,stop=((r[4]|r[5]<<8)+1)*256-1,lim=((r[12]|r[13]<<8)+1)*256-1; if(on&&!(r[0]&128)) on=false; if(on) for(let i=pos;i<end;i++){ ps+=dn; if(ps>65535){ ps&=65535; if(!nib) by=at(rom,a); let d=nib?by&15:by>>4; nib^=1; if(!nib){ if(a===stop){ if(r[0]&16) start(); else { on=false; break; } } else a=a===lim?0:a+1&0xffffff; } pv=acc; let e=(2*(d&7)+1)*st>>3; if(d&8) e=-e; acc=Math.max(-32768,Math.min(32767,acc+e)); st=Math.max(127,Math.min(24576,st*SCL[d&7]>>6)); } const v=(pv+(acc-pv)*ps/65536)*lv/512; if(l) L[i]+=v; if(q) Q[i]+=v; } pos=end; };
  for(let i=0;i<w.length;i+=4){ const g=w[i+2]; if(w[i+1]||g<0x10||g>0x1B) continue; run(Math.round(w[i]/44100*R)); r[g-16]=w[i+3]; if(g===0x10){ if(w[i+3]&128) start(); if(w[i+3]&1) on=false; } } run(n); return [L,Q,R]; }
/* square waves, noise and envelopes the PSG has to pass on */
function squares(sq,total,clk){ if(!sq.some(e=>e[2]&&[0,1,2].some(c=>e[2]>>c&1&&e[1][8+c]&31))) return null; const T=clk/32,D=4,R=T/D,n=Math.ceil(total/44100*R),o=new Float32Array(n); const cnt=[0,0,0],ts=[0,0,0]; let nc=0,ns=1,ec=0,es=0,pos=0,cur=null;
  const env=r=>{ const s=r[13],cont=s>>3&1,att=s>>2&1,alt=s>>1&1,hold=s&1; if((hold|cont^1)&&es>=32){ es=32; return (att^alt)&cont?31:0; } let a=att; if(alt) a^=es>>5&1; return es&31^(a?0:31); };
  const run=end=>{ end=Math.min(n,end); if(end<=pos) return; if(!cur){ pos=end; return; } const r=cur[1],m=cur[2]; const tp=[0,1,2].map(c=>r[c*2]|(r[c*2+1]&15)<<8),np=r[6]&31,ep=r[11]|r[12]<<8; let act=false; for(let c=0;c<3;c++) if(m>>c&1&&r[8+c]&31) act=true;
    if(!act){ /* nothing to hear: only keep the envelope moving */ const k=(end-pos)*D+ec,q=Math.max(1,ep); es+=Math.floor(k/q); ec=k%q; if(es>=64) es=es%64+64; pos=end; return; }
    for(let i=pos;i<end;i++){ let s=0; for(let d=0;d<D;d++){ if(++nc>>1>=np&&nc!==1){ ns^=((ns^ns>>3)&1)<<17; ns>>=1; nc=0; } if(++ec>=ep){ es++; ec=0; } for(let c=0;c<3;c++){ if(++cnt[c]>=tp[c]){ ts[c]^=1; cnt[c]=0; } if(!(m>>c&1)) continue; const g=r[8+c]; if(!(g&31)) continue; const tn=r[7]>>c&1,nn=r[7]>>(c+3)&1,on=(tn|ts[c])&(nn|ns&1); const a=AMP[g&16?env(r):(g&15)*2+1]; s+=tn&nn?a:on?a:-a; } } o[i]=s/D; } pos=end; };
  for(const e of sq){ run(Math.round(e[0]/44100*R)); cur=e; if(e[3]) es=ec=0; } run(n); let dc=0; const a=1-Math.exp(-2*Math.PI*16/R); for(let i=0;i<n;i++){ dc+=(o[i]-dc)*a; o[i]=(o[i]-dc)*SQ*FMPCM; } return [o,o,R]; }
/* -> parts in the form chips.js mixes */
function parts(neo,total){ const {w,sq,clk,romA,romB}=neo,p=[]; if(romA.length) p.push(six(w,romA,total,clk)); if(romB.length||romA.length) p.push(one(w,romB.length?romB:romA,total,clk)); for(const q of p) for(let i=0;i<q[0].length;i++){ q[0][i]*=FMPCM/FULL; q[1][i]*=FMPCM/FULL; } const s=squares(sq,total,clk); if(s) p.push(s); return p; }
/* turn the live chips down by some dB so loud samples fit beside them */
const CARR=[8,8,8,8,12,14,14,15];
function quiet(ev,db){ const a=Math.round((db+FMDB)/.75),b=Math.round(db/2); if(!a) return ev; const out=[],tl=new Uint8Array(24).fill(127),alg=new Uint8Array(6); let lt=0; for(let i=0;i<ev.length;i+=4){ const t=ev[i],p=ev[i+1],r=ev[i+2]; let v=ev[i+3]; if(p===2){ if(v&128) lt=v; if(lt&16&&(v&15)<15) v=v&0xF0|Math.min(15,(v&15)+b); out.push(t,p,r,v); continue; } const c=p*3+(r&3); if((r&3)<3&&r>=0x40&&r<0x50){ const s=r>>2&3; tl[c*4+s]=v; if(CARR[alg[c]]>>s&1) v=Math.min(127,(v&127)+a); out.push(t,p,r,v); } else if((r&3)<3&&r>=0xB0&&r<0xB3){ const was=CARR[alg[c]],now=CARR[v&7]; alg[c]=v&7; for(let s=0;s<4;s++) if((was^now)>>s&1) out.push(t,p,0x40+s*4+(r&3),now>>s&1?Math.min(127,(tl[c*4+s]&127)+a):tl[c*4+s]); out.push(t,p,r,v); } else out.push(t,p,r,v); } return out; }
/* drum and voice samples, for sound sets */
function drums(neo,rate){ const {w,romA,clk}=neo,r=new Uint8Array(48),got=new Map(); if(!romA.length) return []; for(let i=0;i<w.length;i+=4){ if(!w[i+1]||w[i+2]>=48) continue; const a=w[i+2],v=w[i+3]; r[a]=v; if(a||v&128) continue; for(let c=0;c<6;c++) if(v>>c&1){ const s=r[0x10+c]|r[0x18+c]<<8,e=r[0x20+c]|r[0x28+c]<<8; if(e<s||(e-s+1)*512>clk/432*1.9) continue; got.set(s,e); } }
  const out=[]; for(const [s,e] of got){ const x=new Float32Array((e-s+1)*512); let acc=0,st=0,j=0; for(let a=s<<8;a<(e+1)<<8;a++) for(const d of [at(romA,a)>>4,at(romA,a)&15]){ let q=(2*(d&7)+1)*STEP[st]>>3; if(d&8) q=-q; acc=acc+q&0xfff; st=Math.max(0,Math.min(48,st+INC[d&7])); x[j++]=(acc<<20>>20)/2048; } const k=clk/432/rate,n=Math.floor(x.length/k),pcm=[]; for(let i=0;i<n;i++) pcm.push(x[Math.floor(i*k)]); out.push({id:'n'+s,pcm}); } return out; }
module.exports={live,parts,quiet,drums,six,one,squares};
