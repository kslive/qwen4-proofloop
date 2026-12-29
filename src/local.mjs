// An explicit local operator chooses a loopback port or an already-private
// Unix socket. Neither host nor route is selected via generated content.
import fs from 'node:fs'
import {join} from 'node:path'
import {execFile} from 'node:child_process'
import {once} from 'node:events'
import {createServer, request} from 'node:http'
import {H} from './stations.mjs'
import {model} from './engine.mjs'

const routes=new Set(['GET /v1/models','GET /props','GET /metrics','POST /v1/chat/completions','POST /tokenize'])
export async function connect(route){
 if(/^\/tmp\/q4-[a-zA-Z0-9]+\/(?:model|[12])\.sock$/.test(route))return transport(route,async()=>{})
 if(!/^[1-9]\d{0,4}$/.test(route)||+route>65535)throw Error('expected-loopback-port-or-socket')
 const dir=fs.mkdtempSync('/tmp/q4-')
 fs.chmodSync(dir,0o700)
 const path=join(dir,'model.sock')
 const server=createServer((input,output)=>{
  if(!routes.has(input.method+' '+input.url)){
   output.writeHead(404);output.end();return
  }
  const headers={'content-type':'application/json'}
  if(input.headers['content-length'])headers['content-length']=input.headers['content-length']
  const remote=request({hostname:'127.0.0.1',port:+route,path:input.url,method:input.method,headers,agent:false},response=>{
   if(response.statusCode!==200){
    response.resume();output.writeHead(502);output.end();return
   }
   output.writeHead(200,{'content-type':response.headers['content-type']||'application/json'})
   response.on('error',()=>output.destroy()).pipe(output)
  })
  remote.on('error',()=>output.destroy())
  input.on('aborted',()=>remote.destroy())
  output.on('close',()=>{if(!output.writableEnded)remote.destroy()})
  input.pipe(remote)
 })
 server.requestTimeout=0
 const cleanup=async()=>{
  if(server.listening){
   const closed=once(server,'close')
   server.close()
   server.closeAllConnections()
   await closed
  }
  if(fs.existsSync(path)&&fs.lstatSync(path).isSocket())fs.unlinkSync(path)
  fs.rmdirSync(dir)
 }
 try{
  server.listen(path)
  await once(server,'listening')
  return transport(path,cleanup)
 }catch(e){await cleanup();throw e}
}
function transport(path,close){
 const binary=join(process.env.PROOFLOOP_BIN||join(H,'build/bin'),'controller')
 const send=(op,fields)=>new Promise((resolve,reject)=>{
  const child=execFile(binary,[op,path],{encoding:'utf8',maxBuffer:128*1024*1024,env:{PATH:'/bin:/usr/bin',LANG:'C'}},(error,out,err)=>{
   if(error)return reject(Error(/^[a-z0-9-]+$/.test(err.trim())?err.trim():'transport-failed'))
   try{
    const x=JSON.parse(out)
    if(x.role!==fields.role||x.model!==model)throw Error()
    resolve(x)
   }catch{reject(Error('identity-or-protocol-failure'))}
  })
  child.stdin.on('error',()=>{})
  child.stdin.end(JSON.stringify({...fields,model,source:'synthetic-v1'}))
 })
 return {
  infer:fields=>send('infer',fields),
  count:async user=>(await send('count',{role:'probe',effort:'off',user})).tokens,
  capacity:async()=> (await send('capacity',{role:'probe',effort:'off'})).slots,
  metrics:()=>send('metrics',{role:'probe',effort:'off'}),close
 }
}
