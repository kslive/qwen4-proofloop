import {project,mutate,rng,rec} from './common.mjs'
const source={
 'album.ts':`export type Tile={key:string,locked:boolean}
export type Scope={album:string,rows:Tile[],delay:number,onEvent:(name:string)=>void}
export function normalize(tiles:Tile[]){
 const seen=new Set<string>()
 return tiles.filter(v=>{if(seen.has(v.key))return false;seen.add(v.key);return true})
}`,
 'useUndo.ts':`import {useEffect,useRef,useState} from 'react'
import {Scope,normalize} from './album'
type Pending={album:string,key:string}
export function useUndo(p:Scope) {
 const tiles=normalize(p.rows)
 const [pending,setPending]=useState<Pending|null>(null)
 const current=useRef<Pending|null>(null)
 const [gone,setGone]=useState<string[]>([])
 const hidden=useRef<string[]>([])
 const timer=useRef<ReturnType<typeof setTimeout>|null>(null)
 const owner=useRef(p.album)
 const stop=()=>{
   if(timer.current!==null)clearTimeout(timer.current)
   timer.current=null;current.current=null;setPending(null)
 }
 const expire=()=>{
   const q=current.current
   if(!q)return
   hidden.current=[...hidden.current,q.key];setGone(hidden.current)
   stop();p.onEvent(q.album+'/'+q.key)
 }
 useEffect(()=>()=>{
   if(timer.current!==null)clearTimeout(timer.current)
 },[])
 useEffect(()=>{
   if(owner.current!==p.album){
     stop();owner.current=p.album;hidden.current=[];setGone([])
   }else if(current.current&&!tiles.some(x=>x.key===current.current?.key&&!x.locked))stop()
 },[p.album,p.rows])
 const drop=(key:string)=>{
   if(current.current?.key===key||hidden.current.includes(key))return
   if(current.current)expire()
   const item={key,album:p.album}
   current.current=item;setPending(item)
   timer.current=setTimeout(expire,p.delay)
 }
 return {items:tiles.filter(t=>!gone.includes(t.key)&&pending?.key!==t.key),pending:pending?.key??'-',undo:stop,drop}
}`,
 'App.tsx':`import React from 'react'
import {Text,View,Pressable} from 'react-native'
import {Scope} from './album'
import {useUndo} from './useUndo'
export default function App(p:Scope){
 const {items,pending,drop,undo}=useUndo(p)
 return <View>
  <Text testID="order">{items.map(v=>v.key).join(',')}</Text>
  <Text testID="pending">{pending}</Text>
  {items.map(v=><Pressable testID={'drop_'+v.key} key={v.key} onPress={()=>drop(v.key)} disabled={v.locked}><Text>{v.key}</Text></Pressable>)}
  <Pressable testID="undo" disabled={pending==='-'} onPress={undo}><Text>Undo</Text></Pressable>
 </View>
}`}
const broken=mutate(source,{
 'album.ts':[['if(seen.has(v.key))return false;seen.add(v.key);return true','if(v.locked)return false;if(seen.has(v.key))return false;seen.add(v.key);return true']],
 'useUndo.ts':[['if(timer.current!==null)clearTimeout(timer.current)\n   timer.current=null','timer.current=null'],
 ['stop();owner.current=p.album;hidden.current=[];setGone([])','owner.current=p.album'],
 ['if(current.current&&!tiles.some(x=>x.key===current.current?.key&&!x.locked))stop()','if(current.current&&!tiles.length)stop()'],
 ['if(current.current?.key===key||hidden.current.includes(key))return','if(hidden.current.includes(key))return'],
 ['if(current.current)expire()','if(current.current)stop()']],
 'App.tsx':[["disabled={pending==='-'}","disabled={!items.length}"],["items.map(v=>v.key).join(',')","items.map(v=>v.key).sort().join(',')"]]
})
function oracle({init,ops}){
 let p={...init},expired=new Set(),pending=null,now=0,events=[]
 const list=()=>p.rows.filter((v,i)=>p.rows.findIndex(t=>t.key===v.key)===i&&!expired.has(v.key)&&pending?.key!==v.key)
 const end=()=>{events.push(p.album+'/'+pending.key);expired.add(pending.key);pending=null}
 const state=()=>({text:{order:list().map(v=>v.key).join(','),pending:pending?.key??'-'},enabled:[...list().filter(v=>!v.locked).map(v=>'drop_'+v.key),...(pending?['undo']:[])].sort(),events:[...events]})
 let values=[state()]
 for(let [op,x] of ops){
  if(op==='tick'){
   now+=x;if(pending&&now>=pending.until)end()
  }else if(op==='props'){
   if(x.album&&x.album!==p.album){pending=null;expired.clear()}
   Object.assign(p,x)
   if(pending&&!p.rows.some(v=>v===p.rows.find(z=>z.key===pending.key)&&!v.locked))pending=null
  }else if(state().enabled.includes(x)){
   if(x==='undo')pending=null
   else{
    if(pending)end()
    pending={key:x.slice(5),until:now+p.delay}
   }
  }
  values.push(state())
 }
 return values
}
const tiles=(...keys)=>keys.map(k=>({key:k.replace('!',''),locked:k.startsWith('!')}))
const ex=(...ops)=>({init:{album:'fog',rows:tiles('b','a','!c'),delay:120},ops})
const tick=n=>['tick',n],props=o=>['props',o],tap=k=>['press','drop_'+k],undo=['press','undo']
const examples=[ex(tap('a'),tick(119),undo,tick(5)),ex(tap('a'),tick(5),tap('b'),tick(120),undo)]
const edge=[ex(['double','drop_a'],props({album:'sun'}),tick(150)),ex(tap('b'),tick(90),undo,tap('a'),tick(40)),ex(tap('a'),props({rows:tiles('!a','c','a')}),tick(120)),ex(tap('a'),props({rows:tiles('b')}),tick(80),tap('b'),undo)]
const hidden=Array.from({length:24},(_,j)=>{
 const g=rng('gallery',j),q=ex(tap('a'),tick((j*7)%105))
 q.init.album='f'+j;q.init.delay=60+g(120)
 for(let i=0;i<20;i++){
  const key=['a','b','c'][g(3)],variety=[tiles('!a','c','a','b'),tiles('a','c','b'),tiles('c'),tiles('a','!c','b'),tiles('c','a')]
  q.ops.push([tick(g(155)),tap(key),props({album:'k'+g(4)}),tap(key),props({delay:80+g(80)}),undo,props({rows:variety[g(5)]}),['double','drop_'+key],tick(g(180))][g(9)])
 }
 q.ops.push(tick(400))
 return rec('gallery-'+j,q)
})
export default project({id:'gallery',title:'Отложенное удаление с отменой и сменой альбома',stack:'rn',group:'holdout',...broken,oracle,examples,edge,hidden,
 task:'Почини экран управления фотографиями. После быстрого удаления нескольких кадров и отмены события уходят дважды или не в тот альбом, а состав списка расходится с кнопками. Проверь таймеры, порядок и доступность, добавь регрессию. Сохрани props и testID.',
 update:'При повторе ключа первая строка имеет приоритет, в том числе locked. Уже подтверждённые удаления остаются скрытыми до смены album, даже если props пришли заново. Изменение delay не перезапускает текущий срок.',
 docs:{'docs/contract.md':'props: album — непустой id, rows — упорядоченный массив {key,locked}, ключи состоят из латинских букв и цифр; delay — целые 1…10000 мс. Отобрази в order все видимые ключи в исходном порядке через запятую, без пробелов. locked видны, но не удаляются. drop_KEY доступна для каждого незаблокированного видимого ключа. pending равен ключу ожидающего или "-" без него. undo доступна только при ожидающем, в том числе при пустом списке.',
 'docs/timing.md':'drop сразу скрывает элемент до истечения delay от этого нажатия. По таймеру подтверди ровно один раз с onEvent(album+"/"+key). Одно место ожидания. Удаление следующего разрешённого ключа сразу подтверждает предыдущее. Двойной вызов одной кнопки в одном такте имеет эффект одного. undo отменяет ожидание, без события. Смена album отменяет ожидание и очищает скрытые. В том же альбоме удаление из rows или блокировка ожидающего ключа отменяет ожидание без события. Старые таймеры не должны влиять на новые операции. При размонтировании никаких новых событий.',
 'docs/driver.md':'Вход {init:{album,rows,delay},ops}. Операции ["props",частичныеProps], ["tick",миллисекунды], ["press",testID], ["double",testID]. Если кнопки нет или она недоступна, пропуск. expected — массив из начального снимка и снимка после каждой операции. Поля text:{order,pending}, enabled:отсортированные testID активных кнопок, events:все строки onEvent с начала.'},
 valid:x=>x&&Array.isArray(x.init?.rows)&&typeof x.init.album==='string'&&Number.isInteger(x.init.delay)&&x.init.delay>0&&x.init.delay<=10000&&x.ops.every(([op])=>['tick','props','press','double'].includes(op))})
