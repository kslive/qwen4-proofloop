// All geometry and labels are derived from the validated benchmark summary.
const ink='#10172e',paper='#ffeed5',blue='#064cb9',orange='#fc481b',ice='#9ecbff'
const escape=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
const text=(x,y,n,s,fill=ink,weight=700,anchor='start',extra='')=>`<text x="${x}" y="${y}" fill="${fill}" font-family="Arial, Helvetica, sans-serif" font-size="${n}" font-weight="${weight}" text-anchor="${anchor}" ${extra}>${escape(s)}</text>`
const tag=(x,y,s,color=ink,size=16,end='start')=>text(x,y,size,s,color,700,end,'letter-spacing="1.7"')
const rect=(x,y,w,h,fill,attr='')=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${fill}" ${attr}/>`
const path=(d,c,w=1,attr='')=>`<path d="${d}" fill="none" stroke="${c}" stroke-width="${w}" ${attr}/>`
const disc=(x,y,r,c)=>`<circle cx="${x}" cy="${y}" r="${r}" fill="${c}"/>`
const line=(x,y,w,c)=>path('M'+x+' '+y+'h'+w,c,1.3)
const series=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
const marks=(h,c)=>[24,1176].map(x=>[24,h-24].map(y=>path(`M${x-8} ${y}h16M${x} ${y-8}v16`,c,1.4)).join('')).join('')
const fig=(h,title,bg,stuff,accent)=>`<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="${h}" viewBox="0 0 1200 ${h}" role="img" aria-labelledby="heading">
<title id="heading">${escape(title)}</title>
<defs><pattern id="dots" width="7" height="7" patternUnits="userSpaceOnUse"><circle cx="2" cy="2" r="1.1" fill="${accent}" opacity=".24"/></pattern>
<pattern id="stripes" width="9" height="9" patternUnits="userSpaceOnUse" patternTransform="rotate(32)"><path d="M1 0 V9" stroke="${accent}" stroke-width="2" opacity=".3"/></pattern></defs>
${rect(0,0,1200,h,bg)}${stuff}${marks(h,accent)}
</svg>
`
const number=n=>n.toLocaleString('en-US')
function sprockets(y,c){
 return series(39,i=>rect(23+i*30,y,14,7,c,'rx="1.5"'))
}
function tape(x,y,check=true){
 const a=check?paper:orange
 return disc(x,y,19,a)+(check?path(`M${x-10} ${y}l7 7 14 -15`,blue,5):path(`M${x-6} ${y-6}l12 12m0 -12l-12 12`,ink,4))
}
export function quality({projects,primary}){
 const sets=[['swift','Swift'],['kt','Kotlin'],['rn','React Native'],['js','JavaScript'],['artifact','Artifacts']]
 const paired=primary.length/2
 const data=paired?primary:projects
 const measure=(rows,k)=>paired?rows.filter(v=>v.arm===k&&v.accepted).length:rows.reduce((s,v)=>s+v[k],0)
 const left=paired?'control':'initial',right=paired?'full':'reference'
 const h=583
 let art=rect(859,0,341,h,blue)+rect(859,0,341,h,'url(#dots)')
 art+=tag(52,52,'01    /    '+(paired?'PAIRED TRIALS':'FIXTURE CALIBRATION'),ice)
 art+=text(50,119,53,paired?'Tasks accepted':'Do the tests catch defects?',paper,900,'start','letter-spacing="-1.7"')
 art+=text(52,156,22,paired?'A pass requires every check on the frozen submission.':'Seeded projects and reference fixes, before any model runs.',ice,400)
 const total=paired?paired:measure(data,right)
 const label=paired?'MATCHED TASKS':'CHECKS RUN'
 const caption=paired?'of '+projects.length+' planned':'per version'
 art+=tag(902,57,label,paper)
 art+=text(896,149,91,number(total),paper,900,'start','letter-spacing="-4"')
 art+=text(903,185,24,caption,paper,400)
 art+=line(902,212,246,paper)
 art+=tag(52,214,paired?'FAMILY':'SUITE',ice)
 art+=tag(463,214,paired?'CONTROL':'SEEDED',ice,15,'end')
 art+=tag(625,214,paired?'PROOFLOOP':'REFERENCE',paper,15,'end')
 art+=tag(796,214,paired?'PAIRS':'HIDDEN',ice,15,'end')
 art+=line(52,232,744,'#5e6e8d')
 sets.forEach(([k,name],i)=>{
  const rows=data.filter(v=>v.stack===k)
  const n=paired?rows.length/2:measure(rows,right)
  const v=measure(rows,left),u=measure(rows,right),last=paired?n:measure(rows,'held'),y=271+i*58
  art+=text(53,y,25,name,paper,700)+text(461,y,26,n?v:'—',ice,700,'end')+text(624,y,27,n?u:'—',paper,800,'end')+text(795,y,25,last||'—',ice,400,'end')+line(52,y+18,744,'#3b4966')
 })
 const score=measure(data,right),other=measure(data,left)
 art+=tag(904,255,paired?'PROOFLOOP':'REFERENCE',paper,15)
 art+=text(901,313,53,score+' / '+total,paper,900)
 art+=rect(904,334,238,9,ink)+rect(904,334,238*score/total,9,orange)
 art+=tag(904,395,paired?'CONTROL':'SEEDED',paper,15)
 art+=text(901,452,53,other+' / '+total,paper,900)
 art+=rect(904,473,238,9,ink)+rect(904,473,238*other/total,9,orange)
 art+=series(11,i=>path(`M${905+i*21} 547 l14 -22`,paper,5))
 art+=text(52,554,17,paired?'Only completed pairs count here. Repeat trials are listed separately.':'These counts measure fixture sensitivity. Model quality is scored separately.',ice,400)
 return fig(h,paired?'Accepted tasks by stack on completed pairs':'Test calibration on seeded and reference projects',ink,art,paper)
}
export function recovery(d){
 const h=430,counts=d.compaction.reduce((s,v)=>s+v.pass,0),checks=d.compaction.reduce((s,v)=>s+v.checks,0)
 const trials=d.retrieval.filter(v=>v.version==='revised')
 const latest=trials.reduce((v,r)=>v.measured>r.measured?v:r,trials[0])
 const metric=Math.max(...d.compaction.map(v=>v.history))
 let art=rect(0,0,1200,95,ink)+sprockets(7,paper)+sprockets(81,paper)
 art+=tag(54,58,'02    /    CONTEXT RECOVERY',paper,20)
 art+=tag(1150,58,'QWEN4     +     SQLITE WAL',paper,17,'end')
 art+=text(49,174,55,number(metric),blue,900,'start','letter-spacing="-2"')
 art+=text(53,207,21,'tokens across the longest history',ink,500)
 art+=text(52,248,20,'Only selected context goes to the model.',ink,400)
 art+=text(52,279,20,'The journal retains the original events.',ink,400)
 art+=text(53,326,20,'State checks after load and recovery',ink)
 art+=text(52,385,49,counts+' / '+checks,blue,900)
 art+=series(6,i=>disc(283+i*33,367,11,orange)+disc(283+i*33,367,5,paper))
 art+=rect(543,95,657,335,blue)+rect(543,95,657,335,'url(#dots)')
 art+=tag(592,146,'FIND ONE RECORD AFTER A RESTART',paper)
 art+=text(590,211,52,number(latest.lines)+' rows',paper,900)
 art+=text(591,248,20,'The prompt contains the key. Its value is archived.',paper,400)
 art+=path('M591 274H1150',paper,1)
 art+=tape(614,316,false)+text(650,323,21,'First run repeated the lookup',paper)
 art+=tape(614,371,trials.every(v=>v.closed))+text(650,378,21,`Revised protocol    ${trials.filter(v=>v.closed).length} / ${trials.length} accepted`,paper)
 return fig(h,'History size, state checks and independent archive retrieval after restart',paper,art,ink)
}
export function workflow(){
 let h=316
 let art=rect(0,0,1200,h,paper)+rect(0,0,1200,85,'url(#dots)')
 art+=text(49,65,41,'How a change earns a pass',ink,900,'start','letter-spacing="-1"')
 art+=tag(1144,59,'C++20    /    LOCAL ONLY',blue,16,'end')
 art+=path('M0 148 H1072 C1188 148 1188 254 1072 254 H444 C372 254 372 148 444 148',orange,58)
 art+=sprockets(124,paper)+sprockets(164,paper)
 art+=path('M482 254h-35l12 -11m-12 11 12 11',ink,4)+path('M1050 254h-35l12 -11m-12 11 12 11',ink,4)
 art+=tag(747,261,'FAILED CHECK   /   REPAIR AND RETEST',ink,16,'middle')
 const labels=[['Scope','Pin the request'],['Plan','Explore risks'],['Edit','Apply one patch'],['Check','Build and test'],['Review','Fresh context'],['Freeze','Run the audit']]
 for(const [i,[name,caption]] of labels.entries()){
  const x=110+i*182
  art+=disc(x+4,152,34,ink)+disc(x,148,34,blue)+text(x,157,24,'0'+(i+1),paper,900,'middle')
  art+=text(x,211,24,name,ink,800,'middle')
  if(i<2)art+=text(x,247,17,caption,ink,400,'middle')
 }
 return fig(h,'A proposed completion still requires current checks and a fresh audit',paper,art,ink)
}

