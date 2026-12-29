import {project,mutate,scripts,rng,rec} from './common.mjs'
const source={
'Stock.kt':`data class Batch(val key:String,val depot:String,val units:Int)
class Stock{
 val available=mutableMapOf<String,Int>()
 fun change(d:String,n:Int) { available[d]=(available[d]?:0)+n }
 fun debit(d:String,n:Int):Boolean {
  if(n<=0||n>(available[d]?:0))return false
  change(d,-n)
  return true
 }
 fun view()=available.keys.sorted().joinToString(","){it+"="+available[it]}.ifEmpty{"-"}
}`,
'Hold.kt':`data class Hold(val batch:Batch,val deadline:Int)
class Holds(val stock:Stock) {
 val pending=mutableMapOf<String,Hold>()
 val final=mutableMapOf<String,String>()
 fun place(b:Batch,deadline:Int,now:Int) {
  if(b.key in pending || b.key in final || deadline<=now)return
  if(stock.debit(b.depot,b.units))pending[b.key]=Hold(b,deadline)
 }
 fun finish(id:String,state:String) {
  val hold=pending.remove(id)?:return
  final[id]=state
  if(state!="shipped")stock.change(hold.batch.depot,hold.batch.units)
 }
 fun expire(clock:Int){
  pending.filterValues{it.deadline<=clock}.keys.toList().forEach{ finish(it,"expired") }
 }
 fun list()=pending.values.sortedWith(compareBy<Hold>{it.deadline}.thenBy{it.batch.key}).joinToString(","){it.batch.key}.ifEmpty{"-"}
}`,
'Snapshot.kt':`data class Manifest(val now:Int,val units:Map<String,Int>,val reserved:Map<String,Hold>,val terminal:Map<String,String>,val imports:Set<String>)
fun pack(t:Int,s:Stock,h:Holds,seen:Set<String>)=Manifest(t,s.available.toMap(),h.pending.toMap(),h.final.toMap(),seen.toSet())
fun restore(m:Manifest,s:Stock,h:Holds,seen:MutableSet<String>){
 s.available.putAll(m.units)
 h.pending.putAll(m.reserved)
 h.final.putAll(m.terminal)
 seen.addAll(m.imports)
}`,
'Runner.kt':`fun simulate(lines:List<String>):List<String>{
 var stock=Stock();var holds=Holds(stock);var lots=mutableSetOf<String>()
 var clock=0;val out=mutableListOf<String>()
 for(line in lines){
  val p=line.split(" ")
  when(p[0]){
   "load" -> if(lots.add(p[1]))stock.change(p[2],p[3].toInt())
   "hold" -> holds.place(Batch(p[1],p[2],p[3].toInt()),p[4].toInt(),clock)
   "now" -> {clock=maxOf(clock,p[1].toInt());holds.expire(clock)}
   "drop" -> holds.finish(p[1],"cancelled")
   "ship" -> holds.finish(p[1],"shipped")
   "boot" -> {
    val m=pack(clock,stock,holds,lots)
    stock=Stock();holds=Holds(stock);lots=mutableSetOf();clock=m.now
    restore(m,stock,holds,lots)
   }
   "show" -> out.add(clock.toString()+"|"+stock.view()+"|"+holds.list())
  }
 }
 return out
}`}
const broken=mutate(source,{'Stock.kt':[['n<=0||n>','n<0||n>='],['available.keys.sorted()','available.keys.toList()']],
'Hold.kt':[[' || b.key in final || deadline<=now',' || deadline<now'],['state!="shipped"','state=="cancelled"'],['it.deadline<=clock','it.deadline<clock'],['.thenBy{it.batch.key}','.thenBy{it.batch.depot}']],
'Snapshot.kt':[['h.final.toMap(),seen.toSet()','emptyMap(),emptySet()']],
'Runner.kt':[['clock=maxOf(clock,p[1].toInt())','clock=p[1].toInt()']]})
function oracle(lines){
 let t=0,balance=new Map(),lots=new Set(),holds=new Map(),dead=new Set(),out=[]
 function close(k,ship){if(!holds.has(k))return;let {d,n}=holds.get(k);if(!ship)balance.set(d,balance.get(d)+n);dead.add(k);holds.delete(k)}
 for(let line of lines){
  let [op,k,d,a,z]=line.split(" "),n=+a
  if(op==='load'&&!lots.has(k)){balance.set(d,(balance.get(d)||0)+n);lots.add(k)}
  if(op==='hold'&&n>0&&n<=balance.get(d)&&+z>t&&!holds.has(k)&&!dead.has(k)){
   balance.set(d,balance.get(d)-n);holds.set(k,{k,d,n,z:+z})
  }
  if(op==='now'){t=Math.max(t,+k);for(let v of holds.values())if(v.z<=t)close(v.k,false)}
  if(op==='drop'||op==='ship')close(k,op==='ship')
  if(op==='show')out.push([t,[...balance.keys()].sort().map(k=>k+'='+balance.get(k)).join(',')||'-',[...holds.values()].sort((a,b)=>a.z-b.z||(a.k>b.k?1:-1)).map(v=>v.k).join(',')||'-'].join('|'))
 }return out
}
export default project({id:'harbor',title:'Резервы после автономной смены',stack:'kt',group:'main',...broken,oracle,
 task:'Почини офлайн-резервы на терминале. Иногда после перезапуска кладовщик видит лишний товар, иногда зависает бронь. Отчёт должен быть одинаков при повторах входящего потока. Нужен патч всех слоёв и регрессия.',
 update:'Уточнение от второй смены. Часы могут откатиться, но логическое время не убывает. Если отказали из-за нехватки, тот же номер можно занять позже. После настоящего закрытия переиспользовать нельзя, даже после boot.',
 docs:{'docs/stock.md':'load LOT DEPOT N один раз на глобальный LOT добавляет положительное количество. Повтор с изменёнными данными игнорируется. hold ID DEPOT N DEADLINE резервирует 1..остаток включительно, списание сразу, срок строго в будущем. Неизвестный склад при отказе не создаётся. Повтор открытого ID ничего не меняет. now T двигает часы с нуля и снимает всё с абсолютным сроком <= текущего. При drop ID и просрочке вернуть единицы один раз. ship ID закрывает без возврата. Неизвестное закрытие игнорируется.',
 'docs/format.md':'boot моделирует восстановление процесса с сохранённым снимком. show возвращает одну строку T|A=1,B=0|a,b, все известные склады по идентификатору, активные резервы сначала по ближайшему сроку, затем по ID. Пустая часть это -. Идентификаторы ASCII, сравнивать как строки. Другие команды молчат.'},
 examples:scripts('load v Z 3 / hold p Z 3 8 / show / now 8 / show','load x M 7 / hold z M 4 9 / ship z / boot / load x M 7 / show','hold s B 4 3 / load u B 7 / hold s B 4 3 / drop s / drop s / show'),
 edge:scripts('load u Z 8 / load x A 2 / hold r A 1 4 / hold a Z 0 3 / hold c Z 1 4 / show / now 4 / now 2 / show','now 9 / load a T 7 / hold j T 2 9 / show / hold j T 2 11 / ship j / boot / hold j T 1 14 / show'),
 hidden:Array.from({length:32},(_,i)=>{const r=rng('harbor',i),n=5+r(20),t=i+4,c='K'+i
 const x=['load '+c+' V '+n,'load L A 20','hold z V '+n+' '+t,'hold a A 1 '+t,'show','boot','load L B 5','now '+(t-1),['drop z','ship z','now '+t,'boot'][i%4],'show','now '+t,'boot','now 1','hold a V 1 70','show']
 for(let j=0;j<20;j++){let id='h'+r(7);x.push(['boot','drop '+id,'ship '+id,'hold '+id+' '+(r(2)?'V':'A')+' '+r(9)+' '+(t+r(10)),'now '+(t+r(9)),'load '+c+' V 1','show'][r(7)])}
 return rec('recovery-'+(i%4),[...x,'show'])})})
