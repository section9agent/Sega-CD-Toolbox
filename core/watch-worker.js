'use strict';
// One worker = one play session at a time: a cartridge being watched, or a finished disc being tried out.
const {parentPort,workerData}=require('worker_threads'); const fs=require('fs'),path=require('path'); const mod=new WebAssembly.Module(fs.readFileSync(path.join(__dirname,'watch.wasm')));
const {run}=require('./watch'); parentPort.on('message',m=>{ try{ parentPort.postMessage({id:m.id,ok:true,r:run(mod,m)}); }catch(e){ parentPort.postMessage({id:m.id,ok:false,error:String(e.message||e)}); } });
