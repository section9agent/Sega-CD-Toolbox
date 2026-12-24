'use strict';
// Loads the WASM picture encoder. Works in Node (main process, workers).
const fs=require('fs'),path=require('path');
class Enc{
  constructor(){ const mod=new WebAssembly.Module(fs.readFileSync(path.join(__dirname,'enc.wasm')));
    const imp={}; for(const i of WebAssembly.Module.imports(mod)){ (imp[i.module]??={})[i.name]=()=>0; }
    this.x=new WebAssembly.Instance(mod,imp).exports; if(this.x._initialize) this.x._initialize(); }
  u8(p,n){ return new Uint8Array(this.x.memory.buffer,p,n); }
  pal(){ return new Uint16Array(this.x.memory.buffer,this.x.p_pal(),64).slice(); }
  reset(){ this.x.reset_state(); }
  frame(rgb,tw,th,budget,dither=8,np=3){ this.u8(this.x.p_in(),rgb.length).set(rgb); const n=this.x.enc_frame(tw,th,budget,dither,np);
    return {data:this.u8(this.x.p_out(),n),attr:this.u8(this.x.p_attr(),tw*th),pal:this.pal()}; }
  image(rgb,tw,th,np,dither=10){ this.u8(this.x.p_in(),rgb.length).set(rgb); const n=this.x.enc_image(tw,th,np,dither);
    return {tiles:this.u8(this.x.p_out(),n*32).slice(),attr:this.u8(this.x.p_attr(),n).slice(),pal:this.pal()}; }
}
module.exports={Enc};
