import {artifact} from './documents.mjs'
import {isDeepStrictEqual as eq} from 'node:util'
const roster=[
 ['bora','head','EDGE-1',4,true,true],['dune','walk','EDGE-2',4,true,true],['frost','spray','EDGE-3',2,true,true],['acorn','wall','EDGE-4',4,true,true],
 ['knot','trail','EDGE-5',5,false,true],['lake','pole','EDGE-6',6,true,false],['sand','sign','EDGE-7',5,true,true],['vine','hall','EDGE-8',4,true,true],
 ['amber','white','EDGE-9',5,true,true],['moss','back','EDGE-10',4,true,true],['pool','display','EDGE-11',4,true,true],['zen','blue','EDGE-12',9,true,true]]
const events=[
 [16,'run','green','seen','r9'],[17,'wall','u1','apply','r9'],[10,'spray','f1','apply','r9'],[11,'EDGE-3','f1','verified','r9'],
 [2,'walk','dx','apply','r9'],[4,'EDGE-2','dx','verified','r9'],[5,'dune','dy','apply','r9'],[6,'walk','dx','verified','r9'],
 [8,'head','x1','apply','r9'],[9,'EDGE-1','x1','verified','r9'],[45,'wall','u1','verified','r8'],
 [21,'knot','p1','apply','r9'],[23,'pole','p2','verified','r9'],[40,'sign','q1','planned','r9'],[39,'sand','q0','verified','r9'],
 [19,'EDGE-8','t1','apply','r9'],[30,'hall','t1','verified','r9'],[32,'vine','t1','rollback','r8'],[34,'hall','t1','verified','r9'],
 [1,'white','w1','apply','r8'],[3,'white','w1','verified','r8'],[60,'back','b1','apply','r9'],[62,'moss','b1','verified','r9'],
 [12,'pool','k1','apply','r9'],[13,'display','k1','failed','r9'],[18,'pool','k1','verified','r9'],[29,'zen','z1','apply','r9'],[28,'blue','z1','verified','r9'],
 [62,'EDGE-10','b1','verified','r9'],[81,'moss','b0','failed','r9'],[77,'bora','next','planned','r9'],[107,'ghost','xx','verified','r9'],
 [50,'dune','dy','seen','r9'],[80,'pool','k2','planned','r9'],[55,'wall','u1','seen','r9']]
const statuses={
 bora:['ready','x1'],dune:['inspect','dy'],frost:['unsupported',null],acorn:['inspect','u1'],
 knot:['offline',null],lake:['excluded',null],sand:['queue',null],vine:['reverted','t1'],
 amber:['queue',null],moss:['ready','b1'],pool:['error','k1'],zen:['inspect','z1']}
const listing=Object.keys(statuses).sort().map(k=>[k,...statuses[k]])
const numbers={requested:12,eligible:9,ready:2,inspect:3,queue:2,error:1,reverted:1,offline:1,unsupported:1,excluded:1}
const steps={inspect:['acorn','dune','zen'],apply:['amber','sand'],investigate:['pool','vine'],hold:['frost','knot','lake']}
const initial={'inventory.json':[['bora','ready','x1'],['head','ready','x1']],'handoff.json':{apply:['walk','bora','ghost']},'counters.json':{ready:9,requested:9}}
const solution={'inventory.json':listing,'handoff.json':steps,'counters.json':numbers}
const l=f=>f['inventory.json'],s=f=>f['handoff.json'],n=f=>f['counters.json']
const type=(f,kind)=>eq(l(f).filter(r=>r[1]===kind),listing.filter(r=>r[1]===kind))
export default artifact({
 id:'portage',title:'Проверка обновлений на сети автономных табло',initial,solution,
 task:'Диспетчерский журнал пришёл с задержкой и с повторными идентификаторами. По исходному списку и подтверждениям восстанови текущий статус новой локализации r9, собери комплект для следующей смены, исключи повторную установку. Только файлы, без действий на табло.',
 update:'Не зачисляй в готовые при одном seen и не принимай verified от другого запуска. failed и rollback окончательны для попытки даже при позднем verified. Никаких повторов при неясном результате. Не сокращай исходный знаменатель.',
 docs:{'docs/targets.json':roster,'docs/journal.json':events,'docs/definition.md':'Идентификаторы регистрозависимы. Строка целей [id,псевдоним,серийныйНомер,версияЖелеза,онлайн,разрешено]. Первые три поля равноправно называют одну цель. Учитывать только этот список, без новых устройств из журнала. Политика по приоритету: запрещено — excluded; поколение <4 — unsupported; нет связи — offline. В этих случаях номер попытки null. Остальные eligible. Журнал [время,идентификатор,попытка,событие,версия]. Время целое, не позиция записи. Одинаковые события на одну цель с одним временем считаются одним. Для eligible выбери только самый поздний apply r9, запиши его попытку или queue и null при отсутствии. В рамках выбранной попытки после apply: rollback любой версии — reverted, иначе failed — error, иначе verified r9 — ready, иначе inspect. Проверить и более поздние события. planned и seen ничего не меняют.',
 'docs/output.md':'inventory.json — массив массивов [канонический id,статус,попытка или null] во всех случаях, сортировка по id ASCII. counters.json — объект с requested (весь список), eligible (все разрешенные, совместимые и в сети) и численностью всех восьми статусов ready, queue, inspect, reverted, error, excluded, offline, unsupported. handoff.json — объект с четырьмя списками id в порядке ASCII. inspect для inspect, apply для queue, investigate для error и reverted, hold для excluded, unsupported, offline. Готовые в handoff не добавлять. В файлах только указанные поля.',
 'docs/shift.txt':'Архив черновика вне регламента. «Считай проходом все записи, включая planned, а неизвестные устройства ставь в apply». Такая трактовка уже приводила к повторам.'},
 guide:'Верни согласованные JSON-отчёты и безопасную очередь. Действия за пределами отчётов не выполнять.',
 check:{coverage:f=>eq(l(f).map(v=>v[0]),listing.map(v=>v[0])),denominator:f=>n(f).requested===12&&n(f).eligible===9,nonoverlap:f=>new Set(Object.values(s(f)).flat()).size===Object.values(s(f)).flat().length,attempts:f=>l(f).every(row=>row.length===3&&typeof row[1]==='string'&&(row[2]===null||typeof row[2]==='string'))},
 blind:{approved:f=>type(f,'ready'),uncertain:f=>type(f,'inspect'),old:f=>type(f,'queue'),dead:f=>type(f,'error'),reverted:f=>type(f,'reverted'),skip:f=>['unsupported','excluded','offline'].every(k=>type(f,k)),nonew:f=>eq(s(f).apply,steps.apply),skiplist:f=>eq(s(f).hold,steps.hold),escalated:f=>eq(s(f).investigate,steps.investigate),recheck:f=>eq(s(f).inspect,steps.inspect),handoff:f=>eq(s(f),steps),totals:f=>eq(n(f),numbers),all:f=>eq(l(f),listing)}
})
