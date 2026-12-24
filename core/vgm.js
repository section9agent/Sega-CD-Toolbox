'use strict';
// VGM/VGZ reader -> Sega CD music stream, plus instrument ("sound set") extraction and swapping.
const zlib=require('zlib'); const S=require('./stream'); const {w16,w32}=require('./screens');
const CLK=7670454, SLOTORD=[0,8,4,12]; // register offsets for operators 1,2,3,4
const CARR=[8,8,8,8,12,14,14,15];       // bit per register-order slot (1,3,2,4)
const LEN={0x30:1,0x3f:1,0x4f:1,0x50:1,0x31:1};
function utf16(b,o){ let s=''; while(o+1<b.length){ const c=b.readUInt16LE(o); o+=2; if(!c) break; s+=String.fromCharCode(c); } return [s,o]; }
function parse(buf){
  let b=Buffer.from(buf); if(b[0]===0x1f&&b[1]===0x8b) b=zlib.gunzipSync(b); if(b.toString('latin1',0,4)!=='Vgm ') throw new Error('Not a VGM file');
  const u32=o=>o+4<=b.length?b.readUInt32LE(o):0; const ver=u32(8); const dataOff=ver>=0x150&&u32(0x34)?0x34+u32(0x34):0x40; const loopOff=u32(0x1C)?0x1C+u32(0x1C):0; const total=u32(0x18),loopS=u32(0x20); const hdr=o=>o+4<=dataOff?u32(o):0;
  const chips={ym2612:hdr(0x2C)||(ver<=0x101?u32(0x10):0),psg:u32(0x0C)}; const other=[]; for(const [o,n] of [[0x10,'YM2413'],[0x30,'YM2151'],[0x38,'Sega PCM'],[0x44,'YM2203'],[0x48,'YM2608'],[0x4C,'YM2610'],[0x50,'YM3812'],[0x54,'YM3526'],[0x5C,'YMF262'],[0x74,'AY8910'],[0x80,'Game Boy'],[0x84,'NES'],[0x6C,'RF5C164 (Sega CD PCM)'],[0x70,'32X PWM'],[0x40,'RF5C68']]) if(hdr(o)&0x3fffffff) other.push(n);
  if(!chips.ym2612&&!chips.psg) throw new Error('This VGM is for other hardware ('+(other.join(', ')||'unknown')+'), not the Genesis sound chips');
  const gd3={}; const go=u32(0x14); if(go){ let o=0x14+go+12; const f=['title','titleJ','game','gameJ','system','systemJ','author','authorJ','date','ripper']; for(const k of f){ [gd3[k],o]=utf16(b,o); } }
  const ev=[],dac=[],trig=[]; let p=dataOff,t=0,ptr=0,loopT=-1,seeked=true; const bank=[]; const blocks=[]; let bankLen=0; const streams={}; let flat=null; const pcmAt=i=>{ if(!flat||flat.length!==bankLen){ flat=Buffer.concat(bank); } return i<flat.length?flat[i]:0x80; };
  const act=[]; // active stream-control playbacks
  const adv=n=>{ const end=t+n; for(const k in streams){ const s=streams[k]; if(!s.on) continue; while(s.next<end&&s.pos<s.end){ dac.push(Math.max(t,s.next),pcmAt(s.pos)); s.pos+=s.step; s.next+=44100/s.freq; if(s.pos>=s.end&&s.loop) s.pos=s.start; } if(s.pos>=s.end) s.on=false; } t=end; };
  while(p<b.length){ if(loopOff&&p>=loopOff&&loopT<0) loopT=t; const c=b[p++];
    if(c===0x66) break; else if(c===0x52||c===0x53){ const r=b[p],v=b[p+1]; p+=2; if(c===0x52&&r===0x2A){ dac.push(t,v); } else ev.push(t,c-0x52,r,v); }
    else if(c===0x50){ ev.push(t,2,0,b[p++]); } else if(c===0x61){ adv(b[p]|b[p+1]<<8); p+=2; } else if(c===0x62) adv(735); else if(c===0x63) adv(882); else if((c&0xF0)===0x70) adv((c&15)+1);
    else if((c&0xF0)===0x80){ if(seeked){ trig.push({t,id:'s'+ptr}); seeked=false; } dac.push(t,pcmAt(ptr++)); adv(c&15); }
    else if(c===0x67){ const ty=b[p+1],n=b.readUInt32LE(p+2)&0x7fffffff; p+=6; const d=b.subarray(p,p+n); if(ty===0){ blocks.push([bankLen,n]); bank.push(d); bankLen+=n; } p+=n; }
    else if(c===0xE0){ const n=u32(p); p+=4; if(n!==ptr) seeked=true; ptr=n; seeked=true; }
    else if(c===0x90){ streams[b[p]]={...streams[b[p]],chip:b[p+1]&127,reg:b[p+3],freq:8000,step:1}; p+=4; } else if(c===0x91){ const s=streams[b[p]]; if(s) s.step=b[p+2]||1; p+=4; } else if(c===0x92){ const s=streams[b[p]]; if(s) s.freq=u32(p+1)||8000; p+=5; }
    else if(c===0x93||c===0x95){ const s=streams[b[p]]; if(s&&s.chip===2){ if(c===0x93){ const o=u32(p+1),m=b[p+5],l=u32(p+6); if(o!==0xffffffff) s.pos=o; s.end=(m&15)===1?s.pos+l:(m&15)===2?s.pos+Math.round(s.freq*l/1000):bankLen; s.loop=m&0x80; } else { const k=blocks[b.readUInt16LE(p+1)]; if(k){ s.pos=k[0]; s.end=k[0]+k[1]; } s.loop=b[p+3]&1; } s.start=s.pos; s.on=true; s.next=t; trig.push({t,id:'x'+s.pos}); } p+=c===0x93?10:4; }
    else if(c===0x94){ for(const k in streams) if(b[p]===255||+k===b[p]) streams[k].on=false; p++; }
    else if(c>=0x30&&c<=0x3f) p+=1; else if(c===0x4f) p+=1; else if(c>=0x40&&c<=0x4e) p+=ver>=0x160?2:1; else if(c>=0x51&&c<=0x5f) p+=2; else if(c===0x64) p+=3; else if(c===0x68) p+=11; else if(c>=0xA0&&c<=0xBF) p+=2; else if(c>=0xC0&&c<=0xDF) p+=3; else if(c>=0xE1) p+=4; else throw new Error('Damaged VGM (unknown command 0x'+c.toString(16)+')'); }
  if(!t) throw new Error('This VGM contains no music');
  return {ev,dac,trig,total:t,loop:loopOff&&loopT>=0&&loopT<t-2000?loopT:-1,gd3,chips,other};
}
/* ---- DAC timeline -> float at our PCM rate ---- */
function renderDac(dac,total,r,gain=1){ const rate=S.rate(r),n=Math.ceil(total/44100*rate)+r.S*2,o=new Float32Array(n); if(!dac.length) return o; let v=0x80; const k=rate/44100; let pos=0; let acc=0;
  for(let i=0;i<=dac.length;i+=2){ const end=i<dac.length?dac[i]*k:n; // box-filtered zero-order hold
    const val=(v-128)/128; let a=pos; while(a<end&&a<n){ const c=Math.floor(a),e=Math.min(c+1,end); o[c]+=val*(e-a); a=e; if(e<=a&&e===end) break; } pos=Math.max(pos,end); if(i<dac.length) v=dac[i+1]; }
  let dc=0; for(let i=0;i<n;i++){ dc+=(o[i]-dc)*0.0012; o[i]=Math.max(-1,Math.min(1,(o[i]-dc)*gain)); } return o; }
