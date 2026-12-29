import {project,mutate,rng,rec,scripts} from './common.mjs'
const source={
'Trips.kt':`data class Hop(val id:String,val start:String,val end:String,val dep:Int,val arr:Int,val fee:Int,val group:String)
class Routes {
 val current=mutableMapOf<String,Hop>()
 val known=mutableMapOf<String,Int>()
 fun change(w:List<String>){
  val id=w[1]
  val rev=w[2].toInt()
  val last=known[id]?:-1
  if(rev<last || (rev==last && w[0]!="cancel"))return
  known[id]=rev
  when(w[0]){
   "cancel"->current.remove(id)
   "trip"->current[id]=Hop(id,w[3],w[4],w[5].toInt(),w[6].toInt(),w[7].toInt(),w[8])
  }
 }
}`,
'Options.kt':`data class Option(val end:String,val time:Int,val cost:Int,val legs:List<String>,val group:String){
 fun extend(h:Hop,cap:Int,wait:Int):Option? {
  val buffer=if(legs.isEmpty()||group==h.group)0 else wait
  if(end!=h.start||time+buffer>h.dep||cost+h.fee>cap)return null
  return Option(h.end,h.arr,cost+h.fee,legs+h.id,h.group)
 }
 fun text()=time.toString()+":"+cost+":"+legs.joinToString(",")
}
val ordering=compareBy<Option>({it.time},{it.cost},{it.legs.size},{it.legs.joinToString(",")})`,
'Planner.kt':`fun Routes.search(w:List<String>):String {
 val src=w[1];val target=w[2];val start=w[3].toInt()
 val cap=w[4].toInt(); val wait=w[5].toInt()
 val options=mutableListOf(Option(src,start,0,emptyList(),""))
 for(h in current.values.sortedBy{it.dep}){
  val fresh=options.mapNotNull{it.extend(h,cap,wait)}
  options.addAll(fresh)
 }
 return options.filter{it.end==target}.minWithOrNull(ordering)?.text()?:"none"
}
fun simulate(lines:List<String>):List<String>{
 val graph=Routes()
 val out=mutableListOf<String>()
 for(line in lines){
  val w=line.split(" ")
  if(w[0]=="ask")out.add(graph.search(w)) else graph.change(w)
 }
 return out
}`}
const broken=mutate(source,{
 'Trips.kt':[['rev<last || (rev==last && w[0]!="cancel")','rev<=last'],['"cancel"->current.remove(id)','"cancel"->{current.remove(id);known.remove(id)}']],
 'Options.kt':[['legs.isEmpty()||group==h.group','legs.isEmpty()'],['time+buffer>h.dep||cost+h.fee>cap','time+buffer>=h.dep||h.fee>cap'],['{it.time},{it.cost},{it.legs.size}','{it.cost},{it.time},{-it.legs.size}']],
 'Planner.kt':[['current.values.sortedBy{it.dep}','current.values'],['options.addAll(fresh)','options.addAll(fresh.filter{p->options.none{it.end==p.end&&it.time<p.time}})']]
})
function oracle(lines){
 let events=[],out=[]
 for(const line of lines){
  let [op,id,rev,a,b,c,d,e,g]=line.split(' ')
  if(op!=='ask'){events.push({op,id,rev:+rev,a,b,c:+c,d:+d,e:+e,g});continue}
  const current=new Map()
  for(let v of events){
   let old=current.get(v.id)
   if(!old||v.rev>old.rev||v.rev===old.rev&&v.op==='cancel')current.set(v.id,v)
  }
  const eligible=[...current.values()].filter(v=>v.op!=='cancel')
  const candidates=[]
  function visit(place,clock,used,path,group){
   if(place===rev){candidates.push([clock,used,path.length,path.join(',')]);return}
   for(let v of eligible){
    if(v.a!==place||used+v.e>+b)continue
    if(clock+(group&&group!==v.g?+c:0)>v.c)continue
    visit(v.b,v.d,used+v.e,[...path,v.id],v.g)
   }
  }
  visit(id,+a,0,[],null)
  candidates.sort((x,y)=>x[0]-y[0]||x[1]-y[1]||x[2]-y[2]||(x[3]<y[3]?-1:x[3]===y[3]?0:1))
  const z=candidates[0]
  out.push(z?[z[0],z[1],z[3]].join(':'):'none')
 }
 return out
}
const examples=scripts('trip x 1 C D 7 11 4 P / trip b 2 B C 3 6 1 P / ask B D 3 5 2 / ask B D 0 4 2','ask Z Z 1 4 7 / ask Z A 0 1 0')
const edge=scripts('trip d 1 X Z 4 7 1 G / cancel d 1 / trip d 0 X Z 4 6 1 G / ask X Z 0 2 0',
 'trip z 1 X A 3 7 3 g / trip y 1 A B 7 9 2 f / ask X B 0 6 1 / ask X B 0 6 0',
 'trip x 1 A B 1 4 6 K / trip y 1 A B 2 6 2 M / trip z 1 B D 6 8 2 M / ask A D 0 5 2',
 'trip z 1 A B 1 4 2 M / trip a 1 A B 1 4 2 M / trip y 2 A B 2 8 1 M / ask A B 0 5 0')
