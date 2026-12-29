import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {join,dirname} from 'node:path'
import {fileURLToPath} from 'node:url'
import {spawn,execFileSync} from 'node:child_process'
import {once} from 'node:events'
import {digest,journal,durable} from '../src/journal.mjs'
import assert from 'node:assert/strict'
const dir=fs.mkdtempSync(join(tmpdir(),'proof-check-'))
const binary=process.argv[2]||join(process.env.PROOFLOOP_BIN||join(dirname(fileURLToPath(import.meta.url)),'../build/bin'),'proofdb')
const db=join(dir,'progress.sqlite')
const open=()=>journal(dir,binary)
const crash=async code=>{
 const proc=spawn(process.execPath,['--input-type=module','-e',
  'import {journal,digest} from '+JSON.stringify(new URL('../src/journal.mjs',import.meta.url).href)+';const j=journal('+JSON.stringify(dir)+','+JSON.stringify(binary)+');'+code+';process.kill(process.pid,"SIGKILL")'
 ],{stdio:['ignore','pipe','pipe']})
 const [status,signal]=await once(proc,'close')
 assert.equal(status,null);assert.equal(signal,'SIGKILL')
}
try{
 let v={hash:digest('version 1'),spec:digest('guide'),pin:'build',arm:'full',calls:1,files:{example:'do not print this content'},waiting:true}
 let a=open(),b=open();a.save(v)
 assert.throws(()=>b.save(v),/stale-checkpoint/)
 assert.deepEqual(open().previous,v)
 assert(!JSON.stringify(a.status()).includes('do not print'))
 assert.throws(()=>a.save({...v,spec:digest('changed')}),/wrong-task/)
 durable(join(dir,'state.json'),v)
 await crash('j.save({...j.previous,calls:2,waiting:false})')
 assert.equal(open().previous.calls,2)
 fs.writeFileSync(join(dir,'state.json'),'{')
 assert.equal(open().previous.waiting,false)
 await crash('j.begin("op1","payload")')
 const c=open()
 assert.equal(c.status().pending,1)
 assert.equal(c.begin('op1','payload'),'reconcile')
 assert.throws(()=>c.begin('op1','bad'),/effect-conflict/)
 assert.equal(c.settle('op1','payload','confirmed','proof1'),'confirmed')
 assert.throws(()=>c.settle('op1','payload','confirmed','proof2'),/conflicting-receipt/)
 assert.equal(open().begin('op1','payload'),'confirmed')
 assert.equal(c.lookup('unused','intent'),'unknown')
 assert.equal(c.begin('op2','request'),'execute')
 assert.equal(c.settle('op2','request','absent','verified no outcome'),'absent')
 assert.equal(c.begin('op2','request'),'absent')
 assert.equal(c.status().pending,0)
 const symlink=join(dir,'elsewhere');fs.symlinkSync(db,symlink)
 assert.throws(()=>journal(dir,binary,'elsewhere'),/unsafe-store/)
 const dir2=fs.mkdtempSync(join(dir,'test-'));fs.chmodSync(dir2,0o755)
 assert.throws(()=>journal(dir2,binary).save(v),/use-private/)
 if(fs.existsSync('/usr/bin/sqlite3')){
  execFileSync('/usr/bin/sqlite3',[db,"update records set body='{}' where seq=1"])
  assert.throws(open,/journal-integrity/)
 }
 console.log('store OK | killed twice, stale writer, scope, redacted read, effects, damaged mirror, filesystem and replay')
}finally{fs.rmSync(dir,{recursive:true,force:true})}
