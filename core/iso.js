'use strict';
// Sega CD disc image writer: boot sectors + ISO9660, MODE1/2048 (.iso) or MODE1/2352 (.bin + .cue).
const fs=require('fs'),path=require('path'); const {w32}=require('./screens');
const ENG=path.join(__dirname,'engine');
const pad=(s,n)=>(s+' '.repeat(n)).slice(0,n);
const san=s=>String(s||'').normalize('NFKD').replace(/[^\x20-\x7e]/g,'');
function bootArea({title='SEGA CD VIDEO',region='US',ip,sp,serial='00000000-00'}){
  const b=Buffer.alloc(32768,0);
  b.write(pad('SEGADISCSYSTEM',16),0,'latin1'); b.write(pad('SCDSTUDIO',12),0x10,'latin1'); b.writeUInt16BE(0x100,0x1C); b.writeUInt16BE(1,0x1E); b.write(pad('SCDSTUDIO',12),0x20,'latin1'); b.writeUInt16BE(0x100,0x2C);
  b.writeUInt32BE(0x800,0x30); b.writeUInt32BE(0x800,0x34); b.writeUInt32BE(0x1000,0x40); b.writeUInt32BE(sp.length,0x44); b.fill(0x20,0x50,0x100);
  b.write(pad(region==='JP'?'SEGA MEGA DRIVE':'SEGA GENESIS',16),0x100,'latin1'); b.write(pad('(C)HOME 2026.JAN',16),0x110,'latin1');
  const t=(san(title).trim()||'SEGA CD DISC').toUpperCase(); b.write(pad(t,48),0x120,'latin1'); b.write(pad(t,48),0x150,'latin1'); b.write(pad('GM '+serial,16),0x180,'latin1'); b.write(pad('J',16),0x190,'latin1'); b.fill(0x20,0x1A0,0x1F0); b.write(pad(region==='JP'?'J':region==='EU'?'E':'U',16),0x1F0,'latin1');
  if(ip.length>0xE00) throw new Error('Initial program is too large ('+ip.length+' bytes, max 3584)'); if(sp.length>0x7000) throw new Error('Sub program is too large ('+sp.length+' bytes, max 28672)');
  Buffer.from(ip).copy(b,0x200); Buffer.from(sp).copy(b,0x1000); return b;
}
const both32=(b,o,v)=>{b.writeUInt32LE(v,o);b.writeUInt32BE(v,o+4);}, both16=(b,o,v)=>{b.writeUInt16LE(v,o);b.writeUInt16BE(v,o+2);};
function dirRec(name,lba,size,dir){ const id=typeof name==='number'?Buffer.from([name]):Buffer.from(name,'latin1'); const len=33+id.length+(id.length%2?0:1); const r=Buffer.alloc(len); r[0]=len; both32(r,2,lba); both32(r,10,size); r.set([126,1,1,0,0,0,0],18); r[25]=dir?2:0; both16(r,28,1); r[32]=id.length; id.copy(r,33); return r; }
/* files: [{name,size}] in on-disc order. returns {sectors(system area excluded) Buffer 16..first file, lbas} */
function layout(files,volume,minDir=1){
  const recs=1+2; let dirBytes=68; for(const f of files){ const l=33+(f.name.length+2)+((f.name.length+2)%2?0:1); if((dirBytes%2048)+l>2048) dirBytes=Math.ceil(dirBytes/2048)*2048; dirBytes+=l; }
  const dirSec=Math.max(minDir,Math.ceil(dirBytes/2048)); const root=20; let lba=root+dirSec; const lbas=[]; for(const f of files){ lbas.push(lba); lba+=Math.max(1,Math.ceil(f.size/2048)); }
  const total=lba+150; const b=Buffer.alloc((root+dirSec-16)*2048);
  const pvd=b.subarray(0,2048); pvd[0]=1; pvd.write('CD001',1); pvd[6]=1; pvd.write(pad('SEGA CD',32),8); pvd.write(pad((san(volume).trim()||'SEGA_CD').toUpperCase().replace(/[^A-Z0-9_]/g,'_'),32),40); both32(pvd,80,total); both16(pvd,120,1); both16(pvd,124,1); both16(pvd,128,2048); both32(pvd,132,10); pvd.writeUInt32LE(18,140); pvd.writeUInt32BE(19,148); dirRec(0,root,dirSec*2048,true).copy(pvd,156); pvd.fill(0x20,190,813); pvd.write('2026010100000000',813); pvd.write('2026010100000000',830); pvd.write('0000000000000000',847); pvd.write('0000000000000000',864); pvd[881]=1;
  b[2048]=255; b.write('CD001',2049); b[2054]=1;
  for(const [o,be] of [[4096,0],[6144,1]]){ b[o]=1; be?b.writeUInt32BE(root,o+2):b.writeUInt32LE(root,o+2); be?b.writeUInt16BE(1,o+6):b.writeUInt16LE(1,o+6); }
  let o=8192; const put=r=>{ if((o%2048)+r.length>2048) o=Math.ceil(o/2048)*2048; r.copy(b,o); o+=r.length; }; put(dirRec(0,root,dirSec*2048,true)); put(dirRec(1,root,dirSec*2048,true)); files.forEach((f,i)=>put(dirRec(f.name+';1',lbas[i],f.size,false)));
  return {head:b,lbas,total,dirSec};
}
// ---- MODE1/2352 sector wrapping (EDC + ECC) ----
const eccF=new Uint8Array(256),eccB=new Uint8Array(256),edcT=new Uint32Array(256);
for(let i=0;i<256;i++){ const j=(i<<1)^(i&0x80?0x11D:0); eccF[i]=j; eccB[i^j&255]=i; let e=i; for(let k=0;k<8;k++) e=(e>>>1)^(e&1?0xD8018001:0); edcT[i]=e>>>0; }
function ecc(s,major,minor,mm,mi,dest){ const size=major*minor; for(let a=0;a<major;a++){ let idx=(a>>1)*mm+(a&1),x=0,y=0; for(let m=0;m<minor;m++){ const t=s[12+idx]; idx+=mi; if(idx>=size) idx-=size; x^=t; y^=t; x=eccF[x]; } x=eccB[eccF[x]^y]; s[dest+a]=x; s[dest+a+major]=x^y; } }
function raw(sec,lba){ const s=new Uint8Array(2352); s.fill(255,1,11); const f=lba+150,bcd=n=>(n/10|0)<<4|n%10; s[12]=bcd(f/4500|0); s[13]=bcd((f/75|0)%60); s[14]=bcd(f%75); s[15]=1; s.set(sec,16); let e=0; for(let i=0;i<2064;i++) e=(e>>>8)^edcT[(e^s[i])&255]; s[2064]=e&255;s[2065]=e>>>8&255;s[2066]=e>>>16&255;s[2067]=e>>>24&255; ecc(s,86,24,2,86,2076); ecc(s,52,43,86,88,2248); return s; }
/* parts: [{name, size, data?:Buffer, file?:path}] ; hooks(lbas) may patch buffers before writing. out: path ending .cue/.bin or .iso */
async function writeDisc({out,boot,parts,volume,onProgress,minDir}){
  const lay=layout(parts,volume,minDir); const patched=boot(lay.lbas); const isRaw=/\.(cue|bin)$/i.test(out); const bin=out.replace(/\.cue$/i,'.bin'); const fd=fs.openSync(bin,'w'); let lba=0;
  const put=buf=>{ if(buf.length%2048) buf=Buffer.concat([buf,Buffer.alloc(2048-buf.length%2048)]); if(!isRaw){ fs.writeSync(fd,buf); lba+=buf.length/2048; return; } const n=buf.length/2048,o=Buffer.alloc(n*2352); for(let i=0;i<n;i++) o.set(raw(buf.subarray(i*2048,i*2048+2048),lba++),i*2352); fs.writeSync(fd,o); };
  try{ put(patched); put(lay.head); for(let i=0;i<parts.length;i++){ const p=parts[i]; if(p.data) put(p.data.length?Buffer.from(p.data):Buffer.alloc(2048)); else { const f=fs.openSync(p.file,'r'); const buf=Buffer.alloc(2048*256); let left=p.size,pos=p.offset||0; if(p.head){ put(Buffer.from(p.head)); left-=p.head.length; } while(left>0){ const n=fs.readSync(f,buf,0,Math.min(buf.length,left),pos); if(n<=0) throw new Error('Could not read '+p.file); put(buf.subarray(0,n)); pos+=n; left-=n; if(onProgress){ onProgress(lba/lay.total); await new Promise(r=>setImmediate(r)); } } fs.closeSync(f); } }
    put(Buffer.alloc(150*2048)); } finally { fs.closeSync(fd); }
  if(isRaw) fs.writeFileSync(out.replace(/\.bin$/i,'.cue'),`FILE "${path.basename(bin)}" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n`);
  return {path:isRaw?out.replace(/\.bin$/i,'.cue'):out,sectors:lay.total};
}
/* standard player disc: engine + TOC */
function engine(region,mars){ const r=n=>fs.readFileSync(path.join(ENG,n)); return {ip:r(`ip_${region.toLowerCase()}.bin`),sp:Buffer.from(r('sub.bin')),main:Buffer.from(r(mars?'main32.bin':'main.bin')),mars:mars?Buffer.from(r('mars.bin')):null}; }
/* discs: [[parts],...] = what is different on each disc. Everything in `parts` lands at the same address on every disc of a set. */
async function writePlayerDisc({out,title,region='US',toc,parts,discs=[[]],mars=false,onProgress}){
  const sec=n=>Math.ceil(n/2048),e=engine(region,mars),size=toc(()=>0).length,N=discs.length; const common=d=>[{name:'MAIN.BIN',size:e.main.length,data:e.main},{name:'TOC.BIN',size,data:null},...(mars?[{name:'MARS.BIN',size:e.mars.length,data:e.mars}]:[]),...parts.map(p=>p.per?{...p,data:p.per(d+1)}:p),...discs[d]];
  const sets=discs.map((_,d)=>common(d)),minDir=Math.max(...sets.map(s=>layout(s,title).dirSec)); const by={}; for(const s of sets){ const l=layout(s,title,minDir); s.forEach((p,i)=>by[p.name]=l.lbas[i]); }
  const tocData=toc(n=>{ if(by[n]===undefined) throw new Error('missing '+n); return by[n]; }); if(mars){ tocData[26]=by['MARS.BIN']>>8; tocData[27]=by['MARS.BIN']&255; { const n=e.mars.readUInt32BE(0x30)/2048; tocData[18]=n>>8; tocData[19]=n&255; } tocData[34]=0; tocData[35]=sec(e.mars.length); } const gp=parts.find(x=>x.name==='GLYPHS.BIN'); const p=e.sp.indexOf('SCDT',0x20,'latin1'); [by['MAIN.BIN'],sec(e.main.length),gp?by['GLYPHS.BIN']:0,gp?sec(gp.size):0].forEach((v,i)=>e.sp.writeUInt32BE(v,p+4+i*4)); e.main.writeUInt32BE(by['TOC.BIN'],8); e.main.writeUInt32BE(sec(size),12);
  const res=[]; for(let d=0;d<N;d++){ sets[d][1].data=tocData; const name=N>1?out.replace(/(\.[^.\\/]+)$/,` Disc ${d+1}$1`):out; res.push(await writeDisc({out:name,volume:N>1?title+' '+(d+1):title,parts:sets[d],minDir,onProgress:f=>onProgress&&onProgress((d+f)/N,d+1,N),boot:()=>bootArea({title:N>1?`${title} DISC ${d+1}`:title,region,ip:e.ip,sp:e.sp})})); }
  return {...res[0],paths:res.map(r=>r.path)};
}
module.exports={writeDisc,writePlayerDisc,bootArea,layout,san,raw};
