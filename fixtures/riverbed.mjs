import {project,mutate,rng,rec,scripts} from './common.mjs'
const source={
 'Journal.swift':`struct Reading {
  let index: Int
  let seq: Int
  let level: Int?
 }
 struct Channel {
  var log=[Int:Reading]()
  mutating func record(_ e:Reading) {
   if let before=log[e.index],before.seq>e.seq || (before.seq==e.seq && before.level==nil) {return}
   log[e.index]=e
  }
  var live:[Reading] {
   log.values.filter{$0.level != nil}.sorted{$0.index<$1.index}
  }
 }`,
 'Window.swift':`func report(_ c:Channel, _ a:Int,_ b:Int,_ gap:Int)->String{
  let data=c.live
  var area=0,covered=0
  for i in data.indices {
   let current=data[i]
   let until=i+1<data.count ? data[i+1].index : b
   let length=max(0,min(b,min(until,current.index+gap))-max(a,current.index))
   covered+=length
   area+=length*current.level!
  }
  if covered==0{return "empty"}
  let mean=roundSym(area,covered)
  return [String(covered),String(b-a-covered),String(mean)].joined(separator:",")
 }`,
 'Math.swift':`func roundSym(_ sum:Int,_ count:Int)->Int{
  let q=abs(sum)/count, rem=abs(sum)%count
  let step=(rem*2>count || (rem*2==count && q%2==1)) ? 1:0
  return sum<0 ? -(q+step) : q+step
 }`,
 'Interpret.swift':`func simulate(_ lines:[String])->[String]{
  var streams=[String:Channel]()
  var reports=[String]()
  for line in lines{
   let w=line.split(separator:" ").map(String.init)
   let k=w[1],t=Int(w[2])!,v=Int(w[3])!
   if w[0]=="range" {
    reports.append(report(streams[k] ?? Channel(),t,v,Int(w[4])!))
   }else{
    let e=Reading(index:t,seq:v,level:w[0]=="erase" ? nil : Int(w[4])!)
    streams[k,default:Channel()].record(e)
   }
  }
  return reports
 }`}
const broken=mutate(source,{
 'Journal.swift':[['before.seq>e.seq || (before.seq==e.seq && before.level==nil)','before.seq>=e.seq'],['log[e.index]=e','if e.level==nil {log[e.index]=nil} else {log[e.index]=e}']],
 'Window.swift':[['min(b,min(until,current.index+gap))-max(a,current.index)','min(b,min(until,current.index+gap))-current.index'],['data[i+1].index : b','data[i+1].index : current.index']],
 'Math.swift':[['rem*2>count || (rem*2==count && q%2==1)','rem*2>=count'],['-(q+step)','-q']]
})
function oracle(lines){
 let data=new Map(),res=[]
 for(const line of lines){
  const [op,key,T,V,Y]=line.split(' '),t=+T,v=+V,y=+Y
  if(!data.has(key))data.set(key,new Map())
  const hist=data.get(key),old=hist.get(t)
  if(op!=='range'){
   if(!old||v>old.v||v===old.v&&op==='erase')hist.set(t,{v,level:op==='erase'?null:y})
   continue
  }
  let usable=0,sum=0
  for(let i=t;i<v;i++){
   for(let j=i;j>i-y;j--){
    let level=hist.get(j)?.level
    if(level!=null){usable++;sum+=level;break}
   }
  }
  if(!usable)res.push('empty')
  else{
   let value=sum/usable,down=Math.floor(value)
   const result=value-down===0.5?(down%2===0?down:down+1):Math.round(value)
   res.push([usable,v-t-usable,result].join(','))
  }
 }
 return res
}
const examples=scripts('put x 0 1 4 / range x 2 9 5','put p 1 1 2 / put p 2 1 3 / range p 1 3 2 / range z 0 4 2')
const edge=scripts('erase b 5 3 / put b 5 1 10 / range b 0 10 5','put x 0 1 -3 / put x 1 1 -4 / range x 0 2 1','put a 1 1 5 / put a 4 3 -8 / erase a 4 3 / put a 4 3 -8 / range a 1 6 50 / range a 5 6 4','put u 2 1 6 / put u 7 2 3 / range u 4 9 2 / range u 3 7 50')
function series(i){
 const g=rng('river',i),rows=['put y 0 0 '+i,'put t 3 0 18']
 const keys=['y','t','y'],key=()=>keys[g(keys.length)]
 const query=()=>{let start=g(20);rows.push(['range',key(),start,start+1+g(16),1+g(16)].join(' '))}
 for(let j=0;j<20;j++){
  const t=g(15),chan=key(),seq=2*j+2,word=[chan,t,seq].join(' ')
  rows.push('put '+word+' '+(g(81)-40))
  if(g(3)===0)rows.push('erase '+word,'put '+[chan,t,seq-1,9].join(' '))
  if(g(2))query()
 }
 query()
 return rec('window-'+i,rows)
}
export default project({id:'riverbed',title:'Журнал датчиков с отзывом и сводкой по окну',group:'holdout',stack:'swift',...broken,oracle,examples,edge,hidden:Array.from({length:28},(_,i)=>series(i+1)),
 task:'Исправь библиотеку обработки измерений. После запоздалых пакетов в выборку возвращались отозванные значения, а интервальная статистика прыгала. Найди и закрой ошибки в разных частях расчёта, сохрани протокол, добавь регрессию.',
 update:'Среднее округляй к ближайшему целому с половинами к чётному, симметрично для отрицательных. Удали измерение из шкалы времени при отзыве, но не забудь его версию. Предыдущее показание может вновь покрыть это время в пределах своей давности.',
 docs:{'docs/ingest.md':'Строка put key t rev level или erase key t rev. Ключ — одно слово из латинских букв, t и rev — целые 0…1000, level — целое от -1000 до 1000. Независимые каналы. Для каждого key и t хранится событие с максимальной ревизией. На равной ревизии erase важнее put. Повторные put той же ревизии имеют одно и то же значение. Новый put с большей ревизией оживляет точку. Порядок прихода произвольный. Пакеты данных не формируют выход.',
 'docs/stats.md':'range key a b gap возвращает одну строку. Целые 0≤a<b≤1000, 1≤gap≤1000. Окно [a,b), шаг 1. В каждый момент i действует последнее НЕ удалённое измерение с t≤i и i-t<gap. Учитываются и замеры до a. Усредняются покрытые секунды по времени действия. Если данных нет, вернуть empty. Иначе строка covered,missing,mean без пробелов. Не менять журнал запросом. Новое выполнение начинается с пустой истории.'},
 valid:x=>x.every(line=>{
   const [k,key,...str]=line.split(' '),[a,b,d]=str.map(Number)
   if(k==='put'&&x.some(t=>t.startsWith('put '+key+' '+str[0]+' '+str[1]+' ')&&t!==line))return false
   return /^[a-zA-Z]+$/.test(key)&&str.every(v=>/^-?\d+$/.test(v)&&Math.abs(+v)<=1000)&&a>=0&&b>=0&&(k==='range'?a<b&&d>=1&&str.length===3:k==='put'?str.length===3:k==='erase'&&str.length===2)
 })})
