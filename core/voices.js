'use strict';
// Sound programs this app knows. A game's sound processor reads its effects and voice recordings straight out of the cartridge.
// Without the cartridge, the effects data moves into the console's memory and the voices play on the Sega CD's own sample chip.
const RATE=6080,FD=Math.round(RATE/(12500000/384)*2048); /* two 4-bit steps of the original become one 8-bit step */
/* the driver found in Konami's games of 1992: 4-bit samples, commands $C0-$DF */
function konami(rom){ const sig=Buffer.from('3afc0221006006080fda2705360010f8c32b05','hex'); const at=rom.indexOf(sig); if(at<0x514) return null; const d=at-0x514; const z=a=>rom[d+a];
  if(rom.subarray(d+0x2FD,d+0x302).toString('hex')!=='d6c0210240'||rom.subarray(d+0x316,d+0x319).toString('hex')!=='2148b6'||z(0x2FC)*0x8000+0x8000>rom.length) return null;
  const lo=z(0x2FC)*0x8000,other=z(0x2FB)*0x8000; let same=0; while(same<0x8000&&rom[lo+same]===rom[other+same]) same++; const size=0x3A40; if(same<0x3710) return null;
  /* the second bank holds the same start and, further up, the empty tracks both use */
  const patch=[0x2FC,0x16FF]; for(let a=0x2D8;a<0x2FC;a++) patch.push(a);
  const v=[]; for(let i=0;i<32;i++){ const e=lo+0x3648+i*6; const a=rom[e+5]*0x8000+(rom[e+1]|(rom[e+2]&0x7F)<<8),len=rom.readUInt16LE(e+3); v.push(len>64&&a+len<=rom.length?{n:i,prio:rom[e],a,len}:null); }
  return {name:'Konami 1992',data:[other,size],patch:patch.map(a=>d+a),code:[[d+0x2FD,[0x32,0xF0,0x17,0xC9]]],box:0xA017F0,port:0xA01A00,first:0xC0,voices:v}; }
/* Streets of Rage 2: difference-coded 4-bit samples in four banks, each with its own list, sample 9 and up = command $8A and up */
function sor2(rom){ const sig=Buffer.from('f331f41faf32fd1f2afa1fcdb001','hex'),d=rom.indexOf(sig); if(d<0||rom.readUInt16BE(d+0x1FF8)!==0x0080) return null; const base=(rom[d+0x1FFA]<<1|rom[d+0x1FFB]>>7)*0x8000; if(base+0x20000>rom.length) return null; const v=[];
  for(let b=0;b<4;b++){ const g=base+b*0x8000,n=rom.readUInt16LE(g)/5; if(n!==(n|0)||n>40) return null; for(let k=0;k<n;k++){ const e=g+k*5,a=g+(rom.readUInt16LE(e)&0x7FFF),len=rom.readUInt16LE(e+2),B=rom[e+4]; v.push(len>24&&len<0x4000&&B?{n:v.length,prio:1,a,len,B,rate:Math.round(3579545/(218+13*B))}:null); } }
  if(v.length>64) return null; const pcm=q=>{ const t=rom.subarray(q.a,q.a+16),o=[]; let c=0x80,last=0; const go=n=>{ if(n){ last=t[n]; c=c+last&255; o.push(c); } else for(let k=t[0]||256;k-->0;){ c=c+last&255; o.push(c); } }; for(let i=q.a+16;i<q.a+q.len&&o.length<40000;i++){ go(rom[i]>>4); go(rom[i]&15); } return o; };
  /* the drawing of the health bars must not be cut in two by the picture interrupt: on the disc it runs a little later than on the cartridge */
  const calls=[[0x5E10,0x6100],[0x7696,0x6100],[0x7A32,0x6100],[0x1019C,0x4EB9]].filter(([a,op])=>rom.readUInt16BE(a)===op&&(op===0x6100?a+2+rom.readInt16BE(a+2):rom.readUInt32BE(a+2))===0x1DAE).map(x=>x[0]);
  return {name:'Streets of Rage 2',data:null,patch:[],port:0xA01FFF,first:0x8A,voices:v,pcm,calm:calls}; }
