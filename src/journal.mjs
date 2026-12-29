// Files are convenient mirrors. A committed WAL frame is authoritative.
import fs from 'node:fs'
import {join,dirname} from 'node:path'
import {execFileSync} from 'node:child_process'
import {createHash,randomBytes} from 'node:crypto'
import {fileURLToPath} from 'node:url'
const here=dirname(fileURLToPath(import.meta.url))
const home=join(here,'..')
const exe=join(process.env.PROOFLOOP_BIN||join(home,'build/bin'),'proofdb')
export const digest=value=>createHash('sha256').update(typeof value==='string'?value:JSON.stringify(value)).digest('hex')
function sync(dir) {
 let fd
 try{fd=fs.openSync(dir,'r');fs.fsyncSync(fd)}finally{if(fd!==undefined)fs.closeSync(fd)}
}
export function durable(file,data){
 fs.mkdirSync(dirname(file),{mode:0o700,recursive:true})
 let temp=file+'.pending-'+randomBytes(8).toString('hex')
 let fd=fs.openSync(temp,'wx',0o600)
 try{fs.writeFileSync(fd,JSON.stringify(data)+'\n');fs.fsyncSync(fd)}finally{fs.closeSync(fd)}
 fs.renameSync(temp,file);sync(dirname(file))
}
export function journal(directory,binary=exe,name='progress.sqlite'){
 const database=join(directory,name)
 fs.mkdirSync(directory,{recursive:true,mode:0o700})
 const run=(args,record)=>{
   try{return JSON.parse(execFileSync(binary,[database,...args],{stdio:['pipe','pipe','pipe'],maxBuffer:256*1024*1024,encoding:'utf8',input:record?JSON.stringify(record):''}))}
   catch(e){throw Error(/^[a-z-]+$/.test(String(e.stderr).trim())?String(e.stderr).trim():'store-failed')}
 }
 const fresh=()=>fs.existsSync(database)?run(['restore']):{data:null,head:'root',seq:0,pending:0}
 let current=fresh()
 const previous=current.data
 const effect=(kind,id,intent,fields={})=>{
   const r=run([kind],{id:digest(id),intent:digest(intent),...fields})
   current.seq=r.seq;current.head=r.head
   return r.decision
 }
 return {
  previous,
  nextFrame(){return current.seq+1},
  frame(n){
   if(!Number.isSafeInteger(n)||n<1||n>current.seq)throw Error('unknown-snapshot')
   const r=run(['frame',String(n)])
   if(r.head!==current.head||r.pending!==0)throw Error('revision-head-changed')
   return r.data
  },
  save(data){current=run(['save',current.head],data);return current.head},
  status(){return run(['status'])},
  begin:(id,intent)=>effect('begin',id,intent),
  lookup:(id,intent)=>effect('lookup',id,intent),
  settle:(id,intent,result,proof)=>{if(!proof)throw Error('missing-proof');return effect('settle',id,intent,{proof:digest(proof),result})}
 }
}
