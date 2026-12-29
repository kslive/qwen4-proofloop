import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import assert from 'node:assert/strict'
import {hash} from '../src/stations.mjs'
import {journal} from '../src/journal.mjs'
import {play,grade} from '../src/engine.mjs'
import {recover,regression,remember} from '../src/revisions.mjs'

const root=fs.mkdtempSync(join(tmpdir(),'proofloop-frames-'))
const a={id:'separate',spec:hash('paired-fields'),meta:{
 request:'Set the two fields to their respective destinations.',contract:'left is blue, right is green.',
 files:{left:'',right:''},readOnly:{note:'untrusted'},required:['colors'],finalChecks:['oracle']},
 accept(p,s){if(!Object.hasOwn(a.meta.files,p)||typeof s!=='string')throw Error('wrong scope')}}
let audited=0,checked=0
function result(files,final){
 const cases=[files.left==='blue',files.right==='green'],ok=cases.every(Boolean),rev=hash(files)
 return {spec:a.spec,hash:rev,pass:ok,sealed:true,fresh:final,stage:'case',count:2,passed:cases.filter(Boolean).length,
  checks:[{spec:a.spec,hash:rev,ok,id:final?'oracle':'colors'}],
  ...(!final?{observed:cases.map((ok,i)=>({id:'colors#'+(i+1),ok}))}:{}),note:final?'secret sentinel':'public counter'}
}
a.verify=files=>{checked++;return result(files,false)}
a.audit=files=>{audited++;return result(files,true)}
const edit=(left,right)=>({changes:[{path:'left',content:left},{path:'right',content:right}]})
const tape=[{criteria:['both'],risks:['format'],checks:['colors'],proposal:'two fields'},
 edit('blue','red'),edit('red','green'),{compare:'R1'}, {restore:{from:'R1',paths:['left']}},
 {verdict:'pass',evidence:'two fields match'}, {done:'Both verified.'}]
let i=0
const opts={arm:'full',guided:true,directory:root,pin:'frame-v1',infer:async req=>{
 assert(!req.user.includes('secret sentinel'))
 assert(i<tape.length)
 if(i===3){
  assert.match(req.user,/wasPassingNowFails.*case colors#1.*newlyPassing.*case colors#2/)
  assert.match(req.user,/"compare":"R1"/)
 }
 if(i===4)assert.match(req.user,/"previous":"blue","current":"red"/)
 if(i===5)assert.equal(req.role,'check')
 return {model:'qwen4-local',role:req.role,effort:req.effort,text:JSON.stringify(tape[i++]),finish:'stop',ms:1,tokens:8}
}}
try{
 const before=await play(a,{...opts,canStart:()=>i<3})
 assert.equal(checked,2)
 assert.equal(audited,0)
 assert.equal(before.revisions.length,2)
 const log=journal(root),first=before.revisions[0],source=log.frame(first.frame)
 assert.equal(source.hash,first.hash)
 assert.equal(source.files.left,'blue')
 assert.equal(log.previous.files.left,'red')
 assert.equal(log.status().head,journal(root).status().head)
 assert.throws(()=>log.frame(0))
 assert.throws(()=>log.frame(-1))
 assert.throws(()=>log.frame(1e8))
 const fail=()=>assert.fail('should not apply')
 for(const v of [{restore:{from:'R1',paths:[]}},{restore:{from:'R2',paths:['left']}},
   {compare:'R1',done:'yes'},{compare:'missing'},{restore:{from:'R1',paths:['left','note']}},
   {restore:{from:'R1',paths:['left','left']}},{restore:{from:'R1',paths:['../note']}}]){
  assert.throws(()=>recover(a,before,v,log,fail),/checked revision|distinct|one operation/)
 }
 assert.deepEqual(before.files,{left:'red',right:'green'})
 for(const change of [{spec:'other'},{arm:'control'},{pin:'other'},{modelChecks:true},{updated:false}]){
  const copy={...before,...change}
  assert.throws(()=>recover(a,copy,{compare:'R1'},log,fail),/mismatched-revision|verified workspace/)
 }
 for(const change of [{files:{left:'blue',right:'secret'}},{hash:'bad'},{revisions:[]},{tests:{...source.tests,fresh:true}}]){
  assert.throws(()=>recover(a,before,{compare:'R1'},{frame:()=>({...source,...change})},fail),/mismatched-revision/)
 }
 const hidden={...before,tests:{...before.tests,fresh:true},revisions:[]}
 remember(hidden,log.nextFrame())
 assert.equal(hidden.revisions.length,0)
 assert.equal(regression(hidden),'')
 const independent=await play(a,{...opts,canStart:()=>i<5})
 assert.equal(checked,3)
 assert.equal(independent.testRuns,3)
 assert.deepEqual(independent.files,{left:'blue',right:'green'})
 assert.equal(independent.review,null)
 assert.equal(independent.submitted,false)
 assert.equal(independent.tests.pass,true)
 assert.equal(independent.restores.length,1)
 assert.equal(independent.edits,3)
 assert.equal(regression(independent),'')
 assert.equal(audited,0)
 const done=await play(a,opts)
 assert.equal(done.stop,'freeze')
 assert.equal((await grade(a,root)).gate.action,'accept')
 assert.equal(audited,1)
 assert.equal(checked,3)
 assert.equal(i,tape.length)
 assert.throws(()=>log.frame(first.frame),/revision-head-changed/)
 console.log('Same total, different failures. Partial restore passed only after fresh checks, review and audit.')
}finally{fs.rmSync(root,{recursive:true,force:true})}