// The two paths are logical execution modes of the same model client.
export function contexts(data){
 const [solo,team]=data.rows
 const h=484
 const arrow=(x,y)=>path(`M${x-10} ${y-8}l10 8 -10 8`,paper,3)
 const cylinder=(x,y,r,c)=>{
   let body=disc(x+4,y+6,r,ink)+disc(x,y,r,c)+disc(x,y,r-7,ink)+disc(x,y,r-12,c)
   body+=series(6,i=>{
    const a=2*Math.PI*i/6
    return disc(x+Math.cos(a)*r*.59,y+Math.sin(a)*r*.59,r*.186,ink)
   })
   return body+disc(x,y,r*.2,ink)+disc(x,y,r*.115,paper)
 }
 const card=(x,y,n,s,fill=ink)=>rect(x+4,y+4,n,49,ink,'rx="7"')+
   rect(x,y,n,49,fill,'rx="7" stroke="'+ink+'" stroke-width="2"')+
   text(x+n/2,y+32,21,s,fill===ink?paper:ink,750,'middle')
 const title='One model, two ways to work'
 let art=rect(0,0,1200,95,ink)+rect(725,0,475,95,'url(#dots)')
 art+=text(48,65,46,title,paper,900,'start','letter-spacing="-1"')
 art+=rect(923,28,224,39,orange,'rx="19"')+tag(1035,54,'FOLIO   /   PILOT',ink,16,'middle')
 art+=line(265,242,879,ink)+path('M960 122V405',ink,1.3)
 art+=path('M132 256H197Q221 256 221 232V192Q221 175 243 175H916',blue,14)
 art+=path('M130 259H196Q221 259 221 283V345H370Q392 345 392 324Q392 301 418 301H579Q600 301 600 324Q600 345 622 345H916',orange,14)
 art+=path('M370 345Q392 345 392 367Q392 389 418 389H579Q600 389 600 367Q600 345 622 345',orange,14)
 art+=series(2,i=>disc(917,175+170*i,13,ink)+arrow(922,175+170*i))
 art+=cylinder(128,257,75,orange)+tag(125,368,'QWEN4',ink,20,'middle')+text(126,393,18,'One endpoint',ink,400,'middle')
 art+=card(276,151,192,'Coordinator',ice)+card(657,151,200,'Final checks',paper)
 art+=tag(568,153,'SOLO',blue,16,'middle')
 art+=card(258,320,99,'Lead',ice)+card(422,277,154,'Rights',paper)+card(422,364,154,'Sound',paper)
 art+=card(633,320,102,'Edit',ice)+card(766,320,109,'Check',paper)
 art+=tag(746,286,'DELEGATED',ink,16,'middle')
 for(const [i,v] of [solo,team].entries()){
  const y=178+i*170
  art+=text(1056,y,48,`${v.passed} / ${v.total}`,blue,900,'middle')
  art+=text(1056,y+34,19,`${v.parentCalls+v.workerCalls} calls`,ink,700,'middle')
 }
 art+=rect(0,432,1200,52,blue)
 art+=text(50,465,20,'Two independent reviews, one editor. Both submissions face the same withheld checks.',paper,700)
 return fig(h,'Folio results using a single Qwen4 endpoint in both modes',paper,art,ice)
}

