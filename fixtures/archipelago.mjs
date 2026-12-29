import {project,mutate,rng,rec} from './common.mjs'
const source={
 'events.mjs':`export function collect(packets){
   const state=new Map(),seen=new Set()
   const rank=(a,b)=>a.t-b.t||(a.sender<b.sender?-1:a.sender>b.sender?1:0)
   for(const p of packets.flat()){
     const key=p.sender+':'+p.t
     if(seen.has(key))continue
     seen.add(key)
     const prev=state.get(p.id)
     if(!prev||rank(p,prev)>0)state.set(p.id,p)
   }
   return {state,received:seen.size}
 }`,
 'links.mjs':`export function normalize(state){
   const parent=new Map(),cuts=[]
   for(const [id,p] of state)parent.set(id,state.has(p.after)?p.after:null)
   const complete=new Set()
   for(const k of state.keys()){
    const path=[],index=new Map()
    let x=k
    while(x!==null&&!complete.has(x)){
     if(index.has(x)){
       const cut=path.slice(index.get(x)).sort()[0]
       parent.set(cut,null);cuts.push(cut)
       break
     }
     index.set(x,path.length);path.push(x);x=parent.get(x)
    }
    for(const id of path)complete.add(id)
   }
   return {parent,cuts:cuts.sort()}
 }`,
 'view.mjs':`export function render(state,parent){
   const children=new Map()
   for(const [id,x] of parent){
    if(!children.has(x))children.set(x,[])
    children.get(x).push(id)
   }
   const visible=[]
   const visit=(x,d)=>{
    for(const id of (children.get(x)||[]).sort()){
      const p=state.get(id)
      if(!p.remove)visible.push([id,p.label,d])
      visit(id,d+Number(!p.remove))
    }
   }
   visit(null,0)
   return visible
 }`,
 'main.mjs':`import {collect} from './events.mjs'
 import {normalize} from './links.mjs'
 import {render} from './view.mjs'
 export function simulate(packets){
   const {state,received}=collect(packets)
   const {parent,cuts}=normalize(state)
   return {visible:render(state,parent),cuts,received}
 }`}
