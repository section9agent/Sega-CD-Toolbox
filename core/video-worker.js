'use strict';
const {parentPort}=require('worker_threads'); const {Enc}=require('./enc'); const {w16,w32}=require('./screens'); const enc=new Enc();
parentPort.on('message',({id,frames,first,tw,th,audioBytes,dither})=>{ const n=tw*th,ab=(n+1>>1)+(n+1>>1&1),size=10240,fb=tw*th*192,count=frames.length/fb; const out=new Uint8Array(count*size); enc.reset();
  for(let f=0;f<count;f++){ const o=f*size,budget=size-112-ab-audioBytes; const r=enc.frame(frames.subarray(f*fb,f*fb+fb),tw,th,budget,dither); w16(out,o,0x5646); w32(out,o+4,first+f); for(let i=0;i<48;i++) w16(out,o+16+i*2,r.pal[i]); for(let i=0;i<n;i+=2) out[o+112+(i>>1)]=r.attr[i]<<4|r.attr[i+1]; out.set(r.data,o+112+ab); }
  parentPort.postMessage({id,out},[out.buffer]); });
