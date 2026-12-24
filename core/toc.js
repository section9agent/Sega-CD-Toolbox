'use strict';
const {w16,w32,hex2md}=require('./screens'); const {san}=require('./iso'); const Cj=require('./cjk');
const plain=(b,o,s,n)=>{ s=san(s); for(let i=0;i<n;i++) b[o+i]=i<s.length&&i<n?s.charCodeAt(i):0; };
const FL={splash:1,bgm:2,multi:4,title:8,cjk:16};
const LAYOUT={artx:2,arty:4,infx:20,infy:4,infw:19,vux:4,vuy:21,vuh:4,lstx:20,lsty:4,lstw:19,lsth:15,timx:20,timy:19,flags:3,vustyle:0};
const UI={text:'#ffffff',text2:'#ffb0e0',shadow:'#000000',panel:'#20104a',select:'#ff2a9d',selectText:'#ffffff',vuLow:'#20e0ff',vuMid:'#ffe040',vuHigh:'#ff3050',bright:'#ffffff'};
function uiPal(u){ u={...UI,...u}; const p=['#000000',u.text,u.text2,u.shadow,u.panel,u.select,u.selectText,u.vuLow,u.vuMid,u.vuHigh,u.panel,u.text2,u.vuLow,u.vuMid,u.vuHigh,u.bright]; return p.map(hex2md); }
const secs=n=>Math.ceil(n/2048);
/* t: {type,title,splash:{part,size,ticks},titleScr,menuScr,bgm,multi,ui,layout,items:[{name,lbaPart,nframes,art:{part,size},tw,th,chapters:[{name,frame}],tracks:[...]}],visuals:[{part,size,name}],vnames,defvis,loops} */
const names=t=>[t.title,...t.items.flatMap(i=>[i.name,...(i.chapters||[]).map(c=>c.name),...(i.tracks||[]).flatMap(x=>[x.name,x.by])]),...(t.vnames||[])].map(x=>x||'');
/* switches a disc to Asian text when any name needs it; returns the glyph file, or null */
function glyphs(t,pref){ const n=names(t); if(!n.some(Cj.isAsian)) return null; t.gl=new Cj.Glyphs(Cj.style(pref,n)); build(t,()=>0); return t.gl.file(); }
function build(t,at){
  const str=t.gl?(b,o,s,n)=>t.gl.put(b,o,s,n):plain;
  const chaps=[],tracks=[]; const I=t.items.length; for(const it of t.items){ if(it.tracks){ it.first=tracks.length; it.tracks.forEach(x=>tracks.push({...x,album:t.items.indexOf(it)})); it.cnt=it.tracks.length; } else { it.first=chaps.length; (it.chapters||[]).forEach(c=>chaps.push(c)); it.cnt=(it.chapters||[]).length; } }
  const vis=t.visuals||[],vn=t.vnames||[]; const segs=t.items.flatMap(it=>{ it.seg0=0; return it.segs||[]; }); { let k=0; for(const it of t.items){ it.seg0=k; k+=(it.segs||[]).length; } } const oI=176,oT=oI+I*80,oC=oT+tracks.length*80,oV=oC+chaps.length*40,oN=oV+vis.length*24,oS=oN+vn.length*36,end=oS+segs.length*16;
  if(end>19456) throw new Error(`Too many entries for one disc's menu (${Math.round(end/1024)} KB of names, limit 19 KB). Use fewer tracks or chapters.`);
  const b=new Uint8Array(end); b.set([83,67,84,67]); w16(b,4,t.type); w16(b,6,(t.splash?FL.splash:0)|(t.bgm?FL.bgm:0)|(t.multi?FL.multi:0)|(t.titleScr?FL.title:0)|(t.gl?FL.cjk:0)); w16(b,8,I); w16(b,10,t.splash?t.splash.ticks:0);
  const scr=(o,s)=>{ if(s){ w32(b,o,at(s.part)); w16(b,o+4,secs(s.size)); } }; scr(12,t.splash); scr(20,t.titleScr); scr(28,t.menuScr); if(t.bgm) w32(b,36,at(t.bgm)); uiPal(t.ui).forEach((c,i)=>w16(b,40+i*2,c)); str(b,72,t.title,40);
  const L={...LAYOUT,...t.layout}; Object.keys(LAYOUT).forEach((k,i)=>w16(b,112+i*2,L[k])); [tracks.length,vis.length,oI,oT,oC,oV,oN,0,t.defvis||0,t.loops||2].forEach((v,i)=>w16(b,144+i*2,v)); w32(b,164,t.span?at(t.span):0); w32(b,168,t.setid||0); w16(b,172,t.ndiscs||1); w16(b,174,oS); segs.forEach((g,i)=>{ const o=oS+i*16; w32(b,o,at(g.part)); w32(b,o+4,g.start); w32(b,o+8,g.n); w16(b,o+12,g.disc); });
  t.items.forEach((it,i)=>{ const o=oI+i*80; str(b,o,it.name,48); w32(b,o+48,it.part?at(it.part):0); w32(b,o+52,it.nframes||0); w16(b,o+56,it.first); w16(b,o+58,it.cnt); if(it.art){ w32(b,o+60,at(it.art.part)); w16(b,o+64,secs(it.art.size)); } b[o+66]=it.tw||0; b[o+67]=it.th||0; w16(b,o+68,it.seg0); w16(b,o+70,(it.segs||[]).length); });
  tracks.forEach((x,i)=>{ const o=oT+i*80; str(b,o,x.name,48); w32(b,o+48,at(x.part)); w32(b,o+52,x.nframes); w32(b,o+56,x.loop??0xFFFFFFFF); b[o+60]=x.vars.length; x.vars.forEach((v,k)=>b[o+61+k]=v); w16(b,o+66,x.album); str(b,o+68,x.by||'',12); });
  chaps.forEach((c,i)=>{ const o=oC+i*40; str(b,o,c.name,36); w32(b,o+36,c.frame); }); vis.forEach((v,i)=>{ const o=oV+i*24; w32(b,o,at(v.part)); w16(b,o+4,secs(v.size)); plain(b,o+8,v.name,16); }); vn.forEach((v,i)=>str(b,oN+i*36,v,36)); return b;
}
module.exports={build,LAYOUT,UI,uiPal,glyphs,names};
