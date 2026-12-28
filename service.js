'use strict';
// Background process: every slow job runs here so the window never freezes.
const path=require('path'); const V=require('./core/video'),P=require('./core/project'),G=require('./core/vgm'),C=require('./core/compile'),Ch=require('./core/chapters'),Th=require('./core/themes'),Sc=require('./core/screens'),T32=require('./core/themes32'),S32=require('./core/screens32'),T=require('./core/toc'),fs=require('fs'); const {Enc}=require('./core/enc'),Cj=require('./core/cjk');
const jobs=new Map(); let watched=''; const Ct=()=>require('./core/cartproj'); let enc; const th={};
const api={
  init:({ffmpeg,watched:w})=>{ watched=w; V.setFfmpeg(ffmpeg); return true; },
  probe:async f=>{ const i=await V.probe(f); let thumb=null; try{ thumb=await V.still(f,Math.min(i.duration*.25,90),160,112); }catch{} return {...i,thumb,shape:V.shape(i.dar)}; },
  still:({file,time})=>V.still(file,time,320,224),
  chapters:f=>{ const o=typeof f==='string'?{file:f}:f; const c=Ch.parse(Cj.decode(fs.readFileSync(o.file),o.enc)); if(!c.length) throw new Error('No chapter times found in that file'); return c; },
  vgm:f=>{ const s=G.parse(fs.readFileSync(f)); return {seconds:(s.total/44100),loop:s.loop>=0,title:s.gd3.title||s.gd3.titleJ||'',game:s.gd3.game||s.gd3.gameJ||'',author:s.gd3.author||s.gd3.authorJ||'',titleJ:s.gd3.titleJ||'',gameJ:s.gd3.gameJ||'',authorJ:s.gd3.authorJ||'',other:s.other,missing:s.missing,sys:s.pwm.length?'32X':s.rf.length?'SEGA CD':s.neo?(!s.gd3.system||/neo.?geo/i.test(s.gd3.system)?'NEO GEO':'ARCADE'):s.chips.ym2612?'GENESIS':/game gear/i.test(s.gd3.system||'')?'GAME GEAR':/sg-?1000/i.test(s.gd3.system||'')?'SG-1000':'MASTER SYS',mars:s.pwm.length>0,plain:!!(s.chips.ym2612||s.chips.psg||s.rf.length||s.opll.length||s.neo)}; },
  bank:({name,files})=>{ const b=G.extractBank(name,files.map(f=>G.parse(fs.readFileSync(f)))); if(!b.patches.length&&!b.drums.length) throw new Error('No FM instruments or drum samples found in those files'); return {...b,patches:b.patches.map(p=>({...p,id:G.voiceId(p)})),drums:b.drums.map(d=>({...d,id:G.drumId(d)}))}; },
  preview:async({project,what})=>P.preview(project,what),
  scene32:({project,what})=>P.scene32(project,what),
  looks32:kind=>(kind==='visuals'?T32.VIS32:T32.LOOKS).map(t=>({name:t.name,scr:T32.screen(t),cover:T32.usesCover(t)})),
  layout:p=>({...T.LAYOUT,...p}), layouts:()=>require('./core/layouts'),
  ui:p=>P.uiOf(p),
  art:async({file,name,seed,jp,mars,raw,fit})=>{ const a=await P.artPic(file,name,seed,null,jp,mars,fit); if(raw) return a; if(mars){ const o=new Uint8ClampedArray(65536); for(let i=0;i<16384;i++){ const k=a[2048+i]-160,c=S32.rgb15(a[8+k*2]<<8|a[9+k*2]); o[i*4]=c[0];o[i*4+1]=c[1];o[i*4+2]=c[2];o[i*4+3]=255; } return o; } const o=new Uint8ClampedArray(128*128*4),r=i=>a[i]<<8|a[i+1]; for(let t=0;t<256;t++)for(let y=0;y<8;y++)for(let x=0;x<8;x++){ const v=a[64+t*32+y*4+(x>>1)],c=Sc.md2rgb(r(8+(x&1?v&15:v>>4)*2)),q=(((t>>4)*8+y)*128+(t&15)*8+x)*4; o[q]=c[0];o[q+1]=c[1];o[q+2]=c[2];o[q+3]=255; } return o; },
  themes:({kind})=>{ if(th[kind]) return th[kind]; enc??=new Enc(); const L=T.LAYOUT; const small=(px)=>{ const o=new Uint8ClampedArray(160*112*4); for(let y=0;y<112;y++)for(let x=0;x<160;x++){ const s=(y*2*320+x*2)*4,d=(y*160+x)*4; for(let c=0;c<3;c++) o[d+c]=(px[s+c]+px[s+4+c]+px[s+1280+c]+px[s+1284+c])>>2; o[d+3]=255; } return o; };
    if(kind==='visuals') return th[kind]=Th.VIS.map((v,i)=>{ const q=Th.visual(i); return {name:v.name,px:small(Sc.preview(Sc.indexed(q.px,q.pal,q.parm)))}; });
    return th[kind]=Th[kind==='music'?'MUSIC':'VIDEO'].map(t=>({name:t.name,ui:Th.uiFor(t),frame:t.frame,px:small(Sc.preview(Sc.screen(enc,Th.drawBoxes(Th.background(t),Th.boxesFor(L,kind),t.frame,Th.P[t.pal]),{np:2,dither:9})))})); },
  build:async({project,out},id)=>{ const ac=new AbortController(); jobs.set(id,ac); try{ return await (project.type==='music'?P.buildMusic:P.buildVideo)(project,out,{signal:ac.signal,onProgress:p=>process.parentPort.postMessage({id,progress:p})}); } finally { jobs.delete(id); } },
  cancel:id=>{ jobs.get(id)?.abort(); return true; },
  cartInfo:o=>Ct().info({...o,dir:watched}), cartRom:o=>Ct().readRom(o.rom,o.patch).rom, cartTeach:o=>Ct().teach({...o,dir:watched}),
  cartBuild:async(o,id)=>{ const ac=new AbortController(); jobs.set(id,ac); try{ return await Ct().build({...o,dir:watched},{signal:ac.signal,onProgress:p=>process.parentPort.postMessage({id,progress:{frac:p.f,text:p.note}})}); } finally { jobs.delete(id); } },
  compile:o=>C.compile(o), detect:f=>C.detect(f), gcc:h=>C.findGcc(h),
};
process.parentPort.on('message',async({data:{id,fn,arg}})=>{ try{ const r=await api[fn](arg,id); process.parentPort.postMessage({id,ok:true,result:r}); }catch(e){ process.parentPort.postMessage({id,ok:false,error:e.message||String(e)}); } });
