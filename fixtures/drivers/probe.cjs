const fs=require("node:fs");
(async()=>{
 const items=JSON.parse(fs.readFileSync(0,'utf8'))
 const out=[]
 for(const item of items){const {simulate}=await import('./src/main.mjs');out.push(await simulate(item))}
 console.log("Q4RESULT "+JSON.stringify(out))
})().catch(e=>{console.error(e.message,e.stack);process.exitCode=1})
