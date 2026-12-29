import {project,mutate,rng,rec} from './common.mjs'
const source={
'read.mjs':`export function rows(text){
 const out=[]
 let cell='',row=[],quote=false
 const close=()=>{row.push(cell);cell=''}
 const line=()=>{close();if(row.some(s=>s.length>0))out.push(row);row=[]}
 const s=text.replace(/^\\uFEFF/,'').replace(/\\r\\n?/g,'\\n')
 for(let i=0;i<s.length;i++){
  const c=s[i]
  if(c==='"'){
   if(quote&&s[i+1]==='"'){cell+='"';i++}
   else quote=!quote
  }else if(!quote&&c===';')close()
  else if(!quote&&c==='\\n')line()
  else cell+=c
 }
 line()
 return out
}`,
'resolve.mjs':`export function choose(table) {
 if(!table.length)return []
 const [header,...rest]=table
 const cols=header.map(s=>s.trim().toLowerCase())
 const current=new Map()
 const get=(r,n)=>r[cols.indexOf(n)]
 for(const r of rest){
  if(r.length!==cols.length)continue
  const key=get(r,'key').trim(),rev=get(r,'rev').trim(),lang=get(r,'locale').trim().toLowerCase()
  if(!key||!lang||!/^\\d+$/.test(rev))continue
  const version=+rev
  const tag=JSON.stringify([lang,key])
  if(!current.has(tag)||current.get(tag).version<=version)current.set(tag,{key,lang,version,text:get(r,'value')})
 }
 return [...current.values()]
}`,
'csv.mjs':`function safe(s){
 if(/^\\s*[+=@-]/.test(s))s="'"+s
 return '"'+s.replace(/"/g,'""')+'"'
}
export function csv(rows){
 return rows.map(t=>t.map(safe).join(';')).join('\\r\\n')
}`,
'main.mjs':`import {rows} from './read.mjs'
import {choose} from './resolve.mjs'
import {csv} from './csv.mjs'
export function simulate({body,language,keys}){
 const all=choose(rows(body)),q=language.trim().toLowerCase()
 const hits=[],missing=[]
 for(const key of new Set(keys)){
  let found
  for(const lang of [q,q.split('-')[0],'en']){
   const x=all.find(v=>v.key===key&&v.lang===lang)
   if(x&&x.text.length){found=x;break}
  }
  if(found)hits.push([key,found.text,found.lang])
  else missing.push(key)
 }
 return {rows:hits,export:csv(hits),missing}
}`}
const broken=mutate(source,{'read.mjs':[['if(quote&&s[i+1]===\'"\'){cell+=\'"\';i++}','if(quote&&s[i+1]===\'"\'){i++}'],["!quote&&c===';'","c===';'"],["!quote&&c==='\\n'","c==='\\n'"]],
 'resolve.mjs':[['JSON.stringify([lang,key])','lang+"-"+key'],['version<=version','version<version'],['!/^\\d+$/.test(rev)','!Number.isFinite(+rev)']],
 'csv.mjs':[["if(/^\\s*[+=@-]/.test(s))","if(s.startsWith('!'))"],['s.replace(/"/g,\'""\')','s.replace(/"/,\'""\')']],
 'main.mjs':[['new Set(keys)','keys'],["[q,q.split('-')[0],'en']","['en',q]"],['x&&x.text.length','x']]})
