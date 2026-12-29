// Proof and liveness tests. No model or operating-system actions required.
import assert from 'node:assert/strict'
import fs from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {play,init,grade} from '../src/engine.mjs'
import {applyAction,question} from '../src/workspace.mjs'
import {journal,digest as h} from '../src/journal.mjs'
const spec=h('sample')
const local=async(f,final=false)=>{
 const hash=h(f),ok=f.a==='record',id=final?'closed':'shape'
 return {spec,hash,note:ok?'check succeeded':'wrong',pass:ok,checks:[{id,ok,spec,hash}],count:1,passed:ok?1:0,stage:'test',sealed:true,fresh:final,ms:1}
}
const a={id:'proof',spec,meta:{name:'demo',request:'review proof',files:{a:'x',b:'untouched'},readOnly:{map:'0'},required:['shape'],finalChecks:['closed'],contract:'inside the scope'},
 accept(p,s){assert(Object.hasOwn(this.meta.files,p))},verify:f=>local(f),audit:f=>local(f,true)}
const design={criteria:['a'],risks:['b'],checks:['c'],proposal:'validate'}
const pass={verdict:'pass',evidence:'verified'},risk={verdict:'issue',risk:'empty input',evidence:'fails?'}
const write=v=>({changes:[{path:'a',content:v}],run:true})
const done={done:'OK'},rebuttal={rebuttal:'Empty input is not valid. See the interface.'}
const base=fs.mkdtempSync(join(tmpdir(),'proof-check-'))
async function replay(k,tape,arm='full'){
 const directory=join(base,k)
 let i=0
 const t=await play(a,{arm,pin:k,directory,infer:async q=>{
  assert(i<tape.length,k+' exhausted tape while requesting '+q.role)
  const text=JSON.stringify(tape[i++])
  if(k==='issue'&&i===6)assert(q.user.includes(rebuttal.rebuttal))
  return {role:q.role,model:'qwen4-local',effort:q.effort,text,finish:'stop',ms:1,tokens:12}
 }})
 assert.equal(i,t.calls);assert.equal(journal(directory).previous.hash,t.hash)
 const v=await grade(a,directory)
 return {t,v}
}
try{
 let {t,v}=await replay('issue',[design,write('record'),risk,done,rebuttal,pass,done])
 assert.equal(v.gate.action,'accept');assert.equal(t.formatErrors,1);assert.equal(t.calls,7);assert.equal(t.edits,1)
 const b=await replay('disputed',[design,write('record'),risk,rebuttal,risk,done,done,done,done,done,done])
 assert.equal(b.v.gate.action,'reject');assert.equal(b.t.stop,'stalled')
 const c=await replay('loop',[design,...Array.from({length:15},(_,i)=>write('bad'+(i%2)))])
 assert.equal(c.v.gate.action,'reject');assert.equal(c.t.stop,'stalled')
 const d=await replay('control',[...Array.from({length:12},(_,i)=>write('bad'+(i%2)))],'control')
 assert.equal(d.v.gate.action,'reject');assert.equal(d.t.stop,'stalled')
 const e=init(a,'full','active')
 const act=x=>applyAction(a,e,{role:'author',text:JSON.stringify(x),finish:'stop'})
 assert.throws(()=>act({changes:[{path:'a',content:'y'},{path:'map',content:'!' }]}))
 assert.equal(e.files.a,'x')
 assert.throws(()=>act({changes:[{path:'../other',content:'z'}]}))
 assert.throws(()=>act({changes:[{path:'a',content:'z',new:'v'}]}))
 assert.throws(()=>act({checks:[true],submitted:true}))
 assert.throws(()=>act({changes:[{path:'a',old:'y',new:'z'}]}))
 assert.throws(()=>act({read:['constructor']}))
 act({read:['*']})
 const view=await question(a.meta,e,'work');assert(view.request.user.includes('untouched'))
 console.log('Unresolved finding, fresh review, both cycle guards, forged evidence and atomic patch rejection OK')
}finally{fs.rmSync(base,{recursive:true,force:true})}