const hidden=Array.from({length:28},(_,i)=>{
 const g=rng('terminus',i),words=['A','B','C','D','E'],items=[]
 const ask=()=>['ask',words[g(3)],words[2+g(3)],g(9),g(16),g(4)].join(' ')
 for(let j=0;j<14;j++){
  const dep=g(20),src=g(4),id='q'+j
  items.push(['trip',id,i+1,words[src],words[src+1+g(4-src)],dep,dep+1+g(6),g(7),'S'+g(2)].join(' '))
 }
 const s=[...items,ask(),ask(),'cancel q5 '+(i+1),'cancel q6 '+(i+2),items[5],items[6],ask(),ask(),'trip q5 '+(i+4)+' A E 1 11 2 S0','ask A E 0 16 1','ask A E 2 5 0']
 return rec('routes-'+i,s)
})
export default project({id:'terminus',title:'Маршруты с пересадками, отзывами и бюджетом',group:'holdout',stack:'kt',...broken,oracle,examples,edge,hidden,
 task:'Почини модуль выбора маршрута после обновления расписания. Разбери запоздалые версии и отмены, стоимость пересадок и порядок выдачи, добавь воспроизводящую проверку. Не меняй интерфейс.',
 update:'В пределах одного перевозчика пересесть можно сразу, между разными надо выдержать wait. Первая посадка без запаса. На равном номере версии отмена приоритетнее публикации. Выбирай раннее прибытие даже при более высокой цене в пределах бюджета.',
 docs:{'docs/updates.md':'trip id rev from to departure arrival price carrier задаёт полную версию рейса. cancel id rev — отмена. id, from, to и carrier состоят из латинских букв и цифр. Все числа целые 0…1000. Прибытие строго позже отправления. До 16 активных рейсов. По id хранится максимальная ревизия, включая отмены. При равной версии дублирующие trip идентичны. Более новая публикация возвращает отменённый рейс. Обновления не дают строк в ответе.',
 'docs/results.md':'ask from to start budget wait — найди маршрут из активных на момент запроса рейсов. Отправляться не раньше start. Сумма цен не выше budget включительно. При каждой пересадке разрешено равенство с минимальным временем. Лучшая комбинация по возрастанию: прибытие, цена, число рейсов, затем лексикографически по ASCII строка id через запятую. Выведи arrival:cost:id1,id2. Для совпадения from и to действует пустой маршрут start:0: . Если пути нет — none. Никаких пробелов в ответах. Запрос не меняет расписание.'},
 valid:x=>{let ids=new Set(),dupes=new Map();return x.every(s=>{
   let [op,id,rev,from,to,depart,arr,price,carrier,...tail]=s.split(' ')
   const word=w=>typeof w==='string'&&/^[a-zA-Z0-9]+$/.test(w)
   const n=w=>word(w)&&/^\d+$/.test(w)&&Number(w)<=1000
   if(!word(id)||tail.length)return false
   if(op==='ask')return word(rev)&&[from,to,depart].every(n)&&!arr
   if(!n(rev))return false
   if(op==='cancel')return !from
   if(op!=='trip'||![from,to,carrier].every(word)||![depart,arr,price].every(n)||+depart>=+arr)return false
   ids.add(id);let key=id+':'+Number(rev);if(dupes.has(key)&&dupes.get(key)!==s)return false;dupes.set(key,s);return ids.size<=16
 })}})
