// An independent layout audit. Never expose the witness to the visual judge.
import {execFileSync} from 'node:child_process'
import {join,dirname} from 'node:path'
import fs from 'node:fs'
import {fileURLToPath} from 'node:url'
import {createHash} from 'node:crypto'
import assert from 'node:assert/strict'
const home=join(dirname(fileURLToPath(import.meta.url)),'..')
export function audit(path,tool=join(process.env.PROOFLOOP_BIN||join(home,'build/bin'),'pixels')){
 const {metrics,shot,out}=JSON.parse(fs.readFileSync(path+'.frame.json'))
 const png=fs.readFileSync(path+'.png')
 assert.equal(createHash('sha256').update(png).digest('hex'),shot.sha)
 assert.equal(shot.w,png.readUInt32BE(16));assert.equal(shot.h,png.readUInt32BE(20))
 const violations=[],seen=[]
 const {nodes,density}=metrics
 const all=nodes.filter(n=>n.shown.every((x,j)=>Math.abs(x-n.rect[j])<2))
 const scrollers=out.filter(e=>e.scroll).map(e=>e.box)
 const partial=nodes.filter(n=>!all.includes(n)&&(n.tap||n.text))
 for(const v of partial){
   const [l,t,r,b]=v.shown
   const vertical=scrollers.some(([x,y,a,z])=>l>=x&&r<=a&&t>=y&&b<=z&&(Math.abs(t-y)<2||Math.abs(b-z)<2)&&l===v.rect[0]&&r===v.rect[2])
   if(!vertical)violations.push(['parent-clip',v.id||v.text||'?'])
 }
 // A scroll may move the accessibility tree without causing a new layout.
 // Reject stale view metrics independently of whether glyph tests would pass.
 for (const e of out.filter(e=>e.tap||e.edit)) {
   if(!nodes.some(n=>n.tap&&n.id===e.id&&n.shown.every((x,j)=>Math.abs(x-e.box[j])<2)))
     violations.push(['coordinate-mismatch',e.id])
 }
 const taps=all.filter(n=>n.tap)
 const labels=all.filter(n=>n.text&&n.fg!==undefined)
 const name=v=>v.id||v.text||'?'
 for(const e of all){
  if(e.brokenWord&&e.tap)violations.push(['broken-word',name(e)])
  if(e.ellipsis)violations.push(['truncated',name(e)])
  if(e.cropped)violations.push(['content-height',name(e)])
  let [l,t,r,b]=e.rect
  if(e.tap&&(Math.min(r-l,b-t)+0.5)/density<48)violations.push(['hitbox',name(e)])
  if(l<0||t<0||r>shot.w||b>shot.h||r<=l||b<=t)violations.push(['outside',name(e)])
 }
 for(const group of [taps,labels])for(let i=0;i<group.length;i++)for(let v of group.slice(i+1)){
   const a=group[i].rect,b=v.rect
   if(Math.min(a[2],b[2])-Math.max(a[0],b[0])>1&&Math.min(a[3],b[3])-Math.max(a[1],b[1])>1)
    violations.push(['overlap',name(group[i]),name(v)])
 }
 const samples=execFileSync(tool,[path+'.png'],{encoding:'utf8',input:labels.map(n=>[...n.rect,n.fg].join(' ')).join('\n')+'\n'}).trim().split('\n')
 assert.equal(samples.length,labels.length)
 for(let i=0;i<samples.length;i++){
   const [ink,fg,bg,ratio]=samples[i].split(' ').map(Number)
   const element=name(labels[i])
   if(ink<5)violations.push(['missing-glyphs',element])
   if(!(ratio>=4.5))violations.push(['contrast',element])
   seen.push({element,ink,ratio,fg,bg})
 }
 if(!taps.length||!labels.length)violations.push(['empty'])
 for(let v of taps){
  if(!out.some(e=>e.id===v.id&&(e.tap||e.edit)))violations.push(['inaccessible',v.id])
 }
 return {violations,samples:seen.length,details:seen,minContrast:Math.min(...seen.map(v=>v.ratio)),taps:taps.length,pass:!violations.length,partiallyScrolled:nodes.length-all.length}
}