/* ---- instruments ---- */
const OPR=[0x30,0x40,0x50,0x60,0x70,0x80,0x90];
const chOf=(port,r)=>port*3+(r&3);
function fresh(){ return {op:Array.from({length:6},()=>new Uint8Array(28).map((_,i)=>i>=4&&i<8?127:0)),b0:new Uint8Array(6),b4:new Uint8Array(6).fill(0xC0),fh:new Uint8Array(6),fl:new Uint8Array(6),key:new Uint8Array(6),g:{0x22:0,0x27:0,0x2B:0},psg:{t:[0,0,0],v:[15,15,15,15],n:0,latch:0},f3:{}}; }
const carr=b0=>CARR[b0&7]; const minTL=(op,b0)=>{ let m=127; for(let i=0;i<4;i++) if(carr(b0)>>i&1) m=Math.min(m,op[4+i]&127); return m; };
const patchKey=(op,b0)=>{ let k=''+(b0&63); for(let i=0;i<28;i++) k+=(i>=4&&i<8&&(carr(b0)>>(i-4)&1))?',c':','+op[i]; return k; };
const noteOf=(fh,fl)=>{ const fn=(fh&7)<<8|fl,bl=fh>>3&7; if(!fn) return 0; const f=fn*CLK/144*Math.pow(2,bl-21); return 69+12*Math.log2(f/440); };
function apply(st,port,r,v){ if(port===2){ const p=st.psg; if(v&0x80){ p.latch=v>>4&7; const c=p.latch>>1; if(p.latch&1) p.v[c]=v&15; else if(c===3) p.n=v&7; else p.t[c]=p.t[c]&0x3F0|v&15; } else { const c=p.latch>>1; if(p.latch&1) p.v[c]=v&15; else if(c===3) p.n=v&7; else p.t[c]=p.t[c]&15|(v&63)<<4; } return; }
  if(r<0x30){ if(r===0x28){ const c=v&3; if(c<3) st.key[c+(v&4?3:0)]=v>>4; } else if(r in st.g) st.g[r]=v; return; } if((r&3)===3) return; const c=chOf(port,r),h=r&0xF0; if(h<0xA0) st.op[c][((h>>4)-3)*4+(r>>2&3)]=v; else if(h===0xA0){ if(r<0xA4) st.fl[c]=v; else if(r<0xA8) st.fh[c]=v; else st.f3[r]=v; } else if(r<0xB4) st.b0[c]=v; else if(r<0xB8) st.b4[c]=v; }
