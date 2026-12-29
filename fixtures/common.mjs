import {hash} from '../src/stations.mjs'
import {isDeepStrictEqual as eq} from 'node:util'
export function random(seed){let n=seed>>>0;return range=>{n^=n<<13;n^=n>>>17;n^=n<<5;return (n>>>0)%range}}
export const rng=(id,n)=>random(parseInt(hash('no-real-data:q4:v2:'+id+'-'+n).slice(0,8),16))
export const scripts=(...lines)=>lines.map(s=>s.split(' / '))
export const rec=(name,x)=>({name,x})
export function project(d){
 const {id,stack,task,update,docs,initial,solution,examples,edge,hidden,oracle}=d
 if(!/^[a-z0-9-]+$/.test(id)||!['kt','swift','js','rn'].includes(stack))throw Error('case')
 const output=(x)=>JSON.parse(JSON.stringify(oracle(structuredClone(x))))
 const rows=(v,t)=>v.map((q,i)=>{const a=q?.x!==undefined?q:rec(t+i,q);return {...a,y:output(a.x)}})
 const visible=rows(examples,'sample-'),more=rows(edge,'regression-'),blind=rows(hidden,'sealed-')
 const used=new Set([...visible,...more].map(v=>hash(v.x)))
 if(blind.some(t=>used.has(hash(t.x)))||new Set(blind.map(t=>hash(t.x))).size!==blind.length)throw Error(id+' duplicate hidden input')
 const editable=Object.keys(initial).sort()
 if(editable.length<3||!eq(editable,Object.keys(solution).sort()))throw Error(id+' scope')
 const testdata=visible.map(({x,y})=>JSON.stringify({input:x,expected:y})).join('\n')
 const intro={js:"Node.js 24. ESM. Вход src/main.mjs, экспорт simulate(input). Каждый вызов независим. Библиотеки не добавлять.",swift:"Swift 6. Приложение собрано как модуль, точка входа func simulate(_ lines:[String]) -> [String]. Все запросы приходят последовательно. Только Foundation.",kt:"Kotlin/JVM. Вход fun simulate(lines: List<String>): List<String>. Только стандартные функции, без внешнего I/O. Не добавлять пакет или main.",rn:"TypeScript strict, React Native и React 19. Компонент src/App.tsx с default export. Тест рендерит его и отправляет реальные обработчики. Импорты из react, react-native и соседних модулей."}[stack]
 const resources={...docs,'README.md':intro+'\n'+(d.readme||'')+'\nКонтракт и примеры лежат в docs/ и tests/. Сохрани существующие интерфейсы.','tests/examples.jsonl':testdata}
 const spec=hash({id,task,update,stack,initial,resources,visible,more})
 return {...d,editable,output,resources,visible,more,blind,spec}
}
export const asSrc=files=>Object.fromEntries(Object.entries(files).map(([k,v])=>['src/'+k,v.trim()+'\n']))
export const build=(correct,bad)=>({initial:asSrc({...correct,...bad}),solution:asSrc(correct)})
export function mutate(source,mods){let result={...source}
 for(let [f,edits] of Object.entries(mods))for(let [a,b] of edits){
  if(result[f].split(a).length!==2)throw Error(f+' faulty seed '+a)
  result[f]=result[f].replace(a,()=>b)
 }return {initial:asSrc(result),solution:asSrc(source)}}
