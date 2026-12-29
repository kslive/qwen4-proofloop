import {project,mutate,scripts,rng,rec} from './common.mjs'
const source={
'Range.swift':`import Foundation
struct Segment {
 let lo:Int
 let hi:Int
 func bounds(_ s:String)->Range<String.Index>? {
  guard lo>=0,lo<=hi,hi<=s.utf16.count else{return nil}
  let a=String.Index(utf16Offset:lo,in:s), b=String.Index(utf16Offset:hi,in:s)
  let edges=Set(s.indices).union([s.endIndex])
  guard edges.contains(a),edges.contains(b) else{return nil}
  return a..<b
 }
 func next(start:Int,end:Int,added:Int)->Segment? {
  let diff=added-(end-start)
  if hi<=start {return self}
  if lo>=end {return Segment(lo:lo+diff,hi:hi+diff)}
  return nil
 }
}`,
'Notes.swift':`import Foundation
struct Sheet {
 var text=""
 var notes=[String:Segment]()
 mutating func mark(_ token:String,_ at:Segment){
  guard at.lo<at.hi,at.bounds(text) != nil else{return}
  notes[token]=at
 }
 mutating func edit(_ range:Segment,_ value:String)->Bool{
  guard let r=range.bounds(text) else{return false}
  let newText=text.replacingCharacters(in:r,with:value)
  let updated=notes.compactMapValues { $0.next(start:range.lo,end:range.hi,added:value.utf16.count) }
  text=newText
  notes=updated.filter{$0.value.bounds(newText) != nil}
  return true
 }
 var summary:String{
  let labels=notes.keys.sorted().map{ k -> String in
   let x=notes[k]!
   return k+"@"+String(x.lo)+"-"+String(x.hi)
  }
  return text+"|"+(labels.isEmpty ? "-" : labels.joined(separator:","))
 }
}`,
'Editor.swift':`func simulate(_ lines:[String])->[String]{
 var sheet=Sheet(),back=[Sheet](),ahead=[Sheet](),result=[String]()
 func val(_ s:String)->String{return s=="_" ? "" : s}
 for cmd in lines{
  let p=cmd.unicodeScalars.split(separator:" ").map {String($0)}
  func span(_ n:Int)->Segment {Segment(lo:Int(p[n])!,hi:Int(p[n+1])!)}
  switch p[0]{
   case "open": sheet=Sheet(text:val(p[1]));back=[];ahead=[]
   case "mark": sheet.mark(p[1],span(2))
   case "edit":
    let prev=sheet
    if sheet.edit(span(1),val(p[3])){back.append(prev);ahead=[]}
   case "undo": if let last=back.popLast(){ahead.append(sheet);sheet=last}
   case "redo": if let last=ahead.popLast(){back.append(sheet);sheet=last}
   case "show":result.append(sheet.summary)
   default:break
  }
 }
 return result
}`}
const broken=mutate(source,{
 'Range.swift':[['hi<=s.utf16.count','hi<=s.count'],['if hi<=start','if hi<start'],['if lo>=end','if lo>end']],
 'Notes.swift':[['at.lo<at.hi','at.lo<=at.hi'],['added:value.utf16.count','added:value.count'],['notes=updated.filter{$0.value.bounds(newText) != nil}','notes=updated']],
 'Editor.swift':[['sheet=Sheet(text:val(p[1]));back=[];ahead=[]','sheet=Sheet(text:val(p[1]));back=[]'],['{back.append(prev);ahead=[]}','{back.append(sheet)}'],['    let prev=sheet','    let _=sheet']]})
