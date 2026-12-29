import {project,mutate,rng,rec} from './common.mjs'
const source={
'limits.ts':`export function normal(s:string){return s.trim().replace(/ +/g,' ')}
export function valid(s:string){
 const v=normal(s)
 return [...v].length>=2 && [...v].length<=12
}`,
'controller.ts':`import {useState,useRef,useEffect} from 'react'
import {normal,valid} from './limits'
export type Props={owner:string,seed:string,online:boolean,reply?:string,onEvent:(x:string)=>void}
export function useDraft(p:Props){
 const [value,setValue]=useState(p.seed)
 const [pending,setPending]=useState('')
 const [base,setBase]=useState(normal(p.seed))
 const [error,setError]=useState(false)
 const seq=useRef(0),gate=useRef(false),sent=useRef('')
 const change=(x:string)=>{setValue(x);setError(false)}
 useEffect(()=>{
   setValue(p.seed);setPending('');setBase(normal(p.seed));setError(false)
   gate.current=false
 },[p.owner])
 useEffect(()=>{
   if(!p.reply||!pending)return
   const [key,result]=p.reply.split('=')
   if(key!==pending)return
   gate.current=false;setPending('')
   if(result==='ok'){setBase(sent.current);setError(false)}
   else setError(true)
 },[p.reply,pending])
 const dirty=normal(value)!==base
 const ok=p.online&&valid(value)&&dirty&&!pending
 const send=()=>{
   if(!ok||gate.current)return
   gate.current=true
   const id=p.owner+'-'+(++seq.current)
   sent.current=normal(value);setPending(id);setError(false)
   p.onEvent(id+':'+sent.current)
 }
 return {value,change,ok,send,canReset:dirty&&!pending,reset:()=>change(base),
 status:pending?'busy':error?'failure':!p.online?'offline':!valid(value)?'invalid':dirty?'changed':'clean'}
}`,
'App.tsx':`import React from 'react'
import {Text,View,TextInput,Pressable} from 'react-native'
import {useDraft,Props} from './controller'
export default function App(p:Props){
 const d=useDraft(p)
 return <View>
  <Text testID="state">{d.status}</Text>
  <Text testID="draft">{d.value}</Text>
  <TextInput testID="name" value={d.value} onChangeText={d.change}/>
  <Pressable testID="save" onPress={d.send} disabled={!d.ok}><Text>Save</Text></Pressable>
  <Pressable testID="reset" onPress={d.reset} disabled={!d.canReset}><Text>Reset</Text></Pressable>
 </View>
}`}
const broken=mutate(source,{'limits.ts':[['s.trim().replace(/ +/g,\' \')','s.trim()'],['[...v].length<=12','v.length<12']],
'controller.ts':[['},[p.owner])','},[p.owner,p.seed])'],['if(key!==pending)return','if(!key)return'],['setBase(sent.current)','setBase(normal(value))'],['!ok||gate.current','!ok'],['dirty&&!pending,reset','dirty,reset'],['pending?\'busy\':error?\'failure\':!p.online?\'offline\'','!p.online?\'offline\':pending?\'busy\':error?\'failure\'']],
'App.tsx':[['disabled={!d.ok}','disabled={!d.ok&&p.online}']]})
const query=(owner,seed,...ops)=>({init:{owner,seed,online:true},ops})
const type=x=>['input','name',x],flip=p=>['props',p],tap=['press','save'],twice=['double','save'],reset=['press','reset']
function oracle(x){
 let p={...x.init},draft=p.seed,events=[],trace=[],s=0,n=null,failed=false
 const tidy=v=>v.trim().split(/ +/).join(' ')
 let base=tidy(draft)
 function frame(){
  let k=[...tidy(draft)].length,ok=k>=2&&k<=12,diff=base!==tidy(draft)
  let state=n?'busy':failed?'failure':!p.online?'offline':!ok?'invalid':diff?'changed':'clean'
  let enabled=[]
  if(diff&&!n){enabled.push('reset');if(ok&&p.online)enabled.push('save')}
  trace.push({text:{state,draft},enabled,events:events.slice()})
 }
 frame()
 for(let [op,a,v] of x.ops){
  if(op==='input'){draft=v;failed=false}
  if(op==='props'){
   let old=p.owner;Object.assign(p,a)
   if(old!==p.owner){base=tidy(p.seed);draft=p.seed;n=null;failed=false}
   if(n&&p.reply?.split('=')[0]===n.id){
    failed=p.reply.endsWith('=bad')
    if(!failed)base=n.val
    n=null
   }
  }
  if((op==='press'||op==='double')&&trace.at(-1).enabled.includes(a)){
   failed=false
   if(a==='reset')draft=base
   else{n={id:p.owner+'-'+(++s),val:tidy(draft)};events.push(n.id+':'+n.val)}
  }
  frame()
 }return trace
}
export default project({id:'pollen',group:'main',stack:'rn',title:'Редактор с конкурентными ответами',...broken,oracle,
 task:'Приведи в порядок мобильное редактирование подписи. На нестабильной связи бывает дубль сохранения, смена профиля возвращает чужой текст, иногда кнопки светятся неправильно. Поправь хук, обработчики и граничные случаи. Нужен тест.',
 update:'Не блокируй поле, пока летит запрос. Успех фиксирует именно отправленный снимок. Введённый позже текст должен остаться и считаться изменённым. Оба нажатия могут прилететь в одном кадре.',
 docs:{'docs/contract.md':'props: owner, seed, online, reply? вида owner-N=ok или =bad. Меняются частично. Новый владелец заново открывает поле из seed и забывает старый запрос и ошибки. Обновление seed того же владельца не меняет сессию. Номер запроса N сквозной с 1 на экземпляр приложения. Нельзя повторно отправить до ответа. Неактуальный ответ игнорируется. Один onEvent("owner-N:текст") при сохранении. Убрать крайние пробелы, схлопнуть серии пробелов в один. Сравнение и сохранение по очищенному тексту, длина 2..12 Unicode code points. draft показывает сырой ввод. reset возвращает очищенную последнюю базу. Обе кнопки выключены без изменений и в ожидании. Иначе reset всегда доступна, save только при валидном поле и сети. Приоритет state: busy, failure, offline, invalid, changed, clean. Ошибка сбрасывается редактированием, reset и новой отправкой.',
 'docs/test.md':'Вход {init,ops}. Снимок сразу после открытия и после каждой операции. input,name,строка, props,частичные поля, press,id и double,id. double дважды вызывает одну функцию в одном React act. Массив enabled отсортирован. events накопительно. Идентификаторы Text и Pressable не менять.'},
 examples:[query('A','base',type('  one   two  '),twice,flip({reply:'A-1=ok'})),query('A','xx',flip({online:false}),type('new'),tap,reset),query('B','Bee',type(' x '),type('12345678901🚲'),tap,type('after'),flip({reply:'B-1=ok'}),reset)],
 edge:[query('O','old',type('first'),tap,flip({owner:'N',seed:'next'}),type('open'),tap,flip({reply:'O-1=ok'}),flip({online:false}),flip({reply:'N-2=bad'})),query('A','hi',type('home'),flip({seed:'other'}),tap,reset,type('there'),flip({reply:'A-1=ok'}))],
 hidden:Array.from({length:24},(_,i)=>{let r=rng('pollen',i),o='Z'+i,n='N'+i
 return rec(['stale','repeat','edit'][i%3],query(o,'label '+i,type(['word   on','🚲'.repeat(7),'B'.repeat(11)+'x'][i%3]),twice,flip({seed:'ignored'}),type('line '+r(400)),reset,flip({reply:o+'-1='+(i%2?'bad':'ok')}),tap,flip({owner:n,seed:'another'}),type(' title '+r(500)),twice,flip({reply:o+'-2=ok'}),flip({online:false}),flip({reply:n+'-3='+(r(2)?'bad':'ok')}),flip({online:true}),tap,reset))})})
