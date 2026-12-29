// Deterministic failure injections. These are protocol tests, never model scores.
import assert from 'node:assert/strict'
import {join} from 'node:path'
import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {spawnSync} from 'node:child_process'
import {fileURLToPath} from 'node:url'
import {hash,read} from '../src/stations.mjs'
import {journal,durable} from '../src/journal.mjs'
import {play,grade} from '../src/engine.mjs'
import {gate,dispatch} from '../src/delegation.mjs'

const spec=hash('paired-update'), files={alpha:'old A',beta:'old B'},target={alpha:'new A',beta:'new B'}
const done={done:'Proposed. Inspect the result.'}
const jobs=[{goal:'Revise the first section.',write:['alpha']},{goal:'Revise the second section.',write:['beta']}]
const assignment={delegate:jobs}
const known={model:'qwen4-local',synthetic:true,phase:'dispatch',base:hash(files),current:hash(files),
 spec,ticket:hash('ticket'),jobs,files:Object.keys(files)}
const proposals=jobs.map((j,index)=>({model:known.model,ticket:known.ticket,base:known.base,spec,index,changed:j.write,
 revision:hash(j),submitted:true,committed:true,pendingEffects:false}))
assert.equal(gate(known).action,'dispatch')
assert.equal(gate({...known,files:[],jobs:[{goal:'Read the contract',write:[]}]}).action,'dispatch')
assert.throws(()=>gate({...known,files:[]}))
assert.equal(gate({...known,phase:'join',proposals}).action,'join')
assert.equal(gate({...known,phase:'join',proposals:proposals.map(p=>({...p,submitted:false}))}).action,'discard')
assert.equal(gate({...known,jobs:jobs.map(j=>({...j,goal:'Update the file'}))}).action,'dispatch')
assert.throws(()=>gate({...known,jobs:[{goal:'Read',write:[]},{goal:'Read',write:[]}]}))
for(const v of [{jobs:[]},{jobs:[...jobs,{goal:'conflict',write:['alpha']}]},
 {jobs:[{goal:'no',write:['readonly']}]},{jobs:[{goal:'no',write:[],endpoint:'external'}]},
 {jobs:[{goal:'no',write:['../../test']}]},{current:hash('changed')},
 {model:'another'},{cancelled:true},{pendingEffects:true},{synthetic:false},{ticket:'bad'}])assert.throws(()=>gate({...known,...v}))
for(const edit of [v=>v.reverse(),v=>v.pop(),v=>v[0].committed=false,v=>v[0].pendingEffects=true,
 v=>v[0].base=hash('other'),v=>v[0].spec=hash('other'),v=>v[0].ticket=hash('other'),
 v=>v[0].changed.push('beta'),v=>v[0].changed.push('alpha'),v=>v[0].model='other']){
 const altered=structuredClone(proposals);edit(altered)
 assert.throws(()=>gate({...known,phase:'join',proposals:altered}))
}
const model=known.model
function receipt(q,v){return {role:q.role,effort:q.effort,text:JSON.stringify(v),model,tokens:17,ms:7,finish:'stop'}}
const revoked=dispatch({arm:'control'},receipt({role:'author'},assignment),true)
assert(revoked.error)
const a={id:'two',spec,meta:{request:'Update both records',contract:'Only assigned paths change',
 files,readOnly:{rules:'Do not alter.'},required:['visible'],finalChecks:['final']},
 accept(p,s){assert(Object.hasOwn(files,p));assert(!s.includes('forbidden'))},
 verify(f){return check(f,false)},audit(f){return check(f,true)}}
