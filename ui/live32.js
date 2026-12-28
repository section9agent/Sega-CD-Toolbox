'use strict';
// Runs the real 32X graphics program inside the app, for the live 32X previews.
class Live32{
  async load(){ if(this.x) return this; Live32.mod??=await WebAssembly.compile(await scd.emuWasm()); Live32.bin??=new Uint8Array(await scd.marsBin()); const imp={}; for(const i of WebAssembly.Module.imports(Live32.mod)) (imp[i.module]??={})[i.name]=()=>0; const x=(await WebAssembly.instantiate(Live32.mod,imp)).exports; x._initialize?.(); this.buf=x.m32_buf(); this.x=x; const p=Live32.bin,n=(p[0x30]<<24|p[0x31]<<16|p[0x32]<<8|p[0x33])>>>0; this.mem().set(p.subarray(0,n),this.buf); x.m32_start(n); this.run(2); this.put(11,0,p.subarray(n)); return this; }
  mem(){ return new Uint8Array(this.x.memory.buffer); }
  put(what,off,d){ for(let i=0;i<d.length;i+=0x4000){ const c=d.subarray(i,i+0x4000); let w=what,o=off+i; if(what===2&&o>=65536){ w=6; o-=65536; } this.mem().set(c,this.buf); this.x.m32_data(w,o,0,c.length>>1); } }
  /* until the 32X has worked off its commands */
  wait(){ let n=0; do this.run(1); while(!this.x.m32_idle()&&++n<200); }
  /* s: {scr, art, ax, ay, hide, wid} */
  show(s){ const x=this.x,r=o=>s.scr[o]<<8|s.scr[o+1]; x.m32_cmd(11,0,0); this.wait(); this.put(7,0,s.scr.subarray(64,576)); x.m32_cmd(8,0,256); this.wait(); const p=new Uint8Array(32); p.set(s.scr.subarray(4,20)); p.set(s.scr.subarray(24,40),16); this.put(7,512,p); let o=2048; const f=r(20); if(f&2){ this.put(3,0,s.scr.subarray(o,o+16384)); o+=16384; } if(f&1) this.put(2,0,s.scr.subarray(o,o+71680)); if(f&4) this.put(2,0,s.scr.subarray(o,o+35840)); x.m32_cmd(7,r(6)|(f&4?0x8000:0),1); this.wait(); if(s.art){ this.put(4,0,s.art.subarray(2048)); this.put(7,0,s.art.subarray(8,200)); x.m32_cmd(8,160,96); this.wait(); x.m32_cmd(9,(s.ax||0)>>1<<8|(s.ay||0),s.hide?0:128); }
    for(const w of s.wid||[]){ const k=w[0]<<8|w[1]; this.put(5,k*80,w.subarray(2)); x.m32_cmd(16,k,0); } this.meters=!!s.wid?.length; x.m32_cmd(10,32,1); this.run(4); }
  run(n){ while(n--) this.x.m32_field(0,-1); }
  frame(vu){ const x=this.x; if(vu){ if(this.meters){ const t=performance.now()/1000,m=new Uint8Array(24); for(let i=0;i<11;i++){ m[i]=Math.max(0,i===10?vu[0]:i===9?vu[1]:45+40*Math.sin(t*(1.7+i*.31)+i)+30*Math.sin(t*(3.1+i*.2))); m[12+i]=Math.min(127,m[i]+8); } this.put(9,0,m); } this.mem().set(vu,this.buf+200000); } x.m32_field(1,vu?200000:-1); return new ImageData(new Uint8ClampedArray(x.memory.buffer,x.emu_fb(),320*224*4).slice(),320,224); }
}
/* keeps one canvas moving while `alive` says so; every = fields per drawn picture */
Live32.play=async(l,cv,alive,vu,every=2,hold)=>{ const g=cv.getContext('2d'); cv.width=320; cv.height=224; const id=l.tok=(l.tok||0)+1,still=matchMedia('(prefers-reduced-motion:reduce)').matches; let last=0; const f=now=>{ if(l.tok!==id||!cv.isConnected||!alive()) return; if(now-last>=every*16.6-3&&!(hold&&hold()&&last)){ last=now; l.run(every-1); g.putImageData(l.frame(vu&&vu(now/1000)),0,0); } if(!still) requestAnimationFrame(f); }; f(1e9); last=0; };
const fakeVu=t=>[Math.max(0,1-(t*2%1)*3)*120|0,Math.max(0,1-((t*2+.5)%1)*4)*80|0,60+Math.sin(t*3)*50|0,60+Math.sin(t*4.1+1)*50|0,60+Math.sin(t*2.3+2)*50|0,50+Math.sin(t*5)*45|0];