// The example project supplies the counts. No task score appears on this plate.
export function workspace(d){
 const h=536
 const card=(x,y,n,label,detail,fill)=>rect(x+6,y+6,363,85,ink)+rect(x,y,363,85,fill)
  +tag(x+20,y+35,n,blue,17)+text(x+69,y+36,26,label,ink,800)
  +text(x+69,y+65,19,detail,ink,400)
 let art=rect(0,0,1200,536,blue)
 art+=disc(254,300,222,'url(#dots)')+disc(254,300,168,ink)
 art+=disc(254,300,165,ink)+path('M92 300h324M254 138v324',ice,1,'opacity=".42"')
 for(const r of [62,105,147])art+=`<circle cx="254" cy="300" r="${r}" fill="none" stroke="${ice}" stroke-width="1" opacity=".38"/>`
 art+=series(60,i=>{
   const a=i/60*2*Math.PI,r=i%5?173:180
   return path(`M${254+Math.cos(a)*165} ${300+Math.sin(a)*165}L${254+Math.cos(a)*r} ${300+Math.sin(a)*r}`,paper,i%5?1:3)
 })
 art+=series(42,i=>{const a=i*2.39996,r=21*Math.sqrt(i+1)
  return disc(254+Math.cos(a)*r,300+Math.sin(a)*r,1+i%3*.55,i%7?paper:ice)})
 art+=disc(218,231,55,orange)+disc(201,215,44,ink)
 art+=`<g transform="translate(255 320) rotate(-32)">`
 art+=rect(-109,-14,44,28,paper)+rect(-85,-20,51,40,ice)+rect(-55,-35,148,70,paper)
 art+=rect(-55,-35,148,19,ice)+rect(61,-35,12,70,orange)+rect(92,-41,18,82,orange)+rect(-60,-35,10,70,blue)
 art+=series(4,i=>rect(5+i*8,-7,4,22,blue))+`</g>`
 art+=path('M181 434L262 333 334 437M258 333v116',paper,11)+disc(261,331,28,blue)+disc(261,331,17,orange)+disc(261,331,6,ink)
 art+=tag(50,53,'FIELD GUIDE     /     DAWN',ice,19)+text(49,101,43,'Bring a project',paper,900)
 art+=rect(492,0,708,536,ink)+rect(496,0,12,536,orange)+series(17,i=>rect(490,i*32+4,18,7,ink))
 art+=tag(550,54,'WORKSPACE  /  01',ice,17)+text(550,94,32,'From brief to verified files',paper,800)
 const inputs=d.inputs.length,outputs=Object.keys(d.outputs).length
 art+=path('M666 177V414',orange,7)
 for(let i=0;i<3;i++)art+=disc(666,177+i*111,15,orange)+disc(666,177+i*111,5,ink)
 art+=card(697,135,'01','Read',inputs+' input file and a brief',paper)
 art+=card(697,246,'02','Prepare',outputs+' outputs in a private copy',ice)
 art+=card(697,357,'03','Check',d.checks.length+' open and '+d.audit.length+' held-out rules',paper)
 art+=tag(635,183,'IN',paper,17,'end')+tag(635,294,'DRAFT',ice,17,'end')+tag(635,405,'AUDIT',paper,17,'end')
 art+=text(550,493,21,'The source directory stays unchanged.',paper,700)
 return fig(h,'Dawn example. Read a project, prepare a private copy and check the final artifacts.',ink,art,ice)
}

