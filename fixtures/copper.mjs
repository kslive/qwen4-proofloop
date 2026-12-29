import {project,mutate,scripts,rng,rec} from './common.mjs'
const source={
'Invoice.kt':`data class Item(val id:String,val price:Long,val group:String)
data class Invoice(val lines:List<Item>,val allocation:Map<String,Long>){
 val paid=lines.associate{it.id to (it.price-allocation.getValue(it.id))}
 val refunded=mutableMapOf<String,Long>()
 fun refund(item:String,n:Long):Long{
  val was=refunded[item]?:0L
  val left=(paid[item]?:0L)-was
  val amount=n.coerceIn(0L,left)
  if(amount>0L)refunded[item]=was+amount
  return amount
 }
}`,
'Discount.kt':`fun allocate(lines:List<Item>,requested:Long):Map<String,Long>{
 val total=lines.sumOf{it.price}
 val n=requested.coerceIn(0,total)
 if(total==0L)return lines.associate{it.id to 0L}
 val parts=lines.associate{it.id to (it.price*n/total)}.toMutableMap()
 val more=n-parts.values.sum()
 val winners=lines.sortedWith(compareByDescending<Item>{it.price*n%total}.thenBy{it.id})
 for(i in 0 until more.toInt())parts[winners[i].id]=parts.getValue(winners[i].id)+1L
 return parts
}`,
'Book.kt':`class Book{
 val invoices=mutableMapOf<String,Invoice>()
 val seen=mutableSetOf<Pair<String,String>>()
 fun open(k:String,coupon:Long,lines:List<Item>){
  if(k in invoices||lines.isEmpty()||lines.map{it.id}.distinct().size!=lines.size)return
  invoices[k]=Invoice(lines,allocate(lines,coupon))
 }
 fun apply(k:String,event:String,item:String,amount:Long){
  val inv=invoices[k]?:return
  val key=k to event
  if(key !in seen && inv.refund(item,amount)>0)seen.add(key)
 }
 fun totals():String{
  val data=mutableMapOf<String,Long>()
  for(inv in invoices.values)for(x in inv.lines){
   data[x.group]=(data[x.group]?:0L)+inv.paid.getValue(x.id)-(inv.refunded[x.id]?:0L)
  }
  return data.toSortedMap().entries.joinToString(","){it.key+"="+it.value}.ifEmpty{"-"}
 }
}`,
'MainBook.kt':`fun simulate(lines:List<String>):List<String>{
 val book=Book()
 val output=mutableListOf<String>()
 for(cmd in lines){
  val p=cmd.split(" ")
  when(p[0]){
   "bill" -> book.open(p[1],p[2].toLong(),p.drop(3).map{val row=it.split(":");Item(row[0],row[1].toLong(),row[2])})
   "refund" -> book.apply(p[1],p[2],p[3],p[4].toLong())
   "total" -> output.add(book.totals())
   "show" -> {
    val inv=book.invoices[p[1]]
    val row=inv?.lines?.sortedBy{it.id}?.joinToString(","){
     it.id+":"+inv.allocation[it.id]+":"+(inv.paid.getValue(it.id)-(inv.refunded[it.id]?:0L))
    }
    output.add(row?:"-")
   }
  }
 }
 return output
}`}
const broken=mutate(source,{'Discount.kt':[['it.price*n/total','(it.price.toInt()*n.toInt()).toLong()/total'],['it.price*n%total','it.price'],['.thenBy{it.id}','.thenByDescending{it.id}'],['for(i in 0 until more.toInt())','for(i in 0 until minOf(more.toInt(),winners.size))']],
 'Book.kt':[['k in invoices||lines.isEmpty()||lines.map{it.id}.distinct().size!=lines.size','lines.isEmpty()'],['val key=k to event','val key="all" to event'],['if(key !in seen && inv.refund(item,amount)>0)seen.add(key)','if(seen.add(key))inv.refund(item,amount)'],['(inv.refunded[x.id]?:0L)','0L']],
 'Invoice.kt':[['val left=(paid[item]?:0L)-was','val left=maxOf(paid[item]?:0L,0)'],['val amount=n.coerceIn(0L,left)','val amount=n.coerceIn(0L,maxOf(0L,left))']],
 'MainBook.kt':[['?.sortedBy{it.id}','?.sortedBy{it.price}']]})
