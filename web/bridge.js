// One World per editing session. IDs are valid only until the worker is replaced.
let worker,workerUrl,seq=0,generation=0,waiting=new Map(),session=null,initializing=null;
let warmTimer,executing=false,failure='',queueRoot=null;
const numberText=v=>Number(v).toLocaleString(L('hu-HU','en-US'));
function engineStatus(){
 const stats=session?.stats,err=failure||stats?.errors||stats?.missing;
 $('engineLight').className=err?'bad':waiting.size||!stats?'busy':'ok';
 $('engineText').textContent=err?L('Motorhiba','Engine error'):waiting.size||!stats?L('Gráf beolvasása…','Reading graph…'):
  'Wasm · '+numberText(stats.cells)+L(' sejt',' cells');
 $('engineText').title=failure||'C++ · Emscripten / Embind · Web Worker'+(stats?' · '+numberText(stats.edges)+L(' él',' edges'):'');
 $('browse').innerHTML=icon('layers',15)+L('Sejtböngésző','Cell browser');
 $('studioOpen').disabled=$('finderOpen').disabled=executing||!!(session&&waiting.size);
 $('arcOpen').disabled=!!pending()||executing||!!liveView;
}
function initEngine(){
 installPinning();
 $('studioOpen').onclick=()=>openStudio();
 $('finderOpen').onclick=openToolFinder;
 $('browse').onclick=()=>openExplorer(selected);
 $('arcOpen').onclick=()=>{stop();controls();openArc()};
 engineStatus();warm();
}
function invalidate(){
 if(session?.pins?.has(selected))selected=g.start;
 stop();clearTimeout(warmTimer);generation++;worker?.terminate();worker=null;
 for(const job of waiting.values())job.resolve(null);
 waiting.clear();initializing=null;session=null;failure='';queueRoot=null;executing=false;
 warmTimer=setTimeout(warm,650);
}
function warm(){ready().catch(e=>{failure=e.message;engineStatus()})}
function send(req){
 const n=++seq;
 const result=new Promise((resolve,reject)=>{
  waiting.set(n,{resolve,reject});
  worker.postMessage({seq:n,req});
 });
 engineStatus();return result;
}
async function ready(){
 if(session)return session;
 if(initializing)return initializing;
 clearTimeout(warmTimer);
 const stamp=generation;
 failure='';
 workerUrl??=URL.createObjectURL(new Blob([@@WORKER@@],{type:'text/javascript'}));
 worker?.terminate();worker=new Worker(workerUrl);
 worker.onerror=e=>{
  if(stamp!==generation)return;
  failure=e.message||'Web Worker';
  for(const job of waiting.values())job.reject(Error(failure));
  waiting.clear();initializing=null;engineStatus()
 };
 worker.onmessage=({data:{seq,result}})=>{
  if(stamp!==generation)return;
  const job=waiting.get(seq);waiting.delete(seq);
  if(!job)return;
  if(result.error)job.reject(Error(result.error));
  else{
   if(!session)session={reverse:new Map(),extra:new Map()};
   if(result.aliases){
    for(const [k,id] of Object.entries(result.types))session.reverse.set(id,T[k]);
    for(const [k,id] of Object.entries(result.keys))session.reverse.set(id,K[k]);
    for(const [id,rid] of Object.entries(result.aliases))session.reverse.set(rid,id);
   }
   if(result.graph&&session.finderUI)delete session.finderUI.comparison;
   Object.assign(session,result);
   if(result.graph&&session.pins)for(const [id,n] of session.pins){
    if(ptr(n.live))Object.assign(n,liveCard(n.live,id,n.x,n.y));
    else session.pins.delete(id)
   }
   job.resolve(result)
  }
  engineStatus()
 };
 initializing=send({...draft(g),...selectedTask()}).catch(e=>{
  if(stamp===generation){initializing=null;failure=e.message;engineStatus()}
  throw e
 });
 return initializing;
}
async function request(req){
 const stamp=generation;
 if(!await ready()||stamp!==generation)return null;
 return send(req)
}
// Render an earlier snapshot synchronously without replacing the live World.
// Worker replies transfer a fresh array, so retaining the previous one is enough.
let graphView;
function readGraph(){return graphView??session}
function withGraph(snapshot,draw){
 const previous=graphView;
 graphView=snapshot;
 try{return draw()}finally{graphView=previous}
}
function ptr(id){const a=readGraph()?.graph;return a&&id>0&&id<a[0]?a[id]:0}
function label(id){const p=ptr(id);return p?readGraph().labels[readGraph().graph[p+2]]:''}
function typeOf(id){const p=ptr(id);return p?readGraph().graph[p+1]:0}
function nameOf(id){return label(id)||'#'+id}
function edgesOf(id){
 const p=ptr(id),a=readGraph().graph,rows=[];
 if(p)for(let i=p+4,end=i+2*a[p+3];i<end;i+=2)rows.push([a[i],a[i+1]]);
 return rows
}
function getEdge(id,key){
 if(key==='__type__')return typeOf(id);
 for(const [k,v] of edgesOf(id))if(k===key||label(k)===key)return v;
 return 0
}
function listValues(id,max=1000){
 const out=[],seen=new Set();
 for(let p=getEdge(id,'first');p&&out.length<max&&!seen.has(p);p=getEdge(p,'next')){
  seen.add(p);out.push(getEdge(p,'value'))
 }
 return out
}
function liveId(id){
 return displayed(id)?.live||session.aliases[id]||session.extra.get(id)||session.keys[g.nodes[id]?.label]||session.types[g.nodes[id]?.typeKey]
}
function project(run){
 const {reverse,extra,aliases,keys}=session;
 const root=reverse.get(run?.root),frames={},calls=[];
 const changed=[],visited=new Set();
 for(const [id,rid] of extra)if(!ptr(rid)){
  discard(g,[id]);reverse.delete(rid);extra.delete(id)
 }
 function materialize(rid,source,hint){
  if(!ptr(rid))return;
  let id=reverse.get(rid);
  if(id&&g.nodes[id])return id;
  const type=label(typeOf(rid)),name=label(rid);
  let num,kind=hint;
  if(type==='Number'){kind='Number';num=Number(name)}
  else if(rid===session.trueId||rid===session.falseId){kind='Bool';num=rid===session.trueId}
  else if(type.startsWith('ListNode'))kind='ListNode';
  else if(type==='StackFrame')kind=type;
  else if(type==='op::Var')kind='Var';
  else if(!kind)kind='Object';
  let n;
  if(kind==='Number'||kind==='Bool'||source.kind==='New'){
   const p=space(g,source.x+275,source.y+148);
   n=make(g,kind,p.x,p.y,name||undefined,num)
  }else{
   id='cpp-'+rid;
   n=g.nodes[id]={id,kind,label:name||kind+' #'+rid,x:0,y:0,links:{[K.__type__]:T[kind]},temp:true}
  }
  reverse.set(rid,n.id);extra.set(n.id,rid);
  if(n.temp)sync(n,rid);
  return n.id
 }
 function sync(n,rid){
  if(!n||!ptr(rid)||visited.has(rid))return;
  visited.add(rid);
  const links=new Map(edgesOf(rid));
  if(active(n)){
   const state=label(links.get(keys.state)).split('::').pop();
   if(state&&state!=='ready')frames[n.id]={state,previous:reverse.get(links.get(keys.previous))}
  }
  function update(key,v,hint){
   const old=n.links[key],dest=materialize(v,n,hint);
   if(dest)n.links[key]=dest;else delete n.links[key];
   if(old!==dest)changed.push([n.id,key]);
   if(g.nodes[dest]?.temp)sync(g.nodes[dest],v)
  }
  if(active(n)&&n.kind!=='Set'||['ConstVar','Var'].includes(n.kind))update(K.value,links.get(keys.value));
  if(n.kind==='Function')update(K.stack,links.get(keys.stack),'ListNode');
  if(n.kind==='ListNode')for(const s of ['previous','next','value'])update(K[s],links.get(keys[s]),s==='value'?'StackFrame':'ListNode');
  if(n.kind==='StackFrame'){
   for(const s of ['method','input','localVars'])update(K[s],links.get(keys[s]),s==='method'?'Function':'Index');
   const saved=listValues(links.get(keys.ops));
   if(saved.length)calls.push({frame:n.id,recursive:true,frames:Object.fromEntries(saved.filter(op=>getEdge(op,'state')===keys.state).map(op=>[reverse.get(getEdge(op,'op'))||op,{state:nameOf(getEdge(op,'value'))}]))})
  }
  if(['Object','Index','StdIndex'].includes(n.kind)&&!label(typeOf(rid)).startsWith('Map')){
   for(const k of fields(n))if(!links.has(liveId(k))){delete n.links[k];changed.push([n.id,k])}
   for(const [k,v] of links)if(reverse.has(k))update(reverse.get(k),v)
  }
 }
 for(const [id,rid] of Object.entries(aliases))sync(g.nodes[id],rid);
 for(const [id,rid] of extra)sync(g.nodes[id],rid);
 if(!run)return;
 const activeId=reverse.get(run.current);
 let cursor;
 if(g.methodInput&&!run.done&&ptr(run.current)&&!g.focus?.includes(activeId)){
  cursor=liveCard(run.current,'active-'+run.current,4*309,4*163);
 }
 runtime={...run,root,current:activeId||cursor?.id||root,fn:reverse.get(run.fn),frames,calls,cursor};
 for(const [id,to,state,value,frame] of run.events){
  const node=reverse.get(id),n=g.nodes[node],dest=reverse.get(to),phaseName=state.split('::').pop();
  const edge=n&&Object.keys(n.links).find(k=>n.links[k]===dest);
  const phase=frame===1?'push':frame===-1?'pop':!n||!active(n)?'passive':edge?title(g.nodes[edge]):'result';
  const name=n?title(n):nameOf(id),valueName=value&&(g.nodes[reverse.get(value)]?title(g.nodes[reverse.get(value)]):nameOf(value));
  const text=frame===1?L('Hívás → ','Call → ')+nameOf(to):frame===-1?L('Visszatérés','Return')+(value?' → '+valueName:''):
   phase==='passive'?L('Passzív sejt','Passive cell')+(value?' · value → '+valueName:''):
   phaseName==='ready'?(value?'value → '+valueName:L('Kész','Done')):phaseName+(edge?' → '+title(g.nodes[dest]):'');
  logs.push({node,kind:n?.kind,name,text,phase,edge:edge?[node,edge]:null,ok:phaseName==='ready'&&phase!=='passive'})
 }
 if(last()){
  const change=last().changed=changed.find(([id])=>id===root)||changed.at(-1);
  if(change&&['Set','Erase'].includes(last().kind)){
   const [id,key]=change,obj=g.nodes[id];
   last().text=title(obj)+'.'+title(g.nodes[key])+' → '+title(g.nodes[obj.links[key]])
  }
 }
 if(run.done)selected=root;
 if(!current())selected=root;
 $('speak').textContent=last()?.text||''
}
async function tick(both=false,steps=1,frame=false){
 if(executing||!pending()&&(!current()||current().live))return;
 const stamp=generation;
 if(!pending()){
  if(liveView)selected=g.start;
  before=snapshot();logs=[];runtime=null;queueRoot=both?g.second:null;
  if(liveView)Object.assign(before,{reverse:new Map(session.reverse),extra:new Map(session.extra)})
 }
 executing=true;controls();
 try{
  const args={steps,frame};
  if(!pending()){
   if(liveView)args.startOp=liveView.op;
   else if(current()?.sys){
    const key=Object.keys(K).find(k=>K[k]===selected);
    const kind=Object.keys(T).find(k=>T[k]===selected);
    if(!key&&!kind)throw Error(L('A kijelölt sejt már nem érhető el.','This cell is no longer available.'));
    args.start=key?'@'+key:'$'+kind
   }else args.start=selected
  }
  const data=await request(args);
  if(!data||generation!==stamp)return;
  project(data.run);
  if(runtime.done&&queueRoot){
   selected=queueRoot;queueRoot=null;
   const more=await request({start:selected,steps:1});
   if(!more||generation!==stamp)return;
   project(more.run)
  }
  if(runtime.done)stop()
 }catch(e){
  if(stamp!==generation)return;
  stop();runtime=null;
  logs.push({node:selected,name:title(current()),text:e.message,error:true});
  setTab('log');notify(e.message);
  if(liveView){
   // The worker has unwound the failed invocation. Read the resulting graph
   // without dropping the worker or any of its studio and finder objects.
   if(await request({})&&before)restoreLiveStart()
  }else{
   if(before)g=copy(before.g);
   invalidate()
  }
 }finally{
  if(stamp===generation)executing=false;
  render(autoFit)
 }
 if(timer&&pending()&&stamp===generation)timer=setTimeout(()=>tick(),820/speed)
}
function autoplay(both=false){
 if(timer){stop();controls();return}
 if((!current()||current().live)&&!pending()||executing)return;
 endWire();rail();timer=-1;tick(both)
}
function runTogether(){if(!pending()&&g.nodes[g.start]&&g.nodes[g.second]){selected=g.start;autoplay(true)}}
function runFast(frameStep=false){
 if((!current()||current().live)&&!pending()||executing)return;
 stop();endWire();rail();
 if(frameStep){if(!pending()&&g.focus)selected=g.start;setTab('stack')}
 return tick(false,20000,frameStep)
}
