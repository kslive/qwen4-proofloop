import {project,mutate,rng,rec} from './common.mjs'
const source={
'query.ts':`export const orEmpty=(v:string)=>v.trim().toLowerCase().replace(/ +/g,' ')
export const ready=(v:string)=>[...v].length>=2
export const merge=(rows:string[])=>[...new Set(rows)].join(' · ')||'none'`,
'search.ts':`import {useEffect,useRef,useState} from 'react'
import {orEmpty,ready,merge} from './query'
export type Props={zone:string,online:boolean,packet?:string,onEvent:(v:string)=>void}
export function useSearch(p:Props){
 const [raw,write]=useState('')
 const q=orEmpty(raw)
 const [state,mark]=useState('idle')
 const [rows,setRows]=useState('-')
 const serial=useRef(0),current=useRef('')
 const timer=useRef<ReturnType<typeof setTimeout>|null>(null)
 function cancel(){if(timer.current!==null)clearTimeout(timer.current);timer.current=null}
 function launch(){
  cancel()
  const key=p.zone+'-'+(++serial.current)
  current.current=key;mark('loading');setRows('-')
  p.onEvent(key+':'+q)
 }
 useEffect(()=>{
  cancel();current.current='';setRows('-')
  if(!ready(q))mark('idle')
  else if(!p.online)mark('paused')
  else {mark('waiting');timer.current=setTimeout(launch,240)}
  return cancel
 },[q,p.zone,p.online])
 useEffect(()=>{
  const [key,result]=p.packet?.split(':')??[]
  if(!current.current||key!==current.current)return
  current.current=''
  if(result==='!')mark('error')
  else {mark('ok');setRows(merge(result?result.split(','):[]))}
 },[p.packet])
 return {raw,write,rows,state,retry:()=>{if(state==='error'&&!current.current)launch()}}
}`,
'App.tsx':`import React from 'react'
import {Text,View,Pressable,TextInput} from 'react-native'
import {useSearch,Props} from './search'
export default function App(p:Props){
 const q=useSearch(p)
 return <View>
  <TextInput testID="search" value={q.raw} onChangeText={q.write}/>
  <Text testID="status">{q.state}</Text><Text testID="hits">{q.rows}</Text>
  <Pressable testID="retry" disabled={q.state!=='error'} onPress={q.retry}><Text>Retry</Text></Pressable>
  <Pressable testID="clear" disabled={!q.raw} onPress={()=>q.write('')}><Text>Clear</Text></Pressable>
 </View>
}`}
const broken=mutate(source,{
 'query.ts':[['.toLowerCase().replace(/ +/g,\' \')','.toLowerCase()'],['[...v].length','v.length'],['[...new Set(rows)]','rows.slice().sort()']],
 'search.ts':[['cancel();current.current=\'\';setRows(\'-\')','cancel()'],['setTimeout(launch,240)','setTimeout(launch,200)'],['  return cancel','  return ()=>{}'],['[q,p.zone,p.online]','[raw,p.online]'],['if(!current.current||key!==current.current)return','if(!key)return'],["state==='error'&&!current.current","state==='error'"]],
 'App.tsx':[["disabled={!q.raw}","disabled={!q.raw.trim()}"]]})