const KNOWN=[konami,sor2];
function find(rom){ for(const f of KNOWN){ const r=f(rom); if(r) return r; } return null; }
/* sign and size, the way the sample chip wants it; 255 means the end */
const conv=b=>{ const v=((b&15)+(b>>4))*8-120; return v>=0?0x80|Math.min(126,v):-v; };
/* CHIP bytes live in the sample chip all the time; what does not fit waits in 32 KB of program memory and is copied over when it is asked for */
const PRG=0x8000;
const sm=x=>{ const v=Math.max(-126,Math.min(126,Math.round(x))); return v>=0?0x80|v:-v; };
/* decoded samples: each keeps its own speed, up to a limit that lets everything the game was heard to use fit */
function pack8(rom,s,used){ const U=[]; for(const v of s.voices) if(v){ let u=U.find(u=>u.a===v.a&&u.len===v.len); if(!u){ u={a:v.a,len:v.len,src:s.pcm(v),want:0,rate:v.rate}; U.push(u); } u.rate=Math.max(u.rate,v.rate); /* the same recording at another speed */ if(used&&used(v)) u.want=1; v.u=u; }
  U.sort((a,b)=>b.want-a.want||s.voices.findIndex(v=>v&&v.u===a)-s.voices.findIndex(v=>v&&v.u===b)); const pad=n=>n+2+255&~255; let best=null;
  for(const cap of [13000,11000,9500,8500,7500,6500,5500]){ for(const u of U){ u.r=Math.min(u.want?cap:Math.min(cap,5500),u.rate); u.n=Math.floor(u.src.length*u.r/u.rate); u.at=u.prg=undefined; } const inPrg=[]; let prg=0,at=0; const W=U; /* the longest wanted ones wait in program memory */ for(const u of [...W].sort((a,b)=>b.want-a.want||b.n-a.n)) if(u.n<14000&&u.n>1500&&prg+u.n+3<=PRG){ u.prg=prg; prg+=u.n+3&~3; inPrg.push(u); } const land=Math.max(0,...inPrg.map(u=>pad(u.n))),room=0x10000-0x100-land; let lost=0; for(const u of U) if(u.prg===undefined){ if(at+pad(u.n)>room){ if(u.want) lost++; continue; } u.at=at; at+=pad(u.n); } best={room,at,prg,inPrg,cap}; if(!lost) break; }
  const chip=Buffer.alloc(0x10000),mem=Buffer.alloc(PRG); chip[0xFFFF]=chip[0xFFFE]=255; const tab=Buffer.alloc(64*10); let missing=0; for(const u of U){ if(u.at===undefined&&u.prg===undefined) continue; const k=u.rate/u.r,o=u.at!==undefined?chip:mem,p=u.at!==undefined?u.at:u.prg; for(let i=0;i<u.n;i++){ let x=0,c=0; for(let j=Math.floor(i*k);j<Math.max(Math.floor(i*k)+1,Math.floor((i+1)*k))&&j<u.src.length;j++){ x+=u.src[j]-128; c++; } o[p+i]=sm(c?x/c:0); } if(o===chip) o[p+u.n]=o[p+u.n+1]=255; }
  s.voices.forEach((v,i)=>{ if(!v) return; const u=v.u,o=i*10; if(u.at===undefined&&u.prg===undefined){ missing++; return; } tab[o]=v.prio; tab[o+1]=u.at!==undefined?1:2; tab.writeUInt16BE(u.at!==undefined?u.at:u.prg>>2,o+2); tab.writeUInt16BE(u.n,o+4); const q=u.r*v.rate/u.rate; tab.writeUInt16BE(Math.round(q/(12500000/384)*2048),o+6); tab.writeUInt16BE(Math.ceil(u.n*60/q)+1,o+8); });
  return {file:Buffer.concat([chip,mem]),table:tab,landing:best.room,missing,cap:best.cap,bytes:best.at+best.prg}; }
function pack(rom,s,wanted,used){ if(s.pcm) return pack8(rom,s,used); const uniq=[]; for(const v of s.voices) if(v){ let u=uniq.find(u=>u.a===v.a&&u.len>=v.len); if(!u){ u=uniq.find(u=>v.a>u.a&&v.a+v.len<=u.a+u.len&&!((v.a-u.a)&255)); } if(!u){ const w=uniq.find(u=>u.a===v.a); if(w){ w.len=v.len; u=w; } } if(!u){ u={a:v.a,len:v.len,want:0}; uniq.push(u); } if(!wanted||wanted.has(v.n)) u.want=1; v.u=u; }
  uniq.sort((a,b)=>b.want-a.want||b.len-a.len); const r=u=>u.len+2+255&~255; let prg=0; const inPrg=[]; for(const u of uniq) if(u.want&&prg+u.len+3<=PRG&&u.len>7000&&u.len<9000){ u.prg=prg; prg+=u.len+3&~3; inPrg.push(u); } for(const u of [...uniq].reverse()) if(u.prg===undefined&&prg+u.len+3<=PRG&&u.len>1500){ u.prg=prg; prg+=u.len+3&~3; inPrg.push(u); }
  const land=Math.max(0,...inPrg.map(r)); const room=0x10000-0x100-land; let at=0; const lost=[]; for(const u of uniq) if(u.prg===undefined){ if(at+r(u)>room){ lost.push(u); continue; } u.at=at; at+=r(u); }
  const chip=Buffer.alloc(0x10000); chip[0xFFFF]=chip[0xFFFE]=255; for(const u of uniq) if(u.at!==undefined){ for(let i=0;i<u.len;i++) chip[u.at+i]=conv(rom[u.a+i]); chip[u.at+u.len]=chip[u.at+u.len+1]=255; }
  const mem=Buffer.alloc(PRG); for(const u of inPrg) for(let i=0;i<u.len;i++) mem[u.prg+i]=conv(rom[u.a+i]);
  const tab=Buffer.alloc(64*10); let missing=0; s.voices.forEach((v,i)=>{ if(!v) return; const u=v.u; if(u.at===undefined&&u.prg===undefined){ missing++; return; } const o=i*10; tab[o]=v.prio; tab[o+1]=u.at!==undefined?1:2; tab.writeUInt16BE(u.at!==undefined?u.at+(v.a-u.a):u.prg+(v.a-u.a)>>2,o+2); tab.writeUInt16BE(v.len,o+4); tab.writeUInt16BE(FD,o+6); tab.writeUInt16BE((v.len*60/RATE|0)+1,o+8); });
  return {file:Buffer.concat([chip,mem]),table:tab,landing:room,missing,bytes:at+prg}; }
module.exports={find,pack,PRG};
