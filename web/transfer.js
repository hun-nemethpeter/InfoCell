// Copy the editable OP projection into a regular main-editor graph. Use
// editor IDs throughout, including the back edges to the enclosing function.
function studioProgram(next,source,schema,reverse,bindings={}){
 const existing=users(next),pool=new Map(),args=new Map();
 const top=existing.length?Math.max(...existing.map(n=>n.y))+190:0;
 let y=top,fn;
 function constant(kind,value,x=550){
  if(kind==='FunctionRef')return fn;
  if(kind==='Reference')return next.nodes[reverse.get(value)];
  if(kind==='Key'&&Object.hasOwn(K,value))return next.nodes[K[value]];
  const key=kind+':'+value;
  if(!pool.has(key))pool.set(key,make(next,kind,x,y,String(value),value));
  return pool.get(key)
 }
 function append(node,x){
  const {kind,value,args:children}=node;
  if(value!==undefined){
   const ref=make(next,'ConstVar',x,y);
   const target=constant(kind,value,x+275);
   if(!target)throw Error(L('A hivatkozás már nem érhető el.','The reference is no longer available.'));
   slot(ref,'value',target);y+=147;
   return ref
  }
  const op=make(next,kind,x,y,kind==='Call'?node.method:undefined);
  if(kind==='Block'){
   let prior;
   for(const child of children){
    const link=make(next,'Activate',x+275,y);
    slot(link,'parent',op);slot(prior||op,prior?'next':'input',link);
    const instruction=append(child,x+550);
    slot(link,'input',instruction);link.y=instruction.y;prior=link
   }
   return op
  }
  if(kind==='Call'){
   const parameters=make(next,'Parameters',x+275,y+147);
   const method=make(next,'ConstVar',x+275,y,node.method+'Ref');
   slot(method,'value',constant('Key',node.method,x+550));
   slot(op,'method',method);slot(op,'parameters',parameters);slot(op,'parentFunction',fn);
   y+=147;
   slot(parameters,'self',append(children[0],x+550));
   slot(parameters,'key',append(children[1],x+550));
   return op
  }
  const keys=kind==='If'?['condition','then','else']:kind==='While'?['condition','statement']:
   kind==='Return'?['result']:schema[kind].map(f=>f.op);
  const items=children.map(child=>append(child,x+275));
  if(!items.length)y+=147;
  else op.y=(items[0].y+items.at(-1).y)/2;
  items.forEach((child,i)=>slot(op,keys[i],child));
  const name=argumentName(node);
  if(name){
   op.label='$'+name;args.set(name,target(next,items[1],'value'))
  }
  return op
 }
 next.example='blank';next.compact=false;
 delete next.focus;delete next.entryFn;delete next.second;delete next.methodInput;
 const method=source.kind==='Function';
 if(method||bindings.function){
  const name=method?'Index::'+source.name:bindings.function;
  fn=make(next,'Function',0,top,name);
  const body=append(method?source.args[0]:source,550);
  slot(fn,'op',body);
  const {node,frame,index}=makeStack(next,fn);
  for(const [key,n] of args){
   if(method&&(key==='self'||key===source.parameter))continue;
   index.links[n.id]=make(next,'Number',275,y,'',0).id;y+=147
  }
  const plan=[[fn,0,0],[node,0,1],[frame,0,2],[index,0,3]],paths=[[node.id,K.value,frame.id]];
  if(method){
   // Share the key object between the frame and receiver. An identically
   // labelled, separately allocated key would take the early return path.
   const receiver=make(next,'StdIndex',275,y,'self');
   const key=make(next,'Key',550,y,bindings.key||'green');
   const other=make(next,'Key',550,y+150,'other');
   const keep=make(next,'Number',825,y+150,'',7);
   receiver.links[other.id]=keep.id;
   index.links[K.self]=receiver.id;
   const param=constant('Key',source.parameter,1100);
   index.links[param.id]=key.id;
   plan.push([receiver,1,4],[key,1,2],[keep,2,4]);
   if(bindings.present!==false){
    const item=make(next,'Number',825,y,'',5);
    receiver.links[key.id]=item.id;plan.push([item,0,4])
   }
   next.methodInput={receiver:receiver.id,key:key.id,initial:bindings.present!==false}
  }
  // The overview shows the actual chain of block instructions, with the
  // receiver and call frame beside it. Full view keeps every operand editable.
  plan.push([body,1,0]);
  let row=0;
  for(let link=body.kind==='Block'&&target(next,body,'input');link;link=target(next,link,'next')){
   const instruction=target(next,link,'input');
   plan.push([link,2,row],[instruction,3,row]);
   if(instruction.kind==='If'){
    const cond=target(next,instruction,'condition');
    plan.push([cond,4,row],[target(next,instruction,'then'),3,row+1]);
    if(cond.kind==='Not')plan.push([target(next,cond,'input'),5,row]);
    if(target(next,instruction,'else'))plan.push([target(next,instruction,'else'),4,row+1]);
    row++
   }else if(instruction.kind==='Erase'){
    plan.push([target(next,instruction,'cell'),4,row],[target(next,instruction,'key'),5,row])
   }
   row++
  }
  next.start=next.entryFn=fn.id;
  next.plan=plan.map(([n,x,y])=>[n.id,x,y]);
  next.focus=next.plan.map(([id])=>id);next.paths=paths;
  next.compact=body.kind==='Block'
 }else next.start=append(source,0).id;
 if(users(next).length>500)throw Error(L('A főgráfon legfeljebb 500 sejt lehet.','The program allows up to 500 cells.'));
 return next
}

