import assert from 'node:assert/strict'
import {init} from '../src/engine.mjs'
import {question,applyAction} from '../src/workspace.mjs'
import {digest} from '../src/journal.mjs'
const a={spec:digest('plain'),meta:{request:'change one field',contract:'read expected value',files:{out:'old'},readOnly:{info:'public'},required:['one'],finalChecks:['final']},accept(){}}
const t=init(a,'full','a')
t.log=[Array.from({length:18},(_,i)=>JSON.stringify({name:'match',k:i})).join('\n'),'end']
const act=v=>applyAction(a,t,{role:'author',text:JSON.stringify(v),finish:'stop'})
const lookup={history:{find:'match'}}
act(lookup)
assert(!t.lookup.repeated)
assert.equal((t.excerpt.match(/match/g)||[]).length,16)
assert.equal(t.excerpt.split('\n')[1],'{"name":"match","k":0}')
const next=JSON.parse(t.excerpt.split('\n').at(-1).match(/\{.*\}/)[0])
const v=await question(a.meta,t,'work')
assert(v.request.user.includes('УЖЕ ВЫПОЛНЕНО '+JSON.stringify(lookup)))
assert(v.request.user.includes('{"name":"match","k":15}'))
act(lookup)
assert(t.lookup.repeated)
act({history:{...next,find:'match'}})
assert.equal((t.excerpt.match(/match/g)||[]).length,2)
assert(t.excerpt.includes('"k":17'))
assert.throws(()=>act({history:{find:'match',offset:-1}}))
act({history:{id:'L0',start:7}})
assert(t.excerpt.includes(t.log[0].slice(7)))
act({changes:[{path:'out',content:'updated'}]})
assert.equal(t.lookup,null)
assert.equal(t.excerpt,null)
console.log('Result labels, raw text, paged hits in a single event and duplicate reads OK')
