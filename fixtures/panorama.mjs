import {project,mutate,rng,rec} from './common.mjs'
const source={
'normalize.mjs':`
// A retry replaces a previous sample, including when a run is later invalidated.
export function latest(rows){
 const last=new Map()
 for(const r of rows){
  const key=JSON.stringify([r.model,r.mode,r.sample])
  const prior=last.get(key)
  if(!prior||prior.rev<=r.rev)last.set(key,r)
 }
 return [...last.values()].filter(r=>r.ok&&r.tokens===320&&Number.isFinite(r.ms)&&r.ms>0)
}`,
'statistics.mjs':`
export function median(samples) {
 const ordered=samples.map(r=>1000*r.tokens/r.ms).sort((a,b)=>a-b)
 const n=ordered.length
 return n?(ordered[Math.floor((n-1)/2)]+ordered[Math.floor(n/2)])/2:null
}
export function measures(rows){
 const pair=rows.filter(v=>v.mode==='pair')
 const one=rows.filter(v=>v.mode==='single')
 const speed=median(pair)
 const p=pair.filter(v=>one.some(z=>z.sample===v.sample))
 const a=one.filter(v=>p.some(z=>z.sample===v.sample))
 const gain=a.length>=2?100*(median(p)/median(a)-1):null
 return {speed,gain}
}`,
'format.mjs':`
export const fixed=x=>x===null?'—':x.toFixed(2)
export const percent=v=>v===null?'—':(v>0?'+':'')+fixed(v)+'%'
export const xml=s=>s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;')
export const cell=s=>s.replaceAll('|','\\\\|')
`,
'chart.mjs':`
import {fixed,xml,percent} from './format.mjs'
export function chart(rows){
 const max=rows[0]?.speed||1
 return '<svg height="'+(rows.length*32)+'">'+rows.map((r,i)=>
  '<g y="'+(32*i)+'"><text>'+xml(r.id)+' '+fixed(r.speed)+' '+percent(r.gain)+'</text><rect width="'+Math.round(240*r.speed/max)+'"/></g>').join('')+'</svg>'
}`,
'table.mjs':`
import {fixed,percent,cell} from './format.mjs'
export function table(rows){
 return ['| Model | tok/s | Gain |','|---|---:|---:|',...rows.map(r=>'| '+cell(r.id)+' | '+fixed(r.speed)+' | '+percent(r.gain)+' |')].join('\\n')
}`,
'main.mjs':`
import {latest} from './normalize.mjs'
import {measures} from './statistics.mjs'
import {table} from './table.mjs'
import {chart} from './chart.mjs'
export function simulate(payload){
 const data=latest(payload.samples)
 const groups=[...new Set(payload.active)].map(id=>({id,...measures(data.filter(x=>x.model===id))}))
 const rows=groups.filter(r=>r.speed!==null).sort((a,b)=>b.speed-a.speed||(a.id<b.id?-1:1))
 return {markdown:table(rows),svg:chart(rows)}
}`}
const broken=mutate(source,{
 'normalize.mjs':[['if(!prior||prior.rev<=r.rev)','if(r.ok&&(!prior||prior.rev<r.rev))'],['r.tokens===320','r.tokens>=320']],
 'statistics.mjs':[['.sort((a,b)=>a-b)','.sort()'],['(ordered[Math.floor((n-1)/2)]+ordered[Math.floor(n/2)])/2','ordered[Math.floor(n/2)]'],['a.length>=2?100*(median(p)/median(a)-1)','one.length?100*(speed/median(one)-1)']],
 'chart.mjs':[["rows.map((r,i)=>","rows.filter(r=>r.gain!==null).map((r,i)=>"],['Math.round(240*r.speed/max)','Math.round(240*Number(fixed(r.speed))/max)']],
 'format.mjs':[[".replaceAll('&','&amp;')",""],["s.replaceAll('|','\\\\|')","s"]],
 'main.mjs':[["[...new Set(payload.active)]","payload.active"],['b.speed-a.speed||(a.id<b.id?-1:1)','b.speed-a.speed']]
})
const sample=(model,mode,sample,ms,rev=1,ok=true,tokens=320)=>({model,mode,sample,ms,rev,ok,tokens})
const input=(active,rows)=>({active,samples:rows.map(x=>sample(...x))})
function oracle(p){
 let dict=[],rows=[]
 for(let q of p.samples){
  let i=dict.findIndex(x=>x.model===q.model&&x.mode===q.mode&&x.sample===q.sample)
  if(i<0)dict.push(q);else if(dict[i].rev<=q.rev)dict[i]=q
 }
 const med=z=>{let v=z.map(x=>320000/x.ms).sort((x,y)=>x-y),i=v.length>>1;return v.length%2?v[i]:(v[i-1]+v[i])/2}
 for(let id of new Set(p.active)){
  let ok=dict.filter(x=>x.model===id&&x.ok&&x.tokens===320&&Number.isFinite(x.ms)&&x.ms>0)
  let pair=ok.filter(x=>x.mode==='pair')
  if(!pair.length)continue
  let base=ok.filter(x=>x.mode==='single'&&pair.find(y=>y.sample===x.sample))
  let good=pair.filter(y=>base.find(x=>x.sample===y.sample))
  let val=med(pair),gain=base.length>1?100*(med(good)/med(base)-1):null
  rows.push({id,val,number:val.toFixed(2),pct:gain===null?'—':(gain>0?'+':'')+gain.toFixed(2)+'%'})
 }
 rows.sort((a,b)=>a.id<b.id?-1:1).sort((a,b)=>b.val-a.val)
 let markdown='| Model | tok/s | Gain |\n|---|---:|---:|',svg='<svg height="'+rows.length*32+'">'
 const esc={'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}
 rows.forEach(({id,val,number,pct},i)=>{
  markdown+='\n| '+id.split('|').join('\\|')+' | '+number+' | '+pct+' |'
  svg+='<g y="'+i*32+'"><text>'+id.replace(/[&<>"]/g,c=>esc[c])+' '+number+' '+pct+'</text><rect width="'+Math.round(240*val/rows[0].val)+'"/></g>'
 })
 return {markdown,svg:svg+'</svg>'}
}
const active=['Vega','A&B','L|1','K<3','Vega']
function series(i){
 const g=rng('dash',i),rows=[]
 for(let id of [...new Set(active),'archive'])for(let n=0;n<6;n++)for(let mode of ['pair','single']){
  if(g(6)===0)continue
  let ms=1000+g(55000)+i
  rows.push([id,mode,n,ms,1,true,320])
  if(g(3)===0)rows.push([id,mode,n,ms+g(500),1+g(2),!!g(2),g(2)?320:600])
 }
 return rec('multi-series',input(active,rows))
}
export default project({id:'panorama',title:'Расхождение SVG и публичной таблицы',stack:'js',group:'main',...broken,oracle,
 task:'Выпускаем статический отчёт. В таблице и на графике не совпадают модели, скорость и проценты. Иногда возвращаются отклонённые замеры. Устрани причину, а не правь готовую картинку. Выходной контракт нельзя сломать. Нужен тест.',
 update:'Сверка с одной машиной только при двух общих запросах. Если пары нет, процент скрыть, саму скорость оставить. Загрузки приходят повторно и имена моделей бывают со спецсимволами.',
 docs:{'docs/source.md':"Активны уникальные строки из active. samples — model, mode (single или pair), sample (целое), ms, tokens, rev и ok. Для каждого тройного ключа брать наибольшую ревизию, при равенстве последнюю, затем фильтровать ok=true, конечное ms>0 и ровно 320 токенов. Публиковать всё с валидной pair. Скорость — медиана 320000/ms по всем pair. Чётная выборка даёт среднее двух центральных.",
 'docs/view.md':"Прирост — 100*(медиана pair / медиана single - 1) на пересечении sample для каждого имени. Нет двух общих — длинное тире. Сортировать убывая по точной скорости, потом по id (строковое сравнение). Вывод в обоих форматах toFixed(2), положительный процент с плюсом. Максимум ширины 240 по точным скоростям с Math.round. Сохранить разметку и порядок атрибутов как в шаблонах. Экранировать в Markdown вертикальные черты обратным слешем. XML экранирует амперсанд, <, >, двойные кавычки."},
 examples:[input(['A'],[['A','pair',1,5000]]),input(['Q'],[['Q','pair',1,2000],['Q','pair',2,8000],['Q','single',1,2500],['Q','single',2,8800]])],
 edge:[input(['a','a'],[['a','pair',1,5000],['a','pair',1,3000,2,false]]),input(['A&B','L|1'],[['A&B','pair',1,1900],['L|1','pair',2,3500]]),input(['y','x'],[['y','pair',2,4000],['x','pair',1,4000]]),input(['a'],[['a','pair',1,5000],['a','pair',1,2400,1],['a','single',1,4000]])],
 hidden:Array.from({length:36},(_,i)=>series(i))})
