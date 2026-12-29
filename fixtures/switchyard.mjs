import {project,mutate,rng,rec} from './common.mjs'
const source={
'manifest.mjs':`export function latest(rows){
 const byId=new Map()
 for(const row of rows){
   const current=byId.get(row.id)
   if(!current||current.rev<row.rev||current.rev===row.rev&&row.remove)byId.set(row.id,row)
 }
 return new Map([...byId].filter(([,row])=>!row.remove))
}
export function reach(index,roots){
 const need=new Set()
 const visit=id=>{
  if(need.has(id))return
  need.add(id)
  for(const dep of index.get(id)?.deps||[])visit(dep)
 }
 for(const x of roots)visit(x)
 return need
}`,
'build.mjs':`function ordering(by){
 return (x,y)=>by.get(y).priority-by.get(x).priority||(x<y?-1:x>y?1:0)
}
export function schedule(index,wanted,available,width){
 const done=new Set(), waves=[]
 for(const k of wanted)if(index.has(k)&&available[k]===index.get(k).rev)done.add(k)
 for(;;){
   const ready=[...wanted].filter(k=>index.has(k)&&!done.has(k)&&index.get(k).deps.every(d=>done.has(d))).sort(ordering(index))
   const wave=[],locks=new Set()
   for(const k of ready){
     const key=index.get(k).pool
     if(key&&locks.has(key))continue
     if(key)locks.add(key)
     wave.push(k)
     if(wave.length===width)break
   }
   if(!wave.length)break
   waves.push(wave)
   for(const k of wave)done.add(k)
 }
 return {waves,done}
}`,
'reasons.mjs':`export function classify(index,left){
 const missing=[...left].filter(k=>!index.has(k)).sort(), cycle=[], blocked=[]
 for(const start of left){
  if(!index.has(start))continue
  let seen=new Set()
  const check=k=>{
   if(!left.has(k)||seen.has(k)||!index.has(k))return false
   seen.add(k)
   return index.get(k).deps.some(d=>d===start||check(d))
  }
  if(check(start))cycle.push(start)
  else blocked.push(start)
 }
 return {missing,cycle:cycle.sort(),blocked:blocked.sort()}
}`,
'main.mjs':`import {latest,reach} from './manifest.mjs'
import {schedule} from './build.mjs'
import {classify} from './reasons.mjs'
export function simulate({rows,targets,cache,width}){
 const index=latest(rows)
 const needed=reach(index,targets)
 const {waves,done}=schedule(index,needed,cache,width)
 const left=new Set([...needed].filter(k=>!done.has(k)))
 return {waves,...classify(index,left)}
}`}
const broken=mutate(source,{
 'manifest.mjs':[['current.rev<row.rev||current.rev===row.rev&&row.remove','current.rev<=row.rev'],['for(const x of roots)visit(x)','for(const x of index.keys())visit(x)']],
 'build.mjs':[['by.get(y).priority-by.get(x).priority','by.get(x).priority-by.get(y).priority'],['available[k]===index.get(k).rev','available[k]!=null'],['if(key&&locks.has(key))continue','if(locks.has(key))break'],['if(key)locks.add(key)','locks.add(key)']],
 'reasons.mjs':[['if(check(start))cycle.push(start)','if(index.get(start).deps.some(k=>left.has(k)&&index.has(k)))cycle.push(start)'],['missing,cycle:cycle.sort(),blocked:blocked.sort()','missing,cycle,blocked']]})
