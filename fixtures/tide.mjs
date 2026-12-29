import {project,mutate,scripts,rng,rec} from './common.mjs'
const source={
'Domain.swift':`
struct Card {
 let id:String
 let rev:Int
 let rank:Int
 let label:String
 init(_ s:String){
  let p=s.split(separator:":").map(String.init)
  id=p[0];rev=Int(p[1])!;rank=Int(p[2])!;label=p[3]
 }
}
struct Ticket { let owner:String; let epoch:Int }
`,
'Timeline.swift':`
struct Timeline{
 var epoch=0
 var cards=[String:Card]()
 var tomb=[String:Int]()
 var pins=Set<String>()
 mutating func insert(_ c:Card){
  guard c.rev > (tomb[c.id] ?? -1) else{return}
  if let old=cards[c.id],old.rev>=c.rev{return}
  cards[c.id]=c
 }
 mutating func remove(_ id:String,_ revision:Int){
  tomb[id]=max(tomb[id] ?? -1,revision)
  if let old=cards[id],old.rev<=revision {cards[id]=nil}
 }
 mutating func refresh(){
  epoch += 1
 }
}
`,
'Presentation.swift':`
extension Timeline {
 func summary()->String {
  let values=cards.values.sorted { l,r in
   if pins.contains(l.id) != pins.contains(r.id){return pins.contains(l.id)}
   if l.rank != r.rank {return l.rank>r.rank}
   return l.id<r.id
  }
  return values.isEmpty ? "-" : values.map{$0.id+"="+$0.label}.joined(separator:",")
 }
}
`,
'Pager.swift':`
struct Pager {
 var buckets=[String:Timeline]()
 var pending=[String:Ticket]()
 var active="A"
 mutating func request(_ id:String) {
  pending[id]=Ticket(owner:active,epoch:buckets[active,default: Timeline()].epoch)
 }
 mutating func receive(_ id:String,_ values:[String]){
  guard let t=pending.removeValue(forKey:id), t.epoch==(buckets[t.owner]?.epoch ?? 0) else{return}
  for value in values{
   buckets[t.owner,default:Timeline()].insert(Card(value))
  }
 }
}
`,
'Session.swift':`
func simulate(_ lines:[String])->[String]{
 var p=Pager(),res=[String]()
 for raw in lines {
  let f=raw.split(separator:" ").map(String.init)
  switch f[0] {
  case "use": p.active=f[1]
  case "begin": p.request(f[1])
  case "page": p.receive(f[1],Array(f.dropFirst(2)))
  case "sync": p.buckets[p.active,default:Timeline()].refresh()
  case "hide": p.buckets[p.active,default:Timeline()].remove(f[1],Int(f[2])!)
  case "pin": p.buckets[p.active,default:Timeline()].pins.insert(f[1])
  case "unpin": p.buckets[p.active,default:Timeline()].pins.remove(f[1])
  case "snapshot": res.append(p.buckets[p.active,default:Timeline()].summary())
  default:break
  }
 }
 return res
}
`}
const broken=mutate(source,{
 'Timeline.swift':[['c.rev > (tomb','c.rev >= (tomb'],['old.rev>=c.rev','old.rev>c.rev'],['old.rev<=revision','old.rev<revision'],['epoch += 1','epoch += 1; tomb.removeAll(); pins.removeAll()']],
 'Presentation.swift':[['return pins.contains(l.id)','return pins.contains(r.id)'],['return l.id<r.id','return l.id>r.id']],
 'Pager.swift':[['pending.removeValue(forKey:id), t.epoch==(buckets[t.owner]?.epoch ?? 0)','pending[id], t.epoch==(buckets[active]?.epoch ?? 0)'],['buckets[t.owner,default:Timeline()]','buckets[active,default:Timeline()]']],
 'Session.swift':[['.pins.remove(f[1])','.pins.removeAll()']]
})
function oracle(lines){
 let t='A',views={},tickets={},out=[]
 const data=id=>views[id]??={epoch:0,p:new Set(),c:new Map(),dead:new Map()}
 for(const l of lines){
  let [op,x,...q]=l.split(' '),v=data(t)
  if(op==='use')t=x
  if(op==='sync')v.epoch++
  if(op==='pin')v.p.add(x)
  if(op==='unpin')v.p.delete(x)
  if(op==='hide'){let k=+q[0];v.dead.set(x,Math.max(k,v.dead.get(x)??-1));if(v.c.get(x)?.rev<=k)v.c.delete(x)}
  if(op==='begin')tickets[x]=[t,v.epoch]
  if(op==='page'&&tickets[x]){
   let [u,e]=tickets[x],s=data(u);delete tickets[x]
   if(e!==s.epoch)continue
   for(let raw of q){let [id,rev,rank,label]=raw.split(':')
    if(+rev>Math.max(s.c.get(id)?.rev??-1,s.dead.get(id)??-1))s.c.set(id,{id,rev:+rev,rank:+rank,label})}
  }
  if(op==='snapshot')out.push([...v.c.values()].sort((a,b)=>Number(v.p.has(b.id))-Number(v.p.has(a.id))||b.rank-a.rank||(a.id<b.id?-1:1)).map(z=>z.id+'='+z.label).join(',')||'-')
 }
 return out
}
function series(i){
 let g=rng('tide',i),q=['begin a'+i,'pin k','use B','page a'+i+' k:3:9:v'+i,'snapshot','use A','snapshot']
 for(let j=0;j<20;j++){
  const id='k'+g(5),v=1+g(3),t='t'+j
  q.push('begin '+t,['use A','use B','sync','pin '+id,'hide '+id+' '+v,'unpin '+id][g(6)],'page '+t+' '+id+':'+v+':'+g(3)+':s'+j+' '+id+':'+v+':4:repeat','snapshot')
 }return rec(['ordering','refresh','cross-account'][i%3],q)
}
export default project({id:'tide',title:'Карточки между аккаунтами',stack:'swift',group:'main',...broken,oracle,
 task:'После смены аккаунта иногда видны чужие карточки. Удалённые возвращаются, закрепления скачут. Разберись в клиенте и почини, включая повторные ответы и подгрузку страниц. Нужен тест на регрессию.',
 update:'При ручном обновлении не сбрасывай закрепления и скрытые. Для пришедших в одну секунду карточек порядок должен быть одинаков при каждом запуске.',
 docs:{'docs/requests.md':"Начальная учётная запись A. use X меняет текущую. begin T запоминает уникальный запрос с владельцем. page T ID:REV:RANK:LABEL ... применяет все записи только владельцу, поглощает запрос ровно один раз. Неизвестный ответ игнорировать. sync аннулирует только более старые запросы текущего владельца, оставляет локальные данные. Запросы других владельцев живы. Идентификаторы и текст без пробелов или двоеточий. Числа неотрицательные.",
 'docs/store.md':"Ревизия растёт на карточку, при равенстве сохраняется первый вариант. hide ID REV удаляет версию не новее REV и не пускает назад ничего до REV включительно. Учитывать максимум всех удалений, даже до первой страницы. pin ID и unpin ID в своём профиле возможны до загрузки. snapshot единственный возвращает строку id=label,id=label или -. Сначала закреплённые, внутри обеих групп RANK убывает, потом id лексикографически по возрастанию."},
 examples:scripts('begin a / page a k:1:2:hi / snapshot','begin x / use B / page x m:1:0:A / snapshot / use A / snapshot'),
 edge:scripts('hide k 3 / sync / begin q / page q k:3:1:no / snapshot','begin x / page x c:2:2:D b:1:2:B a:2:1:X / pin a / pin c / unpin c / snapshot','begin a / sync / page a a:1:1:Z / snapshot','begin x / page x c:2:1:A c:2:1:B / page x z:2:1:X / snapshot / hide c 2 / snapshot','begin t / use B / sync / page t x:3:2:Z / use A / snapshot'),
 hidden:Array.from({length:24},(_,i)=>series(i))})
