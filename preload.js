'use strict';
const {contextBridge,ipcRenderer,webUtils}=require('electron'); const fs=require('fs'); let fd=null,raw=false,size=0;
contextBridge.exposeInMainWorld('scd',{
  call:(fn,arg)=>ipcRenderer.invoke('svc',fn,arg), onProgress:cb=>ipcRenderer.on('progress',(_,p)=>cb(p)), cancel:()=>ipcRenderer.invoke('cancel'),
  open:o=>ipcRenderer.invoke('open',o), save:o=>ipcRenderer.invoke('save',o), readText:f=>ipcRenderer.invoke('readText',f), writeText:(f,t)=>ipcRenderer.invoke('writeText',f,t), listDir:f=>ipcRenderer.invoke('listDir',f), scan:p=>ipcRenderer.invoke('scan',p), examples:()=>ipcRenderer.invoke('examples'), show:f=>ipcRenderer.invoke('show',f), link:u=>ipcRenderer.invoke('link',u), tmp:n=>ipcRenderer.invoke('tmp',n), settings:s=>ipcRenderer.invoke('settings',s), info:()=>ipcRenderer.invoke('info'), update:()=>ipcRenderer.invoke('update'), onMenu:cb=>ipcRenderer.on('menu',(_,m)=>cb(m)),
  pathOf:f=>webUtils.getPathForFile(f), emuWasm:()=>ipcRenderer.invoke('emuWasm'), marsBin:async()=>new Uint8Array(await ipcRenderer.invoke('marsBin')),
  discOpen:f=>{ if(fd!==null) fs.closeSync(fd); const p=/\.cue$/i.test(f)?f.replace(/\.cue$/i,'.bin'):f; fd=fs.openSync(p,'r'); size=fs.fstatSync(fd).size; const b=Buffer.alloc(16); fs.readSync(fd,b,0,16,0); raw=b[0]===0&&b[1]===255&&b[11]===0; return size/(raw?2352:2048)|0; },
  discRead:l=>{ const b=new Uint8Array(2048); if(fd!==null) fs.readSync(fd,b,0,2048,raw?l*2352+16:l*2048); return b; }, discClose:()=>{ if(fd!==null) fs.closeSync(fd); fd=null; }
});