function check(f,final){
 const rev=hash(f),ok=hash(f)===hash(target)
 return {spec,hash:rev,pass:ok,note:ok?'Ready':'Still missing a section.',sealed:true,fresh:final,
  count:1,passed:ok?1:0,checks:[{id:final?'final':'visible',ok,spec,hash:rev}]}
}
const design={criteria:['both'],risks:['conflict'],checks:['review']}
const review={verdict:'pass',evidence:'Both values match.'}
const pin='offline-replay'
const [mode,folder]=process.argv.slice(2)
async function run(directory,{width=1,crash=false,partial=false,drop=false}={}){
 const changes=(p)=>({changes:[{path:p,content:target[p]}],...done})
 let active=0,peak=0,calls=[],parentCalls=0
 const propose=async q=>{
   assert(!q.system.includes('{"delegate"'))
   const p=q.user.includes(jobs[0].goal)?'alpha':'beta'
   assert(!q.user.includes(p==='alpha'?jobs[1].goal:jobs[0].goal))
   assert(!q.user.includes('new A')&&!q.user.includes('new B'))
   calls.push(p);active++;peak=Math.max(peak,active)
   await new Promise(resolve=>setImmediate(resolve))
   active--
   if(drop&&p==='beta')throw Error('offline')
   if(partial&&p==='beta')return receipt(q,{changes:[{path:'alpha',content:'invalid'}]})
   return receipt(q,changes(p))
  }
 const state=await play(a,{arm:'full',pin,directory,team:true,parallelism:width,infer:async q=>{
  if(q.user.includes('You own only this subtask.'))return propose(q)
  parentCalls++
  if(q.role==='designer')return receipt(q,design)
  if(q.role==='check')return receipt(q,review)
  assert(q.system.includes('{"delegate"'))
  if(q.user.includes('Incomplete batch discarded.'))return receipt(q,q.user.includes('"verified":true')?done:{changes:Object.entries(target).map(([path,content])=>({path,content}))})
  if(q.user.includes('Batch merged.'))return receipt(q,done)
  return receipt(q,assignment)
 },onWorker:e=>{
  if(crash&&e.index===0&&e.stage==='freeze')process.kill(process.pid,'SIGKILL')
 }})
 return {state,verdict:await grade(a,directory),calls,peak,parentCalls}
}
if(mode==='die'){
 await run(folder,{crash:true})
 process.exitCode=2
}else{
 const base=fs.mkdtempSync(join(tmpdir(),'proof-workers-'))
 try{
  for(const width of [1,2,7]){
   const directory=join(base,'width'+width)
   const {state,verdict,calls,peak}=await run(directory,{width})
   assert.equal(peak,Math.min(width,2))
   assert.equal(state.batches[0].peak,Math.min(width,2))
   assert.equal(state.batches[0].action,'join')
   assert.equal(state.batches[0].reports.length,2)
   assert.equal(state.edits,1)
   assert.equal(state.testRuns,1)
   assert.deepEqual(state.files,target)
   assert.deepEqual(calls,['alpha','beta'])
   assert.equal(verdict.gate.action,'accept')
   assert.equal(verdict.workers.proposals,2)
   assert.equal(verdict.allCalls,state.calls+2)
   assert.equal(verdict.allTokens,state.tokens+34)
   assert.equal((await run(directory,{width})).calls.length,0)
   await assert.rejects(play(a,{arm:'full',pin,directory}),/changed-execution-mode/)
   const path=join(directory,'proposals',state.batches[0].ticket,'0','turn-1.json')
   const saved=read(path)
   durable(path,{...saved,request:hash('wrong request')})
   await assert.rejects(grade(a,directory),/bad-worker-receipt/)
   durable(path,saved)
   const child=journal(join(directory,'proposals',state.batches[0].ticket,'1'))
   child.begin('interrupted','unknown')
   await assert.rejects(grade(a,directory),/unsettled-worker/)
  }
  await assert.rejects(play(a,{arm:'full',pin,directory:join(base,'bad-client'),team:[]}),/invalid-execution-mode/)
  // Assignment count is independent of the number of available slots.
  for(const parallelism of [1,3]){
   const directory=join(base,'cohort-'+parallelism)
   const tasks=Array.from({length:7},(_,i)=>({goal:'Independent scope item '+i,write:[]}))
   let n=0,peak=0
   const visited=[]
   const state=await play(a,{arm:'full',pin,directory,team:true,parallelism,infer:async q=>{
    if(q.role==='designer')return receipt(q,design)
    if(q.role==='check')return receipt(q,review)
    if(q.user.includes('You own only this subtask.')){
     const i=tasks.findIndex(v=>q.user.includes(v.goal))
     assert(i>=0)
     assert.equal(tasks.filter(v=>q.user.includes(v.goal)).length,1)
     n++;peak=Math.max(peak,n)
     await new Promise(resolve=>setImmediate(resolve))
     n--;visited.push(i)
     return receipt(q,{done:'Findings for '+i})
    }
    if(!q.user.includes('Batch merged.'))return receipt(q,{delegate:tasks})
    return receipt(q,{changes:Object.entries(target).map(([path,content])=>({path,content})),...done})
   }})
   assert.equal(state.batches.length,1)
   assert.deepEqual(visited.sort(),[0,1,2,3,4,5,6])
   assert.equal(peak,parallelism)
   const scored=await grade(a,directory)
   assert.equal(scored.workers.proposals,7)
   assert.equal(scored.workers.peak,parallelism)
   assert.equal(scored.gate.action,'accept')
  }
  const bad=await run(join(base,'partial'),{partial:true})
  assert.equal(bad.state.batches[0].action,'discard')
  assert.equal(bad.state.edits,1)
  assert.equal(bad.verdict.gate.action,'accept')
  const lost=join(base,'lost')
  await assert.rejects(run(lost,{drop:true}),/offline/)
  assert(journal(lost).previous.batch)
  assert.deepEqual(journal(lost).previous.files,files)
  const recovered=await run(lost,{width:2})
  assert.deepEqual(recovered.calls,['beta'])
  assert.equal(recovered.verdict.gate.action,'accept')
  for(const corrupt of [false,true]){
   const dir=join(base,corrupt?'tampered':'crash')
   const child=spawnSync(process.execPath,[fileURLToPath(import.meta.url),'die',dir],{stdio:['ignore','ignore','pipe']})
   assert.equal(child.signal,'SIGKILL')
   const root=journal(dir).previous
   assert.equal(root.calls,1)
   assert(root.waiting&&root.batch&&root.batch.jobs===2)
   const first=join(dir,'proposals',root.batch.ticket,'0')
   assert(journal(first).previous.frozen)
   if(corrupt){
    const path=join(first,'turn-1.json'),v=read(path)
    v.result.text='changed'
    durable(path,v)
    await assert.rejects(run(dir),/bad-worker-receipt/)
    assert.deepEqual(journal(dir).previous.files,files)
   }else{
    const again=await run(dir)
    assert.deepEqual(again.calls,['beta'])
    assert.equal(again.parentCalls,2)
    assert.equal(again.verdict.gate.action,'accept')
   }
  }
  console.log('Serial and parallel proposals, exclusive scopes, partial discard, crash replay and corrupted receipt rejection OK')
 }finally{fs.rmSync(base,{recursive:true,force:true})}
}