// A pin refers to a live registry entry. Never put registry IDs into an
// editor draft, its undo history or the JSON used to build the next World.
function pinButton(id){
 if(!session||!ptr(id)||readGraph()!==session)return '';
 return '<button class="outline pinCell" data-pin="'+id+'" title="'+L('Élő sejt kitűzése a főgráfra','Pin live cell to the program graph')+'">'+
  icon('plus',15)+L('Kitűzés','Pin cell')+'</button>'
}
function installPinning(){
 dlg.addEventListener('click',event=>{
  const button=event.target.closest('[data-pin]');
  if(!button)return;
  event.stopPropagation();
  pinCell(Number(button.dataset.pin))
 },true)
}
function pinCell(rid){
 if(!ptr(rid))return;
 stop();endWire();stackView=false;
 if(dlg.open)dlg.close();
 const local=session.reverse.get(rid);
 const pins=session.pins??=new Map();
 if(local&&g.nodes[local]&&!g.nodes[local].temp&&!g.nodes[local].sys){
  selected=local;
  if(g.compact&&!g.focus?.includes(local))g.compact=false
 }else{
  selected='pin-'+rid;
  if(!pins.has(selected)){
   const {nodes}=visible();
   const x=nodes.length?Math.min(...nodes.map(n=>n.x)):0;
   let y=nodes.length?Math.max(...nodes.filter(n=>!n.live).map(n=>n.y),-156)+156:0;
   let col=0;
   while(nodes.some(n=>Math.abs(n.y-y)<110&&Math.abs(n.x-x-col*275)<220)){
    if(++col===4){col=0;y+=156}
   }
   pins.set(selected,liveCard(rid,selected,x+col*275,y))
  }
 }
 $('inspector').scrollTop=0;render(true);
 if(mobileLayout())rail('right')
}
function liveCard(rid,id,x,y){
 const type=label(typeOf(rid)),kind=Object.keys(kinds).find(k=>kinds[k].type===type&&k!=='Type')||'Object';
 return {id,x,y,live:rid,sys:true,kind,liveType:type||'#'+typeOf(rid),label:nameOf(rid),links:{}}
}
function withPins(scene){
 if(!session?.pins?.size)return scene;
 const {nodes,links}=scene;
 const byId=new Map(nodes.map(n=>[n.id,n]));
 for(const n of session.pins.values()){
  nodes.push(n);byId.set(n.id,n)
 }
 for(const a of session.pins.values()){
  const edges=edgesOf(a.live);
  if(types)edges.unshift([session.typeKey,typeOf(a.live)]);
  for(const [key,rid] of edges){
   const b=byId.get('pin-'+rid)||byId.get(session.reverse.get(rid));
   if(b)links.push({a,b,key:key===session.typeKey?K.__type__:'key-'+key,pinName:nameOf(key)})
  }
 }
 return scene
}
function inspectPin(n,box){
 const rid=n.live;
 box.innerHTML='<div class="headcell">'+badge(n.kind)+'<div><div class="name">'+esc(title(n))+'</div><div class="id">#'+rid+' · '+esc(n.liveType)+'</div></div></div>'+
  '<div class="fields"><p>'+L('Élő nézet. Egy kulcsra vagy célra kattintva azt is kitűzheted.','Live view. Select a key or target to pin it too.')+'</p>'+
  '<button class="outline" id="pinInspect">'+L('Sejtböngésző','Cell browser')+'</button>'+
  (session.pins?.has(n.id)?'<button class="outline" id="unpin">'+L('Kitűzés levétele','Unpin')+'</button>':'')+'</div>'+
  '<div class="memberList">'+[[session.typeKey,typeOf(rid)],...edgesOf(rid)].map(([k,v])=>'<div>'+jump(k)+'<span>→</span>'+jump(v)+'</div>').join('')+'</div>';
 $('pinInspect').onclick=()=>openExplorer(null,rid);
 if($('unpin'))$('unpin').onclick=()=>{session.pins.delete(n.id);selected=g.start;render(true)};
 box.querySelector('.memberList').onclick=e=>{
  const id=e.target.closest('[data-jump]')?.dataset.jump;
  if(id)pinCell(+id)
 }
}
