const React=require('react')
const {act,create}=require('react-test-renderer')
const {Text,Pressable,TextInput}=require('react-native')
const App=require('./src/App').default
const inputs=require('./inputs.json')
globalThis.IS_REACT_ACT_ENVIRONMENT=true
jest.useFakeTimers()
function plain(node){if(typeof node==='string')return node; if(node==null)return '';return node.children.map(plain).join('')}
test('mounted application',async()=>{
 const outputs=[]
 for (const q of inputs) {
  let view,events=[],trace=[]
  const props={...q.init,onEvent:v=>events.push(v)}
  await act(async()=>{view=create(React.createElement(App,props))})
  const buttons=()=>view.root.findAll(n=>n.props.testID && typeof n.props.onPress==='function',{deep:false}); const snapshot=()=>{
   let dict={}
   for(let node of view.root.findAllByType(Text))if(node.props.testID)dict[node.props.testID]=plain(node)
   let enabled=[]; for(let node of buttons())if(node.props.testID&&!node.props.disabled)enabled.push(node.props.testID)
   trace.push({text:dict,enabled:enabled.sort(),events:events.slice()})
  }
  snapshot()
  for(const [op,a,b] of q.ops){
   await act(async()=>{
    if(op==='tick')jest.advanceTimersByTime(a)
    if(op==='props'){Object.assign(props,a);view.update(React.createElement(App,props))}
    if(op==='press'||op==='double'){
     let p=buttons().find(v=>v.props.testID===a)
     if(p&&!p.props.disabled){p.props.onPress?.();if(op==='double')p.props.onPress?.()}
    }
    if(op==='input'){let p=view.root.findAllByType(TextInput).find(v=>v.props.testID===a);p?.props.onChangeText?.(b)}
   })
   snapshot()
  }
  await act(async()=>view.unmount())
  jest.clearAllTimers();outputs.push(trace)
 }
 process.stdout.write("Q4RESULT "+JSON.stringify(outputs)+"\n")
},22000)
