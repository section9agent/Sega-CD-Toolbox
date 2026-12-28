'use strict';
// Large smooth title lettering for 32X discs, scaled from one big font (Orbitron Black, SIL OFL 1.1).
const zlib=require('zlib'); let F; const font=()=>{ if(!F){ F=require('./title-font.json'); F.b=zlib.inflateSync(Buffer.from(F.d,'base64')); } return F; };
const clean=s=>[...s.normalize('NFKD').replace(/[\u0300-\u036f]/g,'').replace(/[‘’]/g,"'").replace(/[“”]/g,'"').replace(/[–—]/g,'-')].map(c=>c>=' '&&c<='~'?c:'?').join('');
const width=(s,k)=>{ const f=font(); let w=0; for(const c of s) w+=f.g[c.charCodeAt(0)-32][3]*k; return w; };
/* coverage (0-1) of a line of text, drawn by averaging the big letters down */
function draw(cov,W,H,s,cx,y,size){ const f=font(),k=size/44; let x=cx-width(s,k)/2; for(const c of s){ const [o,w,l,a]=f.g[c.charCodeAt(0)-32]; const X0=x+l*k; for(let py=Math.floor(y);py<y+f.h*k+1;py++){ if(py<0||py>=H) continue; for(let px=Math.floor(X0);px<X0+w*k+1;px++){ if(px<0||px>=W) continue; let t=0; for(let j=0;j<4;j++)for(let i=0;i<4;i++){ const u=(px+(i+.5)/4-X0)/k,v=(py+(j+.5)/4-y)/k; if(u>=0&&v>=0&&u<w&&v<f.h) t+=f.b[o+(v|0)*w+(u|0)]; } const q=py*W+px; cov[q]=Math.min(1,cov[q]+t/4080); } } x+=a*k; } }
/* splits a title into up to three lines and picks the biggest size that fits */
function fit(str,maxW=292,maxH=100,top=40){ const s=clean(str).trim(),w=s.split(/\s+/); let best={size:0,lines:[s]}; const tryL=L=>{ const sz=Math.min(top,...L.map(l=>maxW/width(l,1/44)),maxH/L.length/1.12); if(sz>best.size*1.04) best={size:sz,lines:L}; }; tryL([s]); for(let i=1;i<w.length;i++){ tryL([w.slice(0,i).join(' '),w.slice(i).join(' ')]); for(let j=i+1;j<w.length;j++) tryL([w.slice(0,i).join(' '),w.slice(i,j).join(' '),w.slice(j).join(' ')]); } return best; }
/* lines: [[text,centre y or top,size]] -> {cov,sh}: letters and the soft dark edge around them */
function layer(items,W=320,H=224){ const cov=new Float32Array(W*H); let y0=H,y1=0; for(const [s,y,size] of items){ draw(cov,W,H,clean(s),W/2,y,size); y0=Math.min(y0,y); y1=Math.max(y1,y+size*1.1); } const sh=new Float32Array(W*H); for(let y=0;y<H;y++)for(let x=0;x<W;x++){ let m=0; for(let j=-2;j<=2;j++)for(let i=-2;i<=2;i++){ const d=i*i+j*j; if(d>5) continue; const X=x-i-(j>0?0:0),Y=y-j; if(X>=0&&Y>=0&&X<W&&Y<H) m=Math.max(m,cov[Y*W+X]*(d>3?.55:1)); const Z=y-j-2,Q=x-i-2; if(Z>=0&&Q>=0&&Q<W) m=Math.max(m,cov[Z*W+Q]*(d>2?.4:.9)); } sh[y*W+x]=m; } return {cov,sh}; }
/* chrome: bright top, dark horizon, light again */
const shade=t=>t<.46?.62+.38*Math.pow(1-t/.46,.8):t<.54?.12+.1*(t-.46)/.08:.3+.62*(t-.54)/.46;
/* the letters as a 4-bit layer: 1 dark edge, 5-15 chrome */
function logo4(items){ const W=320,H=224,{cov,sh}=layer(items),o=new Uint8Array(W*H/2),at=y=>{ for(const [,t,z] of items) if(y>=t&&y<t+z*1.15) return Math.max(0,Math.min(1,(y-t-z*.24)/(z*.76))); return 0; }; for(let y=0;y<H;y++){ const g=shade(at(y)); for(let x=0;x<W;x++){ const c=cov[y*W+x],s=sh[y*W+x]; let v=0; if(c>.3){ v=5+Math.round(g*10-(1-Math.min(1,c*1.15))*5); v=Math.max(c>.55?5:4.6,Math.min(15,v)); v=Math.round(v); if(v<5) v=1; } else if(s>.5) v=1; if(v) o[(y*W+x)>>1]|=x&1?v:v<<4; } } return o; }
/* palette entries 5-15 for it, dark to light */
function logoCols(pal,c15,stops){ const h=stops.map(s=>[1,3,5].map(i=>parseInt(s.slice(i,i+2),16))); for(let i=0;i<11;i++){ const f=i/10*(h.length-1),k=Math.min(h.length-2,f|0); pal[5+i]=c15(...h[k].map((v,j)=>Math.round(v+(h[k+1][j]-v)*(f-k)))); } pal[1]=c15(6,4,16); }
/* the same letters painted into a full-colour picture */
function paint(rgb,items,stops,W=320,H=224){ const {cov,sh}=layer(items,W,H),h=stops.map(s=>[1,3,5].map(i=>parseInt(s.slice(i,i+2),16))); for(const [,t,z] of items) for(let y=Math.max(0,Math.floor(t));y<Math.min(H,t+z*1.2);y++){ const g=shade(Math.max(0,Math.min(1,(y-t-z*.24)/(z*.76)))),f=g*(h.length-1),k=Math.min(h.length-2,f|0),c=h[k].map((v,j)=>v+(h[k+1][j]-v)*(f-k)); for(let x=0;x<W;x++){ const i=y*W+x,o=i*3,s=sh[i]*.9,a=cov[i]; for(let j=0;j<3;j++) rgb[o+j]=(rgb[o+j]*(1-s))*(1-a)+c[j]*a; } } }
const title=(str,y=44,maxH=100,top=40)=>{ const b=fit(str,292,maxH,top); return b.lines.map((l,i)=>[l,y+i*b.size*1.12,b.size]); };
module.exports={fit,title,logo4,logoCols,paint,clean};
