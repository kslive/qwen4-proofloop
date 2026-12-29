import fs from 'node:fs'
import {join} from 'node:path'
import {tmpdir} from 'node:os'
import assert from 'node:assert/strict'
import {replay} from '../examples/replay.mjs'
import {journal} from '../src/journal.mjs'
const dir=fs.mkdtempSync(join(tmpdir(),'proofloop-example-'))
try{
 const r=await replay(dir)
 assert.equal(r.gate.action,'accept')
 assert.equal(r.checks,3)
 assert(r.actions.includes('repair'))
 assert.equal(r.actions.filter(v=>v==='verify').length,2)
 const s=journal(dir).status()
 assert.equal(s.pending,0)
 assert.deepEqual(await replay(dir),r)
 assert.equal(journal(dir).status().seq,s.seq)
 console.log('Offline example rejected premature completion, repaired it and replayed without another turn')
}finally{fs.rmSync(dir,{recursive:true,force:true})}