export function fieldChart({arms,cases}){
 const h=548
 let art=rect(0,0,1200,152,blue)+rect(623,0,577,152,'url(#dots)')
 const x=i=>334+i*93
 // A printed ticket with a perforated edge, date wheels and six punches per row.
 art+=tag(52,54,'FIELD TESTS    /    SMALL TASKS',ice,18)
 art+=text(50,114,52,'Six short requests',paper,900)
 art+=path('M665 34v91',ice,2,'stroke-dasharray="3 7"')
 art+=tag(710,55,'MODEL',ice,15)+text(708,100,34,'Qwen4',paper,900)
 art+=tag(891,55,'RUNS',ice,15)+text(891,100,34,arms.length*cases.length,paper,900)
 art+=series(3,i=>path(`M977 ${69+i*15}q25 12 50 0t50 0t50 0`,ink,3))
 art+=disc(1089,79,57,orange)+disc(1089,79,46,paper)+disc(1089,79,38,orange)
 art+=path('M1068 78l15 14 29-34',ink,9)
 art+=series(19,i=>path('M1003 '+(54+i*3)+'h26',ink,1))
 art+=tag(54,205,'MODE',ink,16)+tag(969,205,'PASSED',ink,16,'middle')+tag(1111,205,'CALLS',ink,16,'middle')
 cases.forEach((v,i)=>{art+=text(x(i),205,20,v.id[0].toUpperCase()+v.id.slice(1),ink,700,'middle')})
 for(const [i,a] of arms.entries()){
  const y=254+i*82
  art+=line(52,y-32,1096,ink)
  art+=text(54,y+9,27,a.title,ink,800)
  art+=rect(286,y-21,559,46,ink,'rx="23"')
  art+=path('M331 '+(y+2)+'H807',ice,3,'stroke-dasharray="4 8"')
  a.list.forEach((v,j)=>{art+=tape(x(j),y+2,v.accepted)})
  art+=text(968,y+12,32,a.ok+' / '+a.attempts,blue,900,'middle')
  art+=text(1110,y+12,32,number(a.calls),ink,900,'middle')
 }
 art+=line(52,466,1096,ink)
 art+=rect(55,489,19,19,blue)+path('M58 498l5 5 8-10',paper,3)
 art+=text(88,506,20,'Passed the full task audit',ink,700)
 art+=text(1146,506,20,'Subagents used on '+arms[2].used+' of '+cases.length+' optional team tasks',ink,700,'end')
 return fig(h,'Six tasks. '+arms.map(r=>r.title+' passed '+r.ok+' and used '+r.calls+' calls').join('. ')+'.',paper,art,ink)
}

