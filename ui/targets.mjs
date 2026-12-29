import assert from "node:assert/strict"
const center=([x,y,a,b])=>[Math.floor((x+a)/2),Math.floor((y+b)/2)]
export function plan(frame,v){
 assert(v&&typeof v==='object'&&Object.keys(v).every(k=>['op','n','text'].includes(k)),'unexpected key')
 if(v.op==='closeKeyboard'){assert(frame.out.some(e=>e.focused));return ['keyevent','111']}
 assert(Number.isInteger(v.n)&&v.n>0);const e=frame.out[v.n-1]
 assert(e&&e.box[0]>=0&&e.box[1]>=0&&e.box[2]<=frame.shot.w&&e.box[3]<=frame.shot.h,'offscreen')
 if(v.op==='tap'){assert(e.tap||e.edit,'target unavailable');return ['tap',...center(e.box).map(String)]}
 if(v.op==='type'){assert(e.edit&&e.focused&&typeof v.text==='string'&&/^[a-zA-Z0-9]{1,48}$/.test(v.text),'type refused');return ['text',v.text]}
 if(v.op==='down'||v.op==='up'){
  assert(e.scroll);const [x0,y0,x1,y1]=e.box,x=Math.floor((x1+x0)/2),dy=Math.round((y1-y0)*0.20)
  let a=y0+dy,b=y1-dy;assert(b>a);if(v.op==='up')[a,b]=[b,a]
  return ['swipe',String(x),String(b),String(x),String(a),'420']
 }
 throw Error('unavailable operation')
}