const split=new Intl.Segmenter('en',{granularity:'grapheme'})
function oracle(lines){
 let doc={text:'',notes:{}},back=[],forward=[],out=[]
 const valid=(a,b)=>{const bits=new Set([...split.segment(doc.text)].map(v=>v.index));bits.add(doc.text.length);return a<=b&&bits.has(a)&&bits.has(b)}
 const val=s=>s==='_'?'':s
 for(let line of lines){
  let [op,x,y,z]=line.split(' '),a=+x,b=+y
  if(op==='open'){doc={text:val(x),notes:{}};back=[];forward=[]}
  if(op==='mark'&&+y<+z&&valid(+y,+z))doc.notes[x]=[+y,+z]
  if(op==='edit'&&valid(a,b)){
   back.push(structuredClone(doc));forward=[]
   const d=val(z).length-b+a
   doc.text=doc.text.slice(0,a)+val(z)+doc.text.slice(b)
   for(let [k,[l,h]] of Object.entries(doc.notes)){
     if(l>=b)doc.notes[k]=[l+d,h+d]
     else if(h>a)delete doc.notes[k]
     if(doc.notes[k]&&!valid(...doc.notes[k]))delete doc.notes[k]
   }
  }
  if(op==='undo'&&back.length){forward.push(doc);doc=back.pop()}
  if(op==='redo'&&forward.length){back.push(doc);doc=forward.pop()}
  if(op==='show')out.push(doc.text+'|'+(Object.keys(doc.notes).sort().map(k=>k+'@'+doc.notes[k].join('-')).join(',')||'-'))
 }return out
}
export default project({id:'atlas',group:'main',title:'Редактор заметок после вставки emoji',stack:'swift',...broken,oracle,
 task:'Восстанови согласованность пометок в редакторе и отмену правок. При вставке фото-эмодзи комментарии прыгают, иногда undo ничего не делает. Исправь конвертацию границ, перенос аннотаций и историю, добавь регрессию.',
 update:'Данные поступают от нативного поля в UTF-16. При разрезании составного символа отклоняй весь edit без изменения истории. Замена, склеившая графемы на ранее валидной границе, снимает соответствующую пометку.',
 docs:{'docs/edits.md':'open STR полностью очищает состояние и обе стопки. В STR нет пробелов, _ означает пустую строку. mark K L R добавляет или заменяет непустую пометку [L,R), не относится к шагам undo. edit L R STR заменяет полуоткрытый диапазон, может вставлять или удалять. Допустимы только границы целых пользовательских символов (Swift Character). Невалидная mark не затирает прошлую. Все индексы абсолютные, неотрицательные, в кодовых единицах UTF-16. При замене всё, что заканчивается до L включительно, остаётся, что начинается с R или правее, смещается на разницу длин, остальные пометки снимаются. Та же логика для L=R.',
 'docs/history.md':'Каждый успешный edit создаёт снимок до правки, включая пометки, и сбрасывает redo. undo и redo перемещаются по снимкам, сохраняя актуальные данные второй стороны. Пустая стопка игнорируется. show единственная команда с выводом, текст|a@1-3,z@0-1 по ключу, без пометок текст|-.'},
 examples:scripts('open A📦B / mark k 3 4 / edit 0 1 🦊 / show / undo / show / redo / show','open abc / mark a 0 1 / mark b 1 3 / edit 1 1 X / show','open éo / mark f 0 2 / edit 1 2 X / show'),
 edge:scripts('open ab / mark a 0 1 / mark a 2 2 / edit 1 1 ́ / show','open XY / edit 0 1 A / undo / edit 0 1 Z / redo / show','open 👩‍💻X / edit 1 3 z / show / edit 0 5 _ / show / undo / show'),
 hidden:Array.from({length:28},(_,i)=>{let r=rng('atlas',i),x=['🍧','é','🇮🇸','👩‍💻'][i%4],n=x.length+1
 return rec(['emoji','combining','flag','zwj'][i%4],['open X'+x+'T'+i,'mark t '+n+' '+(n+1),'mark s 0 1','mark v 1 '+n,'edit 2 2 zz','show','edit 1 1 '+['🐶','_','aa','Z'][r(4)],'show','undo','show','redo','show','undo','edit 0 1 _','redo','show','edit 0 '+(n-1)+' Q','show','undo','open T'+i,'redo','show'])})})
