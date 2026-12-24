'use strict';
// 8-bit square-law delta sound for the 32X's PWM output. One picture (1/15 s) holds N samples per channel.
const {w16}=require('./screens'),S=require('./stream');
const N=1472,CLOCK={NTSC:23011361,PAL:22801467},FPS=S.fps(S.RATES.hi),RATE=N*FPS; const cycle=pal=>Math.round(CLOCK[pal?'PAL':'NTSC']/RATE)+1; const bytes=ch=>16+ch*(4+N);
const SQ=Int32Array.from({length:128},(_,i)=>2*i*i);
/* square-law delta: even codes are a value, odd codes add to the last value. Error is pushed gently towards high notes */
function chan(get,b,o,st){ let v=st.v|0,f=st.f||0; w16(b,o,v&65535); b[o+2]=b[o+3]=0; o+=4; for(let k=0;k<N;k++){ const x=Math.max(-32000,Math.min(32000,get(k)*32000)),w=x-f*.5; let best=0,bv=0,be=1e12; for(let odd=0;odd<2;odd++){ const base=odd?v:0,d=w-base,s=d<0?-1:1; let m=Math.floor(Math.sqrt(Math.abs(d)/2)); if((m&1)!==odd) m--; for(let t=m;t<=m+2;t+=2){ if(t<0||t>127) continue; const y=base+s*SQ[t]; if(y>32767||y<-32768) continue; const e=Math.abs(y-w); if(e<be){ be=e; bv=y; best=s*t; } } } v=bv; f=v-w; b[o+k]=best&255; } st.v=v; st.f=f; }
/* writes the 16-byte packet header and sound; f(channel,sample) gives -1..1 */
function packet(b,o,{ch=2,pal,f,st,flags=0,bw=0,bh=0,words}){ w16(b,o,cycle(pal)); w16(b,o+2,N); w16(b,o+4,(ch===2?2:0)|flags); w16(b,o+6,bw<<8|bh); w16(b,o+14,words??bytes(ch)>>1); for(let c=0;c<ch;c++) chan(k=>f(c,k),b,o+16+c*(4+N),st[c]??={}); }
module.exports={N,FPS,RATE,cycle,bytes,packet};