export function estuaryChart({rows}){
 const h=546
 let art=rect(0,0,410,h,blue)+rect(0,0,410,h,'url(#dots)')
 art+=disc(254,201,97,orange)+disc(281,173,77,blue)
 art+=series(19,i=>disc(45+(i*83%320),117+(i*57%140),i%4?1.4:3,paper))
 art+=`<path d="M171 235L0 166V222L171 246Z M226 235L410 148V221L226 246Z" fill="${ice}" opacity=".72"/>`
 art+=`<path d="M0 437L112 408L165 384H250L286 427L361 447L410 480V546H0Z" fill="${ink}"/>`
 art+=`<path d="M172 259H224L243 395H153Z" fill="${paper}"/><path d="M168 288L228 270L232 302L164 322Z M160 350L236 328L240 360L156 384Z" fill="${orange}"/>`
 art+=rect(183,360,27,36,ink)+rect(162,248,73,11,ink)+rect(171,219,55,29,ink)+rect(181,224,35,23,paper)
 art+=path('M198 178v41M198 221v27',ink,5)+disc(198,180,4,paper)
 art+=`<path d="M156 219h84l-42-29Z" fill="${ink}"/>`
 art+=path('M151 258H247M155 256V237H168M242 256V237H227',ink,3)
 art+=series(6,i=>path(`M0 ${455+14*i}q16 -12 32 0${'t32 0'.repeat(12)}`,i===0?paper:ice,i===0?5:3))
 art+=rect(410,0,15,h,orange)+series(17,i=>rect(410,14+32*i,15,7,ink))
 art+=tag(45,53,'CODE STUDY   /   02',ice,17)+text(42,105,48,'Estuary',paper,900)
 art+=tag(471,53,'HELD-OUT CHECKS',ice,18)+text(469,110,43,'After integration',paper,900)
 const xs=[880,1070]
 art+=tag(472,175,'FIRST EDIT',ice,16)+tag(xs[0],175,'SOLO',ice,16,'middle')+tag(xs[1],175,'DELEGATED',ice,16,'middle')
 const titles=['Availability','Priority','Integration']
 for(let i=0;i<3;i++){
  const y=221+i*63
  art+=line(471,y-26,675,blue)+text(471,y+9,26,titles[i],paper)
  rows.forEach((v,j)=>{
   const c=v.components[i]
   const fg=c.initial===c.count?paper:orange
   art+=text(xs[j],y+9,28,c.initial+' / '+c.count,fg,800,'middle')
  })
 }
 art+=rect(466,384,688,66,blue)+text(482,428,27,'Final version',paper,900)
 rows.forEach((v,j)=>{art+=text(xs[j],428,31,v.hidden+' / '+v.checks,paper,900,'middle')})
 art+=text(471,501,23,'Both modes needed a repair after the first edit.',ice)
 return fig(h,'Estuary. Initial integration cases by mode, then totals after repair.',ink,art,ice)
}