function features(p){ const c=carr(p.b0),op=p.op; let ar=0,d1=0,sl=0,d2=0,rr=0,n=0,br=0,mul=16; for(let i=0;i<4;i++){ const m=op[i]&15; if(c>>i&1){ n++; ar+=op[8+i]&31; d1+=op[12+i]&31; d2+=op[16+i]&31; sl+=op[20+i]>>4; rr+=op[20+i]&15; mul=Math.min(mul,m||0.5); } else br+=Math.pow(2,-(op[4+i]&127)/16)*(m||0.5); }
  return {ar:ar/n/31,d1:d1/n/31,d2:d2/n/31,sl:sl/n/15,rr:rr/n/15,br:Math.log2(1+br*4+((p.b0>>3&7)/3)),mul}; }
/* walk several parsed songs and collect their FM voices and drum samples */
function extractBank(name,songs){ const P=new Map(),D=new Map(); for(const s of songs){ const st=fresh(); for(let i=0;i<s.ev.length;i+=4){ const port=s.ev[i+1],r=s.ev[i+2],v=s.ev[i+3]; const was=st.key.slice(); apply(st,port,r,v); if(port===0&&r===0x28&&(v&3)<3&&v>>4){ const c=(v&3)+(v&4?3:0); if(was[c]) continue; if(c===5&&st.g[0x2B]&0x80) continue; const k=patchKey(st.op[c],st.b0[c]); let p=P.get(k); if(!p){ p={op:[...st.op[c]],b0:st.b0[c],b4:st.b4[c]&0x37,n:0,note:0,tl:127,tls:[]}; P.set(k,p); } p.n++; p.note+=noteOf(st.fh[c],st.fl[c]); const m=minTL(st.op[c],st.b0[c]); p.tls.push(m); if(m<p.tl){ p.tl=m; p.op=[...st.op[c]]; } } }
    for(const d of drums(s)) if(!D.has(d.id+name)) D.set(d.id+'/'+D.size,d); }
  const patches=[...P.values()].filter(p=>p.n>0).sort((a,b)=>b.n-a.n).slice(0,48).map(p=>{ p.tls.sort((a,b)=>a-b); return {op:p.op,b0:p.b0,b4:p.b4,n:p.n,note:+(p.note/p.n).toFixed(1),ref:p.tls[p.tls.length>>1]}; });
  const seen=[]; for(const d of D.values()){ if(!seen.some(e=>Math.abs(e.len-d.len)<0.004&&Math.abs(e.z-d.z)<0.01)) seen.push(d); }
  return {name,patches,drums:seen.slice(0,24).map(d=>({len:d.len,z:d.z,pk:d.pk,pcm:Buffer.from(Int8Array.from(d.pcm,x=>Math.max(-127,Math.min(127,Math.round(x*127)))).buffer).toString('base64')}))}; }
