import {execute,suite} from '../src/check.mjs'
import assert from 'node:assert/strict'
const stacks=[
 ['swift',{'src/First.swift':'func inc(_ n:Int) -> Int { n + 1 }','src/Logic.swift':'func simulate(_ xs:[String])->[String] { xs.map {String(inc(Int($0)!))} }'},[["1","7"],["-1"]],[["2","8"],["0"]]],
 ['kt',{'src/Math.kt':'fun plus(x:Int)=x+1','src/Logic.kt':'fun simulate(xs:List<String>):List<String> = xs.map{ plus(it.toInt()).toString() }'},[["1","7"],["-1"]],[["2","8"],["0"]]],
 ['js',{'src/math.mjs':'export const plus=x=>x+1','src/main.mjs':"import {plus} from './math.mjs';export const simulate=xs=>xs.map(plus)"},[[1,7],[-1]],[[2,8],[0]]],
 ['rn',{'src/title.ts':'export const title="ok"','src/App.tsx':"import React from 'react';import {Text,Pressable} from 'react-native';import {title} from './title';export default function App({onEvent}:{onEvent:(v:string)=>void}){return <Pressable testID='go' onPress={()=>onEvent(title)}><Text testID='label'>{title}</Text></Pressable>}"},[{init:{},ops:[['press','go']]}],[[{text:{label:'ok'},enabled:['go'],events:[]},{text:{label:'ok'},enabled:['go'],events:['ok']}]]]
]
for(let [s,f,x,y] of stacks){if(process.argv[2]&&process.argv[2]!==s)continue;
 const r=await execute(s,f,x)
 try{assert.deepEqual(r.out,y); console.log(s,'pass',r.ms)}
 catch{console.log(s,'FAIL',r.stage,(r.error||JSON.stringify(r.out)||'').slice(0,320));process.exitCode=1}
}
for(let [path,source] of [['../outside.mjs',''],['src/bad.mjs',"import fs from 'node:fs'"],['src/main.mjs','process.exit(0)']]){
 const r=await execute('js',{[path]:source},[1]);assert.equal(r.stage,'scope');assert.equal(r.ok,false)
}
console.log('scope checks pass')