export function briefChart(brief){
 const n=Object.keys(brief.outputs).length
 const outline=(x,y,w,h,fill,c=ink)=>rect(x,y,w,h,fill,'stroke="'+c+'" stroke-width="3"')
 const arrow=x=>path('M'+x+' 224h66m-14-14 14 14-14 14',ink,4)
 const bars=(x,y,color)=>[78,54,98].map((w,i)=>rect(x,y+21*i,w,6,color)).join('')
 const file=(x,y,color,bg)=>outline(x+7,y+7,138,139,color)+outline(x,y,138,139,bg)+
  rect(x+18,y+20,36,13,color)+bars(x+18,y+54,color)+line(x+18,y+119,99,color)
 const a=tag(51,48,'FIELD MANUAL    /    CHECKS WITHOUT A TEST SUITE',blue)+
  tag(1149,48,brief.id.toUpperCase()+'    /    '+n+' OUTPUTS',blue,16,'end')+
  text(48,108,49,'Who checks the work?')+line(50,130,1100,ink)
 const input=file(93,162,ink,paper)+disc(222,254,36,orange)+disc(222,254,26,paper)+text(222,265,34,'?',ink,900,'middle')
 const rules=file(373,162,ink,ice)+[0,1,2].map((i)=>disc(502,201+35*i,13,blue)+path('M495 '+(201+35*i)+'l5 5 10-11',paper,3)).join('')
 const packageArt=outline(660,200,176,101,orange)+outline(648,181,198,33,ink)+rect(729,182,32,118,paper)+
  outline(686,234,100,43,paper)+tag(736,261,'DRAFT',ink,15,'middle')
 const stamp=disc(1040,232,82,blue)+disc(1040,232,72,paper)+disc(1040,232,68,blue)+
  path('M1001 230l28 28 54-57',paper,14)+series(12,i=>disc(1040+57*Math.sin(i*Math.PI/6),232+57*Math.cos(i*Math.PI/6),2.3,paper))
 const keys=[
  [168,'01   USER','Brief','Describe the result.'],
  [447,'02   QWEN4','Predictions','Write checks first.'],
  [745,'03   QWEN4','Candidate','Freeze the files.'],
  [1040,'04   OPERATOR','Verification','Run a separate audit.']
 ].map(([x,k,label,note])=>tag(x,350,k,blue,16,'middle')+text(x,390,31,label,ink,700,'middle')+text(x,425,20,note,ink,500,'middle')).join('')
 const footer=rect(46,459,1108,70,ink)+rect(46,459,12,70,orange)+tag(82,501,'RELEASE RULE',ice,17)+
  text(295,503,24,'Only independent checks can promote the frozen files to delivery.',paper,700)
 return fig(560,'From an untested request to an independently verified delivery',paper,
  a+input+rules+packageArt+stamp+arrow(272)+arrow(551)+arrow(868)+keys+footer,ink)
}