const DR=22050;
function drums(s){ const out=new Map(); if(!s.trig.length) return []; let i=0; const d=s.dac; for(let k=0;k<s.trig.length;k++){ const t0=s.trig[k].t,t1=k+1<s.trig.length?s.trig[k+1].t:s.total; while(i<d.length&&d[i]<t0) i+=2; let j=i,last=t0; const pcm=[]; let v=0x80; while(j<d.length&&d[j]<t1&&d[j]-last<900){ last=d[j]; const at=Math.floor((d[j]-t0)*DR/44100); while(pcm.length<at&&pcm.length<DR*2) pcm.push((v-128)/128); v=d[j+1]; j+=2; } i=j; if(pcm.length<120) continue; const old=out.get(s.trig[k].id); if(old&&old.pcm.length>=pcm.length) continue; let m=0; for(const x of pcm)m+=x; m/=pcm.length; let z=0,pk=0; for(let q=1;q<pcm.length;q++){ if((pcm[q]-m)*(pcm[q-1]-m)<0) z++; pk=Math.max(pk,Math.abs(pcm[q]-m)); } if(pk<0.02) continue; out.set(s.trig[k].id,{id:s.trig[k].id,pcm:pcm.map(x=>x-m),len:pcm.length/DR,z:z/pcm.length,pk}); }
  return [...out.values()].filter(d=>d.len<1.9); }
/* pick, for every voice in the song, the closest-behaving voice of the other game */
function mapPatches(own,bank){ const used=new Map(),m=new Map(); if(!bank.patches.length) return m; const T=bank.patches.map(p=>({p,f:features(p)}));
  for(const o of own){ const f=features(o); let b=null,bd=1e9; for(const t of T){ const oct=Math.round(Math.log2(t.f.mul/f.mul)); const d=3*Math.abs(f.ar-t.f.ar)+2.2*Math.abs(f.d1-t.f.d1)+1.5*Math.abs(f.d2-t.f.d2)+2.5*Math.abs(f.sl-t.f.sl)+Math.abs(f.rr-t.f.rr)+0.5*Math.abs(f.br-t.f.br)+Math.abs(o.note-t.p.note)/9+(used.get(t)||0)*0.45+Math.abs(oct)*0.1-Math.min(0.3,t.p.n/2000); if(d<bd){bd=d;b=t;} } used.set(b,(used.get(b)||0)+1); m.set(patchKey(o.op,o.b0),{p:b.p,oct:Math.round(Math.log2(b.f.mul/f.mul)),ref:o.ref}); } return m; }