function oracle({rows,targets,cache,width}){
 const table=new Map()
 for(const row of rows.slice().sort((x,y)=>y.rev-x.rev||Number(y.remove)-Number(x.remove)))if(!table.has(row.id))table.set(row.id,row.remove?null:row)
 let keys=new Set(targets)
 for(const x of keys)for(let k of table.get(x)?.deps||[])keys.add(k)
 const active=[...keys].filter(k=>table.get(k)).sort(),missing=[...keys].filter(k=>!table.get(k)).sort(),waves=[]
 let todo=new Set([...keys].filter(k=>!table.get(k)||table.get(k).rev!==cache[k]))
 while(true){
  let ready=active.filter(k=>todo.has(k)&&table.get(k).deps.every(x=>!todo.has(x))).sort((a,b)=>table.get(b).priority-table.get(a).priority)
  const batch=[]
  for(let k of ready)if(batch.length<width&&(!table.get(k).pool||!batch.some(x=>table.get(k).pool===table.get(x).pool)))batch.push(k)
  if(!batch.length)break
  waves.push(batch);batch.forEach(k=>todo.delete(k))
 }
 let cycle=[],blocked=[]
 for(const k of active.filter(k=>todo.has(k))){
   let reachable=new Set(table.get(k).deps)
   for(const a of reachable)if(todo.has(a))for(const b of table.get(a)?.deps||[])reachable.add(b)
   ;(reachable.has(k)?cycle:blocked).push(k)
 }
 return {waves,missing,cycle,blocked}
}
const row=(id,deps=[],priority=1,pool='',rev=1,remove=false)=>({id,deps,priority,pool,rev,remove})
const task=(rows,targets,width=3,cache={})=>({rows,targets,width,cache})
export default project({id:'switchyard',group:'main',title:'Планировщик сборочных волн',stack:'js',...broken,oracle,
 task:'После оптимизации сборка пропускает нужные модули из кэша, а отчёт объявляет циклом половину графа. Разберись с версиями манифеста, параллельностью и объяснением остановки. Верни стабильное расписание, включая независимые ветви.',
 update:'Удалённые записи при одинаковой ревизии сильнее живых. Если несколько свободных задач требуют один ресурс, пропусти занятую и заполни волну другими. Не запускай сборку, это только расчёт.',
 docs:{'docs/revisions.md':'rows могут приходить в произвольном порядке. На id взять наибольший rev. Для равных живых данных оставить первую строку. Удалённая вершина отсутствует. Обрабатывается только транзитивное замыкание targets, включая зависимости кэшированных вершин. Кэш делает вершину готовой с начала только при совпадении её версии. Он не восстанавливает удалённые записи. Учитывать все запрошенные вершины, включая неизвестные.',
 'docs/parallel.md':'В начале волны задачи с выполненными зависимостями сортируются по приоритету по убыванию, затем по ASCII id по возрастанию. Можно взять не более width задач и только одну на непустой pool. Готовность пересчитывается после всей волны. В конце вернуть waves плюс три массива по возрастанию: missing отсутствующие, cycle сами участники циклов оставшегося графа (включая петлю), blocked все прочие неготовые. Никогда не терять независимые ветви.'},
 examples:[task([row('a',['b','z']),row('b'),row('dead')],['a']),task([row('u',['q']),row('q',['q']),row('c')],['u','c']),task([row('f',[],8,'x'),row('b',[],7,'x'),row('k',[],6,'y')],['f','b','k'],2)],
 edge:[task([row('r',[],1,'',2,true),row('r',[],1,'',2),row('g',['r'])],['g'],2,{r:2}),task([row('v',['t']),row('t',['v']),row('l',['v'])],['l'],2,{v:1}),task([row('a'),row('c'),row('b',[],10)],['a','b','c'],2,{b:2})],
 hidden:Array.from({length:34},(_,i)=>{let r=rng('switchyard',i),labels=Array.from({length:14},(_,k)=>'x'+i+'-'+k)
 const rows=labels.map((id,j)=>row(id,[...new Set(Array.from({length:r(4)},()=>labels[r(Math.min(j+1,12))]))],r(5),['','box','rack',''][r(4)],1+r(3)))
 rows.push(row('self',['self']),row('top',['self',labels[7],'gone']),row('gone',[],2,'',4,true),row('gone',[],8,'',4),row('extra'))
 return rec('dag-'+(i%4),task(rows,['top',labels[4],labels[10],labels[13]],1+r(5),{[labels[1]]:2,[labels[5]]:r(3)+1}))})})
