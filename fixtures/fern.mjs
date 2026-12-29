import {project,mutate,rng,rec} from './common.mjs'
const source={
'model.ts':`export type Row={key:string,locked:boolean}
export function eligible(xs:Row[]){
 const seen=new Set<string>()
 return xs.filter(x=>{if(seen.has(x.key))return false;seen.add(x.key);return !x.locked}).map(x=>x.key)
}
export function choose(active:string[],allowed:string[],max:number){
 return active.filter(x=>allowed.includes(x)).slice(0,Math.max(0,max))
}`,
'controller.ts':`import {useEffect,useRef,useState} from 'react'
import {Row,eligible,choose} from './model'
export type Props={rows:Row[],limit:number,scope:string,onEvent:(s:string)=>void}
export function useSelection(p:Props){
 const [active,set]=useState<string[]>([])
 const live=useRef<string[]>([])
 const name=useRef(p.scope),ids=eligible(p.rows)
 const next=(xs:string[])=>{live.current=xs;set(xs)}
 const allowed=choose(active,ids,p.limit)
 useEffect(()=>{
  next(name.current===p.scope?choose(live.current,ids,p.limit):[])
  name.current=p.scope
 },[p.scope,p.rows,p.limit])
 const flip=(id:string)=>{
  const xs=live.current
  if(xs.includes(id))next(xs.filter(v=>v!==id))
  else if(xs.length<p.limit)next([...xs,id])
 }
 const confirm=()=>{
  if(!live.current.length)return
  const sorted=ids.filter(k=>live.current.includes(k))
  next([])
  p.onEvent(p.scope+':'+sorted.join(','))
 }
 return {flip,confirm,ids,selected:allowed,reset:()=>next([])}
}`,
'App.tsx':`import React from 'react'
import {Text,Pressable,View} from 'react-native'
import {Props,useSelection} from './controller'
export default function App(p:Props){
 const f=useSelection(p)
 return <View>
  <Text testID="picked">{f.selected.join(',')||'-'}</Text>
  <Text testID="count">{f.selected.length}/{p.limit}</Text>
  {f.ids.map(id=><Pressable key={id} testID={'pick-'+id} disabled={!f.selected.includes(id)&&f.selected.length>=p.limit} onPress={()=>f.flip(id)}><Text>{id}</Text></Pressable>)}
  <Pressable testID="send" disabled={!f.selected.length} onPress={f.confirm}><Text>Send</Text></Pressable>
  <Pressable testID="reset" disabled={!f.selected.length} onPress={f.reset}><Text>Reset</Text></Pressable>
 </View>
}`}
const broken=mutate(source,{'model.ts':[['if(seen.has(x.key))return false;seen.add(x.key);return !x.locked','if(x.locked||seen.has(x.key))return false;seen.add(x.key);return true'],['active.filter(x=>allowed.includes(x))','allowed.filter(x=>active.includes(x))']],
'controller.ts':[['[p.scope,p.rows,p.limit]','[p.scope,p.limit]'],['const xs=live.current','const xs=active'],['if(!live.current.length)return','if(!active.length)return'],['const sorted=ids.filter(k=>live.current.includes(k))','const sorted=active'],['name.current===p.scope?choose(live.current,ids,p.limit):[]','choose(live.current,ids,p.limit)']],
'App.tsx':[['!f.selected.includes(id)&&f.selected.length>=p.limit','f.selected.length>=p.limit']]})
const rows=(...xs)=>xs.map(k=>({key:k.replace('!',''),locked:k.startsWith('!')}))
const query=(limit,...ops)=>({init:{rows:rows('a','b','c','!x'),limit,scope:'one'},ops})
const pick=k=>['press','pick-'+k],set=p=>['props',p],double=k=>['double','pick-'+k],submit=['double','send']
function oracle(x){
 let p={...x.init},sel=[],trace=[],events=[]
 function keys(){return [...new Set(p.rows.map(v=>v.key))].filter(k=>!p.rows.find(v=>v.key===k).locked)}
 function frame(){trace.push({
  text:{picked:sel.join(',')||'-',count:sel.length+'/'+p.limit},events:events.slice(),
  enabled:[...keys().filter(k=>sel.includes(k)||sel.length<p.limit).map(k=>'pick-'+k),...sel.length?['reset','send']:[]].sort()
 })}
 frame()
 for(let [op,k] of x.ops){
  if(op==='props'){
   const scope=p.scope;Object.assign(p,k)
   sel=scope===p.scope?sel.filter(v=>keys().includes(v)).slice(0,p.limit):[]
  }else if(trace.at(-1).enabled.includes(k)){
   for(let i=0;i<(op==='double'?2:1);i++){
    if(k==='reset')sel=[]
    else if(k==='send'){if(sel.length)events.push(p.scope+':'+keys().filter(t=>sel.includes(t)).join(','));sel=[]}
    else if(sel.includes(k.slice(5)))sel=sel.filter(v=>v!==k.slice(5))
    else if(sel.length<p.limit)sel.push(k.slice(5))
   }
  }
  frame()
 }
 return trace
}
export default project({id:'fern',group:'main',stack:'rn',title:'Пакетный выбор между разделами',...broken,oracle,
 task:'Приведи в порядок массовый выбор. Нельзя снять отметку на лимите, перестановка строк меняет выбор, а двойное нажатие иногда отправляет два события. Восстанови согласованность текста, событий и доступности кнопок.',
 update:'Если лимит понизили, сохраняются первые по времени выбора. В событии порядок другой — по текущему отображению списка. Ни одно снятое значение само возвращаться не должно.',
 docs:{'docs/selection.md':'В rows учитывай первое вхождение ключа. Заблокированные исключить. Выбор изначально пустой. Пункт pick-КЛЮЧ переключается, включён при свободной квоте или если сам выбран. Лимит >=0. На любом обновлении удалить пропавшие и заблокированные, при смене scope полностью очистить. reset и send доступны только при непустом выборе. send инициирует onEvent("scope:key,key") и сразу очищает выбор. Повторный send в том же кадре ничего не отправляет. Двойной pick эквивалентен двум переключениям.',
 'docs/checks.md':'Снимок до первого действия и после каждого. Text picked через запятую в порядке выбора либо -, count как занято/лимит. Список enabled по testID сортируется лексикографически. events накопительно. В ops элементы ["press",id], ["double",id] (дважды в одном кадре), ["props",частичные свойства]. Существующие кнопки и testID сохранить.'},
 examples:[query(2,pick('c'),pick('a'),submit),query(1,double('b'),pick('c'),set({scope:'two'})),query(3,pick('b'),pick('a'),set({limit:1}),set({rows:rows('!b','b','a','c')}))],
 edge:[query(2,pick('a'),pick('b'),set({rows:rows('!a','b')}),set({rows:rows('a','b')}),submit),query(0,pick('c'),set({limit:1}),pick('c'),pick('c'),submit)],
 hidden:Array.from({length:28},(_,i)=>{let r=rng('fern',i),k='n'+i
 return rec('quota-'+(i%4),query(2+r(2),pick('b'),pick('a'),double('a'),set({rows:rows(k,'a','b','!y','y')}),set({limit:r(4)}),pick(k),submit,set({scope:k}),set({limit:2}),pick('a'),pick(k),set({rows:rows('!a','a',k,'b')}),set({rows:rows('a','b',k)}),pick('b'),submit))})})
