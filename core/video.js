'use strict';
const fs=require('fs'),os=require('os'),path=require('path'); const {spawn,execFile}=require('child_process'); const {Worker}=require('worker_threads'); const S=require('./stream');
let FF='ffmpeg'; const setFfmpeg=p=>{FF=p||'ffmpeg';}, ffmpeg=()=>FF;
const run=(args)=>new Promise((ok,no)=>{ const p=spawn(FF,['-hide_banner','-nostdin',...args]); const out=[];let err=''; p.stderr.setEncoding('utf8'); p.stdout.on('data',d=>out.push(d)); p.stderr.on('data',d=>{err+=d;if(err.length>2e5)err=err.slice(-1e5);}); p.on('error',no); p.on('close',c=>ok({code:c,out:Buffer.concat(out),err})); });
async function probe(file){ const r=await run(['-i',file]); const d=/Duration: (\d+):(\d+):([\d.]+)/.exec(r.err),v=/Stream.*Video:.*?(\d{2,5})x(\d{2,5})(?:.*?DAR (\d+):(\d+))?/.exec(r.err); if(!v) throw new Error('No video found in '+path.basename(file)); const w=+v[1],h=+v[2];
  const chapters=[...r.err.matchAll(/Chapter #\d+:\d+: start ([\d.]+), end [\d.]+(?:\s+Metadata:\s+title\s*: (.*))?/g)].map((m,i)=>({time:+m[1],name:(m[2]||'Chapter '+(i+1)).trim()}));
  return {duration:d?+d[1]*3600+ +d[2]*60+ +d[3]:0,width:w,height:h,dar:v[3]?v[3]/v[4]:w/h,audio:/Stream.*Audio:/.test(r.err),chapters}; }
function shape(dar){ const PAR=7/6; let w=Math.round(160*dar/PAR/16)*16,h=160; if(w>256){ w=256; h=Math.max(64,Math.round(256*PAR/dar/8)*8); if(h>160)h=160; } if(w<96)w=96; return {tw:w/8,th:h/8}; }
/* Encodes to a stream file: 1 header sector + 5 sectors per picture. */
async function encode(file,out,{stereo=true,dither=8,start=0,length=0,volume=0,signal,onProgress}={}){
  const info=await probe(file),{tw,th}=shape(info.dar),n=tw*th,ch=stereo?2:1; const room=10240-112-(n/2+1)-n*12; const r=ch*S.RATES.hi.S<=room?S.RATES.hi:S.RATES.lo; const fps=S.fps(r),W=tw*8,H=th*8;
  const cut=[...(start?['-ss',String(start)]:[])],len=length?['-t',String(length)]:[]; const dur=length||Math.max(0,info.duration-start);
  // --- sound ---
  const pcmFile=out+'.pcm'; if(info.audio){ const a=await run([...cut,'-i',file,...len,'-vn','-ac',String(ch),'-af',`volume=${volume}dB,highpass=f=30,acompressor=threshold=-18dB:ratio=2.2:attack=8:release=160:makeup=5dB,alimiter=limit=0.93:level=0,aresample=${Math.round(S.rate(r))}:filter_size=64`,'-f','f32le','-y',pcmFile]); if(a.code) throw new Error('Sound conversion failed: '+a.err.slice(-300)); }
  const af=info.audio?fs.openSync(pcmFile,'r'):null; const st=[{},{}];
  // --- picture ---
  const vf=`fps=${fps.toFixed(6)},scale=${W}:${H}:force_original_aspect_ratio=increase:flags=lanczos`.replace('force_original_aspect_ratio=increase:','')+(Math.abs(info.dar/(W*7/6/H)-1)>0.02?'':'')+',unsharp=3:3:0.5,format=rgb24';
  const pre=`scale=iw*sar:ih,setsar=1,crop='min(iw,ih*${(W*7/6/H).toFixed(5)})':'min(ih,iw/${(W*7/6/H).toFixed(5)})',`;
  const ff=spawn(FF,['-hide_banner','-nostdin','-v','error',...cut,'-i',file,...len,'-an','-sn','-vf',pre+vf,'-f','rawvideo','-pix_fmt','rgb24','pipe:1']); let ferr=''; ff.stderr.on('data',d=>ferr+=d);
  const fb=W*H*3,CH=90,cb=fb*CH; const fd=fs.openSync(out,'w'); fs.writeSync(fd,Buffer.alloc(2048)); const nW=Math.max(1,Math.min(16,os.cpus().length)); const workers=[]; let done=0,total=0,failed=null;
  try{ await new Promise((ok,no)=>{ const queue=[],idle=[]; let cur=Buffer.allocUnsafe(cb),fill=0,id=0,ended=false,act=0; const est=Math.ceil(dur*fps);
      const fin=()=>{ if(ended&&!queue.length&&!act) ok(); };
      const give=()=>{ while(idle.length&&queue.length){ const w=idle.pop(),j=queue.shift(); act++; w.postMessage(j,[j.frames.buffer]); } if(queue.length<nW&&ff.stdout.isPaused()) ff.stdout.resume(); fin(); };
      const push=(b,bytes)=>{ const f=new Uint8Array(bytes); f.set(b.subarray(0,bytes)); queue.push({id:id++,frames:f,first:total,tw,th,audioBytes:r.S*ch,dither}); total+=bytes/fb; if(queue.length>=nW+1) ff.stdout.pause(); give(); };
      for(let i=0;i<nW;i++){ const w=new Worker(path.join(__dirname,'video-worker.js')); workers.push(w); idle.push(w); w.on('error',no); w.on('message',({id,out:o})=>{ act--; idle.push(w); const cnt=o.length/10240,at=id*CH;
          for(let k=0;k<cnt;k++){ if(af!==null){ const buf=Buffer.alloc(r.S*ch*4); fs.readSync(af,buf,0,buf.length,(at+k)*r.S*ch*4); const fa=new Float32Array(buf.buffer,buf.byteOffset,r.S*ch); for(let c=0;c<ch;c++){ const m=new Float32Array(r.S); for(let i=0;i<r.S;i++)m[i]=fa[i*ch+c]; S.pcm(m,0,r.S,o,k*10240+10240-r.S*(ch-c),st[c]={}); } } else o.fill(0x80,k*10240+10240-r.S*ch,k*10240+10240); }
          fs.writeSync(fd,o,0,o.length,2048+at*10240); done+=cnt; onProgress&&onProgress(Math.min(1,done/Math.max(1,est)),done); give(); }); }
      ff.stdout.on('data',d=>{ let p=0; while(p<d.length){ const k=Math.min(cb-fill,d.length-p); d.copy(cur,fill,p,p+k); fill+=k; p+=k; if(fill===cb){ push(cur,cb); fill=0; } } });
      ff.on('error',no); ff.on('close',c=>{ if(c&&!total&&!fill) return no(new Error('Could not decode video: '+ferr.slice(-300))); const whole=fill-fill%fb; ended=true; if(whole) push(cur,whole); give(); });
      if(signal) signal.addEventListener('abort',()=>{ ff.kill(); no(new Error('Cancelled')); }); });
  } finally { workers.forEach(w=>w.terminate()); if(af!==null){ fs.closeSync(af); } fs.rmSync(pcmFile,{force:true}); }
  const h=S.header({type:1,spf:5,nframes:total,r,ch,tw,th}); fs.writeSync(fd,h,0,2048,0); fs.closeSync(fd); return {file:out,nframes:total,tw,th,fps,rate:S.rate(r),ch,size:2048+total*10240};
}
async function still(file,time,w=320,h=224){ const r=await run(['-ss',String(time),'-i',file,'-frames:v','1','-vf',`scale=${w}:${h}:flags=lanczos`,'-f','rawvideo','-pix_fmt','rgb24','pipe:1']); if(r.out.length<w*h*3) throw new Error('No picture at that time'); return new Uint8Array(r.out.subarray(0,w*h*3)); }
module.exports={ffmpeg,probe,shape,encode,still,setFfmpeg,run};
