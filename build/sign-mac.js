'use strict';
/* Apple Silicon refuses to open an app with no signature at all. This gives the Mac app a free "ad-hoc" one, before it goes into the .dmg. */
const path=require('path'),{execFileSync}=require('child_process');
exports.default=async c=>{ if(c.electronPlatformName!=='darwin'||process.platform!=='darwin') return; const app=path.join(c.appOutDir,c.packager.appInfo.productFilename+'.app'); execFileSync('codesign',['--force','--deep','--sign','-',app],{stdio:'inherit'}); execFileSync('codesign',['--verify','--deep','--strict',app],{stdio:'inherit'}); };
