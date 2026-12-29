// An authored regression has to fail on the original project and pass on the new files.
// The optional exploratory probe observes a different snapshot with a different signature.
import assert from 'node:assert/strict'
import {adapter} from '../src/adapters.mjs'
import {hash} from '../src/stations.mjs'

const file='src/main.mjs'
const initial={[file]:'export const simulate = n => n'}
const output=n=>n+1
const record=x=>({x,y:output(x)})
const project=adapter({
 id:'increment',title:'Integers',spec:'one',stack:'js',task:'Increment a signed integer.',
 initial,editable:[file],resources:{},output,
 visible:[record(0)],more:[record(1)],blind:[{...record(-4),name:'negative'}]
})
const make=(input,expected)=>({[file]:'export const simulate = n => n+1',
 'tests/new.json':JSON.stringify({input,expected})})
const good=make(5,6)
const result=await project.verify(good)
assert(result.pass&&result.hash===hash(good))
assert.equal(result.checks.find(c=>c.id==='reproduced').ok,true)
const observation=await project.probe(good,[7,9])
assert.deepEqual(observation.observed.outputs,[8,10])
assert.deepEqual((await project.probe(project.meta.files,[7,9])).observed.outputs,[7,9])
assert.equal(observation.hash,result.hash)
const repeat=await project.verify(good)
assert(repeat.pass&&repeat.hash===result.hash)
const final=await project.audit(good,hash(good))
assert(final.pass&&final.fresh&&final.legal)
for(const draft of [make(0,1),make(5,5),make(5,7)]){
 assert(!(await project.verify(draft)).pass)
 assert(!(await project.audit(draft,hash(draft))).pass)
}
assert((await project.verify(good)).pass)
console.log('Original, working copy, regression and untouched final audit passed')