const broken=mutate(source,{
 'events.mjs':[['a.sender<b.sender?-1:a.sender>b.sender?1:0','a.sender<b.sender?1:a.sender>b.sender?-1:0'],["const key=p.sender+':'+p.t","const key=p.id+':'+p.t"]],
 'links.mjs':[['state.has(p.after)?','state.has(p.after)&&!state.get(p.after).remove?'],['path.slice(index.get(x)).sort()[0]','path.slice(index.get(x)).sort().at(-1)'],['cuts:cuts.sort()','cuts']],
 'view.mjs':[['(children.get(x)||[]).sort()','(children.get(x)||[])'],['d+Number(!p.remove)','d+1']],
 'main.mjs':[['cuts,received}','cuts,received:state.size}']]
})
function oracle(packets){
 const all=packets.flat(),ids=[...new Set(all.map(v=>v.id))].sort()
 const rows={},above={}
 for(const id of ids){
  const events=all.filter(v=>v.id===id).sort((a,b)=>b.t-a.t||(a.sender>b.sender?-1:a.sender===b.sender?0:1))
  rows[id]=events[0]
  above[id]=ids.includes(rows[id].after)?rows[id].after:null
 }
 const cuts=[]
 for(const root of ids){
  const track=[]
  let x=root
  while(x&&track.indexOf(x)===-1){track.push(x);x=above[x]}
  if(x===root){above[x]=null;cuts.push(x)}
 }
 function below(k,d){
  return ids.filter(id=>above[id]===k).flatMap(id=>rows[id].remove?below(id,d):[[id,rows[id].label,d],...below(id,d+1)])
 }
 return {visible:below(null,0),cuts,received:new Set(all.map(v=>v.t+'/'+v.sender)).size}
}
function e(t,id,after=null,remove=false,sender='east',label=id){return {t,id,after,remove,sender,label}}
function sample(i){
 const g=rng('archipelago',i),ids=['n2','n12','y','a','b','f','s','r','g','h','x','z'].slice(0,6+g(7))
 const packets=[[],[],[]]
 const parents=[null,null,'missing',...ids]
 let t=1000*i
 for(const x of ids){
   const row=e(++t,x,parents[g(parents.length)],!g(3),'a','v'+i+'-'+x)
   packets[g(3)].push(row)
   if(g(2))packets[g(3)].push(row)
   if(g(3)===0)packets[g(3)].push(e(t,x,parents[g(parents.length)],false,'z','new'+i))
 }
 for(let j=0;j<5;j++)packets[g(3)].push(e(++t,ids[g(ids.length)],parents[g(parents.length)],!g(3),'x','edit'+j))
 return rec('pack-'+i,packets)
}
const examples=[[[e(1,'d'),e(2,'c','a'),e(3,'a')]],[[e(1,'b','c'),e(2,'c','b')],[e(2,'c','b'),e(3,'a','b',true),e(4,'d','a')]]]
const edge=[[],[[e(9,'c','c'),e(8,'c')]],[[e(5,'a',null,false,'z','last')],[e(5,'a','k',true,'a')]],[[e(10,'u','z'),e(11,'z','u'),e(12,'b','a'),e(13,'a','b',true),e(14,'d','a')]],[[e(8,'a'),e(9,'b','a',true),e(10,'c','b')]]]
export default project({id:'archipelago',title:'Слияние офлайн-правок и отображение дерева',stack:'js',group:'holdout',...broken,oracle,examples,edge,hidden:Array.from({length:36},(_,i)=>sample(i+1)),
 task:'После обмена пакетами правок две копии оглавления расходятся, ветки пропадают, отчёт о синхронизации дублирует строки. Восстанови детерминированное слияние, диагностику повреждённых ссылок и порядок отображения. Добавь регрессию. Сохрани внешнее API.',
 update:'Удалённые узлы оставь как невидимые промежуточные точки в графе. Они участвуют в разрыве циклов, но не прибавляют глубину детям. Применяется и к удалённому корню. Тест должен ловить поведенческую ошибку.',
 docs:{'docs/packets.md':'Вход: массив пакетов, каждый — массив снимков {t,id,after,remove,sender,label}. t целое ≥0, id и sender состоят из строчных латинских букв и цифр, начинаются с буквы. after — такой же id или null, remove — boolean, label — строка. Пара (sender,t) уникальна для события, дубликаты побайтно эквивалентны. received — число разных событий, включая замещённые и удалённые. На каждый id побеждает максимальная пара (t,sender), sender по возрастанию ASCII. Порядок доставки не важен.',
 'docs/layout.md':'after — id родителя. Отсутствующий родитель равен null. Для каждого цикла, в т.ч. петли, обнули родителя у минимального id САМОГО цикла; входящие в него ветки не менять. cuts — отсортированные id этих разрывов. visible — обход дерева начиная с корней, сначала узел, затем ветви. Дети каждого родителя и корни по id в лексикографическом порядке ASCII (n12 раньше n2). Строка [id,label,глубина], у корней 0. Объект результата ровно {visible,cuts,received}. Каждый запуск независим.'},
 valid:x=>Array.isArray(x)&&x.every(p=>Array.isArray(p)&&p.every(v=>Number.isSafeInteger(v.t)&&v.t>=0&&/^[a-z][a-z0-9]*$/.test(v.id)&&typeof v.remove==='boolean'&&typeof v.label==='string'&&typeof v.sender==='string'&&(v.after===null||typeof v.after==='string')))&&x.flat().every(e=>x.flat().filter(o=>o.sender===e.sender&&o.t===e.t).every(o=>Object.keys(e).every(k=>e[k]===o[k])))})
