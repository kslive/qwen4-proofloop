import assert from 'node:assert/strict'
import {tokenCounter} from '../src/cache.mjs'
import {init} from '../src/engine.mjs'
import {question,applyAction} from '../src/workspace.mjs'
import {digest} from '../src/journal.mjs'
const scope={pin:'build-a',model:'qwen4-local',spec:digest('example'),capacity:2}
let calls=0
const count=async s=>{calls++;return s.length}
const c=tokenCounter(count,scope)
await Promise.all([c('red'),c('red'),c('red')])
assert.equal(calls,1)
await c('blu')
assert.equal(calls,2)
assert.equal(await c('red'),3)
await c('green')
await c('blu')
assert.deepEqual(c.stats(),{hits:3,misses:4,failures:0,evictions:2,size:2})
for(const field of ['model','spec','pin']){
 const other=tokenCounter(count,{...scope,[field]:'other'})
 await other('blu');assert.equal(other.stats().misses,1)
}
let time=0
const broken=tokenCounter(async()=>{if(time++===0)throw Error('offline');return time===2?NaN:22},scope)
await assert.rejects(broken('x'),/offline/)
await assert.rejects(broken('x'),/invalid-token-count/)
assert.equal(await broken('x'),22)
assert.equal(broken.stats().failures,2)
assert.equal(broken.stats().hits,0)
const a={spec:scope.spec,meta:{request:'assemble',contract:'scope',files:{asset:'INITIAL'},readOnly:{a:'immutable source',b:'other'},required:['one'],finalChecks:['final']},accept(){}}
const t=init(a,'full','a')
const act=v=>applyAction(a,t,{role:'author',text:JSON.stringify(v),finish:'stop'})
const prompt=async()=>(await question(a.meta,t,'work')).request.user
act({read:['*']})
const first=await prompt()
act({read:['b','asset','a']})
assert.equal(first,await prompt())
t.tests={hash:t.hash,spec:t.spec,sealed:true,checks:[{hash:t.hash,spec:t.spec,id:'one',ok:true}],note:'passed'}
const ready=await prompt()
assert(ready.startsWith(first.slice(0,first.indexOf('ПРОГРЕСС ТЕКУЩЕЙ ВЕРСИИ'))))
assert(ready.includes('"verified":true'))
act({changes:[{path:'asset',content:'REPLACED'}]})
t.hash=digest(t.files)
const modified=await prompt()
assert(!modified.includes('INITIAL')&&modified.includes('REPLACED')&&modified.includes('"verified":false'))
assert(modified.startsWith(first.slice(0,first.indexOf('INITIAL'))))
assert(!modified.includes('"verified":true'))
a.meta.request='new request'
assert(!(await prompt()).startsWith('ЗАДАНИЕ\nassemble'))
console.log('Scoped counter, coalescing, invalidation, retry, prefix stability and fresh receipts OK')