function swap(song,bank){ const own=extractBank('own',[song]); const map=mapPatches(own.patches,bank); const st=fresh(),out=[]; const cur=new Array(6).fill(null); const chip=new Map();
  const put=(t,port,r,v)=>{ out.push(t,port,r,v); };
  const sendVol=(t,c)=>{ const m=cur[c]; if(!m) return; const port=c>2?1:0,b=c%3,cs=carr(m.p.b0); const delta=minTL(st.op[c],st.b0[c])-m.ref; const base=minTL(m.p.op,m.p.b0),lift=Math.min(m.p.ref,m.ref+4)-base; for(let i=0;i<4;i++) if(cs>>i&1){ const tl=Math.max(0,Math.min(127,(m.p.op[4+i]&127)+lift+delta)); const k=c*4+i; if(chip.get(k)!==tl){ chip.set(k,tl); put(t,port,0x40+i*4+b,tl); } } };
  const freq=(t,c)=>{ const m=cur[c]; let h=st.fh[c]; if(m&&m.oct){ const bl=Math.max(0,Math.min(7,(h>>3&7)-m.oct)); h=h&7|bl<<3; } const port=c>2?1:0; put(t,port,0xA4+c%3,h); put(t,port,0xA0+c%3,st.fl[c]); };
  for(let i=0;i<song.ev.length;i+=4){ const t=song.ev[i],port=song.ev[i+1],r=song.ev[i+2],v=song.ev[i+3]; const pk=st.key.slice(); apply(st,port,r,v);
    if(port===2){ put(t,2,0,v); continue; } if(r<0x30){ if(r===0x28&&(v&3)<3&&v>>4){ const c=(v&3)+(v&4?3:0); if(!pk[c]){ const m=map.get(patchKey(st.op[c],st.b0[c])); if(m&&cur[c]!==m){ cur[c]=m; const b=c%3,q=c>2?1:0; put(t,q,0xB0+b,m.p.b0); for(let k=0;k<28;k++) if(!(k>=4&&k<8&&(carr(m.p.b0)>>(k-4)&1))) put(t,q,OPR[k>>2]+(k&3)*4+b,m.p.op[k]); for(let k=0;k<4;k++) chip.delete(c*4+k); put(t,q,0xB4+b,st.b4[c]&0xC0|m.p.b4); freq(t,c); } sendVol(t,c); } } put(t,port,r,v); continue; }
    if((r&3)===3&&r<0xA8) continue; const c=chOf(port,r),h=r&0xF0; if(!cur[c]){ put(t,port,r,v); continue; } if(h===0x40) sendVol(t,c); else if(h===0xA0){ if(r>=0xA8) put(t,port,r,v); else if(r<0xA4) freq(t,c); } else if(r>=0xB4) put(t,port,r,v&0xC0|cur[c].p.b4); }
  let dac=song.dac; const own2=drums(song); if(bank.drums.length&&own2.length&&song.trig.length){ const T=bank.drums.map(d=>({...d,s:new Int8Array(Buffer.from(d.pcm,'base64'))})); const pick={}; for(const d of own2){ let b=T[0],bd=1e9; for(const t of T){ const e=Math.abs(Math.log((t.z+0.01)/(d.z+0.01)))*2+Math.abs(Math.log((t.len+0.03)/(d.len+0.03)))*0.8; if(e<bd){bd=e;b=t;} } pick[d.id]=b; }
    dac=[]; song.trig.forEach((g,k)=>{ const s=pick[g.id]; if(!s) return; const end=k+1<song.trig.length?song.trig[k+1].t:song.total; for(let q=0;q<s.s.length;q++){ const t=g.t+q*2; if(t>=end) break; dac.push(t,s.s[q]+128); } dac.push(Math.min(end,g.t+s.s.length*2),0x80); }); }
  return {...song,ev:out,dac}; }
