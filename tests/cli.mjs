// Real CLI, C++ socket, local HTTP stream, SQLite and final acceptance.
// Scripted model output only. Nothing here enters the measured benchmark.
import assert from 'node:assert/strict'
import {createServer} from 'node:http'
import {spawn} from 'node:child_process'
import {once} from 'node:events'
import {join} from 'node:path'
import fs from 'node:fs'
import {randomBytes} from 'node:crypto'
import {H,hash} from '../src/stations.mjs'
import {connect} from '../src/local.mjs'
const trial='offline-'+randomBytes(7).toString('hex')
const dir=join(H,'runs',trial)
const id='qwen4-local'
const identity=hash('test-only')
const replies=[
 {read:['*']},
 {criteria:['a'],risks:['b'],checks:['c']},
 {done:'premature'},
 {changes:[{path:'manifest.json',content:{East:[34,10],South:[25]}}],run:true},
 {verdict:'pass',evidence:'Two destinations and no repeats'},
 {done:'complete'},
 {read:['*']},
 {changes:[{path:'manifest.json',content:{East:[10,34],South:[25]}}],run:true},
 {done:'complete'}
]
let calls=0
let port
async function cli(args,code=0){
 const child=spawn(process.execPath,[join(H,'bin/proofloop.mjs'),...args],{stdio:['ignore','pipe','pipe']})
 let out='',diagnostic=''
 child.stdout.on('data',v=>out+=v)
 child.stderr.on('data',v=>diagnostic+=v)
 const [exit]=await once(child,'close')
 assert.equal(exit,code,diagnostic)
 return out.trim()?out.trim().split('\n').map(l=>JSON.parse(l)):[]
}
const api=createServer(async(q,r)=>{
 let body=''
 for await(const v of q)body+=v
 if(q.url==='/v1/models')return r.end(JSON.stringify({data:[{id}]}))
 if(q.url==='/tokenize')return r.end('{"tokens":[1,2,3]}')
 if(q.url==='/metrics')return r.end('llamacpp:prompt_tokens_cached_total 80\nllamacpp:prompt_tokens_total 102\n')
 assert.equal(q.url,'/v1/chat/completions')
 const p=JSON.parse(body)
 assert.equal(p.model,id)
 assert.equal(p.messages.length,2)
 assert.equal(p.reasoning_effort,'high')
 assert(!Object.hasOwn(p,'max_tokens'))
 const next=replies[calls++]
 assert(next)
 const frame=x=>'data: '+JSON.stringify(x)+'\n\n'
 r.write(frame({model:id,choices:[{delta:{content:JSON.stringify(next)},finish_reason:'stop'}]}))
 r.end(frame({choices:[],usage:{completion_tokens:10,prompt_tokens:22}})+'data: [DONE]\n')
})
try{
 api.listen(0,'127.0.0.1')
 await once(api,'listening')
 port=String(api.address().port)
 await assert.rejects(connect('https://invalid.invalid'),/expected-loopback/)
 const c=await connect(port)
 try{
  assert.equal(await c.count('item'),3)
  assert.equal((await c.metrics()).cached,80)
 }finally{await c.close()}
 const run=k=>['run','postcards',trial,k,port,identity]
 const full=await cli(run('full'))
 assert.equal(full.at(-1).status,'frozen')
 const states=await cli(['status','postcards',trial])
 assert(states.some(v=>v.frozen&&v.arm==='full'&&v.pending===0))
 assert(!JSON.stringify(states).includes('ledger order'))
 await cli(['score','postcards',trial],1)
 assert(!fs.existsSync(join(dir,'postcards/full/verdict.json')))
 await cli(run('full'))
 assert.equal(calls,6)
 await cli([...run('control').slice(0,-1),hash('wrong-deployment')],1)
 assert.equal(calls,6)
 await cli(run('control'))
 const scores=await cli(['score','postcards',trial])
 assert.deepEqual(scores.map(v=>v.accepted),[false,true])
 assert.equal(calls,9)
 console.log('CLI integrity, restart, loopback and held-out rejection passed')
}finally{
 api.close()
 api.closeAllConnections()
 fs.rmSync(dir,{recursive:true,force:true})
}
