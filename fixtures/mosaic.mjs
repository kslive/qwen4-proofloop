import {artifact} from './documents.mjs'
import {isDeepStrictEqual as eq} from 'node:util'
const latest=[
 ['B4',1,'blue',3,6,'open'],['C2',1,'green',2,14,'open'],['A1',3,'amber',4,7,'open'],
 ['D1',3,'green',4,9,'cancel'],['E8',2,'blue',5,4,'open'],['F7',4,'green',5,11,'open'],
 ['I4',2,'amber',1,30,'open'],['H2',2,'blue',7,14,'open'],['G8',3,'amber',6,10,'open']
]
const old=[['D1',2,'blue',1,15,'open'],['A1',1,'blue',2,12,'open'],['C2',1,'green',2,14,'open'],['G8',2,'green',5,6,'open'],['H2',1,'amber',3,2,'open'],['I4',1,'amber',1,44,'open'],['X3',1,'blue',6,7,'open'],['X3',2,'blue',6,7,'cancel']]
const adjustments=[['S1','H2',-2],['S3','G8',1],['S2','A1',-2],['S1','H2',-2],['S4','D1',2],['S5','F7',-4],['S6','FAKE',2],['S7','I4',-2],['S8','I4',2]]
const source=[...old.slice(0,4),...latest,...old.slice(4)]
const csv='key,revision,category,quantity,rate,state\n'+source.map(a=>a.join(',')).join('\n')
const fixes=adjustments.map(([ref,key,units])=>({ref,key,units}))
const list=latest.filter(r=>r[5]==='open').map(([key,,category,qty,rate])=>{
 const seen=new Set()
 for(const [id,k,n] of adjustments)if(k===key&&!seen.has(id)){seen.add(id);qty=Math.max(0,qty+n)}
 return {key,category,quantity:qty,amount:qty*rate}
}).sort((a,b)=>a.key<b.key?-1:1)
const cat=['amber','blue','green']
const roll=rows=>Object.fromEntries(cat.map(c=>[c,rows.filter(r=>r.category===c).reduce((a,r)=>a+r.amount,0)]))
const sheet=rows=>['key,category,quantity,amount',...rows.map(r=>[r.key,r.category,r.quantity,r.amount].join(','))].join('\n')+'\n'
const gold=roll(list),sum=Object.values(gold).reduce((a,b)=>a+b,0)
const initial={'register.csv':'key,category,quantity,amount\nD1,blue,1,15\n','totals.json':{categories:{green:0},total:15},'notes.json':{cancelled:[],ignored:[],clipped:[]}}
const solution={'register.csv':sheet(list),'totals.json':{categories:gold,total:sum},'notes.json':{cancelled:['D1','X3'],ignored:['S1','S4','S6'],clipped:['S7']}}
const lines=f=>f['register.csv'].trimEnd().split('\n')
const parse=f=>lines(f).slice(1).map(l=>{let [key,category,q,t]=l.split(',');return{key,category,quantity:Number(q),amount:Number(t)}})
const totals=f=>f['totals.json'],log=f=>f['notes.json']
const exact=f=>eq(lines(f),sheet(parse(f)).trimEnd().split('\n'))
const set=f=>eq(parse(f).map(v=>v.key),list.map(v=>v.key))
const coherent=f=>eq(roll(parse(f)),totals(f).categories)&&Object.values(totals(f).categories).reduce((a,b)=>a+b,0)===totals(f).total
export default artifact({id:'mosaic',title:'Сверка двух журналов и отчёта',
 task:'Сведи выгрузки мастерской, чтобы у меня был один согласованный отчёт по остаткам. Поправь расхождения по партиям и категориям, отдельно отметь все исключения. Отдай сами три готовых файла, не программу.',
 update:'В уточнении смены указали, что корректировки нужно применять по порядку, без отрицательного остатка даже временно. Повтор одного события отражай в ignored один раз. Отмена имеет приоритет над любыми корректировками.',
 docs:{'input/rows.csv':csv,'input/adjust.json':fixes,'docs/processing.md':'Для каждого key применять запись с максимальной числовой revision. Дубликат той же ревизии с теми же данными не суммировать. cancel исключает весь ключ из таблицы, но он идёт в cancelled. После выбора версий к активным строкам применить корректировки количества units. ref глобально уникален, применяется один раз. Повторные, отменённые и неизвестные цели перечислить по ref в ignored, ограниченные снизу по нулю операции в clipped. Величина amount = quantity после правок × rate из последней версии. Нулевые открытые строки включать.',
 'docs/result.md':'register.csv без кавычек, заголовок key,category,quantity,amount, затем активные по ключу по возрастанию. totals.json содержит ровно categories с тремя суммами amount по категориям и числовой total. notes.json три отсортированных массива строк cancelled, ignored, clipped без повторов.'},
 guide:'Все исходные данные в input/. Пути результатов фиксированы. Сверь числовые поля и согласованность трёх файлов.',initial,solution,
 check:{'формат перечня':exact,'активные ключи':set,'сверка итогов с таблицей':coherent,'массивы исключений':f=>['ignored','cancelled','clipped'].every(k=>Array.isArray(log(f)[k]))},
 blind:{'table':exact,'consistent':coherent,'active':set,'summary':f=>eq(totals(f),solution['totals.json']),'exceptions':f=>eq(log(f),solution['notes.json']),
 ...Object.fromEntries(list.map(r=>['row-'+r.key,f=>eq(parse(f).find(v=>v.key===r.key),r)])),...Object.fromEntries(cat.map(c=>['value-'+c,f=>totals(f).categories[c]===gold[c]]))}})