/* ---- meters ---- */
class Env{ constructor(){ this.a=new Float32Array(11).fill(96); this.ph=new Uint8Array(11); }
  tick(st,ons,pcmPk){ const o=new Uint8Array(24); for(let c=0;c<6;c++){ const op=st.op[c],b0=st.b0[c]; let k=3; let best=127; for(let i=0;i<4;i++) if(carr(b0)>>i&1){ const tl=op[4+i]&127; if(tl<best){best=tl;k=i;} } const dr=x=>x?Math.pow(2,(x-13)/2)*0.4:0; if(ons>>c&1){ this.a[c]=0; this.ph[c]=1; } if(st.key[c]){ const sl=(op[20+k]>>4)*3; this.a[c]+=this.a[c]<sl?Math.min(dr(op[12+k]&31),24):Math.min(dr(op[16+k]&31),24); } else this.a[c]+=Math.max(3,dr((op[20+k]&15)*2+1)); this.a[c]=Math.min(96,this.a[c]); const db=best*0.75+this.a[c]; const lv=Math.max(0,Math.round(127-db*2.1)); o[c]=c===5&&st.g[0x2B]&0x80?0:lv; if(o[c]>8) o[12+c]=Math.max(1,Math.min(127,Math.round(noteOf(st.fh[c],st.fl[c])))); }
    for(let c=0;c<4;c++){ o[6+c]=(15-st.psg.v[c])*8; if(o[6+c]&&c<3&&st.psg.t[c]) o[18+c]=Math.max(1,Math.min(127,Math.round(69+12*Math.log2(3579545/32/st.psg.t[c]/440)))); else if(o[6+c]) o[18+c]=60; } o[10]=Math.min(127,Math.round(pcmPk*150)); if(o[10]>30) o[22]=36; return o; } }
/* ---- stream writer ---- */
const ser=(list)=>{ const o=[]; let i=0; while(i<list.length){ const [p]=list[i]; if(p===2){ o.push(4,list[i][2]); i++; continue; } let n=0; while(i+n<list.length&&list[i+n][0]===p&&n<120) n++; o.push(p===0?2:3,n); for(let k=0;k<n;k++) o.push(list[i+k][1],list[i+k][2]); i+=n; } return o; };
function snapshot(st){ const l=[]; l.push([0,0x22,st.g[0x22]],[0,0x27,st.g[0x27]&0xC0],[0,0x2B,st.g[0x2B]&0x80]); for(let c=0;c<6;c++){ const p=c>2?1:0,b=c%3; l.push([p,0xB0+b,st.b0[c]],[p,0xB4+b,st.b4[c]]); for(let i=0;i<28;i++) l.push([p,OPR[i>>2]+(i&3)*4+b,st.op[c][i]]); l.push([p,0xA4+b,st.fh[c]],[p,0xA0+b,st.fl[c]]); } for(const r of [0xAC,0xA8,0xAD,0xA9,0xAE,0xAA]) if(r in st.f3) l.push([0,r,st.f3[r]]); l.sort((a,b)=>a[0]-b[0]); for(let c=0;c<6;c++) l.push([0,0x28,st.key[c]<<4|(c>2?c+1:c)]); for(let c=0;c<3;c++) l.push([2,0,0x80|c<<5|st.psg.t[c]&15],[2,0,st.psg.t[c]>>4&63]); l.push([2,0,0xE0|st.psg.n]); for(let c=0;c<4;c++) l.push([2,0,0x90|c<<5|st.psg.v[c]]); return [...ser(l),0]; }
function framesOf(song,r,gain){ const T=r.S/S.rate(r)*44100,slot=T/48; const n=Math.max(2,Math.ceil(song.total/T)); const pcm=renderDac(song.dac.map((v,i)=>i&1?v:v+840),song.total+840,r,gain); const st=fresh(),env=new Env(),fr=[]; let i=0; const last={}; const loopF=song.loop>=0?Math.round(song.loop/T):-1; const hasDac=song.dac.length>0;
  for(let f=0;f<n;f++){ const snap=(f%4===0||f===loopF)?snapshot(st):null; const ev=[]; let idle=0; const meta=new Uint8Array(96);
    if(f===loopF) for(const k in last) delete last[k];
    for(let s=0;s<48;s++){ const end=(f*48+s+1)*slot; const l=[]; let ons=0; while(i<song.ev.length&&song.ev[i]<end){ const p=song.ev[i+1],a=song.ev[i+2]; let v=song.ev[i+3]; i+=4; if(p<2){ if(a===0x24||a===0x25||a===0x26||a===0x2A||a<0x22||(a>0x2B&&a<0x30)||a>0xB6||(a>=0x30&&(a&3)===3&&a<0xA8)||(a>=0xA8&&p)) { if(!(a===0x22)) continue; } if(a===0x27) v&=0xC0; if(a===0x2B) v&=0x80; if(a===0x28&&v>>4&&(v&3)<3){ const c=(v&3)+(v&4?3:0); if(!st.key[c]) ons|=1<<c; } apply(st,p,a,v); const k=p*256+a; if(a!==0x28&&(a<0xA0||a>0xAF)){ if(last[k]===v) continue; last[k]=v; } } else apply(st,2,0,v); l.push([p,a,v]); }
      this_ons|=ons; if(l.length){ if(idle){ ev.push(1,idle); } ev.push(...ser(l)); idle=0; } idle++;
      if(s%12===11){ let pk=0; const a=f*r.S+Math.floor((s-11)/48*r.S),b=f*r.S+Math.floor((s+1)/48*r.S); if(hasDac) for(let q=a;q<b;q+=3) pk=Math.max(pk,Math.abs(pcm[q]||0)); meta.set(env.tick(st,this_ons,pk),(s-11)/12*24); this_ons=0; } }
    ev.push(0); if(ev.length>4300) throw new Error('A passage in this song sends more notes per second than the player can handle'); fr.push({snap,ev,meta}); }
  return {fr,pcm,n,loopF,hasDac}; }