const x=(zone,...ops)=>({init:{zone,online:true},ops})
const input=s=>['input','search',s], tick=n=>['tick',n], set=props=>['props',props], ack=packet=>set({packet})
const clear=['press','clear'],retry=['double','retry']
function oracle(x){
 const p={...x.init}
 let now=0,due=null,raw='',q='',serial=0,want='',status='idle',hits='-',events=[],out=[]
 function snapshot(){out.push({text:{status,hits},events:events.slice(),enabled:[...(raw?['clear']:[]),...(status==='error'?['retry']:[])]})}
 function send(){want=p.zone+'-'+(++serial);status='loading';events.push(want+':'+q);due=null;hits='-'}
 snapshot()
 for(const [op,a,v] of x.ops){
  const before=JSON.stringify([q,p.online,p.zone])
  if(op==='input')raw=v
  if(op==='press'&&a==='clear')raw=''
  if(op==='props')Object.assign(p,a)
  q=raw.toLowerCase().trim().split(/ +/).join(' ')
  if(before!==JSON.stringify([q,p.online,p.zone])){
   status=[...q].length<2?'idle':!p.online?'paused':'waiting';hits='-';want=''
   due=status==='waiting'?now+240:null
  }
  if(op==='tick'){now+=a;if(due!==null&&due<=now)send()}
  if((op==='double'||op==='press')&&a==='retry'&&status==='error')send()
  if(op==='props'&&a.packet&&want){
   const [key,result]=a.packet.split(':')
   if(key===want){
    want='';status=result==='!'?'error':'ok'
    if(status==='ok')hits=[...new Set(result.split(',').filter(Boolean))].join(' · ')||'none'
   }
  }
  snapshot()
 }
 return out
}
export default project({id:'lantern',group:'main',stack:'rn',title:'Живой поиск при смене сети и раздела',...broken,oracle,
 task:'Исправь мобильный поиск. При наборе лишние запросы, иногда результаты из предыдущего раздела. Потеря связи и кнопка повторить тоже ведут себя странно. Доведите правку до запуска всего набора, с проверкой на регрессию.',
 update:'При переходе на другой раздел текст сохраняется, запрос инвалидируется. Эквивалентный ввод с пробелами и новым регистром не перезапускает таймер. Повторный ответ не должен переписать результат.',
 docs:{'docs/lookup.md':'raw — ввод как есть. Нормализация: убрать крайние пробелы, схлопнуть серии пробелов, lowercase. При изменении нормализованного текста, zone или online отменить таймер и ожидание, удалить выдачу (hits="-"). До 2 кодовых точек (не UTF-16 единиц) idle даже офлайн. Иначе офлайн paused, онлайн waiting и ровно через 240 мс onEvent("zone-N:query") и loading. N с 1 сквозной в течение жизни. packet="zone-N:a,b,b" или пусто после двоеточия. Принимать только первое совпадение с ожидающим запросом. При успехе ok, hits через " · " без повторов в исходном порядке или none. packet с ! после двоеточия даёт error. retry доступна только при error, повторяет немедленно ровно один раз. clear доступна при любом непустом сыром вводе.',
 'docs/actions.md':'Поддерживаются ["tick",ms], ["input","search",строка], ["props",поля], ["press",id], ["double","retry"] с двумя нажатиями за один кадр. Массив снимков text/status/hits, доступных enabled и всех накопленных events до действий и после каждого. Все testID сохраняются.'},
 examples:[x('A',input(' Tea '),tick(239),tick(1),ack('A-1:c,a,c'),clear),x('D',input('ab'),tick(240),set({zone:'E'}),ack('D-1:a'),tick(250),ack('E-2:!'),retry,ack('E-3:'))],
 edge:[x('Z',input('  '),input('🎈'),tick(300),input('A   B'),tick(200),input(' a b '),tick(40),set({online:false}),ack('Z-1:q'),set({online:true}),tick(300)),x('N',input('ui'),tick(300),ack('N-1:y'),ack('N-1:!'),set({zone:'Q'}),tick(239),clear,tick(40))],
 hidden:Array.from({length:25},(_,i)=>{let r=rng('lantern',i),a='S'+i,b='E'+i,t=r(235);return rec('lifecycle-'+(i%3),x(a,input('map '+i),tick(t),input(' MAP   '+i+' '),tick(240-t),set({zone:b}),ack(a+'-1:none'),tick(240),ack(b+'-2:!'),retry,set({online:false}),ack(b+'-3:d'),set({online:true}),tick(239),tick(1),ack(b+'-4:'+(i%2?'e,a,e':'')),ack(b+'-4:!'),clear,input('📎'),tick(302),input('👌a'),tick(300)))})})
