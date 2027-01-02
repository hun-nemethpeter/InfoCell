// node web/test.cjs <emscripten build directory> [native executable]
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const {spawnSync}=require('node:child_process');
const moduleFactory=require(path.resolve(process.argv[2],'infocell.js'));
const read=name=>fs.readFileSync(path.join(__dirname,name),'utf8');
// Use the editor's actual sample graphs, without a DOM.
const editor=read('editor.js');
const samples=Function("const L=(hu,en)=>en;"+
 editor.slice(editor.indexOf('const kinds='),editor.indexOf('const $=id=>')).replace('@@LINES@@','{}')+
 read('model.js')+'\nreturn {draft,demo,demos,K}')();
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