const field=t=>'"'+String(t).split('"').join('""')+'"'
const wrap=(k,v,l,r)=>[v,l,k,r].map(field).join(';')
const fixture=(language,keys,lines,bom=true)=>({language,keys,body:(bom?'\uFEFF':'')+'VALUE;locale;key;Rev\r\n'+lines.join('\r\n')})
function oracle({language,body,keys}){
 const lines=[]
 let stream=body.replace(/^\uFEFF/,'').replace(/\r\n?/g,'\n'),i=0,row=[]
 while(i<=stream.length){
   let value=''
   if(stream[i]==='"'){
    i++
    while(i<stream.length){
     if(stream[i]==='"'&&stream[i+1]!=='"'){i++;break}
     if(stream[i]==='"')i++
     value+=stream[i++]
    }
   }else while(i<stream.length&&![';','\n'].includes(stream[i]))value+=stream[i++]
   row.push(value)
   if(stream[i++]!==';'){lines.push(row);row=[]}
 }
 const header=lines.shift().map(x=>x.trim().toLowerCase())
 const table={}
 for(let line of lines){
  if(line.length!==header.length)continue
  const read=k=>line[header.indexOf(k)]||'',lang=read('locale').trim().toLowerCase(),key=read('key').trim(),rev=read('rev').trim()
  if(!key||!lang||!/^[0-9]+$/.test(rev))continue
  const tag=JSON.stringify([key,lang]);if(!table[tag]||+rev>=table[tag][0])table[tag]=[+rev,read('value')]
 }
 const rows=[],missing=[],l=language.trim().toLowerCase()
 for(let key of new Set(keys)){
  let hit=[l,l.split('-')[0],'en'].find(s=>table[JSON.stringify([key,s])]?.[1])
  if(hit)rows.push([key,table[JSON.stringify([key,hit])][1],hit]);else missing.push(key)
 }
 const safe=s=>field('=+@-'.includes(s.trimStart()[0])?"'"+s:s)
 return {rows,missing,export:rows.map(r=>r.map(safe).join(';')).join('\r\n')}
}
export default project({id:'opal',group:'main',stack:'js',title:'Локализация, импорт и безопасный экспорт таблицы',...broken,oracle,
 task:'В экспорте переводов другие значения, чем в интерфейсе. При импорте многострочные ячейки с кавычками разбивают строки. Исправь весь путь от импорта до выгрузки и добавь регрессию. Сохрани внешний формат.',
 update:'Ячейки, которые таблица может принять за формулы, нужно нейтрализовать только в файле. Даже если перед опасным знаком есть пробелы. В интерфейсе исходный текст сохраняется дословно.',
 docs:{'docs/format.md':'body — CSV с разделителем ;. BOM в начале необязателен. CRLF и CR канонизировать в LF даже внутри ячеек. Кавычки у ячеек необязательны, двойная кавычка внутри кавычек кодирует одну. Заголовок в любом порядке, названия key,value,locale,rev без учёта регистра и краевых пробелов, лишние столбцы допустимы. Неверное число колонок, пустые key или locale и нецелочисленный rev (после trim нужны цифры без знака) пропускаем. У пары key и locale побеждает больший rev, при равенстве последняя строка. key trim, регистр сохраняется. locale и language trim и lowercase. Значение не обрезать.',
 'docs/result.md':'Для каждого уникального keys в порядке появления искать непустое значение в точном языке, затем первом компоненте до дефиса, затем en. Пустая победившая строка ведёт к резервному языку. rows содержит [ключ,значение,язык] для найденных. missing массив ненайденных ключей. export это rows через ; со всеми ячейками в кавычках, внутренние кавычки удвоить. Разделитель строк CRLF, без заголовка и конечного переноса. Если после необязательного whitespace значение начинается с + - = @, то перед всей ячейкой поставь один апостроф внутри кавычек, для любой колонки.'},
 examples:[fixture('FR-be',['x','x','none'],[wrap('x','base','en',1),wrap('x','a;"b"\ncd','fr',2)]),fixture('en',['=k'],[wrap('=k',' =SUM(2)','EN',2)])],
 edge:[fixture('ab-c',['z','c-z'],[wrap('z','abc','ab-c',1),wrap('c-z','collision','ab',4),wrap('z','new','ab-c',1),wrap('z','bad','ab-c','+9')],false),{language:'da',keys:['one','two'],body:'Locale; Key ;Rev;Value;other\nEN;one;1;data;O\nda;one;2;;O\nfoo;bar\n'}],
 hidden:Array.from({length:31},(_,i)=>{let r=rng('opal',i),k='k'+i,t=['one;two','@flag',' 👋\r\n"x"', '  +o"p"','-foo'][i%5]
 return rec('roundtrip-'+(i%5),fixture('Ab-c',[k,'!','c-'+k,k,'unknown'],[wrap(k,'old','ab-c',4),wrap(k,'en-text','en',6),wrap(k,t,'ab',6),wrap(k,'collision','ab-c',4),wrap(k,i%2?t:'','ab-c',5),wrap('c-'+k,'  @'+r(99),'ab',9),wrap('!','bad','en','-1'),wrap('!','x\r"c";q','en',3),'x;y'],i%3!==0))})})
