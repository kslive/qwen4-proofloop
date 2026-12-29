// Deliberate process deaths in a hermetic, simulated transport test.
import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {fileURLToPath} from 'node:url'
import {spawnSync} from 'node:child_process'
import {init,play,grade} from '../src/engine.mjs'
import {digest as hash,durable,journal} from '../src/journal.mjs'
import {choose,pack,windowSize,progressView} from '../src/context.mjs'
import {question,applyAction} from '../src/workspace.mjs'
import assert from 'node:assert/strict'
const spec=hash('sample')
const local=async files=>({hash:hash(files),spec,checks:[{id:'safe',ok:files.a==='OK',hash:hash(files),spec}],sealed:true,pass:files.a==='OK',count:1,passed:files.a==='OK'?1:0,note:'verified',stage:'example'})
const adapter={id:'proof',spec,meta:{request:'KEEP-ALPHA',update:'NO-DELETION',contract:'contract',files:{a:'-'},readOnly:{b:'guide'},required:['safe'],finalChecks:['safe']},accept(){},verify:local,audit:async files=>({...await local(files),fresh:true,pass:true})}
const [mode,directory]=process.argv.slice(2)
const pin='pin'
const tapes=[{read:['*']},{criteria:['a'],risks:['b'],checks:['abc'],proposal:'fix'},{changes:[{path:'a',content:'OK'}],run:true},{verdict:'pass',evidence:'checked'},{done:'ok'}]
if(mode==='child'){
  let r=0
  await play(adapter,{directory,arm:'full',pin,infer:async q=>{
   if(!r++)process.kill(process.pid,'SIGKILL')
  }})
}else if(mode==='after-receipt'){
  await play(adapter,{directory,arm:'full',pin,infer:async q=>{
   const result={model:'qwen4-local',role:q.role,effort:q.effort,text:JSON.stringify(tapes[0]),tokens:10,ms:20,finish:'stop'}
   durable(join(directory,'turn-1.json'),{request:hash(q),result})
   process.kill(process.pid,'SIGKILL')
  }})
}else{
 const base=fs.mkdtempSync(join(tmpdir(),'proof-resume-'))
 try{
  for(const name of ['child','after-receipt']){
   const directory=join(base,name)
   let r=spawnSync(process.execPath,[fileURLToPath(import.meta.url),name,directory],{stdio:['ignore','pipe','pipe']})
   assert.equal(r.signal,'SIGKILL',String(r.stderr))
   assert(journal(directory).previous.waiting)
   fs.writeFileSync(join(directory,'state.json'),'{')
   let offset=name==='child'?0:1,seen=0
   let state=await play(adapter,{directory,arm:'full',pin,infer:async q=>{
    assert(q.user.includes('KEEP-ALPHA'))
    assert.equal(q.user.includes('NO-DELETION'),offset>0)
    seen++
    return {model:'qwen4-local',role:q.role,effort:q.effort,text:JSON.stringify(tapes[offset++]),tokens:10,ms:20,finish:'stop'}
   }})
   assert.equal(seen,name==='child'?5:4)
   assert(state.frozen&&state.gate===undefined&&state.tests.pass&&state.hash===hash({a:'OK'}))
   assert.equal(state.meter.length,5)
   assert.equal((await grade(adapter,directory)).gate.action,'accept')
   assert.equal(journal(directory).status().data.frozen,true)
   assert.equal((await play(adapter,{directory,arm:'full',pin,infer:()=>assert.fail()})).calls,5)
   assert.equal(state.context.length,5)
   const altered=structuredClone(adapter.meta);altered.update='different'
   await assert.rejects(play({...adapter,meta:altered},{directory,arm:'full',pin}),/scope-change/)
   console.log(name,'resumed, observed calls',seen)
  }
  const b={window:windowSize,reserve:104857,pinned:10000}
  const capacity=b.window-b.reserve-b.pinned
  const p={id:'a',priority:10,cost:capacity}
  assert.equal(choose({...b,parts:[p]}).compacted,false)
  assert.equal(choose({...b,parts:[{...p,cost:p.cost+1}]}).compacted,true)
  assert.throws(()=>choose({...b,parts:[p,p]}),/duplicate/)
  assert.throws(()=>choose({...b,pinned:windowSize,parts:[]}),/overflow/)
  const state=init(adapter,'full',pin)
  state.updated=true;state.tests=await local({a:'OK'})
  state.log=['EVIDENCE '+(' x'.repeat(551000)),'latest']
  let c=await question(adapter.meta,state,'work')
  assert(c.receipt.compacted&&c.receipt.archived.includes('L0'))
  assert(c.request.user.includes('NO-DELETION')&&c.request.user.includes('latest')&&!c.request.user.includes('EVIDENCE'))
  assert.deepEqual(progressView(state).pending,['safe'])
  const {request}=await pack({system:'x',role:'x',base:'pinned',parts:[{id:'L0',text:'one',priority:1}]})
  assert(request.user.includes('one'))
  assert.throws(()=>applyAction(adapter,state,{text:'{"recall":["L8"]}',finish:'stop'}))
  console.log('threshold equality, overflow, archives, restored obligations, stale evidence and recall OK')
 }finally{fs.rmSync(base,{recursive:true,force:true})}
}
