import {project,mutate,scripts,rng,rec} from './common.mjs'
// A private invented two-tenant outbox. The oracle uses a separate array model.
const code={
'keys.mjs':"export function key(space,id) { return JSON.stringify([space,id]) }\nexport function delta(a,b){return a.order-b.order}",
'queue.mjs':`import {key,delta} from './keys.mjs'
export function put(db,space,id,value){
 const k=key(space,id)
 if(db.closed.has(k))return
 const item=db.items.get(k)
 if(item){if(item.phase==='wait')item.value=value;return}
 db.items.set(k,{space,id,value,phase:'wait',seq:0,order:db.tick++})
}
export function pump(db,space){
 if([...db.items.values()].some(t=>t.space===space&&t.phase==='sent'))return '-'
 const n=[...db.items.values()].filter(t=>t.space===space&&t.phase==='wait').sort(delta)[0]
 if(!n)return '-'
 n.phase='sent'; n.seq++
 return [n.id,n.seq,n.value].join(':')
}`,
'receipt.mjs':`import {key} from './keys.mjs'
export function receive(s,op,space,id,seq){
 const k=key(space,id), item=s.items.get(k)
 if(!item||item.phase!=='sent'||item.seq!==Number(seq))return
 if(op==='again'){item.phase='wait';return}
 s.closed.add(k)
 s.items.delete(k)
}
export function cancel(s,space,id){
 const k=key(space,id)
 if(!s.items.has(k))return
 s.items.delete(k);s.closed.add(k)
}`,
'storage.mjs':`export function empty(){return {items:new Map(),tick:1,closed:new Set()}}
export function restart(s){
 const data=JSON.parse(JSON.stringify({items:[...s.items],closed:[...s.closed],tick:s.tick}))
 for(const [,q] of data.items)q.phase='wait'
 return {items:new Map(data.items),closed:new Set(data.closed),tick:data.tick}
}`,
'main.mjs':`import {put,pump} from './queue.mjs'
import {receive,cancel} from './receipt.mjs'
import {restart,empty} from './storage.mjs'
export function simulate(records){
 let state=empty(),out=[]
 for(const raw of records){
  const [op,space,id,arg]=raw.split(' ')
  switch(op){
  case 'put':put(state,space,id,arg);break
  case 'send':out.push(pump(state,space));break
  case 'ok':case 'again':receive(state,op,space,id,arg);break
  case 'drop':cancel(state,space,id);break
  case 'restart':state=restart(state);break
  case 'left':out.push(String([...state.items.values()].filter(t=>t.space===space).length));break
  }
 }
 return out
}`}
const broken=mutate(code,{
 'keys.mjs':[['JSON.stringify([space,id])','space+"-"+id']],
 'queue.mjs':[['if(db.closed.has(k))return','if(db.closed.has(id))return'],["if(item.phase==='wait')item.value=value","item.order=db.tick++;item.value=value"],["t.space===space&&t.phase==='sent'","t.phase==='sent'"]],
 'receipt.mjs':[['||item.seq!==Number(seq)',''],["s.closed.add(k)\n s.items","s.closed.delete(k)\n s.items"]],
 'storage.mjs':[["q.phase='wait'","{q.phase='wait';q.seq=0}"],["new Set(data.closed)","new Set()"]]
})
function oracle(records){
 let done=[],q=[],out=[]
 for(let rec of records){
  let [op,s,id,v]=rec.split(' '),k=s+'/'+id,item=q.find(z=>z.k===k)
  if(op==='restart'){q.forEach(z=>z.busy=false);continue}
  if(op==='put'&&!done.includes(k)){if(!item)q.push({s,id,k,v,busy:false,n:0});else if(!item.busy)item.v=v}
  if(op==='send'){let m=q.find(z=>z.s===s)
   if(!m||m.busy)out.push('-')
   else{m.busy=true;out.push(m.id+':'+(++m.n)+':'+m.v)}
  }
  if(op==='left')out.push(String(q.filter(z=>z.s===s).length))
  if(item&&(op==='drop'||(item.busy&&item.n===+v&&op==='ok'))){done.push(k);q=q.filter(z=>z!==item)}
  if(op==='again'&&item?.busy&&item.n===+v)item.busy=false
 }return out
}
function hidden(i){
 const p=rng('relay',i),events=['put a-b c v'+i,'put a b-c w'+i,'send a','send a-b','restart','send a','ok a b-c 1','left a']
 for(let j=0;j<39;j++){
  const s=['a','a-b','b'][p(3)],id=['c','b-c','d'][p(3)]
  const op=['put','put','send','send','drop','ok','again','restart','left'][p(9)]
  events.push(op==='restart'?op:[op,s,...(['send','left'].includes(op)?[]:[id]),...(op==='put'?['x'+j]:['ok','again'].includes(op)?[String(p(3)+1)]:[])].join(' '))
 }
 return rec(['retry','collision','late'][i%3],events.concat(['send a','send a-b','left a','left a-b','left b']))
}
export default project({id:'relay',group:'pilot',stack:'js',title:'Очередь после обрыва',...broken,oracle,
 task:'После потери связи некоторые отправки теряются, а уже подтверждённые появляются второй раз. Почини очередь во всех сценариях, включая восстановление. Не меняй публичный формат. Добавь регрессионный тест.',
 update:'Уточнение поддержки. Вторая организация должна продолжать отправлять, пока первая ждёт. В названиях и ключах бывает дефис. Порядок при повторной постановке должен сохраняться.',
 docs:{'docs/protocol.md':"simulate получает массив строк. put SPACE ID VALUE создаёт запись. Для ожидающей замени значение на месте. Во время отправки игнорируй put. В пределах SPACE FIFO, одна запись в полёте. send SPACE выводит ID:номер_попытки:VALUE, либо - если нечего отправить или слот занят. Номер у каждой записи начинается с 1. left SPACE выводит строкой число незакрытых. Остальные команды ничего не выводят. Идентификаторы непустые, без пробелов.",
 'docs/recovery.md':"ok SPACE ID N закрывает отправленную попытку N. again SPACE ID N возвращает её на то же место в ожидание. Устаревшие или дублированные ответы игнорируем. drop SPACE ID закрывает существующую запись. Закрытая пара (SPACE, ID) никогда не оживает. restart имитирует новый процесс, сохраняет очередь и историю, снимает in-flight. Следующий send увеличивает номер попытки. Разделитель '-' встречается в обоих полях."},
 examples:scripts('put a x first / send a / ok a x 1 / left a','put a x v / put a y j / send a / restart / send a / ok a x 1 / left a / send a'),
 edge:scripts('put u-a b g / put u a-b h / send u-a / send u','put k q z / send k / ok k q 1 / restart / put k q z / left k','put k a q / put k b r / put k a s / send k / put k a t / again k a 1 / send k','put x y z / send x / restart / send x / again x y 1 / send x / left x','put a b z / drop a b / put a b x / left a'),
 hidden:Array.from({length:36},(_,i)=>hidden(i))})
