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
 read('model.js')+read('studio.js')+read('transfer.js')+
 'let session,graphView;'+bridge.slice(bridge.indexOf('function readGraph'),bridge.indexOf('function liveId'))+
 '\nreturn {draft,demo,demos,K,studioSamples,studioProgram,project:(state,id)=>{session=state;return studioProjection(id)}}')();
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
 assert.deepEqual(output(operation('match',set.id)),[entry]);
 operation('register',add.id,'selfBuilders',finder,false);
 const self=operation('match',add.id,'selfBuilders');
 assert.equal(graph(self).edge(add.tool,'selfBuilders'),shared);
 assert.equal(graph(self).edge(output(self)[0],'tool'),add.tool);
 for(const id of [green5,green7,green5])operation('register',id,'knowledge',finder,false);
 const capture=operation('match',greenX,'knowledge');
 assert.deepEqual(output(capture).map(id=>graph(capture).edge(id,'effect')).sort(),[green5,green7].sort());
 const exact=operation('match',green5,'knowledge');
 assert.equal(output(exact).length,1);
 assert.equal(graph(exact).edge(output(exact)[0],'effect'),green5);
 const discovery=operation('register',equation,'solvers',existing[0]);
 const sameSolvers=operation('register',equation,'solvers',existing[0]);
 assert.equal(discovery.stats.cells,sameSolvers.stats.cells);
 const solver=operation('match',equation,'solvers',existing[0]);
 assert(output(solver).length && output(solver).every(id=>graph(solver).edge(id,'solver')));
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
}
run().catch(e=>{console.error(e);process.exitCode=1});
