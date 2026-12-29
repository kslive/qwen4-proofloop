import assert from 'node:assert/strict'
import {hash,lockstep} from '../src/stations.mjs'
const vr=hash('sample'),tag=hash('spec'),base={model:'qwen4-local',hash:vr,spec:tag,synthetic:true,arm:'full',calls:5,tokens:4500,updated:true,required:['criterion-1','target-2','dynamic-3'],finalChecks:['accept'],planOK:true,submitted:true}
const pass=(ids)=>({hash:vr,spec:tag,sealed:true,checks:ids.map(id=>({id,ok:true,hash:vr,spec:tag}))})
const done={...base,tests:pass(base.required),review:{hash:vr,spec:tag,recorded:true,verdict:"pass"},frozen:true,audit:{...pass(base.finalChecks),count:2,fresh:true}}
let n=0
function check(o,expect){assert.equal(lockstep(o).action,expect);n++}
check(done,'accept')
check({...done,review:{...done.review,verdict:'issue'}},'reject')
check({...done,review:{...done.review,verdict:''}},'reject')
check({...done,frozen:false,review:{...done.review,verdict:'issue'}},'repair')
check({...done,frozen:false,loop:true,review:{...done.review,verdict:'issue'}},'alternate')
for(let [k,v] of [['offline',true],['cancelled',true],['model','foreign'],['synthetic',false],['spec',''],['hash',''],['submitted',false],['planOK',false],['review',{}],['updated',false],['finalChecks',[]],['required',[]],['tests',null],['audit',null]]){
 assert.notEqual(lockstep({...done,[k]:v}).action,'accept');n++
}
for(let k of ['tests','audit'])for(let edit of [v=>v.sealed=false,v=>v.checks[0].ok=false,v=>v.checks[0].spec=vr,v=>v.checks[0].hash=tag,v=>v.checks.pop(),v=>v.checks.push(v.checks[0]),v=>v.checks[0].id='other',v=>v.hash=tag]){
 let d=structuredClone(done);edit(d[k]);assert.notEqual(lockstep(d).action,'accept');n++
}
check(base,'run')
check({...base,submitted:false,loop:true},'alternate')
check({...base,tokens:2000000,calls:1045},'run');check({...base,stalled:true},'stalled')
check({...done,frozen:false},'freeze')
check({...done,frozen:false,review:null},'review')
check({...done,frozen:false,planOK:false},'design')
console.log(n,'gate assertions passed')
