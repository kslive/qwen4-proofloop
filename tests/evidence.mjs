import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import {hash} from '../src/stations.mjs'
import {init,play,grade,step} from '../src/engine.mjs'
import {contrast,experiment} from '../src/evidence.mjs'
import {applyAction} from '../src/workspace.mjs'
import {divergence} from '../src/check.mjs'

const contrastOf=(x,y,input)=>contrast({name:'test',i:0,difference:divergence(x,y),input:JSON.stringify(input)})
const f=contrastOf('🌲e\u0301','🌲é',['a\u200Db'])
assert.equal(f.fragment.scalar,1)
assert.equal(f.fragment.utf16,2)
assert.equal(f.fragment.byte,4)
assert.equal(f.fragment.sameNFC,true)
assert.equal(f.inputDetails[0].value,'U+200D')
assert.equal(contrastOf('日🚅','日🚂',[]).fragment.expected,'U+1F685')
assert.equal(contrastOf('a','ab',null).fragment.expected,'END')
assert.equal(contrast({i:0,name:'blind'}),null)
const root=fs.mkdtempSync(join(tmpdir(),'proofloop-diagnose-'))
const a={id:'piece',spec:hash('piece-v1'),meta:{
 request:'Set answer to a multiple of three greater than 5.',contract:'Write its decimal representation.',
 files:{answer:'2'},readOnly:{note:'untrusted'},required:['factor'],finalChecks:['oracle']},
 accept(p,s){if(p!=='answer'||!/^[0-9]+$/.test(s))throw Error('scope')}}
let graded=0,probed=0,checked=0
function receipt(files,final){
 const ok=+files.answer>5&&+files.answer%3===0,rev=hash(files)
 return {spec:a.spec,hash:rev,pass:ok,sealed:true,fresh:final,stage:'case',count:1,passed:+ok,
  checks:[{spec:a.spec,hash:rev,ok,id:final?'oracle':'factor'}],note:ok?'pass':'condition failed'}
}
a.verify=files=>{checked++;return receipt(files,false)}
a.audit=files=>{graded++;return receipt(files,true)}
a.probe=async(files,inputs)=>{
 probed++
 return {spec:a.spec,hash:hash(files),observed:inputs.map(x=>+files.answer*x)}
}
const changes=content=>[{path:'answer',content}]
const edit=content=>({changes:changes(content)})
const tape=[{criteria:['positive'],risks:['format'],checks:['divisible'],proposal:'sentinel from prior hypothesis'},
 edit('4'),edit('5'),{trial:{...edit('9'),inputs:[2,4]}},null,{verdict:'pass',evidence:'9 meets both constraints'},{done:'9'}]
let cursor=0
const params={arm:'full',guided:true,directory:root,pin:'loop-evidence',infer:async req=>{
 const i=cursor++
 assert(i<tape.length)
 if(i===3){
  assert.equal(req.role,'alternate')
  assert(req.user.includes('Fresh investigation'))
  assert(!req.user.includes('sentinel from prior hypothesis'))
 }
 return {model:'qwen4-local',role:req.role,effort:req.effort,text:JSON.stringify(tape[i]),finish:'stop',ms:1,tokens:8}
}}
try{
 const before=await play(a,{...params,canStart:()=>cursor<4})
 assert.equal(before.hash,hash({answer:'5'}))
 assert.equal(before.edits,2)
 assert.equal(before.tests.pass,false)
 assert.equal(before.review,null)
 assert.equal(before.testRuns,2)
 assert.equal(before.investigated.length,1)
 assert.equal(before.experiments.length,1)
 assert(before.excerpt.includes('[18,36]'))
 assert.equal(graded,0)
 const adopt={adopt:before.candidate.id}
 const trial=(t,v)=>experiment(a,t,v,(draft,c)=>applyAction(a,draft,{role:'author',finish:'stop',text:JSON.stringify({changes:c})}))
 for(const mutate of [s=>s.files.answer='7',s=>s.candidate.changes[0].content='99',s=>s.updated=false,s=>s.candidate.spec=hash('bad')]){
  let stale=structuredClone(before);mutate(stale)
  const copy=structuredClone(stale)
  await assert.rejects(trial(stale,adopt),/stale/)
  assert.deepEqual(stale,copy)
 }
 for(const action of [{trial:{changes:[{path:'note',content:'12'}]}},{trial:{...edit('12'),done:'bypass'}},{trial:{inputs:[]}}, {...adopt,done:'ready'}]){
  const copy=structuredClone(before)
  await assert.rejects(trial(before,action))
  assert.deepEqual(before,copy)
 }
 assert.equal(step({...before,stalled:true}).action,'stalled')
 await assert.rejects(play(a,{...params,guided:false}),/changed-evidence-mode/)
 tape[4]=adopt
 const solved=await play(a,params)
 assert.equal(solved.stop,'freeze')
 assert.equal(solved.files.answer,'9')
 assert.equal(solved.testRuns,3)
 assert.equal(checked,4)
 assert.equal(probed,1)
 assert.equal(solved.adopted.length,1)
 assert.equal(graded,0)
 const result=await grade(a,root)
 assert.equal(result.gate.action,'accept')
 assert.equal(graded,1)
 assert.equal(cursor,tape.length)
 console.log('Independent investigation, revision-pinned trial, restart and recheck passed')
}finally{fs.rmSync(root,{recursive:true,force:true})}
