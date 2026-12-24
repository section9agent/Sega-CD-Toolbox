'use strict';
// Reads chapter markers from the common formats.
const ts=s=>{ const p=String(s).trim().replace(',','.').split(':').map(Number); return p.reduce((a,b)=>a*60+b,0); };
function parse(text,fps=30){ text=text.replace(/^\uFEFF/,'').replace(/\r/g,''); const out=[]; let m; const add=(t,n)=>{ if(isFinite(t)&&t>=0) out.push({time:+t.toFixed(3),name:(n||'').trim()}); };
  if(/^;FFMETADATA/.test(text)){ for(const b of text.split('[CHAPTER]').slice(1)){ const tb=/TIMEBASE=(\d+)\/(\d+)/.exec(b),st=/START=(\d+)/.exec(b),ti=/^title=(.*)$/m.exec(b); if(st) add(st[1]*(tb?tb[1]/tb[2]:1e-9),ti&&ti[1]); } }
  else if(/^CHAPTER\d+=/mi.test(text)){ for(m of text.matchAll(/^CHAPTER(\d+)=([\d:.,]+)/gmi)){ const n=new RegExp(`^CHAPTER${m[1]}NAME=(.*)$`,'mi').exec(text); add(ts(m[2]),n&&n[1]); } }
  else if(/<Chapter(Atom|s)/i.test(text)){ for(m of text.matchAll(/<ChapterAtom[\s\S]*?<\/ChapterAtom>/gi)){ const t=/<ChapterTimeStart>\s*([\d:.]+)/i.exec(m[0]),n=/<ChapterString>\s*([^<]*)/i.exec(m[0]); if(t) add(ts(t[1]),n&&n[1]); } if(!out.length) for(m of text.matchAll(/<Chapter[^>]*time="([\d:.]+)"[^>]*(?:name|title)="([^"]*)"/gi)) add(ts(m[1]),m[2]); }
  else if(/^\s*TRACK\s+\d+/mi.test(text)&&/INDEX\s+01/i.test(text)){ for(const b of text.split(/^\s*TRACK\s+/mi).slice(1)){ const i=/INDEX\s+01\s+(\d+):(\d+):(\d+)/i.exec(b),t=/TITLE\s+"?([^"\n]*)"?/i.exec(b); if(i) add(+i[1]*60+ +i[2]+i[3]/75,t&&t[1]); } }
  else if(/^WEBVTT/.test(text)||/-->/.test(text)){ for(m of text.matchAll(/([\d:.,]+)\s*-->\s*[\d:.,]+[^\n]*\n([^\n]*)/g)) add(ts(m[1]),m[2]); }
  else if(/^\s*\d{3}\s+\S+\s+V\s+C/m.test(text)){ for(m of text.matchAll(/^\s*\d+\s+\S+\s+V\s+C\s+\d+:\d+:\d+[:;]\d+\s+\d+:\d+:\d+[:;]\d+\s+(\d+):(\d+):(\d+)[:;](\d+).*\n?(?:.*\|M:([^|\n]*))?/gm)) add(+m[1]*3600+ +m[2]*60+ +m[3]+m[4]/fps,m[5]); const t0=out[0]&&out[0].time>=3600?3600:0; out.forEach(c=>c.time-=t0); }
  else for(const l of text.split('\n')){ if((m=/^\s*(\d+\.\d+)\t(?:\d+\.\d+\t)?(.*)$/.exec(l))) add(+m[1],m[2]); else if((m=/(?:^|[\s,;"'([])((?:\d{1,2}:)?\d{1,3}:\d{2}(?:[.,]\d+)?)/.exec(l))){ const n=l.replace(m[1],' ').replace(/(?:\d{1,2}:)?\d{1,3}:\d{2}(?:[.,]\d+)?/g,' ').replace(/^[\s\d.)\]\-–—,;:"'(\[|]*|[\s,;"'|)\]–—-]+$/g,''); add(ts(m[1]),n); } }
  out.sort((a,b)=>a.time-b.time); const r=out.filter((c,i)=>!i||c.time-out[i-1].time>0.2).slice(0,99); r.forEach((c,i)=>{ if(!c.name) c.name='Chapter '+(i+1); }); return r; }
module.exports={parse,ts};
