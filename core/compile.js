'use strict';
// Section 3: builds bootable Sega CD discs from Sega CD or Genesis source code.
const fs=require('fs'),path=require('path'),os=require('os'); const {spawn}=require('child_process'); const {writeDisc,bootArea}=require('./iso'); const SGDK=require('./sgdk');
const ENG=path.join(__dirname,'engine'),LIB=path.join(__dirname,'clib');
const un=p=>p.replace(/app\.asar([\\/])/,'app.asar.unpacked$1');
const asmPath=()=>un(path.join(__dirname,'..','bin',`${process.platform}-${process.arch}`,process.platform==='win32'?'asm68k.exe':'asm68k'));
const run=(cmd,args,cwd)=>new Promise(ok=>{ let o=''; const p=spawn(cmd,args,{cwd,windowsHide:true}); p.stdout.on('data',d=>o+=d); p.stderr.on('data',d=>o+=d); p.on('error',e=>ok({code:-1,out:String(e.message)})); p.on('close',c=>ok({code:c,out:o})); });
async function findGcc(hint){ const ex=process.platform==='win32'?'.exe':''; const c=[]; if(hint){ if(fs.existsSync(hint)&&fs.statSync(hint).isDirectory()) for(const n of ['bin/m68k-elf-gcc','bin/gcc','m68k-elf-gcc','gcc']) c.push(path.join(hint,n+ex)); else c.push(hint); } if(!process.env.SCD_TOOL_WRAPPER&&SGDK.bundledGcc()) c.push(SGDK.bundledGcc()); for(const g of [process.env.GDK,process.env.GDK_WIN,'C:/sgdk','C:/SGDK']) if(g) c.push(path.join(g,'bin','m68k-elf-gcc'+ex),path.join(g,'bin','gcc'+ex)); c.push('m68k-elf-gcc','m68k-linux-gnu-gcc','m68k-unknown-elf-gcc');
  for(const g of c){ if(/[\\/]/.test(g)&&!fs.existsSync(g)) continue; const r=await run(g,['-dumpmachine']); if(r.code===0&&/m68k/.test(r.out)) return g; } return null; }
