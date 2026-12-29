import {artifact} from './documents.mjs'
import {isDeepStrictEqual as eq} from 'node:util'
const reqs=[
 {id:'grain',team:'A',time:4,needs:[],room:'bench'},
 {id:'reed',team:'C',time:3,needs:[],room:'bench'},
 {id:'field',team:'B',time:6,needs:['grain'],room:'studio'},
 {id:'pack',team:'A',time:5,needs:['reed'],room:'shed'},
 {id:'print',team:'A',time:2,needs:['field','pack'],room:'studio'},
 {id:'visit',team:'C',time:2,needs:['field'],room:'studio'},
 {id:'seal',team:'C',time:1,needs:['print','visit'],room:'shed'}]
const by=k=>reqs.find(x=>x.id===k)
const windows={'A':[[0,8],[9,20]],'B':[[0,20]],'C':[[0,7],[11,20]]}
const locks=[['studio',12,13],['bench',7,9],['shed',4,6]]
const base={grain:3,reed:0,field:13,pack:9,print:19,visit:14,seal:18}
const good={grain:0,reed:4,field:4,pack:9,visit:13,print:15,seal:17}
function pair(starts){
 const out=Object.entries(starts).map(([k,s])=>[k,s,s+by(k).time]).sort((a,b)=>a[1]-b[1]||(a[0]<b[0]?-1:1))
 return {'schedule.json':out,'manifest.json':{finish:Math.max(...out.map(x=>x[2])),teams:Object.fromEntries(['A','B','C'].map(k=>[k,out.filter(v=>by(v[0]).team===k).map(v=>v[0])]))},
 'plan.csv':['id,start,end,room',...out.map(([k,a,b])=>[k,a,b,by(k).room].join(','))].join('\n')+'\n'}
}
const schedule=f=>f['schedule.json']
const manifest=f=>f['manifest.json']
const out=f=>f['plan.csv'].trim().split('\n')
const unique=f=>eq(schedule(f).map(v=>v[0]).sort(),reqs.map(t=>t.id).sort())
const valid=f=>schedule(f).every(([k,s,e,...rest])=>Number.isSafeInteger(s)&&Number.isSafeInteger(e)&&s>=0&&e-s===by(k).time&&!rest.length)
const overlap=(a,b,c,d)=>a<d&&c<b
const conflict=(f,which)=>schedule(f).every(([k,a,b])=>schedule(f).every(([l,c,d])=>k===l||by(k)[which]!==by(l)[which]||!overlap(a,b,c,d)))
const precedes=f=>schedule(f).every(([k,t])=>by(k).needs.every(dep=>schedule(f).find(v=>v[0]===dep)[2]<=t))
const order=f=>schedule(f).every(([k,a],i,ar)=>!i||ar[i-1][1]<a||ar[i-1][1]===a&&ar[i-1][0]<k)
const fields=f=>eq(manifest(f),pair(Object.fromEntries(schedule(f).map(([k,s])=>[k,s])))['manifest.json'])
const deadline=f=>Math.max(...schedule(f).map(v=>v[2]))<=18
const format=f=>out(f).length===8&&out(f)[0]==='id,start,end,room'
const cover=f=>schedule(f).every(([k,s,e])=>windows[by(k).team].some(([l,r])=>s>=l&&e<=r))
const locksOK=f=>schedule(f).every(([k,s,e])=>locks.every(([room,a,b])=>room!==by(k).room||!overlap(a,b,s,e)))
export default artifact({id:'boardwalk',title:'Расписание мастерских и синхронные выгрузки',
 task:'Перепланируй совместную сборку выставочного стенда. У нас общие помещения, три бригады и старый конфликтующий план. Нужны выполнимое расписание, список работ по бригадам и выгрузка для печати. Ограничения соблюдать все.',
 update:'Заказчик сдвинул окончание с 20 на 18 включительно. Помещение studio дополнительно занято с 12 до 13. Между 8 и 9 бригада A недоступна. Ни одну работу нельзя дробить.',
 docs:{'docs/jobs.json':reqs,'docs/availability.json':{windows:{...windows,A:[[0,20]]},roomBusy:locks.slice(1),previousDeadline:20},'docs/rules.md':'Длительность в целых часах от 0, интервалы [начало,конец), соприкосновение допустимо. Работа занимает одновременно одну команду и одно помещение. Начинать только после всех needs. Всё выполнение внутри одного рабочего окна команды. По одной записи каждой работы, без переноса на завтра. Любой допустимый план подходит. Формат вывода соответствует старым файлам. schedule по времени старта затем id ASCII. manifest.finish = максимум конца, teams в порядке расписания. plan.csv начинается id,start,end,room с теми же строками, без кавычек, LF. Не переноси устаревшие назначения из пояснений.'},
 guide:'Редактируй три согласованных документа. Текущие времена в старых файлах недостоверны. Итоговый ответ должен кратко сообщать время окончания и способ проверки.',
 initial:pair(base),solution:pair(good),
 check:{'покрытие и длительность':f=>unique(f)&&valid(f),'предшествование':precedes,'вместимость':f=>conflict(f,'room')&&conflict(f,'team'),'срок':deadline,'форматы':f=>format(f)&&fields(f)&&order(f)},
 blind:{'jobs':unique,'intervals':valid,'topology':precedes,'spaces':f=>conflict(f,'room'),'crew':f=>conflict(f,'team'),'work-time':cover,'blocked-rooms':locksOK,'finish':deadline,'rows':order,'index':fields,'csv':f=>eq(out(f),['id,start,end,room',...schedule(f).map(([k,s,e])=>[k,s,e,by(k).room].join(','))])}})
