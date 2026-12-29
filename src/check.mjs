// Trusted outside-process test driver. Only inputs reach the sandbox. Never expose
// the oracle, verdicts for withheld tests, task storage or station endpoints.
import {spawn} from "node:child_process"
import {isDeepStrictEqual as equal} from 'node:util'
import {join,resolve} from "node:path"
import {randomBytes} from 'node:crypto'
import fs from 'node:fs'
import {H,file,hash} from './stations.mjs'
const clip=(x,n=1350)=>String(x).replaceAll(H,'$LAB').replace(/\/(Users|private|opt|home)\/[^\s:]*/g,'[local]').slice(0,n)
const nonce=()=>randomBytes(8).toString('hex')
const shape=(s,v)=>{if(!s)throw Error(v)}
export const stackExt={js:/\.mjs$/,swift:/\.swift$/,kt:/\.kt$/,rn:/\.tsx?$/}
export function validateSource(stack,path,text){
 shape(/^src\/[a-zA-Z0-9_-]+\.[a-z]+$/.test(path)&&stackExt[stack].test(path),'file scope')
 shape(typeof text==='string'&&!text.includes('\0'),'source size')
 if(stack==='js'||stack==='rn'){
  const decoded=text.replace(/\\u(?:\{([0-9a-f]{1,6})\}|([0-9a-f]{4}))/ig,(_,a,b)=>String.fromCodePoint(parseInt(a||b,16)))
  shape(!/\b(?:eval|Function|process|require|globalThis|Deno|Bun|fetch|WebSocket|XMLHttpRequest|navigator|Buffer|constructor|__proto__|setImmediate)\b|\bimport\s*\(|\bimport\.meta\b|sourceMappingURL/.test(decoded),'forbidden capability')
  for(let m of text.matchAll(/(?:\bfrom\s*|\bimport\s*)['"]([^'"]+)['"]/g)){
    shape(/^\.\/[a-zA-Z0-9_-]+(?:\.mjs)?$/.test(m[1])||(stack==='rn'&&['react','react-native'].includes(m[1])),'module boundary')
  }
 }else{
  shape(!/(?:\b(?:exec|system|exit|abort|fork|Process|Runtime|ProcessBuilder|Network|URLSession|FileManager|FileHandle|File|Application|UserDefaults|Thread|stdin|stdout|readLine|readln|loadLibrary|native|Unsafe\w*|NS\w*Task)\b|java\.(?:io|nio|net|lang\.reflect)|kotlin\.(?:io|reflect)|#(?:file|sourceLocation|externalMacro)|@(?:main|_silgen_name)|@file:DependsOn|Darwin|Glibc)/.test(text),'forbidden capability')
 }
}
const sw="import Foundation\nwhile let line=readLine() {\n let data=line.components(separatedBy:\"\\t\")\n let response=simulate(data)\n print(\"!\" + response.map { \"\\t\"+$0 }.joined())\n}"
const kt="fun main() {\n generateSequence(::readLine).forEach { line ->\n  val response = simulate(line.split('\\t'))\n  println(\"!\"+response.joinToString(\"\") { \"\\t\"+it })\n }\n}"
const js="const fs=require(\"node:fs\");\n(async()=>{\n const items=JSON.parse(fs.readFileSync(0,'utf8'))\n const out=[]\n for(const item of items){const {simulate}=await import('./src/main.mjs');out.push(await simulate(item))}\n console.log(\"Q4RESULT \"+JSON.stringify(out))\n})().catch(e=>{console.error(e.message,e.stack);process.exitCode=1})"
const rn="const React=require('react')\nconst {act,create}=require('react-test-renderer')\nconst {Text,Pressable,TextInput}=require('react-native')\nconst App=require('./src/App').default\nconst inputs=require('./inputs.json')\nglobalThis.IS_REACT_ACT_ENVIRONMENT=true\njest.useFakeTimers()\nfunction plain(node){if(typeof node==='string')return node; if(node==null)return '';return node.children.map(plain).join('')}\ntest('mounted application',async()=>{\n const outputs=[]\n for (const q of inputs) {\n  let view,events=[],trace=[]\n  const props={...q.init,onEvent:v=>events.push(v)}\n  await act(async()=>{view=create(React.createElement(App,props))})\n  const buttons=()=>view.root.findAll(n=>n.props.testID && typeof n.props.onPress==='function',{deep:false}); const snapshot=()=>{\n   let dict={}\n   for(let node of view.root.findAllByType(Text))if(node.props.testID)dict[node.props.testID]=plain(node)\n   let enabled=[]; for(let node of buttons())if(node.props.testID&&!node.props.disabled)enabled.push(node.props.testID)\n   trace.push({text:dict,enabled:enabled.sort(),events:events.slice()})\n  }\n  snapshot()\n  for(const [op,a,b] of q.ops){\n   await act(async()=>{\n    if(op==='tick')jest.advanceTimersByTime(a)\n    if(op==='props'){Object.assign(props,a);view.update(React.createElement(App,props))}\n    if(op==='press'||op==='double'){\n     let p=buttons().find(v=>v.props.testID===a)\n     if(p&&!p.props.disabled){p.props.onPress?.();if(op==='double')p.props.onPress?.()}\n    }\n    if(op==='input'){let p=view.root.findAllByType(TextInput).find(v=>v.props.testID===a);p?.props.onChangeText?.(b)}\n   })\n   snapshot()\n  }\n  await act(async()=>view.unmount())\n  jest.clearAllTimers();outputs.push(trace)\n }\n process.stdout.write(\"Q4RESULT \"+JSON.stringify(outputs)+\"\\n\")\n},22000)"
function run(dir,mode,input=''){
 return new Promise(res=>{
  let done=false,bytes=0,out='',err='',reason=''
  const child=spawn('/bin/bash',[join(H,'isolate.sh'),dir,mode],{cwd:H,detached:true,stdio:['pipe','pipe','pipe'],env:{PATH:process.env.PATH,HOME:process.env.HOME,LC_ALL:'en_US.UTF-8'}})
  const kill=r=>{if(reason)return;reason=r;try{process.kill(-child.pid,'SIGKILL')}catch{}}
  const timer=setTimeout(()=>kill('timeout'),['swift','kotlin','tsc'].includes(mode)?80000:mode==='jest'?32000:10000)
  const finish=(code)=>{if(!done){done=true;clearTimeout(timer);res({code,reason,out,err,mode})}}
  child.on('error',()=>{reason='spawn';finish(-1)});child.on('close',(code)=>finish(code))
  for(let name of ['stdout','stderr']){child[name].setEncoding('utf8');child[name].on('data',t=>{bytes+=Buffer.byteLength(t);if(bytes>1800000){kill('output-limit');return}if(name==='stdout')out+=t;else err+=t})}
  child.stdin.on('error',()=>{});child.stdin.end(input)
 })
}
function parseLines(mode,out,N){
 if(mode==='krun'||mode==='srun'){
  let a=out.trimEnd().split('\n');shape(a.length===N&&a.every(t=>t==='!'||t.startsWith('!\t')),'invalid line count')
  return a.map(t=>t.slice(1).split('\t').slice(1))
 }
 let l=out.split('\n').filter(l=>l.startsWith('Q4RESULT '));shape(l.length===1,'invalid output')
 let a=JSON.parse(l[0].slice(9));shape(Array.isArray(a)&&a.length===N,'invalid case count');return a
}
export async function execute(stack,files,inputs){
 const job='job_'+nonce(),d=join(H,'sandbox',job),start=Date.now()
 const write=(p,t)=>fs.writeFileSync(join(d,p),t,{mode:0o600,flag:'wx'})
 fs.mkdirSync(join(H,'sandbox'),{mode:0o700,recursive:true})
 shape(!fs.lstatSync(join(H,'sandbox')).isSymbolicLink(),'sandbox symlink')
 fs.mkdirSync(d,{mode:0o700});fs.mkdirSync(join(d,'src'),{mode:0o700})
 let phase='scope',compiled=false
 try{
  shape(Object.keys(files).length>=1&&Object.keys(files).length<48,'files')
  for(const [p,t] of Object.entries(files)){validateSource(stack,p,t);write(p,t)}
  let modes=[],stdin=JSON.stringify(inputs)
  if(stack==='js'){write('probe.cjs',js);modes=['check']}
  if(stack==='kt'||stack==='swift'){
   shape(inputs.every(a=>Array.isArray(a)&&a.length>0&&a.every(t=>typeof t==='string'&&t.length>0&&!/[\r\n\t]/.test(t))),'wire type')
   stdin=inputs.map(a=>a.join('\t')).join('\n')+'\n'
   if(stack==='kt'){modes=['kotlin','krun'];write('Main.kt',kt)}else{modes=['swift','srun'];write('main.swift',sw)}
  }
  if(stack==='rn'){
   let root=fs.realpathSync(join(H,'kits/rn/node_modules'))
   write('tsconfig.json',JSON.stringify({compilerOptions:{target:'es2022',module:'commonjs',jsx:'react-jsx',esModuleInterop:true,strict:true,allowSyntheticDefaultImports:true,noEmit:true,lib:['ES2022'],skipLibCheck:true,moduleResolution:'node',typeRoots:[root+'/@types'],types:['react'],baseUrl:'.',paths:{'react':[root+'/@types/react/index.d.ts'],'react/*':[root+'/@types/react/*'],'react-native':[root+'/react-native/types/index.d.ts']}},include:['src/*.ts','src/*.tsx']}))
   write('jest.config.cjs',file(join(H,'policies/jest.cjs')));write('inputs.json',stdin);write('unit.test.js',rn)
   modes=['tsc','jest'];stdin=''
  }
  shape(modes.length>0,'stack')
  let result
  for(let mode of modes){
    phase=mode;let r=await run(job,mode,mode===modes.at(-1)?stdin:'')
    if(r.reason||r.code!==0){
      const error=(r.reason||clip((r.err+'\n'+r.out).trim(),1850)||'nonzero exit')
      return {ok:false,compiled:false,stage:mode,error,ms:Date.now()-start}
    }
    compiled=true;result=r.out
  }
  phase='result'
  const out=parseLines(modes.at(-1),result,inputs.length)
  for(const [p,t] of Object.entries(files))shape(file(join(d,p))===t,'source changed')
  return {ok:true,compiled:true,stage:'test',out,ms:Date.now()-start}
 }catch(e){return {ok:false,compiled,stage:phase,error:clip(e.message,380),ms:Date.now()-start}}
 finally{fs.rmSync(d,{recursive:true,force:true})}
}
export const show=(a,n=450)=>JSON.stringify(a)?.slice(0,n)
// Point to the first divergence even if it is beyond the preview. Only for
// disclosed checks. Never return withheld inputs or expected output.
export function divergence(expected,observed,path='$'){
 if(equal(expected,observed))return null
 if(expected&&observed&&typeof expected==='object'&&typeof observed==='object'&&Array.isArray(expected)===Array.isArray(observed)){
  for(const key of new Set([...Object.keys(expected),...Object.keys(observed)])){
   if(!Object.hasOwn(expected,key)||!Object.hasOwn(observed,key)||!equal(expected[key],observed[key])){
    const loc=path+'['+JSON.stringify(key)+']'
    if(path.length>180)return {path:loc,reason:'deep value differs'}
    const e=Object.hasOwn(expected,key)?expected[key]:undefined
    const a=Object.hasOwn(observed,key)?observed[key]:undefined
    return divergence(e,a,loc)
   }
  }
 }
 if(typeof expected==='string'&&typeof observed==='string'){
  let offset=0
  while(offset<expected.length&&offset<observed.length&&expected[offset]===observed[offset])offset++
  return {path,offset,want:expected.slice(Math.max(0,offset-20),offset+100),got:observed.slice(Math.max(0,offset-20),offset+100)}
 }
 return {path,want:show(expected,150)??'missing',got:show(observed,150)??'missing'}
}
export async function suite(stack,files,cases,{blind=false}={}){
 if(!cases?.length)throw Error("empty suite")
 let r=await execute(stack,files,cases.map(t=>t.x))
 let failures=[],passed=0,by={},observed=[]
 let outputs=r.out;delete r.out
 if(r.ok)for(let i=0;i<cases.length;i++){
   let t=cases[i],match=equal(outputs[i],t.y);let k=t.name??'case'
   const q=by[k]??={passed:0,total:0};q.total++
   if(!blind)observed.push({id:k+'#'+q.total,ok:match})
   if(match){passed++;q.passed++}
   else failures.push(blind?{i,name:k}:{i,name:k,difference:divergence(t.y,outputs[i]),input:show(t.x),want:show(t.y),actual:show(outputs[i])})
 }
 return {...r,by,...(!blind&&r.ok?{observed}:{}),count:cases.length,passed,pass:r.ok&&passed===cases.length,failures:failures.slice(0,blind?cases.length:4),digest:r.ok?hash(outputs):null}
}
