// node web/test.cjs <emscripten build directory> [native executable]
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const {spawnSync}=require('node:child_process');
const moduleFactory=require(path.resolve(process.argv[2],'infocell.js'));
const read=name=>fs.readFileSync(path.join(__dirname,name),'utf8');
// Use the editor's actual sample graphs, without a DOM.
const editor=read('editor.js');
const bridge=read('bridge.js');
const samples=Function("const L=(hu,en)=>en;"+
 editor.slice(editor.indexOf('const kinds='),editor.indexOf('const $=id=>')).replace('@@LINES@@','{}')+
 read('model.js')+read('studio.js')+read('custom-lessons.js')+read('transfer.js')+
 'let session,graphView;'+bridge.slice(bridge.indexOf('function readGraph'),bridge.indexOf('function liveId'))+
 '\nreturn {draft,demo,demos,K,studioSamples,studioProgram,lessonPart,lessonDraft,readLesson,project:(state,id)=>{session=state;return studioProjection(id)}}')();
function program(example) {
 const g=samples.demo(example);
 return {...samples.draft(g),start:g.start,steps:20000}
}
async function run(){
 const m=await moduleFactory({print:()=>{}});
 const e=new m.InfoCellEngine();
 function send(request){
  const r=JSON.parse(e.request(JSON.stringify(request)));
  assert(!r.error,r.error);
  if(r.stats){
   assert.equal(r.stats.errors+r.stats.missing,0,JSON.stringify(r.stats));
   if(request.stability)assert(r.stable)
  }
  return r
 }
 function graph(r){
  const a=e.snapshot();
  const label=i=>r.labels[a[a[i]+2]];
  const edge=(id,key)=>{
   const p=a[id];
   for(let j=p+4;j<p+4+2*a[p+3];j+=2)if(label(a[j])===key)return a[j+1];
   return 0
  };
  return {label,edge}
 }
 const req={tests:true,stability:true};
 const checks=send(req);
 assert(checks.tests.basic && checks.tests.rows.length===17 && checks.tests.rows.every(row=>row.pass&&row.identical));
 if(process.argv[3]){
  const native=spawnSync(path.resolve(process.argv[3]),[],{encoding:'utf8',input:JSON.stringify(req)+'\n'});
  assert.equal(native.status,0,native.stderr);
  const result=JSON.parse(native.stdout);
  assert(result.stable);assert.deepEqual(result.tests,checks.tests);
  assert.deepEqual(result.stats,checks.stats)
 }
 console.log('BasicControlOpTest, RecursiveCall, activate() vs step()',checks.read);
 // A standalone finder is an ordinary live cell in the same World as the libraries.
 const {edge:readEdge}=graph(checks);
 const existing=checks.libraries.map(lib=>readEdge(lib,'toolFinder'));
 assert(existing.length>=3 && existing.every(Boolean));
 const one=send({createToolFinder:true,stability:true}).createdFinder;
 const created=send({createToolFinder:true,stability:true});
 const seenRoots=new Set();
 const read=graph(created);
 const snapshot=e.snapshot();
 assert.equal(new Set([...existing,one,created.createdFinder]).size,existing.length+2);
 for(const id of [...existing,one,created.createdFinder]){
  assert.equal(snapshot[snapshot[id]+1],created.finderType);
  assert(read.edge(id,'tools'));
  for(const name of ['consequences','selfBuilders','solvers','knowledge']){
   const map=read.edge(id,name),root=read.edge(map,'rootNode');
   assert(root && !seenRoots.has(root));seenRoots.add(root);
   if(existing.includes(id))continue;
   assert.equal(read.label(read.edge(map,'size')),'0');
   assert(!read.edge(root,'data')&&!read.edge(root,'children'));
  }
 }
 assert(read.edge(read.edge(read.edge(existing[0],'consequences'),'rootNode'),'children'));
 console.log('PASS · library finders and two independent empty ToolFinders');
 // ToolFinder operations run in C++. Verify the actual key, referenced entries
 // and result list cells, independently of the visual projection.
 const finder=one, other=created.createdFinder;
 const set=created.finderInputs.find(i=>i.source==='consequences'&&read.label(i.tool)==='op::Set');
 const add=created.finderInputs.find(i=>i.source==='selfBuilders'&&read.label(i.tool)==='op::Add');
 const sample=name=>created.finderInputs.find(i=>i.source==='sample'&&read.label(i.id)===name).id;
 const green5=sample('pixel.green = 5'),green7=sample('pixel.green = 7'),greenX=sample('pixel.green = X');
 const equation=sample('X + 2 = 5');
 const shared=read.edge(add.tool,'selfBuilders');
 const list=(edge,id)=>{
  const items=[];
  for(let n=edge(id,'first');n;n=edge(n,'next'))items.push(edge(n,'value'));
  return items
 };
 function operation(action,input,index='consequences',target=finder,snapshot=true){
  return send({finder:{finder:target,index,action,input},snapshot})
 }
 const output=r=>list(graph(r).edge,r.finderResult.list);
 // Read substitutions through ListNode.value -> MatchResult -> bindings ->
 // KVPair. No assignments or expected answers are supplied by the UI.
 function solutionRows(r){
  const {edge,label}=graph(r),a=e.snapshot();
  const values=id=>list(edge,id);
  const hits=new Set(output(r));
  const rows=values(r.finderResult.results).map(id=>{
   assert.match(label(a[a[id]+1]),/(^|::)MatchResult$/);
   assert.equal(edge(id,'input'),r.finderResult.input);
   const bindings=values(edge(id,'bindings')),entries=values(edge(id,'entries'));
   assert.equal(new Set(bindings.map(pair=>edge(pair,'key'))).size,bindings.length);
   assert(entries.length && entries.every(entry=>hits.has(entry)));
   return {id,entries,bindings,solution:bindings.map(pair=>label(edge(pair,'key'))+'='+label(edge(pair,'value'))).sort().join(',')};
  });
  assert.deepEqual(new Set(rows.flatMap(row=>row.entries)),hits);
  return rows
 }
 const bad=JSON.parse(e.request(JSON.stringify({finder:{finder,index:'knowledge',action:'register',input:finder}})));
 assert(bad.error);
 assert.deepEqual(output(operation('match',green5)),[]);
 const serialized=operation('serialize',set.id);
 const key=output(serialized);
 assert(key.length && !graph(serialized).edge(graph(serialized).edge(finder,'tools'),'first'));
 operation('register',set.id,'consequences',finder,false);
 const registered=operation('register',set.id);
 const {edge:edgeOf}=graph(registered);
 assert.deepEqual(list(edgeOf,edgeOf(finder,'tools')),[set.tool]);
 assert(!edgeOf(edgeOf(other,'consequences'),'first'));
 const pair=edgeOf(edgeOf(edgeOf(finder,'consequences'),'first'),'value');
 assert.deepEqual(list(edgeOf,edgeOf(pair,'key')),key);
 const entry=edgeOf(pair,'value');
 assert.equal(edgeOf(entry,'tool'),set.tool);
 const matched=operation('match',green5);
 assert.deepEqual(output(matched),[entry]);
 assert.deepEqual(solutionRows(matched).map(row=>row.entries),[[entry]]);
 assert.deepEqual(output(operation('match',set.id)),[entry]);
 operation('register',add.id,'selfBuilders',finder,false);
 const self=operation('match',add.id,'selfBuilders');
 assert.equal(graph(self).edge(add.tool,'selfBuilders'),shared);
 assert.equal(solutionRows(self).length,output(self).length);
 assert.equal(graph(self).edge(output(self)[0],'tool'),add.tool);
 for(const id of [green5,green7,green5])operation('register',id,'knowledge',finder,false);
 const capture=operation('match',greenX,'knowledge');
 assert.deepEqual(output(capture).map(id=>graph(capture).edge(id,'effect')).sort(),[green5,green7].sort());
 const bound=solutionRows(capture);
 assert.deepEqual(bound.map(row=>row.solution).sort(),['X=5','X=7']);
 for(const {bindings:[pair],entries:[entry]} of bound){
  const {edge}=graph(capture);
  assert.equal(edge(pair,'key'),edge(edge(greenX,'rhs'),'value'));
  assert.equal(edge(pair,'value'),edge(edge(edge(entry,'effect'),'rhs'),'value'));
 }
 const exact=operation('match',green5,'knowledge');
 assert.deepEqual(solutionRows(exact).map(row=>row.bindings),[[]]);
 assert(bound.every(row=>!e.snapshot()[row.id]&&!e.snapshot()[row.bindings[0]]));
 assert.equal(output(exact).length,1);
 assert.equal(graph(exact).edge(output(exact)[0],'effect'),green5);
 const discovery=operation('register',equation,'solvers',existing[0]);
 const sameSolvers=operation('register',equation,'solvers',existing[0]);
 assert.equal(discovery.stats.cells,sameSolvers.stats.cells);
 const solver=operation('match',equation,'solvers',existing[0]);
 assert(output(solver).length && output(solver).every(id=>graph(solver).edge(id,'solver')));
 assert(solutionRows(solver).every(row=>!row.bindings.length));
 const editor=send({...samples.draft(samples.demo('get'))});
 const getInput=editor.finderInputs.find(i=>i.source==='editor');
 assert(getInput && Object.values(editor.aliases).includes(getInput.id));
 const editorKey=output(operation('serialize',getInput.id,'knowledge'));
 operation('register',getInput.id,'knowledge',other,false);
 const lookedUp=operation('match',getInput.id,'knowledge',other);
 assert.equal(output(lookedUp).length,1);
 const ed=graph(lookedUp).edge;
 const editorPair=ed(ed(ed(other,'knowledge'),'first'),'value');
 assert.deepEqual(list(ed,ed(editorPair,'key')),editorKey);
 assert(send({stability:true}).stable);
 console.log('PASS · Serialize, Register, Match, captures, self-builders, solvers and editor inputs');
 // Compare hand-built operations with the output of both real compiler entry points.
 const leaf=(kind,value)=>({kind,value,args:[]}),node=(kind,...args)=>({kind,args});
 const num=v=>leaf('Number',v),param=v=>leaf('Parameter',v);
 const getPixel=node('Get',leaf('Object','pixel'),leaf('Key','green'));
 const fact=node('Equal',getPixel,num(5));
 const create=(action,tree,snapshot=false)=>send({studio:{action,tree},snapshot,stability:snapshot}).studioResult;
 const reject=(action,tree)=>assert(JSON.parse(e.request(JSON.stringify({studio:{action,tree}}))).error);
 assert.deepEqual(editor.studioTypes.Equal,[{ast:'self',op:'lhs'},{ast:'other',op:'rhs'}]);
 assert.deepEqual(editor.studioTypes.Set.map(f=>f.op),['cell','key','value']);
 reject('compile',leaf('UnknownVar','X'));
 reject('compileAsPrompt',node('Return'));
 reject('compileAsPrompt',param('x'));
 reject('op',node('Get',num(1)));
 reject('op',num(2147483648));
 reject('op',leaf('Reference',existing[0]));
 reject('op',leaf('Key','🙂'));
 reject('compile',param('__type__'));
 const sourceCell=ed(ed(getInput.id,'cell'),'value');
 assert(editor.studioRefs.includes(sourceCell));
 const liveRef=create('compileAsPrompt',node('Get',leaf('Reference',sourceCell),leaf('Key','érték')));
 reject('op',leaf('FunctionRef',existing[0]));
 reject('compile',node('Block'));
 const source=create('ast',fact);
 const hand=create('op',fact);
 const prompt=create('compileAsPrompt',fact);
 const compiled=create('compile',fact);
 assert.equal(compiled.ast,source.ast);
 assert.equal(prompt.ast,source.ast);
 const block=node('Block',node('If',node('Not',node('Has',param('index'),param('key'))),node('Return')),
  node('Erase',param('index'),param('key')));
 const body=create('compile',block);
 const branch=create('op',node('If',leaf('Bool',true),num(2),num(-3)));
 const eq=create('compileAsPrompt',node('Equal',node('Add',leaf('UnknownVar','X'),num(2)),num(5)));
 const snapshot1=send({stability:true});
 const {edge:field,label:caption}=graph(snapshot1);
 const type=id=>caption(e.snapshot()[e.snapshot()[id]+1]);
 assert.equal(field(field(liveRef.op,'cell'),'value'),sourceCell);
 assert.equal(type(source.ast),'ast::Call');
 assert.equal(field(field(source.ast,'method'),'name'),editor.types.Equal);
 assert.equal(type(field(body.op,'input')),'op::Activate');
 assert.equal(field(field(body.op,'input'),'parent'),body.op);
 assert.equal(type(field(field(body.op,'input'),'input')),'op::If');
 assert.equal(type(field(field(field(body.op,'input'),'next'),'input')),'op::Erase');
 assert.equal(field(compiled.function,'op'),compiled.op);
 assert.equal(caption(field(field(branch.op,'else'),'value')),'-3');
 assert(!body.finder&&!branch.finder&&!source.op);
 assert(snapshot1.finderInputs.some(i=>i.id===eq.op&&i.equation));
 for(const item of [hand,prompt,compiled]){
  assert(item.finder);
  assert.equal(type(item.op),'op::Equal');
  assert.equal(field(field(item.op,'rhs'),'value'),field(field(green5,'rhs'),'value'));
  assert.equal(field(field(field(item.op,'lhs'),'cell'),'value'),field(field(field(green5,'lhs'),'cell'),'value'));
 }
 assert.deepEqual(create('compile',fact),compiled);
 assert.equal(send({stability:true}).stats.cells,snapshot1.stats.cells);
 assert.deepEqual(output(operation('serialize',hand.op)),output(operation('serialize',prompt.op)));
 const studioMatch=operation('match',compiled.op,'knowledge');
 assert.equal(graph(studioMatch).edge(output(studioMatch)[0],'effect'),green5);
 console.log('PASS · AST / OP, compile, compileAsPrompt, shared literals, controls and validation');
 const method=samples.studioSamples(true).remove;
 reject('compile',node('Self'));
 reject('compile',leaf('Member','__type__'));
 reject('compileAsPrompt',method);
 reject('compile',{...method,parameter:'wrongKey'});
 reject('compile',{...method,args:[{...method.args[0].args[2],method:'missing'}]});
 const declaration=create('ast',method),compiledMethod=create('compile',method);
 assert.equal(declaration.ast,compiledMethod.ast);
 const directMethod=create('op',samples.studioSamples(false).remove);
 const state=send({stability:true});
 const {edge:member,label:name}=graph(state);
 for(const fn of [compiledMethod,directMethod]){
  assert.equal(member(fn.function,'op'),fn.op);
  const first=member(fn.op,'input');
  const check=member(member(member(first,'input'),'condition'),'input');
  const remove=member(member(member(first,'next'),'next'),'input');
  for(const [call,methodName] of [[check,'hasMember'],[remove,'removeMember']]){
   assert.equal(name(member(member(call,'method'),'value')),methodName);
   assert.equal(member(call,'parentFunction'),fn.function)
  }
 }
 const projected=samples.project({...editor,...state,graph:e.snapshot()},compiledMethod.function);
 assert.equal(projected.name,'remove');assert.equal(projected.parameter,'key');
 assert.deepEqual(projected.args[0].args.map(op=>op.kind),['If','Erase','Call']);
 // The default execution path must never rebuild the program or replay registrations.
 const liveEntry=output(studioMatch)[0],storedRoot=member(member(finder,'knowledge'),'rootNode');
 const invalid=request=>assert(JSON.parse(e.request(JSON.stringify(request))).error);
 invalid({openOp:{op:finder}});
 invalid({openOp:{op:eq.op}});
 invalid({openOp:{op:compiledMethod.op,key:'other'}});
 const open=(op,params={})=>send({openOp:{op,...params},stability:true});
 const close=()=>send({closeOp:true,snapshot:false});
 const sum=create('compile',node('Add',num(1),num(2)));
 const sumView=open(sum.op);
 assert.equal(sumView.liveOp.root,sum.op);
 invalid({startOp:compiledMethod.op,steps:1});
 invalid({startOp:sum.op+2**32,steps:1});
 const firstStep=send({startOp:sum.op,steps:1,snapshot:false});
 assert.equal(firstStep.run.root,sum.op);
 invalid({openOp:{op:compiledMethod.op}});
 invalid({closeOp:true});
 const sumResult=send({steps:20000,stability:true});
 assert.equal(graph(sumResult).label(graph(sumResult).edge(sum.op,'value')),'3');
 close();
 // A write to a shared object is visible to a separately compiled OP.
 // Reset undoes the last invocation, while closing preserves its effects.
 const write=create('compile',samples.studioSamples(true).set);
 const readBack=create('compile',getPixel);
 const writeStart=open(write.op);
 const {edge:sharedEdge}=graph(writeStart);
 const pixel=sharedEdge(sharedEdge(compiled.op,'lhs'),'cell');
 const target=graph(writeStart).edge(pixel,'value');
 const previous=graph(writeStart).edge(target,'green');
 const runLive=op=>send({startOp:op,steps:20000,stability:true});
 const written=runLive(write.op);
 assert.equal(graph(written).label(graph(written).edge(target,'green')),'7');
 const undone=send({resetOp:true,stability:true});
 assert.equal(graph(undone).edge(target,'green'),previous);
 runLive(write.op);
 close();
 open(readBack.op);
 const readValue=runLive(readBack.op);
 assert.equal(graph(readValue).label(graph(readValue).edge(readBack.op,'value')),'7');
 close();
 const returning=create('op',node('Return',num(7)));
 open(returning.op);
 const returned=runLive(returning.op);
 assert.equal(graph(returned).label(graph(returned).edge(returning.function,'value')),'7');
 close();
 const badDivide=create('compile',node('Divide',num(1),num(0)));
 send({openOp:{op:badDivide.op},snapshot:false});
 invalid({startOp:badDivide.op,steps:20000});
 close();
 const methodView=open(compiledMethod.op);
 const view=methodView.liveOp,head=graph(methodView).edge(view.root,'stack');
 assert.equal(view.root,compiledMethod.function);
 assert.equal(graph(methodView).edge(view.root,'op'),compiledMethod.op);
 const enter=()=>send({startOp:view.op,steps:20000,frame:true,snapshot:false});
 assert.equal(enter().run.peak,2);
 assert.equal(send({steps:20000,frame:true,snapshot:false}).run.peak,3);
 const reset=()=>send({resetOp:true,stability:true});
 const interrupted=reset();
 assert.equal(graph(interrupted).edge(view.root,'stack'),head);
 assert(!graph(interrupted).edge(head,'next'));
 const {receiver,key:frameKey}=view.index;
 const metadata=result=>{
  const snapshot=e.snapshot(),type=snapshot[snapshot[receiver]+1],{edge}=graph(result);
  return edge(edge(type,'members'),'index')
 };
 const descriptor=graph(interrupted).edge(metadata(interrupted),'green');
 assert(descriptor);
 for(let i=0;i<2;++i){
  const done=send({startOp:view.op,steps:20000,stability:true});
  assert.equal(done.run.root,compiledMethod.function);
  assert(done.run.done&&!graph(done).edge(receiver,'green')&&!graph(done).edge(metadata(done),'green'));
  const restored=reset();
  assert.equal(graph(restored).edge(metadata(restored),'green'),descriptor);
  assert.equal(graph(restored).label(graph(restored).edge(receiver,'green')),'5');
  assert.equal(graph(restored).edge(graph(restored).edge(graph(restored).edge(head,'value'),'input'),'key'),frameKey);
  assert.equal(restored.stats.cells,interrupted.stats.cells)
 }
 close();
 const missing=open(directMethod.op,{present:false});
 assert.equal(missing.liveOp.root,directMethod.function);
 const early=send({startOp:directMethod.op,steps:20000,stability:true});
 assert(early.run.done&&early.run.peak===3);
 close();
 // A hand-built Return may expose the temporary stack node itself.
 const stackRead=node('Get',leaf('FunctionRef',0),leaf('Key','stack'));
 const borrowed=create('op',{...method,args:[node('Return',stackRead)]});
 const stackView=open(borrowed.op,{present:false});
 const borrowedHead=graph(stackView).edge(borrowed.function,'stack');
 const stackResult=runLive(borrowed.op);
 assert(borrowedHead && graph(stackResult).edge(borrowed.function,'value')===borrowedHead);
 close();
 const sameWorld=operation('match',compiled.op,'knowledge');
 assert.equal(graph(sameWorld).edge(borrowed.function,'value'),0);
 assert.equal(graph(sameWorld).label(graph(sameWorld).edge(returning.function,'value')),'7');
 assert.equal(graph(sameWorld).edge(graph(sameWorld).edge(finder,'knowledge'),'rootNode'),storedRoot);
 assert.equal(output(sameWorld)[0],liveEntry);
 assert.equal(graph(sameWorld).edge(liveEntry,'effect'),green5);
 assert.equal(graph(sameWorld).edge(directMethod.function,'stack'),0);
 assert.equal(graph(sameWorld).edge(compiledMethod.function,'stack'),0);
 console.log('PASS · original OP IDs, interrupted frame rollback, repeated runs and persistent ToolFinder');
 let shortPath;
 for(const present of [false,true]){
  const g=samples.studioProgram(samples.demo('blank'),projected,editor.studioTypes,new Map(),{present});
  const first=send({...samples.draft(g),start:g.start,steps:1,stability:true});
  const self=first.aliases[g.methodInput.receiver],key=first.aliases[g.methodInput.key];
  const initial=graph(first);
  assert.equal(Boolean(initial.edge(self,'green')),present);
  assert.equal(initial.edge(initial.edge(initial.edge(initial.edge(first.run.root,'stack'),'value'),'input'),'key'),key);
  const result=send({steps:20000,stability:true});
  const {edge,label}=graph(result);
  assert(result.run.done);
  assert.equal(edge(self,'green'),0);
  assert.equal(label(edge(self,'other')),'7');
  const snapshot=e.snapshot(),type=snapshot[snapshot[self]+1];
  const members=edge(edge(type,'members'),'index');
  assert(members&&edge(members,'other'));
  assert.equal(edge(members,'green'),0);
  if(!present)shortPath=result.run;
  else assert(result.run.count>shortPath.count&&result.run.peak>shortPath.peak);
  console.log('PASS · Index::remove',present?'erase':'early return',result.run.count)
 }
 for(const key of Object.keys(samples.demos).filter(k=>k!=='blank')){
  const cmd=program(key);
  if(key==='recursion'){cmd.frame=true;cmd.stability=true}
  let r=send(cmd);
  const aliases=r.aliases;
  if(key==='recursion'){
   const {edge,label}=graph(r);
   const get=(...names)=>names.reduce((i,k)=>edge(i,k),r.run.root);
   // Follow the same schema edges used to suspend a recursive invocation.
   function operandPhases(type){
    const members=edge(r.types[type],'members'), result=[];
    for(let n=edge(members,'first');n;n=edge(n,'next')){
     const pair=edge(n,'value'), member=edge(pair,'value'), state=edge(member,'activationState');
     if(state)result.push([label(edge(pair,'key')),label(state)]);
    }
    return result;
   }
   assert.deepEqual(operandPhases('Multiply'),[['lhs','Multiply::State::activateLhs'],['rhs','Multiply::State::activateRhs']]);
   assert.deepEqual(operandPhases('Set'),[['cell','Set::State::activateCell'],['key','Set::State::activateKey'],['value','Set::State::activateValue']]);
   assert.equal(label(get('stack','value','input','input')),'4');
   assert.equal(label(get('stack','previous','value','input','input')),'5');
   r=send({steps:20000,stability:true});
   const count=r.stats.cells;
   for(let i=0;i<10;i++){
    r=send({start:cmd.start,steps:20000});
    assert.equal(r.stats.cells,count);
    assert.equal(r.run.peak,6);assert.equal(r.run.count,530);
    const {edge,label}=graph(r);
    assert.equal(label(edge(r.run.root,'value')),'120')
   }
  }
  assert(r.run.done);assert.equal(r.run.root,aliases[cmd.start]);
  const {edge,label}=graph(r);
  const expected={get:'1',add:'52',call:'14',nested:'11',recursion:'120'};
  if(key in expected)assert.equal(label(edge(r.run.root,'value')),expected[key]);
  console.log(key,r.run.count,r.stats.cells)
 }
 // This order suspends Multiply before its left operand has a value.
 const reversed=samples.demo('recursion');
 const product=Object.values(reversed.nodes).find(n=>n.kind==='Multiply').links;
 const {lhs,rhs}=samples.K;
 [product[lhs],product[rhs]]=[product[rhs],product[lhs]];
 const left=send({...samples.draft(reversed),start:reversed.start,steps:20000,stability:true});
 assert(left.run.done);
 const leftGraph=graph(left);
 assert.equal(leftGraph.label(leftGraph.edge(left.run.root,'value')),'120');
 console.log('PASS · recursive call in the left operand',left.run.count);
 const task={train:[{input:[[1]],output:[[2]]}],test:[{input:[[3,4]]},{input:[[6]]}]};
 const r=send({taskId:'a',task,outputs:[[[4,3]],[[1]]],stability:true});
 const {edge,label}=graph(r);
 const get=(...names)=>names.reduce((i,k)=>edge(i,k),r.taskRoot);
 assert.equal(label(get('tests','last','value','output','width')),'1');
 const px=get('tests','first','value','input','pixels','first','value');
 assert.equal(label(edge(px,'color')),'arc::Color::green');
 assert.equal(edge(edge(px,'right'),'left'),px);
 assert.equal(label(edge(edge(px,'right'),'color')),'arc::Color::yellow');
 assert(send({probe:true,snapshot:false}).probe);
 console.log('PASS · full graph, ARC, orphan, cyclic links, unnamed key, address reuse, Index erase, String.size')
 const expectedLessons=[
  ['X=5'],['X=5','X=7'],[''],[],['X=7'],[],['X=1,Y=7','X=2,Y=5'],['X=1','X=3'],
  ['X=1,Y=5,Z=3','X=2,Y=7,Z=4'],['X=2,Y=7'],['','X=5'],['X=2'],['X=5'],['X=3','X=5'],['X=5'],['X=5,X=7']
 ];
 invalid({finderLesson:0});invalid({finderLesson:17});
 const lessonDrafts=new Map();
 function compileLesson(tree,facts,lesson){
  const studioFacts=facts&&{lesson,facts};
  return send({studio:{action:'compileAsPrompt',tree},studioFacts,snapshot:false}).studioResult
 }
 function runLesson(result,finder=result.finderId){
  assert(result.finder && finder);
  return solutionRows(operation('match',result.op,'knowledge',finder))
 }
 const assignments=rows=>rows.map(row=>row.solution).sort();
 const decodeLesson=text=>samples.readLesson(text,editor.studioTypes);
 const customRequest=({query,facts},custom)=>({studio:{action:'compileAsPrompt',tree:query},studioFacts:{custom,facts},snapshot:false});
 const customLesson=(data,custom)=>send(customRequest(data,custom)).studioResult;
 const lessonIds=new Set();
 for(const [index,expected] of expectedLessons.entries()){
  const number=index+1;
  const {lesson}=send({finderLesson:number,snapshot:false});
  assert.equal(lesson.number,number);
  assert(!lessonIds.has(lesson.finder));lessonIds.add(lesson.finder);
  const req={finder:lesson.finder,index:'knowledge',action:'match',input:lesson.input};
  const page=send({finder:req,stability:number===1||number===16});
  const rows=solutionRows(page);
  assert.deepEqual(rows.map(row=>row.solution).sort(),expected,'Match lesson '+number);
  if(number===14)assert.deepEqual(rows.map(row=>row.entries.length).sort(),[1,2]);
  if(number===16){
   assert.deepEqual(send({finderLesson:number,snapshot:false}).lesson,lesson);
   const again=send({finder:req,stability:true});
   assert.equal(again.stats.cells,page.stats.cells);
   assert(!e.snapshot()[rows[0].id]);
   assert.deepEqual(solutionRows(again).map(row=>row.solution),expected);
   invalid({finder:{...req,action:'register'}})
  }
  // The actual editor projection must preserve identity across a full
  // round trip, including references in the facts and the loop headers.
  const snapshot={...editor,...page,graph:e.snapshot()};
  const tree=samples.project(snapshot,lesson.input);
  const facts=page.finderInputs.filter(i=>i.lesson===number&&!i.query).map(i=>samples.project(snapshot,i.id));
  lessonDrafts.set(number,{tree,facts,lesson});
  const answer=compileLesson(tree,facts,number);
  assert.equal(answer.factInputs.length,facts.length);
  lessonDrafts.get(number).copy=answer.finderId;
  if(number===16)assert.notEqual(answer.finderId,lessonDrafts.get(6).copy);
  assert.notEqual(answer.finderId,lesson.finder);
  assert.deepEqual(assignments(runLesson(answer)),expected,'Edited copy '+number);
  const againstOriginal=runLesson(answer,lesson.finder);
  assert.deepEqual(assignments(againstOriginal),expected,'Recompiled query '+number);
  assert.deepEqual(againstOriginal.map(row=>row.entries),rows.map(row=>row.entries));
  // Persist the actual editor projection, including the distinction between
  // missing defaults and an ordered header, without retaining live IDs.
  const parts=[tree,...facts].map(t=>samples.lessonPart(structuredClone(t),lesson.input));
  parts[0].tree.folded=true;
  const file=JSON.stringify(samples.lessonDraft({title:'Lesson '+number,note:'Test',parts}));
  const restored=decodeLesson(file);
  assert.deepEqual(restored.query,tree);
  assert.deepEqual(restored.facts,facts);
  const own=customLesson(restored,number);
  assert.notEqual(own.finderId,answer.finderId);
  assert.deepEqual(assignments(runLesson(own)),expected,'Saved lesson '+number);
  assert.equal(customLesson(restored,number).finderId,own.finderId);
  invalid({finder:{finder:own.finderId,action:'register',index:'knowledge',input:own.factInputs[0]}});
  if(number===16){
   const {edge}=graph(send({stability:true}));
   const keys=id=>list(edge,edge(id,'asts')).map(expr=>edge(edge(expr,'rhs'),'value'));
   assert.deepEqual(keys(answer.op),keys(lesson.input));
   assert.notEqual(...keys(answer.op));
  }
  if(number===5){
   invalid({finder:{...req,action:'serialize'}});
   invalid({finder:{...req,finder}});
   const both=create('compileAsPrompt',node('Block',...['green','blue'].map(k=>
    node('Equal',node('Get',leaf('Object','pixel'),leaf('Key',k)),leaf('UnknownVar','X')))));
   assert(both.promptBlock && both.finder && !both.function);
   const same=send({finder:{...req,input:both.op}});
   assert.deepEqual(solutionRows(same).map(row=>row.solution),expected);
   invalid({finder:{...req,input:both.op,action:'register'}})
  }
 }
 const variable=name=>leaf('Var',name);
 const personal={title:'New',note:'',parts:[samples.studioSamples(true).query,fact].map(t=>samples.lessonPart(t))};
 const doc=samples.lessonDraft(personal);
 const firstCustom=customLesson(doc,101);
 assert.notEqual(customLesson(doc,102).finderId,firstCustom.finderId);
 const alt={...doc,facts:[node('Equal',getPixel,num(9))]};
 const edited=customLesson(alt,101);
 assert.notEqual(edited.finderId,firstCustom.finderId);
 assert.deepEqual(assignments(runLesson(edited)),['X=9']);
 assert.deepEqual(assignments(runLesson(firstCustom)),['X=5']);
 assert.throws(()=>decodeLesson('bad JSON'));
 const malformed=[
  {format:'graph'},{version:2},{title:' '},{facts:[]},{facts:Array(17).fill(fact)},
  {facts:[fact,null]},{facts:[node('Block',fact)]},{query:{...doc.query,id:1}},
  {query:node('Equal',leaf('Reference',1),num(2))},{query:node('Equal',variable('lost'),num(2))},
  {query:node('For',variable('i'),leaf('Table','A'))},{query:node('Equal',num(5))},
  {query:node('Block',...Array(256).fill(fact))},{query:node('Equal',getPixel,{...leaf('UnknownVar','X'),slot:3})},
  {query:node('Equal',getPixel,num(2147483648))},{query:node('constructor')},{query:node('While',num(1),fact)}
 ];
 for(const change of malformed)assert.throws(()=>decodeLesson(JSON.stringify({...doc,...change})));
 for(const id of [0,-1,'1',null])invalid(customRequest(doc,id));
 invalid(customRequest({...doc,facts:[]},101));
 invalid(customRequest({...doc,facts:Array(17).fill(fact)},101));
 const ambiguous=customRequest(doc,101);
 ambiguous.studioFacts.lesson=1;
 invalid(ambiguous);
 console.log('PASS · personal lesson format, all 16 round trips, validation, finder reuse and isolation');
 const {tree:local,lesson:letLesson}=lessonDrafts.get(12);
 assert.equal(local.args[1].kind,'VarDecl');
 local.args[1].args[1]=num(3);
 local.args[2].args[1]=num(8);
 assert.deepEqual(assignments(runLesson(compileLesson(local),letLesson.finder)),['X=2','X=3']);
 const nested=lessonDrafts.get(15);
 const outerLoop=nested.tree,innerLoop=outerLoop.args[2].args[0];
 assert.equal(innerLoop.kind,'For');
 innerLoop.args[0].value=innerLoop.args[2].args[0].args[1].value='j';
 assert.deepEqual(assignments(runLesson(compileLesson(outerLoop),nested.lesson.finder)),['X=5']);
 const {tree:loop,facts,lesson:loopLesson}=lessonDrafts.get(13);
 const header=facts[0];
 assert.equal(header.args[2].kind,'Values');
 assert.deepEqual(header.args[2].args,[num(1),num(2)]);
 header.args[2].args.pop();
 const copy=compileLesson(loop,facts,13);
 assert.deepEqual(assignments(runLesson(copy)),['X=3','X=5']);
 assert.equal(compileLesson(loop,facts,13).finderId,copy.finderId);
 assert.deepEqual(assignments(runLesson(copy,loopLesson.finder)),['X=5']);
 const headerInput=compileLesson(header);
 const headerTokens=operation('serialize',headerInput.op,'knowledge',copy.finderId);
 assert(output(headerTokens).length);
 assert.equal(runLesson(headerInput,copy.finderId).length,1);
 invalid({finder:{finder:copy.finderId,action:'register',index:'consequences',input:headerInput.op}});
 invalid({finder:{finder:copy.finderId,action:'register',index:'knowledge',input:copy.op}});
 const explicit=structuredClone(loop);
 explicit.args.splice(2,0,node('Values'));
 assert.deepEqual(runLesson(compileLesson(explicit),loopLesson.finder),[]);
 explicit.args[2].args.push(num(1),num(2));
 assert.deepEqual(assignments(runLesson(compileLesson(explicit),loopLesson.finder)),['X=5']);
 const same=structuredClone(lessonDrafts.get(16).tree);
 delete same.args[1].args[1].slot;
 assert.deepEqual(runLesson(compileLesson(same),lessonDrafts.get(16).lesson.finder),[]);
 reject('compile',header);
 reject('op',loop);
 reject('compileAsPrompt',node('For',variable('i'),leaf('Table','A')));
 reject('compileAsPrompt',node('For',num(1),leaf('Table','A'),fact));
 reject('compileAsPrompt',node('For',variable('i'),leaf('Table','A'),node('Values',variable('i'))));
 reject('compileAsPrompt',node('Equal',loop,num(1)));
 reject('compileAsPrompt',node('VarDecl',num(1),num(2)));
 reject('compileAsPrompt',node('Block',local.args[1],local.args[1]));
 reject('compileAsPrompt',leaf('Table','C'));
 reject('compileAsPrompt',{...leaf('UnknownVar','X'),slot:3});
 invalid({studio:{action:'compileAsPrompt',tree:loop},studioFacts:{lesson:13,facts:[loop]}});
 assert(send({stability:true}).stable);
 console.log('PASS · AST round trips, edited facts, let, headers, nested loops, capture identity and validation');
 assert.equal(output(operation('match',compiled.op,'knowledge'))[0],liveEntry);
 console.log('PASS · 16 Match lessons, concrete bindings, original entries, prompt blocks, isolation and cleanup');
}
run().catch(e=>{console.error(e);process.exitCode=1});
