// Content-addressed, in-process token counts only. There is deliberately no
// answer or acceptance cache. Concurrent callers share the same pending count.
import {digest} from './journal.mjs'
export function tokenCounter(count, {pin, model, spec, capacity = 4096}){
 if(!count)return undefined
 if(![pin,model,spec].every(x=>typeof x==='string'&&x)||!Number.isSafeInteger(capacity)||capacity<1)throw Error('cache-scope')
 const scope=digest(['token-count-v1',pin,model,spec])
 const entries=new Map()
 const stats={hits:0,misses:0,failures:0,evictions:0}
 const measure=async text=>{
  if(typeof text!=='string')throw Error('text-required')
  const k=digest([scope,digest(text)])
  if(entries.has(k)){
   stats.hits++
   const previous=entries.get(k)
   entries.delete(k);entries.set(k,previous)
   return previous
  }
  stats.misses++
  const current=Promise.resolve().then(()=>count(text)).then(n=>{
    if(!Number.isSafeInteger(n)||n<0||(text.length&&n===0))throw Error('invalid-token-count')
    return n
  }).catch(e=>{
    stats.failures++
    if(entries.get(k)===current)entries.delete(k)
    throw e
  })
  entries.set(k,current)
  if(entries.size>capacity){entries.delete(entries.keys().next().value);stats.evictions++}
  return current
 }
 measure.stats=()=>({...stats,size:entries.size})
 return measure
}
