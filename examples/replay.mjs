// Deterministic tape to exercise the loop without model weights.
// The first completion claim is intentionally premature. Never scored as a trial.
import {manifest} from './manifest.mjs'
import {play,grade} from '../src/engine.mjs'
import {journal} from '../src/journal.mjs'

export async function replay(directory){
 const a=manifest()
 const tape=[
  ['author',{read:['*']}],
  ['designer',{criteria:['Only open orders'],risks:['Incorrect order'],checks:['Compare id order to the ledger']}],
  ['author',{done:'I think I am finished.'}],
  ['repair',{changes:[{path:'manifest.json',content:{East:[34,10],South:[25]}}],run:true}],
  ['check',{verdict:'pass',evidence:'Each open id appears once in ledger order.'}],
  ['author',{done:'Saved the local list. No dispatch.'}]
 ]
 const state=journal(directory).previous
 let i=state?.calls??0
 const t=await play(a,{arm:'full',pin:'offline-demo-v1',directory,infer:async q=>{
  const [role,action]=tape[i++]||[]
  if(role!==q.role)throw Error('unexpected-demo-transition')
  return {model:'qwen4-local',role,effort:q.effort,text:JSON.stringify(action),tokens:1,ms:0,finish:'stop'}
 }})
 const v=await grade(a,directory)
 return {mode:'scripted offline demonstration',actions:t.events.map(e=>e.kind),gate:v.gate,revision:v.hash,checks:v.hidden.passed,files:t.files}
}
