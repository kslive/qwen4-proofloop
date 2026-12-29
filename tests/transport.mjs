// Guard against rejected, fragmented and forged server replies without real weights.
import {createServer} from 'node:http'
import {execFile} from 'node:child_process'
import {resolve,dirname,join} from 'node:path'
import {fileURLToPath} from 'node:url'
import fs from 'node:fs'
import assert from 'node:assert/strict'
import {once} from 'node:events'
import {setImmediate as tick} from 'node:timers/promises'
const base=resolve(dirname(fileURLToPath(import.meta.url)),'..')
const root=fs.mkdtempSync('/tmp/q4-'),path=join(root,'1.sock')
fs.chmodSync(root,0o700)
const id='qwen4-local',req={role:'probe',effort:'high',source:'synthetic-v1',system:'Check',user:'éΩ',model:id}
let mode='ok',runs=0
const server=createServer(async(q,r)=>{
 let body='';q.setEncoding('utf8');for await(const data of q)body+=data
 if(q.url==='/metrics')return r.end('llamacpp:prompt_tokens_cached_total 80\nllamacpp:prompt_tokens_total 102\nllamacpp:requests_processing 0\nllamacpp:requests_deferred 0\n')
 if(q.url==='/v1/models')return r.end(JSON.stringify({data:mode==='multiple'?[{id},{id:'other'}]:[{id:mode==='wrong'?'other':id}]}))
 const v=JSON.parse(body)
 if(q.url==='/tokenize'){assert.equal(v.content,req.user);return r.end('{"tokens":[3,4,5]}')}
 assert.equal(q.url,'/v1/chat/completions')
 assert.equal(v.model,id);assert.equal(v.messages[1].content,req.user)
 assert(!Object.hasOwn(v,'max_tokens')&&!Object.hasOwn(v,'max_completion_tokens'))
 assert.equal(v.reasoning_effort,'high');assert.equal(v.stream,true)
 runs++
 const line=x=>'data: '+JSON.stringify(x)+'\r\n\r\n'
 const piece=(delta,finish_reason=null)=>line({model:mode==='switch'?'other':id,choices:[{delta,finish_reason}]})
 if(mode==='cycle'||mode==='varied'){
   const parts=Array.from({length:2600},(_,i)=>piece({reasoning_content:'block '+(mode==='cycle'?i%16:i)})).join('')
   r.end(parts+piece({content:'OK'},'stop')+line({choices:[],usage:{completion_tokens:2601,prompt_tokens:22}})+'data: [DONE]\n')
   return
 }
 const bytes=Buffer.from(': ping\n\nevent: message\n'+piece({reasoning_content:'discard'})+piece({content:'{"g":"Ω'})+
  piece(mode==='tool'?{tool_calls:[{}]}:{content:'"}'},'stop')+(mode==='unmetered'?'':line({choices:[],usage:{completion_tokens:220,prompt_tokens:22,prompt_tokens_details:{cached_tokens:13}}}))+(mode==='partial'?'':'data: [DONE]\n')+(mode==='duplicate'?'data: [DONE]\n':mode==='late'?piece({}):''))
 r.writeHead(200,{'Content-Type':'text/event-stream'})
 for(let i=0;i<bytes.length&&!r.destroyed;i+=3){r.write(bytes.subarray(i,i+3));await tick()}
 r.end()
})
server.listen(path);await once(server,'listening')
function invoke(k='infer',x=req,host=path){
 return new Promise((ok,no)=>{
  const p=execFile(join(process.env.PROOFLOOP_BIN||join(base,'build/bin'),'controller'),[k,host],{env:{PATH:'/bin:/usr/bin',HTTP_PROXY:'http://127.0.0.1:1'}},(err,out,se)=>{
   if(err)return no(Error(se.trim()))
   ok(JSON.parse(out))
  })
  p.stdin.on('error',()=>{})
  p.stdin.end(JSON.stringify(x))
 })
}
try{
 const reply=await invoke()
 assert.equal(reply.text,'{"g":"Ω"}');assert(!JSON.stringify(reply).includes('discard'))
 assert(reply.reasoningObserved&&reply.tokens===220&&reply.promptTokens===22&&reply.chunks===3)
 assert.equal(reply.cachedTokens,13)
 const stats=await invoke('metrics');assert.equal(stats.cached,80);assert.equal(stats.total,102);assert.equal(stats.busy,0);assert.equal(stats.queued,0)
 mode='cycle';const stopped=await invoke()
 assert.equal(stopped.finish,'cycle');assert(!stopped.text&&!stopped.tokens)
 mode='varied';assert.equal((await invoke()).text,'OK')
 mode='ok'
 assert.equal((await invoke('count')).tokens,3)
 for(let variant of ['wrong','multiple','switch','tool','partial','duplicate','late','unmetered']){
   mode=variant;await assert.rejects(invoke())
 }
 mode='ok';const start=runs
 for(let diff of [{role:'system'},{source:'external'},{model:'other'},{effort:'invalid'}])await assert.rejects(invoke('infer',{...req,...diff}))
 await assert.rejects(invoke('infer',req,root+'/bad.sock'))
 fs.chmodSync(root,0o755)
 await assert.rejects(invoke());assert.equal(runs,start)
 console.log('Fragmented SSE, tokenizer, foreign model, partial replies and socket policy passed')
}finally{server.closeAllConnections();server.close();fs.rmSync(root,{recursive:true,force:true})}