/* ---- what kind of project is this? ---- */
const SRC=/\.(asm|s|68k|x68|inc|i|c|h)$/i;
function detect(files){ const src=files.filter(f=>/\.(asm|s|68k|x68|c)$/i.test(f)); const base=f=>path.basename(f).toLowerCase(); const txt=f=>{ try{ return fs.readFileSync(f,'latin1'); }catch{ return ''; } };
  const isC=src.some(f=>/\.c$/i.test(f)); if(!src.length&&files.some(f=>/\.(bin|md|gen|smd)$/i.test(f))) return {kind:'rom'};
  const find=re=>src.find(f=>re.test(base(f))); const sp=find(/^(sp|sub|subcpu|sub_cpu)([._-].*)?\.(asm|s|68k|x68)$/)||src.find(f=>/MAIN\s*["'].*|5F22/i.test(txt(f))&&/\bMAIN(-|\s|_)/.test(txt(f))),ip=find(/^(ip|maincpu|main_cpu|main)([._-].*)?\.(asm|s|68k|x68)$/);
  if(sp&&ip&&sp!==ip) return {kind:'segacd',ip,sp}; if(isC) return {kind:'genesis-c',sources:src.filter(f=>/\.c$/i.test(f)),sgdk:src.some(f=>/#include\s*[<"]genesis\.h/.test(txt(f)))};
  let main=find(/^(main|game|rom|sonic|build)\.(asm|s|68k|x68)$/); if(!main){ const inc=new Set(); for(const f of src) for(const m of txt(f).matchAll(/^\s*include\s+["']?([^"'\s]+)/gim)) inc.add(path.basename(m[1].replace(/\\/g,'/')).toLowerCase()); main=src.find(f=>!inc.has(base(f))); } return {kind:'genesis-asm',main:main||src[0]}; }
/* ---- rewriting Genesis assembly so it runs from word RAM ---- */
const STUB=`
; ---- added by Sega CD Toolbox ----
scdSetSR:	movem.l	d0-d1/a0,-(sp)
	move.w	#$4EF9,($FFFFFD06).w
	move.l	($200078).l,($FFFFFD08).w
	move.w	#$4EF9,($FFFFFD0C).w
	move.l	($200070).l,($FFFFFD0E).w
	move.w	#$FD0C,($A12006).l
	movem.l	(sp)+,d0-d1/a0
	move.w	4(sp),sr
	rts
`;
function rewriteAsm(text,file,log){ let out=[],n=0; const say=(l,m,k='changed')=>log.push({kind:k,file:path.basename(file),line:l+1,text:m});
  text.split(/\r?\n/).forEach((line,i)=>{ const code=line.replace(/;.*$/,''); let L=line; let m;
    if((m=/^(\s*[\w.@]*:?\s+)move(?:\.w)?\s+#(\$2[0-6][0-9a-f]{2})\s*,\s*sr\b/i.exec(code))&&parseInt(m[2].slice(1),16)<0x2600){ L=`${m[1]}move.w\t#${m[2]},-(sp)\n\tjsr\tscdSetSR\n\taddq.l\t#2,sp`; n++; say(i,'Interrupt enable now restores the Sega CD jump table first'); }
    else if(/\b(andi?|eori?)(\.w)?\s+#[^,]+,\s*sr\b/i.test(code)) say(i,'Changes interrupt level with AND/EOR. Works, but not if this program clears all of RAM first','check');
    if(/\$0*A130[0-9a-f]{2}/i.test(code)){ L=';'+L+'\t; cartridge-only register, removed'; say(i,'Removed cartridge bank/save register access'); }
    if(/\$(00)?(95|96|97)00/i.test(code)&&/(>>\s*(1|9|17)\b|\/\s*(2|\$200|512|\$20000)\b)/.test(code)){ const L2=L.replace(/\(\s*([\\\w.@]+)\s*\)?\s*(>>\s*(?:1|9|17)\b|\/\s*(?:2|\$200|512|\$20000)\b)/g,(a,x,op)=>a.includes(')')?`((${x})+2)${op}`:`((${x}+2)${op}`); if(L2!==L){ L=L2; say(i,'DMA source moved one word: the console delivers word RAM one word late'); } else say(i,'DMA source is worked out here. Add 2 to it, or graphics will be shifted by 4 pixels','check'); }
    else if(/#\$(95|96)00\b/i.test(code)&&!/>>|\//.test(code)) say(i,'DMA source built at run time. If graphics look shifted by 4 pixels, add 2 to the source address','check');
    if((m=/^(\s*(?:[\w.@]+:?)?\s*org\s+)(\$[0-9a-f]+|\d+)\s*$/i.exec(code))){ const v=m[2][0]==='$'?parseInt(m[2].slice(1),16):+m[2]; if(v<0x200000){ L=m[1]+'$'+(0x200000+v).toString(16).toUpperCase(); say(i,'Program address moved from cartridge to word RAM ($200000)'); } }
    else if(/\bmove[a]?\.l\s+#?\(?\$0*([0-9a-f]{1,3})\)?(\.w|\.l)?\s*,/i.test(code)&&!/#/.test(code)){ const v=/\(?\$0*([0-9a-f]{1,3})\)?/i.exec(code); if(parseInt(v[1],16)<0x200){ L=L.replace(v[0],`($200${v[1].padStart(3,'0')}).l`); say(i,'Header read redirected to the program\'s new location'); } }
    out.push(L); }); return out.join('\n'); }
function copyTree(from,to,skip){ for(const e of fs.readdirSync(from,{withFileTypes:true})){ if(skip&&skip(e.name)) continue; const a=path.join(from,e.name),b=path.join(to,e.name); if(e.isDirectory()){ fs.mkdirSync(b,{recursive:true}); copyTree(a,b,skip); } else if(e.isFile()) fs.copyFileSync(a,b); } }
const asmErr=o=>o.split(/\r?\n/).filter(l=>/error|fatal/i.test(l)||/^\s/.test(l)).slice(0,40).join('\n')||o.slice(-1500);
async function assemble(src,out,cwd,defs=[]){ const r=await run(asmPath(),['/p','/o','ae-,c+,l+',...defs.flatMap(d=>['/e',d]),`${src},${path.relative(cwd,out)}`],cwd); const ok=r.code===0&&fs.existsSync(out)&&fs.statSync(out).size>0; return {ok,out:r.out}; }
/* opts: {files:[...], root, region, title, out, gcc, override:{kind,ip,sp,main}, data:[files], onLog} */
async function compile(opts){ const log=[]; const L=(kind,text)=>{ log.push({kind,text}); }; const files=opts.files.map(f=>path.resolve(f)); const d={...detect(files),...opts.override}; const region=opts.region||'US'; const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'scdc-'));
  const fail=msg=>({ok:false,log:[...log,{kind:'error',text:msg}],detected:d}); const eng=n=>fs.readFileSync(path.join(ENG,n)); const sec=eng(`security_${region.toLowerCase()}.bin`); const data=(opts.data||[]).map(f=>({name:path.basename(f).toUpperCase().replace(/[^A-Z0-9_.]/g,'_').slice(0,30),size:fs.statSync(f).size,file:f}));
  try{
    if(d.kind==='rom') return fail('That is an already-built cartridge ROM. A ROM has its addresses baked in, and a Sega CD puts its own BIOS where the cartridge would be, so a ROM cannot be moved automatically. Add the source code (.asm or .c) instead.');
    let root=opts.root||path.dirname(d.main||d.ip||files[0]); if(!opts.root&&d.sgdk&&/^(src|res|inc)$/i.test(path.basename(root))) root=path.dirname(root); const work=path.join(tmp,'src'); fs.mkdirSync(work); copyTree(root,work,n=>n==='.git'||n==='node_modules'); const rel=f=>path.relative(root,f);
    if(d.kind==='segacd'){ L('info','Sega CD project: '+path.basename(d.ip)+' (main CPU) + '+path.basename(d.sp)+' (sub CPU)'); const defs=[`IP_BASE=${0xFF0000+sec.length}`,`REGION_${region}=1`]; const bins={};
      for(const k of ['ip','sp']){ const o=path.join(tmp,k+'.bin'); const src=path.join(work,rel(d[k])); const r=await assemble(path.basename(src),o,path.dirname(src),defs); if(!r.ok) return fail(path.basename(d[k])+' did not assemble:\n'+asmErr(r.out)); let b=fs.readFileSync(o); /* drop padding produced by a high org */ let z=0; while(z<b.length&&b[z]===0) z++; if(z>=0x1000) b=b.subarray(z&~1); bins[k]=b; L('ok',`${path.basename(d[k])}: ${b.length} bytes`); }
      const has=['us','eu','jp'].some(r=>{ const s=eng(`security_${r}.bin`); return bins.ip.subarray(0,s.length).equals(s); }); const ip=has?bins.ip:Buffer.concat([sec,bins.ip]); if(!has) L('changed',`Added the ${region} boot block in front of the main program (your code starts at $${(0xFF0000+sec.length).toString(16).toUpperCase()}, also available as IP_BASE)`);
      if(bins.sp.toString('latin1',0,4)!=='MAIN') return fail('The sub-CPU program must begin with a "MAIN" module header. The segacd-asm example shows the layout.');
      const parts=data.length?data:[{name:'README.TXT',size:16,data:Buffer.from('Sega CD Toolbox\r\n')}]; const r=await writeDisc({out:opts.out,volume:opts.title,parts,boot:()=>bootArea({title:opts.title,region,ip,sp:bins.sp})}); return {ok:true,log,detected:d,...r}; }
    let bin; 
    if(d.kind==='genesis-asm'){ L('info','Genesis assembly project, starting from '+path.basename(d.main)); const walk=p=>{ for(const e of fs.readdirSync(p,{withFileTypes:true})){ const f=path.join(p,e.name); if(e.isDirectory()) walk(f); else if(/\.(asm|s|68k|x68|inc|i)$/i.test(e.name)){ const t=fs.readFileSync(f,'latin1'); fs.writeFileSync(f,rewriteAsm(t,f,log),'latin1'); } } }; walk(work);
      const src=path.join(work,rel(d.main)); let t=fs.readFileSync(src,'latin1'); if(!/\borg\s+\$2[0-3][0-9a-f]{4}\b/i.test(t)){ t='\torg\t$200000\n'+t; L('changed','Program base set to word RAM ($200000)'); } if(/^\s*end\b.*$/im.test(t)) t=t.replace(/^\s*end\s*$/im,''); t+=STUB; fs.writeFileSync(src,t,'latin1');
      const o=path.join(tmp,'game.bin'); const r=await assemble(path.basename(src),o,path.dirname(src),['SEGACD=1']); if(!r.ok) return fail('Assembly stopped:\n'+asmErr(r.out)); bin=fs.readFileSync(o); if(bin.length>0x200000) bin=bin.subarray(0x200000); }
    else if(d.kind==='genesis-c'){ if(d.sgdk){ L('info','SGDK project'); const b=await SGDK.build({work,tmp,gccHint:opts.gcc,findGcc,run,elf2bin,log}); if(!b.ok) return fail(b.error); bin=b.bin; } else { const gcc=await findGcc(opts.gcc); if(!gcc) return fail('C code needs a 68000 C compiler, which this app does not include. Install m68k-elf-gcc, then set its folder in Compiler settings. Assembly projects need nothing extra.');
      L('info','C project, using '+gcc); const elf=path.join(tmp,'game.elf'); const srcs=d.sources.map(f=>path.join(work,rel(f))); const cf=['-m68000','-Os','-fomit-frame-pointer','-ffreestanding','-fno-builtin','-fno-tree-loop-distribute-patterns','-fno-store-merging','-nostdlib','-Wall','-Wno-misleading-indentation','-Wno-main','-I',LIB,'-I',work]; if(!/elf/.test(path.basename(gcc))) cf.push('-mstrict-align');
      const own=gcc===SGDK.bundledGcc(); /* the built-in compiler has to be told where its other half is */ const r=await run(gcc,[...(own?['-B'+path.dirname(gcc)+path.sep,'-fno-use-linker-plugin','-fno-lto']:[]),...cf,'-Wl,--build-id=none','-T',path.join(LIB,'genesis.ld'),'-o',elf,path.join(LIB,'crt0.S'),path.join(LIB,'scd.c'),...srcs],work); if(!fs.existsSync(elf)) return fail('The C compiler reported:\n'+r.out.slice(0,4000)); const w=r.out.split('\n').filter(x=>/warning/.test(x)&&!/note.GNU|RWX|deprecated/.test(x)); if(w.length) L('check',w.slice(0,12).join('\n')); bin=elf2bin(fs.readFileSync(elf)); } }
    else return fail('No source code found. Add .asm, .s or .c files.');
    if(bin.length>0x40000) return fail(`The program is ${Math.round(bin.length/1024)} KB. Word RAM holds 256 KB, so it would have to load parts from disc instead of keeping everything in memory.`);
    L('ok',`Program built: ${bin.length} bytes`); const sp=Buffer.from(eng('gl_sub.bin')),ip=eng(`gl_ip_${region.toLowerCase()}.bin`); const parts=[{name:'GAME.BIN',size:bin.length,data:bin},...data];
    const r=await writeDisc({out:opts.out,volume:opts.title,parts,boot:l=>{ const p=sp.indexOf('SCDT',0x20,'latin1'); sp.writeUInt32BE(l[0],p+4); sp.writeUInt32BE(Math.ceil(bin.length/2048),p+8); return bootArea({title:opts.title,region,ip,sp}); }}); return {ok:true,log,detected:d,...r};
  } finally { fs.rmSync(tmp,{recursive:true,force:true}); } }
function elf2bin(e){ const n=e.readUInt16BE(44),off=e.readUInt32BE(28),sz=e.readUInt16BE(42); let end=0; const segs=[]; for(let i=0;i<n;i++){ const o=off+i*sz; if(e.readUInt32BE(o)!==1) continue; const fo=e.readUInt32BE(o+4),pa=e.readUInt32BE(o+12),fs_=e.readUInt32BE(o+16); if(!fs_||pa<0x200000||pa>=0x240000) continue; segs.push([pa-0x200000,e.subarray(fo,fo+fs_)]); end=Math.max(end,pa-0x200000+fs_); } const b=Buffer.alloc(end); segs.forEach(([a,s])=>s.copy(b,a)); return b; }
module.exports={compile,detect,findGcc,rewriteAsm,asmPath};