function oracle(lines){
 let bills=new Map(),res=[]
 for(let s of lines){
  const [op,k,d,...rest]=s.split(' ')
  if(op==='bill'&&!bills.has(k)&&rest.length){
   const rows=rest.map(line=>{const [key,x,c]=line.split(':');return {key,v:BigInt(x),c,r:0n}})
   if(new Set(rows.map(r=>r.key)).size!==rows.length)continue
   const total=rows.reduce((s,r)=>s+r.v,0n)
   const want=BigInt(d)>total?total:BigInt(d)
   for(let r of rows){r.disc=total===0n?0n:r.v*want/total;r.frac=total?r.v*want%total:0n}
   rows.sort((a,b)=>a.key<b.key?-1:1)
   const order=rows.slice().sort((a,b)=>Number(b.frac-a.frac))
   const more=Number(rows.reduce((n,r)=>n-r.disc,want))
   for(let r of order.slice(0,more))r.disc++
   bills.set(k,{rows,seen:new Set()})
  }
  if(op==='refund'){
   let b=bills.get(k),r=b?.rows.find(r=>r.key===rest[0])
   if(!r||b.seen.has(d))continue
   let left=r.v-r.disc-r.r,n=BigInt(rest[1]);n=n>left?left:n
   if(n>0n){b.seen.add(d);r.r+=n}
  }
  if(op==='show')res.push(bills.get(k)?.rows.map(x=>[x.key,x.disc,x.v-x.disc-x.r].join(':')).join(',')||'-')
  if(op==='total'){
   let totals=new Map()
   for(let b of bills.values())for(let x of b.rows)totals.set(x.c,(totals.get(x.c)||0n)+x.v-x.disc-x.r)
   res.push([...totals.keys()].sort().map(k=>k+'='+totals.get(k)).join(',')||'-')
  }
 }return res
}
export default project({id:'copper',title:'Скидки и корректировки счёта',group:'main',stack:'kt',...broken,oracle,
 task:'В расчёте возвратов расходятся итог по категориям и чек. Иногда скидка пропадает на одной строке и задваивается на другой. Сделай обработку пригодной для пакетного повтора, включая частичные возвраты и большие целые суммы. Требуется регрессия.',
 update:'Из разных счетов реально приходят одинаковые номера событий. Ключ нужно занимать только при фактическом возврате. Скидка после возврата не перераспределяется.',
 docs:{'docs/ledger.md':'bill ID COUPON KEY:CENTS:GROUP ... создаёт счёт единожды. Пустой и с дублями KEY отклоняется без резервирования ID. До 12 позиций. Цены и купон целые 0..100000000. Ограничить купон суммой. Поделить пропорционально цене в целых центах: сначала целые части, затем по одному центу в порядке убывания точных остатков, при равенстве KEY в возрастающем ASCII. Нулевой итог означает нулевую скидку.',
 'docs/refund.md':'refund ID EVENT KEY N возвращает положительные центы до фактического оплаченного и ещё не возвращённого остатка. Неизвестные строки игнорируются. Одно событие в рамках ID учитывается один раз. show ID -> KEY:скидка:остаток через запятую по KEY. total -> GROUP=остаток через запятую по группе, включая известные нулевые. Пустой ответ или неизвестный ID означает -. Только show и total имеют вывод.'},
 examples:scripts('bill q 1 b:1:Y a:1:X / show q / total','bill a 80 k:30:Z / refund a e k 2 / show a / total','bill r 0 x:12:A / refund r id x 6 / refund r z x 10 / show r / total'),
 edge:scripts('bill u 2 x:3:A x:7:B / show u / bill u 0 x:5:B / refund u k f 7 / refund u k x 1 / show u / total','bill u 99999999 a:100000000:X b:99999999:Y / show u','bill t 4 a:0:K / bill v 0 a:7:K / refund t f a 2 / refund v f a 2 / total'),
 hidden:Array.from({length:28},(_,i)=>{let r=rng('copper',i),p=10+r(95000000),a=2+r(p-1),k='A'+i
 return rec(['retry','scale','residual','tie'][i%4],['bill '+k+' '+a+' z:'+p+':V b:'+p+':B a:'+r(p)+':B','show '+k,'total','refund '+k+' f z 0','refund '+k+' f z 5','refund '+k+' f z 9','bill Y 0 z:15:B','refund Y f z 2','show Y','total','refund '+k+' v z 100000000','refund '+k+' t z 3','show '+k,'total','bill Y 4 z:8:L','total'])})})
