import {project,mutate,rng,rec,scripts} from './common.mjs'
const source={
'Window.kt':`data class Booking(val id:String,val room:String,val start:Int,val end:Int){
 fun valid()=start>=0&&end>start
 fun overlaps(other:Booking)=room==other.room&&maxOf(start,other.start)<minOf(end,other.end)
}
fun parseRow(row:String):Booking{
 val p=row.split(":");val t=p[2].toInt()
 return Booking(p[0],p[1],t,t+p[3].toInt())
}`,
'Apply.kt':`class Directory {
 var calendar=mutableMapOf<String,Booking>()
 val used=mutableSetOf<String>()
 val history=mutableListOf<Map<String,Booking>>()
 fun submit(key:String,ops:List<String>):Boolean{
  if(key in used)return false
  val staged=calendar.toMutableMap()
  for(op in ops){
   if(op.startsWith('-'))staged.remove(op.drop(1))
   else{
    val v=parseRow(op)
    if(!v.valid())return false
    staged[v.id]=v
   }
  }
  val all=staged.values.toList()
  if(all.any{a->all.any{b->a.id!=b.id&&a.overlaps(b)}})return false
  history.add(calendar.toMap())
  calendar=staged;used.add(key)
  return true
 }
 fun undo(){
  if(history.isEmpty())return
  calendar=history.removeAt(history.lastIndex).toMutableMap()
 }
}`,
'Availability.kt':`fun Directory.slot(room:String,from:Int,to:Int,length:Int):String{
 if(length<1)return "-"
 var cursor=from
 for(b in calendar.values.filter{it.room==room}.sortedBy{it.start}){
  if(b.end<=cursor||b.start>=to)continue
  if(b.start-cursor>=length)return cursor.toString()
  cursor=maxOf(cursor,b.end)
 }
 return if(cursor+length<=to)cursor.toString() else "-"
}
fun Directory.dump()=calendar.values.sortedWith(compareBy<Booking>{it.room}.thenBy{it.start}.thenBy{it.id}).joinToString(","){it.id+"@"+it.room+":"+it.start+"-"+it.end}.ifEmpty{"-"}`,
'Desk.kt':`fun simulate(lines:List<String>):List<String>{
 val d=Directory()
 val out=mutableListOf<String>()
 for(s in lines){
  val p=s.split(" ")
  when(p[0]){
   "edit"->out.add(if(d.submit(p[1],p.drop(2)))"ok" else "no")
   "undo"->d.undo()
   "show"->out.add(d.dump())
   "slot"->out.add(d.slot(p[1],p[2].toInt(),p[3].toInt(),p[4].toInt()))
  }
 }
 return out
}`}
const broken=mutate(source,{
 'Window.kt':[['end>start','end>=start'],['other.start)<minOf','other.start)<=minOf']],
 'Apply.kt':[['val staged=calendar.toMutableMap()','val staged=calendar'],['  if(key in used)return false','  if(!used.add(key))return false'],['    staged[v.id]=v','    if(staged.values.any{it.id!=v.id&&it.overlaps(v)})return false\n    staged[v.id]=v'],['history.removeAt(history.lastIndex)','history.removeAt(0)']],
 'Availability.kt':[['it.room==room','it.room==room || it.start>=from'],['b.start-cursor>=length','b.start-cursor>length'],['if(cursor+length<=to)','if(cursor+length<to)'],['{it.room}.thenBy{it.start}','{it.start}.thenBy{it.room}']]})
function oracle(lines){
 let table=new Map(),history=[],used=new Set(),out=[]
 for(let line of lines){
  const [op,key,...args]=line.split(' ')
  if(op==='undo'&&history.length)table=history.pop()
  if(op==='edit'){
   let copy=new Map(table),ok=!used.has(key)
   for(let v of args)if(v.startsWith('-'))copy.delete(v.slice(1));else{
    let [id,room,a,b]=v.split(':');if(+a<0||+b<1)ok=false
    copy.set(id,{room,a:+a,b:+a+ +b,id})
   }
   let end=new Map()
   for(let x of [...copy.values()].sort((a,b)=>a.a-b.a)){
    if(end.get(x.room)>x.a)ok=false;end.set(x.room,x.b)
   }
   if(ok){history.push(table);used.add(key);table=copy}
   out.push(ok?'ok':'no')
  }
  if(op==='slot'){
   const [start,end,len]=args.map(Number)
   let answer='-'
   for(let s=start;len>0&&s+len<=end;s++)if([...table.values()].every(t=>t.room!==key||t.b<=s||t.a>=s+len)){answer=''+s;break}
   out.push(answer)
  }
  if(op==='show')out.push([...table.values()].sort((x,y)=>x.room===y.room?x.a-y.a:x.room<y.room?-1:1).map(x=>x.id+'@'+x.room+':'+x.a+'-'+x.b).join(',')||'-')
 }
 return out
}
export default project({id:'cabin',title:'Транзакционная перестановка броней',group:'main',stack:'kt',...broken,oracle,
 task:'В календаре переселение между помещениями иногда отменяется наполовину. Ломается отмена и администратор получает неверное время свободного слота. Восстанови атомарные пакетные правки и согласуй их с поиском и историей.',
 update:'Проверяй занятость только в конечном состоянии — перемещения могут образовать цикл. Отменённый ключ уже был доставлен и по сети повторно не применяется, отказ из-за конфликта ключ не расходует.',
 docs:{'docs/ops.md':'edit TX ID:ROOM:START:LENGTH ... возвращает ok или no. Единицы целые минуты, начало >=0, длина >0. Положительные длины проверяются для каждой операции. Внутри пакета слева направо замена по ID или -ID для удаления, удаление отсутствующего допустимо. Последняя запись побеждает. Успех даже если нет изменений, ключ TX принимается один раз. В одной комнате полуоткрытые интервалы [start,end) не пересекаются. Разные комнаты независимы. При отказе нет ни частичных записей, ни записи истории. undo без вывода снимает последний успешный пакет, на пустой истории ничего.',
 'docs/read.md':'show возвращает ID@ROOM:start-end через запятую, по ROOM затем start, пустой -. slot ROOM FROM TO LENGTH находит самое раннее начало свободного интервала указанной положительной длины в диапазоне [FROM,TO), включая точное заполнение. При отсутствии или неположительной длине -. Ключи ASCII, интервалы целые до 5000.'},
 examples:scripts('edit T x:B:10:5 y:A:10:5 / edit U x:A:10:5 y:B:10:5 / show / undo / show','edit a x:W:4:2 / slot W 0 7 4 / edit b y:W:6:2 / show','edit a x:W:4:4 / edit b -x y:A:5:0 / show / edit b z:B:1:1 / show'),
 edge:scripts('edit x a:B:10:1 / edit y a:A:5:2 / undo / edit y -a / undo / show','edit x a:Q:5:10 / slot B 1 11 10 / slot Q 5 17 2 / slot Q 12 13 0'),
 hidden:Array.from({length:34},(_,i)=>{let r=rng('cabin',i),n=r(10)+1,t=10+i
 return rec('exchange-'+(i%4),['edit a z:C:'+t+':'+n+' a:A:'+t+':'+n+' y:B:'+t+':'+n,'show','edit bad -z k:B:'+t+':1','show','edit bad z:A:'+t+':'+n+' a:B:'+t+':'+n+' y:C:'+t+':'+n,'show','slot A 0 '+(t+n)+' '+t,'slot B '+t+' '+(t+n+1)+' 1','edit d w:B:'+(t+n)+':3','show','undo','undo','edit bad -a','show','undo','show'])})})