let this_ons=0;
/* variants: [song, song2...]; returns {data,nframes,loop,spf} */
function buildStream(variants,{drumGain=0.8,onProgress}={}){ const r=S.RATES.hi; let V=variants.slice(0,4).map(s=>framesOf(s,r,drumGain)); const n=V[0].n; const al=x=>(x+3)&~3;
  const size=f=>{ let o=64; V.forEach(v=>{ const q=v.fr[Math.min(f,v.n-1)]; o+=r.S+96+al(q.ev.length)+(q.snap?al(q.snap.length):0); }); return o; };
  let max=0; for(;;){ max=0; for(let f=0;f<n;f++) max=Math.max(max,size(f)); if(max<=10240) break; if(V.length===1) throw new Error('Song is too dense for the disc stream'); V=V.slice(0,-1); }
  const spf=Math.max(2,Math.ceil(max/2048)),fb=spf*2048; const data=new Uint8Array(2048+n*fb); const loop=V[0].loopF>=0?V[0].loopF:0xFFFFFFFF; data.set(S.header({type:2,spf,nframes:n,loop,r,nvar:V.length})); const est=V.map(()=>({}));
  for(let f=0;f<n;f++){ const b=data.subarray(2048+f*fb,2048+(f+1)*fb); w16(b,0,0x4D46); w32(b,4,f); let o=64; V.forEach((v,k)=>{ const q=v.fr[Math.min(f,v.n-1)],h=8+k*12; w16(b,h,o); S.pcm(v.pcm,f*r.S,r.S,b,o,est[k]); o+=r.S; w16(b,h+10,o); b.set(q.meta,o); o+=96; w16(b,h+2,o); w16(b,h+4,q.ev.length); b.set(q.ev,o); o+=al(q.ev.length); if(q.snap){ w16(b,h+6,o); w16(b,h+8,q.snap.length); b.set(q.snap,o); o+=al(q.snap.length); } }); }
  return {data,nframes:n,loop,spf,nvar:V.length,seconds:n/S.fps(r)}; }
module.exports={parse,extractBank,swap,buildStream,mapPatches,features};
