// Generic autonomous loop. Inputs are a manifest and capabilities, never an oracle.
import fs from 'node:fs'
import {join} from 'node:path'
import {hash,lockstep,read,put} from './stations.mjs'
import {journal,durable} from './journal.mjs'
import {tokenCounter} from './cache.mjs'
import {dispatch,collect,integrate,instructions,checkBatches} from './delegation.mjs'
import {observe,canInvestigate,pivot,experiment} from './evidence.mjs'
import {remember,recover} from './revisions.mjs'
import {queryBuild} from './query.mjs'
import {question,applyAction,unpack} from './workspace.mjs'
export const model='qwen4-local'
const scopes=(a,arm,pin)=>({model,synthetic:true,spec:a.spec,hash:hash(a.meta.files),arm,required:a.meta.required,finalChecks:a.meta.finalChecks,pin})
export function init(a,arm,pin){
 return {...scopes(a,arm,pin),brief:{request:a.meta.request,update:a.meta.update??null,contract:a.meta.contract},files:{...a.meta.files},seen:[],log:[],events:[],meter:[],review:null,plan:null,planOK:false,first:null,
   updated:!a.meta.update,pendingRun:false,submitted:false,calls:0,tokens:0,tests:null,edits:0,testRuns:0,loop:false,diagnostics:[],spent:0}
}
export function step(t,extra={}){
 let {spec,hash,model,synthetic,arm,calls,tokens,submitted,updated,planOK,loop,required,finalChecks}=t
 const brief=v=>v?{hash:v.hash,spec:v.spec,recorded:v.recorded,verdict:v.verdict,checks:v.checks,sealed:v.sealed}:null
 return lockstep({spec,hash,model,synthetic,arm,calls,tokens,submitted,updated,planOK,loop,required,finalChecks,
  tests:brief(t.tests),review:brief(t.review),modelChecks:!!t.modelChecks,stalled:!!t.stalled,investigate:canInvestigate(t),...extra})
}
function mark(t,k,msg){
 t.events.push({time:Date.now(),call:t.calls,kind:k,hash:t.hash.slice(0,12),note:msg.slice(0,385)})
 t.log.push(msg)
}
function again(t,stamp){
 let prev=t.diagnostics.slice(-3);t.diagnostics.push(stamp);t.loop=t.loop||prev.includes(stamp)
}
async function test(a,t,log){
 let v=await a.verify(t.files)
 if(v.hash!==t.hash||v.spec!==t.spec)throw Error('wrong receipt')
 t.pendingRun=false;t.tests=v;t.testRuns++;t.spent+=v.ms||0
 observe(t,v)
 remember(t,log.nextFrame())
 mark(t,'verify',v.note)
 if(!v.pass)again(t,hash([v.stage,v.checks.map(q=>q.ok),v.note.slice(0,112)]))
 return v
}
export async function play(a,{arm,effort='high',pin,directory,infer,count,forceCompact=()=>false,canStart=()=>true,onEvent=()=>{},team=false,workbench=false,guided=false,parallelism=1,onWorker=()=>{}}){
 const path=join(directory,'state.json')
 const log=journal(directory)
 if(log.previous&&log.status().pending!==0)throw Error('unsettled-journal')
 if(!log.previous&&fs.existsSync(path))throw Error('untracked-state')
 let t=log.previous??init(a,arm,pin)
 if(typeof team!=='boolean'||!Number.isSafeInteger(parallelism)||parallelism<1)throw Error('invalid-execution-mode')
 if(log.previous&&!!t.modelChecks!==!!a.modelChecks)throw Error('changed-check-authority')
 if(a.modelChecks)t.modelChecks=true
 const assisted=team
 if(assisted&&arm!=='full')throw Error('delegation-scope')
 if(log.previous&&Boolean(t.assisted)!==assisted)throw Error('changed-execution-mode')
 t.assisted=assisted
 if(typeof guided!=='boolean'||(log.previous&&!!t.guided!==guided))throw Error('changed-evidence-mode')
 if(guided){t.guided=true;t.probeAvailable=typeof a.probe==='function'}
 if(typeof workbench!=='boolean')throw Error('invalid-workbench-mode')
 const calculator=workbench?queryBuild():null
 if(workbench&&!calculator)throw Error('missing-query-binary')
 if(log.previous&&((t.calculator??null)!==calculator||!!t.workbench!==workbench))throw Error('changed-calculator')
 if(workbench){t.calculator=calculator;t.workbench=true}
 const counter=tokenCounter(count,{pin,model,spec:a.spec})
 const prior=t.countCache??{}
 const save=()=>{
  if(counter){const {size,...stats}=counter.stats();t.countCache=Object.fromEntries(Object.entries(stats).map(([k,n])=>[k,(prior[k]??0)+n]))}
  t.hash=hash(t.files);log.save(t);durable(path,t)}
 if(hash(t.brief)!==hash({request:a.meta.request,update:a.meta.update??null,contract:a.meta.contract}))throw Error('scope-change')
 if(t.pin!==pin||t.spec!==a.spec||t.arm!==arm||t.hash!==hash(t.files)||t.effort&&t.effort!==effort)throw Error('incompatible checkpoint')
 if(log.previous)durable(path,t)
 if(t.frozen){
  const done=join(directory,'frozen.json')
  if(!fs.existsSync(done)||hash(read(done).files)!==t.hash)throw Error('damaged-final-state')
  return t
 }
 t.effort=effort
 if(t.waiting){
  const resPath=join(directory,'turn-'+(t.calls+1)+'.json')
  if(t.batch&&!fs.existsSync(resPath))throw Error('missing-dispatch-receipt')
  if(!fs.existsSync(resPath)){t.abandoned=(t.abandoned||0)+1;t.waiting=false;if(t.context?.at(-1)?.call===t.calls+1)t.context.pop();mark(t,'interrupted','Разрыв до получения результата. Внешних действий у inference нет.');save()}
 }
 for(;;){
  if(t.pendingRun){await test(a,t,log);save()}
  let move=step(t)
  const action=move.action
  if(action==='block'||action==='pause')throw Error('gate:'+move.reason)
  if(action==='freeze'||action==='stalled'){
   if(t.tests?.hash!==t.hash)await test(a,t,log)
   t.frozen=true;t.stop=action;t.frozenAt=Date.now();mark(t,action,move.reason)
   durable(join(directory,'frozen.json'),{spec:a.spec,hash:t.hash,files:t.files,stop:t.stop,summary:t.summary??''})
   save();onEvent(t,action);return t
  }
  if(action==='run'){t.pendingRun=true;save();continue}
  if(!canStart())return t
  const {request:p,receipt}=await question(a.meta,t,action,{count:counter,force:forceCompact(t,action)})
  const card={...receipt,action,call:t.calls+1}
  if(!t.context)t.context=[]
  if(t.context.at(-1)?.call!==card.call)t.context.push(card)
  else if(hash(t.context.at(-1))!==hash(card))throw Error('context-replay-diverged')
  t.compactions=t.context.filter(c=>c.compacted).length
  const aux=['designer','check'].includes(p.role)
  const previous=t.meter.filter(m=>m.role===p.role)
  const cuts=previous.filter(m=>m.finish==='length').length
  const stuck=t.meter.filter(m=>m.finish==='cycle'&&m.revision===t.hash)
  const level=['off','low','high','xhigh']
  const chosen=action==='investigate'?effort:stuck.length?'off':level[Math.max(0,level.indexOf(effort)-cuts-(t.loop&&aux?1:0))]
  const request={...p,effort:chosen}
  if(assisted&&!aux&&t.updated&&t.planOK)request.system+='\n'+instructions
  if(stuck.length)request.user+='\nПредыдущий ответ зациклился. Поменяй гипотезу, сделай одно локальное действие, не усложняй текущую задачу.'
  if(cuts)request.user+='\nОтвет обрывался. Сделай один короткий шаг. Не повторяй прошлый незаконченный ответ.'
  if(aux&&previous.length)request.user+='\nПопытка '+(previous.length+1)+'. Верни краткий валидный JSON, только требуемые поля.'
  const fingerprint=hash(request)
  const turn=join(directory,'turn-'+(t.calls+1)+'.json')
  let result
  if(fs.existsSync(turn)){
    let old=read(turn)
    if(old.request!==fingerprint)throw Error('receipt/request mismatch')
    result=old.result
  }else{
    t.waiting=true;save()
    result=await infer(request)
    if(result.model!==model||result.role!==p.role)throw Error('foreign model')
    durable(turn,{request:fingerprint,result})
  }
  if(action==='investigate')pivot(t)
  if(result.finish==='cycle'&&result.model===model&&result.role===p.role&&result.effort===chosen&&Number.isSafeInteger(result.chunks)&&result.chunks>0&&!result.text){
   t.waiting=false;t.calls++;t.spent+=result.ms;t.interruptedStreams=(t.interruptedStreams||0)+1
   t.meter.push({...result,revision:t.hash,action,requestHash:fingerprint,resultHash:hash(result),outputChars:0})
   t.loop=true;t.submitted=false
   if(stuck.length&&chosen==='off'&&stuck.some(v=>v.effort==='off'))t.stalled=true
   mark(t,'cycle','Внутри одного потока обнаружен дословный цикл. Никаких действий не выполнено, меняю подход.')
   save();onEvent(t,'cycle');continue
  }
  if(result.model!==model||result.role!==p.role||result.effort!==chosen||!Number.isSafeInteger(result.tokens)||result.tokens<=0)throw Error('invalid-receipt')
  const entry=assisted?dispatch(t,result,assisted):null
  let joined=null
  if(t.batch&&(!entry||entry.error||entry.ticket!==t.batch.ticket))throw Error('changed-dispatch')
  if(entry&&!entry.error){
   if(!t.batch){
    t.batch={ticket:entry.ticket,jobs:entry.payload.jobs.length,revision:t.hash}
    save()
    onEvent(t,'dispatch')
   }
   if(log.status().pending!==0)throw Error('unsettled-journal')
   joined=await collect({a,t,entry,directory,infer,count,parallelism,play,effort,canStart,onWorker})
   if(!joined)return t
   if(log.status().pending!==0)throw Error('unsettled-journal')
   delete t.batch
  }
  let {text,...stats}=result
  t.waiting=false;t.calls++;t.tokens+=stats.tokens;t.spent+=stats.ms
  t.meter.push({...stats,action,requestHash:fingerprint,resultHash:hash(result),outputChars:text.length})
  if(t.loop&&action==='alternate'){t.diagnostics=[];t.loop=false}
  const oldhash=t.hash,wasUpdated=t.updated,oldfiles=t.files
  let msg
  if(joined){
   msg=integrate(a,t,joined)
   onWorker({ticket:entry.ticket,stage:joined.record.action,jobs:joined.record.reports.length})
  }else try{
   if(entry?.error)throw Error(entry.error)
   const v=t.guided&&!aux&&result.finish==='stop'?unpack(result.text):null
   if(v&&(Object.hasOwn(v,'compare')||Object.hasOwn(v,'restore'))){
    msg=recover(a,t,v,log,changes=>applyAction(a,t,{...result,text:JSON.stringify({changes,run:true})}))
   }else if(v&&(Object.hasOwn(v,'trial')||Object.hasOwn(v,'adopt'))){
    msg=await experiment(a,t,v,(draft,changes)=>applyAction(a,draft,{...result,text:JSON.stringify({changes})}))
   }else msg=applyAction(a,t,result)
   t.planOK=!!t.plan
  }
  catch(e){msg='Отклонено. '+e.message;t.submitted=false;t.pendingRun=false;t.formatErrors=(t.formatErrors||0)+1}
  t.hash=hash(t.files)
  if(t.guided&&t.hash!==oldhash){
   t.editPaths=Object.keys(t.files).filter(p=>t.files[p]!==oldfiles[p])
   t.candidate=null
  }
  if(!wasUpdated){
   t.updated=true;t.submitted=false;t.tests=null;t.pendingRun=false;t.review=null
   msg+='. Получено уточнение, сверяйся с ним.'
  }
  if(t.hash!==oldhash||(aux&&t.planOK&&(p.role==='designer'||t.review?.hash===t.hash))){
    t.diagnostics=[];t.loop=false
  }else if(!t.pendingRun)again(t,hash(msg))
  if(t.hash!==oldhash&&t.arm==='full')t.pendingRun=true
  // Detect reversals by content, not by turn number or elapsed time. Changing
  // requirements and discovering new files both establish fresh evidence.
  if(t.hash!==oldhash&&t.updated&&wasUpdated){
   const key=hash([oldhash,t.hash,t.seen.slice().sort(),t.required,t.tests?.digest,t.tests?.note])
   const turns=t.transitions??={}
   const prior=turns[key]
   if(prior){
    t.loop=true
    if(prior.diverged&&prior.acknowledged){t.stalled=true;msg+='. Повторилась та же цепочка версий после смены подхода.'}
    if(prior.diverged)prior.acknowledged=true
    if(action==='alternate'||arm==='control')prior.diverged=true
   }else turns[key]={diverged:action==='alternate',acknowledged:false}
  }
  // Track only repeated semantic actions on an unchanged workspace. There is
  // no timer, task turn counter or token ceiling controlling termination.
  const signature=hash([t.hash,msg,t.tests?.digest,t.tests?.note,t.tests?.pass,t.updated,t.seen,t.excerpt,t.planOK,t.review?.hash,t.review?.verdict,t.reconsider?.hash])
  const samePrior=(t.history??=[]).filter(v=>v.key===signature)
  if(samePrior.length&&t.hash===oldhash&&!(t.submitted&&(arm==='control'||(t.tests?.pass&&t.review?.verdict==='pass')))){
    t.loop=true
    if((samePrior.some(z=>z.alternative)&&t.altFor===t.hash)||((arm==='control'||aux)&&(samePrior.some(z=>z.echo===hash(text))||samePrior.some(z=>z.repeated))))t.stalled=true
  }
  if(action==='alternate')t.altFor=t.hash
  t.history.push({key:signature,echo:hash(text),alternative:action==='alternate',repeated:samePrior.length>0})
  mark(t,joined?joined.record.action:action,msg);save();onEvent(t,action)
 }

}
// Called by a separate scoring command only after candidates have been frozen.
export async function grade(a,path,{record=true}={}){
 let t=read(join(path,'state.json')),v=read(join(path,'frozen.json'))
 if(fs.existsSync(join(path,'progress.sqlite'))){
  const log=journal(path)
  if(hash(log.previous)!==hash(t)||log.status().pending!==0)throw Error('unsettled-journal')
 }
 if(!t.frozen||t.waiting||v.hash!==hash(t.files)||v.hash!==hash(v.files)||t.spec!==a.spec||v.spec!==a.spec)throw Error('missing/stale frozen submission')
 if(!!t.modelChecks!==!!a.modelChecks)throw Error('changed-check-authority')
 const workers=t.assisted?checkBatches(a,path,t):null
 const r=await a.audit(v.files,v.hash)
 const gate=step(t,{frozen:true,audit:r})
 const receipt={task:a.id,spec:t.spec,hash:v.hash,arm:t.arm,pin:t.pin,effort:t.effort,gate,hidden:r,
  ...(workers?{workers,allCalls:t.calls+workers.calls,allTokens:t.tokens+workers.tokens}:{}),
  calls:t.calls,tokens:t.tokens,edits:t.edits,tests:t.testRuns,spent:t.spent,stop:t.stop,summary:t.summary,submitted:t.submitted,
  local:t.tests?.pass===true,review:t.review?.verdict??null,changed:Object.keys(t.files).filter(p=>t.files[p]!==a.meta.files[p]),
  firstHash:t.first?.hash??null,tools:t.events.map(e=>e.kind),model,failures:t.formatErrors??0}
 if(record)put(join(path,'verdict.json'),receipt)
 return receipt
}
