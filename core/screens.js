'use strict';
// Converts pictures to the disc's screen files.
const w16=(b,o,v)=>{b[o]=v>>8&255;b[o+1]=v&255;}, w32=(b,o,v)=>{w16(b,o,v>>>16);w16(b,o+2,v&65535);};
const LEV=[0,52,87,116,144,172,206,255];
const hex2md=h=>{ const n=parseInt(h.replace('#',''),16); const q=v=>{let b=0;for(let i=0;i<8;i++)if(Math.abs(LEV[i]-v)<Math.abs(LEV[b]-v))b=i;return b;}; return q(n&255)<<9|q(n>>8&255)<<5|q(n>>16&255)<<1; };
const md2rgb=c=>[LEV[c>>1&7],LEV[c>>5&7],LEV[c>>9&7]];
function pack(tiles,attr,pal,tw,th,parm,max=1000){
  // de-duplicate; if still over the VRAM limit, merge the closest tiles
  const n=tw*th,map=new Uint16Array(n),uniq=[],keys=new Map(),cnt=[];
  for(let t=0;t<n;t++){ const d=tiles.subarray(t*32,t*32+32),k=Buffer.from(d).toString('latin1'); let u=keys.get(k); if(u===undefined){u=uniq.length;uniq.push({d,a:attr[t]});cnt.push(0);keys.set(k,u);} if(uniq[u].a!==attr[t])uniq[u].multi=1; cnt[u]++; map[t]=u; }
  const alive=uniq.map(()=>true); let over=uniq.length-max;
  if(over>0){ const col=[];for(let i=0;i<64;i++)col.push(md2rgb(pal[i]));
    const px=uniq.map(u=>{const o=new Float32Array(48);for(let y=0;y<4;y++)for(let x=0;x<4;x++){let r=0,g=0,b=0;for(let j=0;j<2;j++)for(let i=0;i<2;i++){const X=x*2+i,Y=y*2+j,v=u.d[Y*4+(X>>1)],c=col[u.a*16+(X&1?v&15:v>>4)];r+=c[0];g+=c[1];b+=c[2];}o.set([r,g,b],(y*4+x)*3);}return o;});
    const pairs=[];for(let i=0;i<uniq.length;i++){let b=-1,bd=1e18;if(uniq[i].multi)continue;for(let j=Math.max(0,i-160);j<uniq.length&&j<i+160;j++){if(j===i||uniq[j].a!==uniq[i].a)continue;let d=0;const A=px[i],B=px[j];for(let k=0;k<48&&d<bd;k++){const e=A[k]-B[k];d+=e*e;}if(d<bd){bd=d;b=j;}}if(b>=0)pairs.push([bd,i,b]);}
    pairs.sort((a,b)=>a[0]-b[0]); const used=new Set(); const to={};
    for(const [,i,j] of pairs){ if(over<=0)break; if(used.has(i)||used.has(j))continue; alive[i]=false;to[i]=j;used.add(i);used.add(j);over--; }
    for(let t=0;t<n;t++) if(to[map[t]]!==undefined) map[t]=to[map[t]]; }
  const idx=[];let k=0;for(let u=0;u<uniq.length;u++)idx[u]=alive[u]?k++:0; if(k>1024)throw new Error('Picture is too detailed');
  const b=new Uint8Array(2432+k*32); b.set([83,67,82,78]); w16(b,4,k); for(let i=0;i<64;i++)w16(b,8+i*2,pal[i]); if(parm)b.set(parm.slice(0,32),136);
  for(let t=0;t<n;t++) w16(b,168+t*2,attr[t]<<13|idx[map[t]]);
  for(let u=0;u<uniq.length;u++) if(alive[u]) b.set(uniq[u].d,2432+idx[u]*32); return b;
}
const screen=(enc,rgb,{np=3,dither=10,parm,max}={})=>{ const r=enc.image(rgb,40,28,np,dither); return pack(r.tiles,r.attr,r.pal,40,28,parm,max); };
function art(enc,rgb,dither=8){ const r=enc.image(rgb,16,16,1,dither); const b=new Uint8Array(64+8192); b.set([65,82,84,49]); for(let i=0;i<16;i++)w16(b,8+i*2,r.pal[i]); b.set(r.tiles.subarray(0,8192),64); return b; }
// indexed picture (for colour-cycling visuals): px = 320x224 bytes (pal<<4|index), pal = 48 md colours
function indexed(px,pal,parm){ const tiles=new Uint8Array(1120*32),attr=new Uint8Array(1120); for(let t=0;t<1120;t++){const bx=t%40*8,by=(t/40|0)*8;attr[t]=px[by*320+bx]>>4;for(let y=0;y<8;y++)for(let x=0;x<8;x+=2){const o=(by+y)*320+bx+x;tiles[t*32+y*4+(x>>1)]=(px[o]&15)<<4|px[o+1]&15;}} const p=new Uint16Array(64);p.set(pal); return pack(tiles,attr,p,40,28,parm); }
function preview(scr){ // decode a SCRN back to RGBA so the app shows exactly what the console will
  const o=new Uint8ClampedArray(320*224*4),r=i=>scr[i]<<8|scr[i+1],pal=[];for(let i=0;i<64;i++)pal.push(md2rgb(r(8+i*2)));
  for(let t=0;t<1120;t++){const e=r(168+t*2),a=e>>13&3,s=2432+(e&2047)*32;for(let y=0;y<8;y++)for(let x=0;x<8;x++){const v=scr[s+y*4+(x>>1)],c=x&1?v&15:v>>4,q=pal[c?a*16+c:0],p=(((t/40|0)*8+y)*320+t%40*8+x)*4;o[p]=q[0];o[p+1]=q[1];o[p+2]=q[2];o[p+3]=255;}} return o; }
module.exports={screen,art,indexed,preview,hex2md,md2rgb,w16,w32,LEV};
