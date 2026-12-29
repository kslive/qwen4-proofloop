import {project,mutate,rng,rec,scripts} from './common.mjs'
const source={
'Civil.swift':`struct Civil {
 var delta=0
 var from=0
 var to=0
 func clock(_ utc:Int)->(Int,Int){
  let total=utc+delta
  let minute=((total%1440)+1440)%1440
  return ((total-minute)/1440,minute)
 }
 func muted(_ minute:Int)->Bool{
  if from==to{return false}
  if from<to{return minute>=from && minute<to}
  return minute>=from || minute<to
 }
}`,
'Store.swift':`struct Alarm {
 let id:String
 let at:Int
 let rank:Int
 let rev:Int
}
struct Schedule {
 var jobs=[String:Alarm]()
 var sent=[String:Int]()
 var high=[String:Int]()
 mutating func save(_ job:Alarm){
  if job.rev>(high[job.id] ?? -1){
   high[job.id]=job.rev;jobs[job.id]=job
  }
 }
 mutating func remove(_ id:String,_ revision:Int){
  if revision>=(high[id] ?? -1){high[id]=revision;jobs[id]=nil}
 }
 mutating func scan(_ utc:Int,_ zone:Civil)->String{
  let (day,minute)=zone.clock(utc)
  if zone.muted(minute){return "-"}
  var pending=[Alarm]()
  for v in jobs.values{
   if v.at<=minute && (sent[v.id] ?? Int.min)<day {pending.append(v)}
  }
  pending.sort{a,b in
   if a.rank != b.rank{return a.rank>b.rank}
   if a.at != b.at{return a.at<b.at}
   return a.id<b.id
  }
  guard let next=pending.first else{return "-"}
  sent[next.id]=day
  return next.id+"@"+String(day)
 }
}`,
'Device.swift':`struct Profile {var zone=Civil();var data=Schedule()}
func simulate(_ lines:[String])->[String]{
 var name="home",store=[String:Profile](),out=[String]()
 for cmd in lines{
  let p=cmd.split(separator:" ").map(String.init)
  func n(_ i:Int)->Int{Int(p[i])!}
  if p[0]=="user"{name=p[1];continue}
  var current=store[name] ?? Profile()
  switch p[0]{
   case "zone":current.zone.delta=n(1)
   case "quiet":current.zone.from=n(1);current.zone.to=n(2)
   case "put":current.data.save(Alarm(id:p[1],at:n(2),rank:n(3),rev:n(4)))
   case "del":current.data.remove(p[1],n(2))
   case "poll":out.append(current.data.scan(n(1),current.zone))
   default:break
  }
  store[name]=current
 }
 return out
}`}
const broken=mutate(source,{
 'Civil.swift':[['((total%1440)+1440)%1440','total%1440'],['if from==to{return false}','if from==to{return true}'],['minute>=from || minute<to','minute>=from && minute<to']],
 'Store.swift':[['job.rev>(high[job.id]','job.rev>=(high[job.id]'],['high[id]=revision;jobs[id]=nil','high[id]=nil;jobs[id]=nil;sent[id]=nil'],['(sent[v.id] ?? Int.min)<day','sent[v.id] != day'],['return a.rank>b.rank','return a.rank<b.rank'],['return a.at<b.at','return a.at>b.at']],
 'Device.swift':[['name=p[1];continue','name="home";continue']]})
function oracle(lines){
 let name='home',users=new Map(),res=[]
 for(let line of lines){
  let [op,k,a,b,c]=line.split(" ")
  if(op==='user'){name=k;continue}
  if(!users.has(name))users.set(name,{zone:0,l:0,r:0,jobs:new Map(),sent:new Map()})
  let s=users.get(name),prev=s.jobs.get(k)
  if(op==='zone')s.zone=+k
  if(op==='quiet'){s.l=+k;s.r=+a}
  if(op==='put'&&(!prev||prev.rev<+c))s.jobs.set(k,{id:k,at:+a,r:+b,rev:+c})
  if(op==='del'&&(!prev||prev.rev<=+a))s.jobs.set(k,{rev:+a,dead:true})
  if(op==='poll'){
   let t=+k+s.zone,day=Math.floor(t/1440),m=t-day*1440
   let muted=(m-s.l+1440)%1440<(s.r-s.l+1440)%1440
   const candidates=[...s.jobs.values()].filter(x=>!x.dead&&x.at<=m&&(!s.sent.has(x.id)||s.sent.get(x.id)<day))
   candidates.sort((a,b)=>b.r-a.r||a.at-b.at||(a.id<b.id?-1:1))
   let x=candidates[0]
   if(!x||muted)res.push('-')
   else{s.sent.set(x.id,day);res.push(x.id+'@'+day)}
  }
 }return res
}
export default project({id:'sundial',title:'Расписание напоминаний после смены часового пояса',stack:'swift',group:'main',...broken,oracle,
 task:'После смены профиля и часового пояса напоминания повторяются или пропадают. Исправь локальный календарь, синхронизацию расписаний и приоритет очереди. Нужна воспроизводимая регрессия.',
 update:'Важно: даже после удаления и повторного создания того же id нельзя отдать его раньше следующего локального дня. При скачке часов назад сравнивай с последним выданным днём. Тихое время не расходует напоминание.',
 docs:{'docs/clock.md':'Начальный профиль home с нулевым смещением и выключенной тишиной. user NAME меняет профиль. Все данные, включая часы и историю, независимы. zone DELTA добавляет к UTC целое число минут со знаком. День floor((UTC+DELTA)/1440), минута 0..1439. quiet START END задаёт тишину [начало,конец) на циферблате, пересечение полуночи допустимо, равные границы выключают её.',
 'docs/delivery.md':'put ID AT PRIORITY REV задаёт ежедневное напоминание на локальную минуту AT по строго большей ревизии для ID. del ID REV при равной или большей ревизии запоминает запрет на старые и равные обновления. poll UTC единственная команда с ответом, один id@день либо -. Готовы все, чья минута наступила в текущем дне, пропуски прошлых дней не восполняются. Сначала больший приоритет, затем более раннее время, затем лексикографически меньший id. Все номера ревизий неотрицательные.'},
 examples:scripts('put a 5 1 1 / poll 5 / poll 5 / poll 1445','zone -90 / put x 0 0 1 / poll 0 / poll 91','put x 0 5 3 / user two / poll 5 / user home / poll 5'),
 edge:scripts('quiet 1200 480 / put a 0 1 4 / poll 479 / poll 480 / poll 2800 / poll 2880','put b 0 2 3 / put a 0 2 3 / del b 3 / put b 0 8 3 / poll 3 / poll 4','put a 0 1 1 / poll 2000 / zone -700 / poll 2000 / del a 2 / put a 0 3 3 / poll 2100'),
 hidden:Array.from({length:28},(_,i)=>{let r=rng('sundial',i),zone=r(600)+100,day=i*1440
 return rec(['clock','tomb','priority'][i%3],['zone -'+zone,'put x 0 3 1','put y 2 4 3','put h 3 4 1','poll '+day,'poll '+day,'quiet 1350 173','poll '+(day+zone+172),'poll '+(day+zone+173),'zone 400','poll '+(day+zone+181),'user b','poll '+day,'put h 0 5 1','poll '+day,'user home','del h 1','put h 0 8 1','poll '+(day+420),'put h 0 7 2','poll '+(day+420),'zone -680','poll '+(day+150),'quiet 3 3','poll '+(day+2879),'poll '+(day+2879)])})})
