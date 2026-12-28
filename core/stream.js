'use strict';
const {w16,w32}=require('./screens');
const PCMCLK=12500000/384/2048; // Hz per frequency step on the RF5C164
const RATES={hi:{S:1460,FD:1376},lo:{S:1060,FD:999}};
const rate=r=>r.FD*PCMCLK, fps=r=>rate(r)/r.S;
function header({type,spf,nframes,loop=0xFFFFFFFF,r,ch=1,tw=0,th=0,nvar=1,twice=0}){ const b=new Uint8Array(2048); b.set([83,67,83,84]); w16(b,4,type); w16(b,6,spf); w32(b,8,nframes); w32(b,12,0); w32(b,16,loop); [r.S,r.FD,ch,tw,th,nvar,twice,255].forEach((v,i)=>w16(b,20+i*2,v)); return b; }
// signed 8-bit value -> chip's sign+magnitude byte (0xFF is reserved as the loop marker)
const sm=v=>{ v=v<-127?-127:v>127?127:v; return v>=0?(v>126?0xFE:0x80|v):-v; };
function pcm(f32,off,n,out,o,st){ for(let i=0;i<n;i++){ const x=(f32[off+i]||0)*127+(st.e||0)*0.6; const q=Math.max(-127,Math.min(126,Math.round(x))); st.e=Math.max(-1,Math.min(1,x-q)); out[o+i]=sm(q); } }
module.exports={PCMCLK,RATES,rate,fps,header,sm,pcm};
