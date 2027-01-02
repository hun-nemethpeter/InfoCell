// The editor holds syntax, never a parallel interpreter. Only FunctionRef leaves
// in a compiled OP projection refer back to a live function in this World.
const studioLeaf=(kind,value)=>({kind,value,args:[]});
const studioNode=(kind,...args)=>({kind,args});
function studioSamples(ast){
 const leaf=studioLeaf,node=studioNode,n=v=>leaf('Number',v),x=()=>leaf('UnknownVar','X');
 const pixel=()=>leaf('Object','pixel'),key=()=>leaf('Key','green'),get=()=>node('Get',pixel(),key());
 const parameter=name=>leaf('Parameter',name),index=()=>parameter('index'),k=()=>parameter('key');
 return {
  fact:node('Equal',get(),n(5)),query:node('Equal',get(),x()),
  equation:node('Equal',node('Add',x(),n(2)),n(5)),sum:node('Add',n(1),n(2)),
  set:node('Set',pixel(),key(),n(7)),
  remove:ast?node('Block',node('If',node('Not',node('Has',index(),k())),node('Return')),
   node('Erase',index(),k())):node('Block',node('If',node('Not',node('Has',pixel(),key())),node('Return')),
   node('Erase',pixel(),key()))
 }
}
function studioExpression(node){
 const {kind,value,args}=node,a=args.map(studioExpression);
 if(!kind)return '…';
 if(kind==='FunctionRef')return 'fn #'+value;
 if(kind==='Reference')return nameOf(value)+' #'+value;
 if(kind==='Parameter')return '$'+value;
 if(value!==undefined)return String(value);
 const op={Equal:'=',NotEqual:'≠',Add:'+',Subtract:'−',Multiply:'×',Divide:'÷',LessThan:'<',GreaterThan:'>',
  LessThanOrEqual:'≤',GreaterThanOrEqual:'≥',And:'∧',Or:'∨',Same:'≡',NotSame:'≢'}[kind];
 if(op)return a.map((v,i)=>args[i].args.length&&args[i].kind!=='Get'?'('+v+')':v).join(' '+op+' ');
 if(kind==='Get')return a[0]+'.'+a[1];
 if(kind==='Block')return '{ '+a.join(' · ')+' }';
 return kind+'('+a.join(', ')+')'
}

// Read the actual OP graph, including compiler-generated Get chains and
// Activate links. Follow operand edges only, never parent, ast or stack.
function studioProjection(root){
 const {types,studioTypes,trueId,falseId}=session;
 let count=0;
 function read(id,depth){
  if(!id||++count>9*256||depth>40)throw Error(L('A gráf túl nagy vagy hiányos.','Graph too large or incomplete.'));
  const type=typeOf(id),value=getEdge(id,'value'),child=key=>read(getEdge(id,key),depth+1);
  if(type===types.ConstVar){
   if(typeOf(value)===types.Function)return studioLeaf('FunctionRef',value);
   if(value===trueId||value===falseId)return studioLeaf('Bool',value===trueId);
   if(session.studioRefs.includes(value))return studioLeaf('Reference',value);
   if(typeOf(value)===types.Number)return studioLeaf('Number',Number(label(value)));
   return studioLeaf(typeOf(value)===types.String?'Key':'Object',label(value))
  }
  if(['ast::Parameter','ast::Self','ast::Member','ast::Return'].includes(label(type)))
   return studioLeaf('UnknownVar',label(getEdge(id,'key'))||label(type).slice(5));
  if(label(type)==='op::UnknownVar')return studioLeaf('UnknownVar',label(value));
  if(type===types.Block){
   const block=studioNode('Block');
   for(let p=getEdge(id,'input');p;p=getEdge(p,'next'))block.args.push(read(getEdge(p,'input'),depth+1));
   return block
  }
  if(type===types.If)return studioNode('If',child('condition'),child('then'),...(getEdge(id,'else')?[child('else')]:[]));
  if(type===types.While)return studioNode('While',child('condition'),child('statement'));
  if(type===types.Return)return studioNode('Return',...(getEdge(id,'result')?[child('result')]:[]));
  const kind=Object.keys(studioTypes).find(k=>types[k]===type);
  if(!kind)throw Error(L('Nem szerkeszthető típus','Unsupported type')+' · '+nameOf(type));
  return studioNode(kind,...studioTypes[kind].map(f=>child(f.op)))
 }
 return read(root,1)
}

async function openStudio(input,root){
 stop();controls();
 const title=L('AST / OP szerkesztő','AST / OP editor');
 modal(title,'<p id="stLoading">'+L('Gráf beolvasása…','Reading graph…')+'</p>');
 try{
  if(!await ready()||!dlg.open||!$('stLoading'))return;
  showStudio(title,input,root)
 }catch(err){
  if($('stLoading'))$('stLoading').textContent=err.message;
  else throw err
 }
}

function showStudio(title,input,root){
 const schema=session.studioTypes;
 const draftFor=ast=>({tree:studioSamples(ast).fact,undo:[],redo:[],selected:'r',scale:1});
 const state=session.studio??={mode:'ast',ast:draftFor(true),op:draftFor(false),titles:new Map(),records:new Map()};
 const edit=L('Sejttípus módosítása','Change cell type'),empty=L('Válassz típust','Choose type');
 const undo=L('Visszavonás','Undo'),redo=L('Mégis','Redo');
 const inputId=input?.id;
 const programInputs=session.finderInputs.filter(i=>i.source==='editor');
 modal(title,`
  <div id="studio">
   <div class="stBar">
    <div class="tfModes"><button id="stAst">AST</button><button id="stOp">OP</button></div>
    <button class="outline" id="stNew">${icon('blank',16)}${L('Új','New')}</button>
    <select id="stSample" aria-label="${L('Minták','Examples')}"></select>
    ${inputId?'<button class="outline" id="stImport">'+icon('load',16)+L('Bemenet másolása','Copy input')+'</button>':''}
    <div class="stTools">
     <button id="stUndo" title="${undo} (Ctrl+Z)" aria-label="${undo}">${icon('undo',16)}</button>
     <button id="stRedo" title="${redo} (Ctrl+Y)" aria-label="${redo}">${icon('redo',16)}</button>
    </div>
    <div class="spacer"></div>
    <div class="stActions">
     <button id="stBuild" class="outline"></button>
     <button class="outline" id="stCompile" data-action="compile">compile</button>
     <button class="primary" id="stPrompt" data-action="compileAsPrompt">compileAsPrompt ${icon('arrow',15)}</button>
    </div>
   </div>
   <div class="stLine"><strong id="stMode"></strong><code id="stExpr"></code><small id="stCount"></small></div>
   <div id="stView" tabindex="0" role="region" aria-label="${L('Szerkeszthető sejtgráf','Editable cell graph')}">
    <div id="stTree"></div>
   </div>
   <div class="stStrip">
    <div class="stTools">
     <button id="stMinus" aria-label="${L('Kicsinyítés','Zoom out')}">${icon('minus',16)}</button>
     <button id="stScale"></button>
     <button id="stPlus" aria-label="${L('Nagyítás','Zoom in')}">${icon('plus',16)}</button>
     <button id="stFit" title="${L('Gráf igazítása','Fit graph')}">${icon('fit',16)}</button>
    </div>
    <div id="stSelection"></div>
   </div>
   <div class="stFoot"><span id="stMessage" role="status"></span><div id="stResult"></div></div>
  </div>`);
 const panel=$('studio'),view=$('stView'),tree=$('stTree'),samples=$('stSample');
 const msg=$('stMessage'),result=$('stResult');
 const values={Number:0,Bool:true,Key:'green',Object:'pixel',UnknownVar:'X',Parameter:'key'};
 if(session.studioRefs.length)values.Reference=session.studioRefs[0];
 const flow=['Block','If','While','Return'];
 let draft,ast,paths,edited;
 const isCall=kind=>Object.hasOwn(schema,kind);
 function typeName(kind){
  if(ast&&isCall(kind))return 'ast::Call';
  const constant=kind==='FunctionRef'||Object.hasOwn(values,kind)&&!['UnknownVar','Parameter'].includes(kind);
  return state.mode+'::'+(constant?'ConstVar':kind)
 }
 function fresh(kind){
  if(Object.hasOwn(values,kind))return studioLeaf(kind,values[kind]);
  const fields=schema[kind]||[];
  const boolean=['Not','And','Or'].includes(kind);
  const children=fields.map(({op})=>op==='cell'?studioLeaf('Object','pixel'):op==='key'?studioLeaf('Key','green'):
   boolean?studioLeaf('Bool',true):studioLeaf('Number',0));
  if(kind==='Block')children.push(studioNode(''));
  if(kind==='While'||kind==='If')children.push(studioLeaf('Bool',true),studioNode(''));
  return studioNode(kind,...children)
 }
 const option=(value,text=value)=>'<option value="'+esc(value)+'">'+esc(text)+'</option>';
 function choices(wrap){
  const group=(title,kinds)=>'<optgroup label="'+title+'">'+kinds.map(k=>option(k)).join('')+'</optgroup>';
  return (wrap?'':group(L('Értékek','Values'),Object.keys(values).filter(k=>ast||k!=='Parameter')))+
   group(L('Műveletek','Operations'),Object.keys(schema))+group(L('Vezérlés','Control flow'),flow)
 }
 function slots(node){
  const {kind,args}=node;
  if(isCall(kind))return schema[kind].map(f=>f[state.mode]);
  if(kind==='Block')return args.map((_,i)=>ast?'asts['+i+']':i?'next · '+(i+1):'input');
  if(kind==='If')return ['condition','then','else'];
  if(kind==='While')return ['condition','statement'];
  return [ast?'value':'result']
 }
 function indexTree(node,path,parent,index){
  paths.set(path,{node,parent,index});
  node.args.forEach((child,i)=>indexTree(child,path+'.'+i,node,i))
 }
 function card(node,path){
  const {kind,args,value}=node,leaf=value!==undefined;
  const header=kind?typeName(kind):empty;
  const toggle=args.length?'<button data-fold="'+path+'" aria-expanded="'+!node.folded+'" title="'+L('Ág nyitása vagy zárása','Expand or collapse branch')+'">'+icon(node.folded?'plus':'minus',14)+'</button>':
   '<button data-pick="'+path+'" title="'+L('Kijelölés','Select cell')+'">'+icon('edit',14)+'</button>';
  const select=`<select class="stType" data-type="${path}" aria-label="${edit} · ${esc(header)}">
   ${option('',empty)}${kind==='FunctionRef'?option(kind):''}${choices(false)}</select>`;
  let html=`<div class="stCell" data-path="${path}"><div class="stHead">
   <label title="${edit}"><span>${esc(header)}</span>${icon('chevron',14)}${select}</label>
   ${toggle}</div>`;
  if(node.folded)return html+'<button class="stSummary" data-fold="'+path+'">'+esc(studioExpression(node))+'</button></div>';
  if(ast&&isCall(kind))html+='<div class="stMethod"><span>method</span><b>op::'+kind+'</b></div>';
  if(leaf){
   const data='data-literal="'+path+'" aria-label="'+kind+'"';
   const input=kind==='Number'?'type="number" step="1"':'type="text" maxlength="60"';
   const field=kind==='Bool'?'<select '+data+'>'+option('true')+option('false')+'</select>':
    kind==='Reference'?'<select '+data+'>'+session.studioRefs.map(id=>option(id,nameOf(id)+' #'+id)).join('')+'</select>':
    kind==='FunctionRef'?'<button data-explore="'+value+'">fn #'+value+'</button>':
    '<input '+data+' '+input+' value="'+esc(value)+'" spellcheck="false">';
   const key=kind==='Parameter'?'key':kind==='UnknownVar'?'name':kind==='FunctionRef'?'value':kind==='Reference'?'ref':kind;
   html+='<div class="stValue" data-kind="'+kind+'"><span>'+key+'</span>'+field+'</div>'
  }
  const names=slots(node);
  args.forEach((child,i)=>{
   const key=path+'.'+i;
   const remove=kind==='Block'||kind==='If'&&i===2||kind==='Return';
   const order=kind==='Block'&&i>0?'<button data-up="'+key+'" title="'+L('Előre','Move up')+'">↑</button>':'';
   html+='<div class="stSlot"><span>'+names[i]+(kind==='Block'&&!ast?'<small>op::Activate.input</small>':'')+'</span>'+
    order+(remove?'<button data-drop="'+key+'" title="'+L('Eltávolítás','Remove')+'">'+icon('minus',14)+'</button>':'')+
    '</div><div class="stLink">'+card(child,key)+'</div>'
  });
  const add=kind==='Block'?L('Utasítás','Statement'):kind==='If'&&args.length===2?'else':kind==='Return'&&!args.length?names[0]:'';
  if(add)html+='<button class="stAdd" data-add="'+path+'">'+icon('plus',13)+add+'</button>';
  return html+'</div>'
 }
 function select(path){
  draft.selected=path;
  tree.querySelector('.stChosen')?.classList.remove('stChosen');
  tree.querySelector('[data-path="'+path+'"]').classList.add('stChosen');
  const {node,parent}=paths.get(path);
  const title=node.kind||empty;
  $('stSelection').innerHTML='<b>'+esc(title)+'</b>'+
   '<select id="stWrap" aria-label="'+L('Köré építés','Wrap in')+'">'+option('',L('Köré építés…','Wrap in…'))+choices(true)+'</select>'+
   (node.args.length>0?'<select id="stLift" aria-label="'+L('Kiemelés','Keep child')+'">'+option('',L('Kiemelés…','Keep child…'))+slots(node).slice(0,node.args.length).map((s,i)=>option(i,s)).join('')+'</select>':'')+
   (node.args.length===2?'<button id="stSwap">'+L('Csere','Swap')+'</button>':'')+
   (parent?'<button id="stRoot">'+L('Gyökérhez','To root')+'</button>':'')+
   '<button id="stClear" title="'+L('Részfa törlése','Clear subtree')+'">'+icon('trash',15)+'</button>'
 }
 function zoom(z){
  draft.scale=Math.min(1.7,Math.max(.1,z));
  tree.style.zoom=draft.scale;
  $('stScale').textContent=Math.round(100*draft.scale)+'%'
 }
 function fit(auto=false){
  const ideal=Math.min(1,(view.clientWidth-4)/tree.offsetWidth,(view.clientHeight-4)/tree.offsetHeight);
  zoom(auto?Math.max(.67,ideal):ideal);
  view.scrollTo(0,0)
 }
 function refresh(){
  const nodes=Array.from(paths.values(),v=>v.node);
  const invalid=nodes.some(n=>!n.kind||n.kind==='Number'&&(!Number.isInteger(n.value)||n.value< -2147483648||n.value>2147483647)||
   typeof n.value==='string'&&(!n.value.trim()||new TextEncoder().encode(n.value).length>128)||
   n.kind==='Parameter'&&['self','__type__'].includes(n.value));
  const control=nodes.some(n=>flow.includes(n.kind)||n.kind==='Parameter'),unknown=nodes.some(n=>n.kind==='UnknownVar');
  $('stUndo').disabled=!draft.undo.length;
  $('stRedo').disabled=!draft.redo.length;
  $('stCompile').disabled=invalid||unknown;
  $('stPrompt').disabled=invalid||control;
  $('stBuild').disabled=invalid;
  $('stCount').textContent=nodes.length+L(' sejt',' cells');
  $('stExpr').textContent=studioExpression(draft.tree);
  const r=draft.result;
  msg.className=invalid?'stWarning':'';
  msg.textContent=invalid?L('Töltsd ki a hiányzó mezőket. A számok 32 bites egészek.','Complete all fields. Numbers must be 32-bit integers.'):
   r?L('Elkészült. A sejteket az azonosítójukra kattintva vizsgálhatod meg.','Ready. Select an ID to inspect its cell.'):
   ast&&unknown&&control?L('Az UnknownVar csak promptban, a vezérlés és a Parameter csak függvényben fordítható.','UnknownVar needs a prompt. Control flow and Parameter need a function.'):
   ast&&unknown?L('Az UnknownVar fordításához válaszd a compileAsPrompt gombot.','Use compileAsPrompt for UnknownVar.'):
   ast&&control?L('A compile függvényt készít. A Parameter neveiből Cell típusú paraméterek lesznek.','compile builds a function with a Cell parameter for each Parameter name.'):
   L('A fejlécben típust válthatsz, az értékeket a gráfon írhatod át.','Change types in the headers and edit values directly on the graph.');
  result.innerHTML=r?[['ast','AST'],['function','op::Function'],['op','OP']].map(([key,title])=>
    r[key]?'<button data-explore="'+r[key]+'">'+title+' #'+r[key]+icon('external',12)+'</button>':'').join('')+
    (!ast&&r.finder&&!unknown&&!pending()?'<button id="stCanvas">'+icon('plus',14)+L('Főgráfra','To program')+'</button>':'')+
    (r.finder?'<button class="primary" id="stFinder">ToolFinder '+icon('arrow',15)+'</button>':''):''
 }
 function render(auto=false){
  draft=state[state.mode];ast=state.mode==='ast';
  panel.dataset.mode=state.mode;
  $('stAst').setAttribute('aria-pressed',ast);$('stOp').setAttribute('aria-pressed',!ast);
  $('stMode').textContent=ast?'AST':'OP';
  const mode=ast?'AST':'OP';
  $('stBuild').textContent=L(mode+' létrehozása','Create '+mode);
  $('stBuild').dataset.action=state.mode;
  $('stCompile').hidden=$('stPrompt').hidden=!ast;
  samples.innerHTML=option('',L('Minták…','Examples…'))+Object.entries(studioSamples(ast)).map(([key,v])=>
   option(key,key==='remove'?'Block · If · Erase':studioExpression(v))).join('');
  if(programInputs.length)samples.innerHTML+='<optgroup label="'+L('Főgráf','Program')+'">'+
   programInputs.map(i=>option('#'+i.id,nameOf(i.id)+' #'+i.id)).join('')+'</optgroup>';
  paths=new Map();indexTree(draft.tree,'r');
  tree.innerHTML=card(draft.tree,'r');
  for(const s of tree.querySelectorAll('[data-type]'))s.value=paths.get(s.dataset.type).node.kind;
  for(const s of tree.querySelectorAll('select[data-literal]'))s.value=paths.get(s.dataset.literal).node.value;
  select(paths.has(draft.selected)?draft.selected:'r');
  refresh();zoom(draft.scale);
  if(auto)fit(true);
  else tree.querySelector('.stChosen>.stHead')?.scrollIntoView({block:'nearest',inline:'nearest'})
 }
 function save(d){
  d.undo.push({tree:structuredClone(d.tree),selected:d.selected,result:d.result});
  if(d.undo.length>60)d.undo.shift();
  d.redo=[];delete d.result
 }
 function history(redo){
  const from=redo?draft.redo:draft.undo,to=redo?draft.undo:draft.redo;
  if(!from.length)return;
  to.push({tree:draft.tree,selected:draft.selected,result:draft.result});
  Object.assign(draft,from.pop());render()
 }
 function change(path,node,auto=false){
  save(draft);
  const {parent,index}=paths.get(path);
  if(parent)parent.args[index]=node;
  else draft.tree=node;
  draft.selected=path;
  render(auto);
  if(paths.size>(ast?256:9*256)||Array.from(paths.keys()).some(p=>p.split('.').length>(ast?32:40))){
   history(false);draft.redo=[];refresh();
   msg.textContent=L('Túl nagy vagy túl mély a gráf.','Graph too large or deeply nested.')
  }
 }
 function updateLiteral(el){
  if(draft.selected!==el.dataset.literal)select(el.dataset.literal);
  const {node}=paths.get(el.dataset.literal);
  if(edited!==el){save(draft);edited=el}
  node.value=node.kind==='Bool'?el.value==='true':node.kind==='Number'||node.kind==='Reference'?(el.value===''?'':Number(el.value)):el.value;
  refresh()
 }
 async function run(action){
  panel.inert=true;panel.setAttribute('aria-busy',true);
  msg.textContent=L('Sejtek létrehozása és gráffrissítés…','Creating cells and reading graph…');
  try{
   // Collapse is a view preference, not part of a program or cache key.
   const syntax=n=>({...('value' in n?{value:n.value}:{}),kind:n.kind,args:n.args.map(syntax)});
   const response=await request({studio:{action,tree:syntax(draft.tree)}});
   if(!response)return;
   const r=response.studioResult;
   draft.result=r;
   if(r.ast)state.records.set(r.ast,{mode:'ast',tree:structuredClone(draft.tree),result:r});
   if(r.finder)state.titles.set(r.op,studioExpression(draft.tree));
   if(ast&&r.op){
    const compiled=studioProjection(r.op);
    // Keep compiler-generated frame access paths legible on first open.
    function compact(n){
     if(n.kind==='Get'&&n.args[0].kind==='Get'&&n.args[0].args[1].value==='input')n.folded=true;
     else n.args.forEach(compact)
    }
    compact(compiled);
    save(state.op);
    Object.assign(state.op,{tree:compiled,selected:'r',result:r});
    state.mode='op'
   }
   if(r.op)state.records.set(r.op,{mode:'op',tree:structuredClone(state.op.tree),result:r});
   if(panel.isConnected&&dlg.open)render(true)
  }catch(err){
   msg.className='stWarning';
   msg.textContent=err.message==='Unknown char!'?L('A kulcs vagy a paraméternév nem támogatott karaktert tartalmaz.','A key or parameter contains an unsupported character.'):err.message
  }finally{panel.inert=false;panel.setAttribute('aria-busy',false)}
 }
 // The main editor owns its own IDs. Append a copy to a draft, keeping
 // references to existing program cells and sharing repeated constants.
 function addToProgram(){
  const next=copy(before?.g||g),literals=new Map();
  let y=users(next).length?Math.max(...users(next).map(n=>n.y))+190:0;
  function append(node,x){
   const {kind,value,args}=node;
   if(value!==undefined){
    const ref=make(next,'ConstVar',x,y);
    const key=kind+':'+value;
    if(!literals.has(key)){
     const target=kind==='Reference'?next.nodes[session.reverse.get(value)]:
      make(next,kind,x+275,y,String(value),value);
     literals.set(key,target)
    }
    slot(ref,'value',literals.get(key));y+=150;
    return ref
   }
   const op=make(next,kind,x,y);
   const children=args.map(child=>append(child,x+275));
   op.y=(children[0].y+children.at(-1).y)/2;
   children.forEach((child,i)=>slot(op,schema[kind][i].op,child));
   return op
  }
  next.start=append(draft.tree,0).id;
  if(users(next).length>500){
   msg.textContent=L('A főgráfon legfeljebb 500 sejt lehet.','The program allows up to 500 cells.');
   return
  }
  next.compact=false;next.example='blank';
  delete next.focus;delete next.entryFn;delete next.second;
  confirmAction(L('Másolat a főgráfra','Copy to program'),
   L('A kifejezés új sejtjei a meglévő programhoz kerülnek. A szerkesztés új Worldöt indít, így a mostani ToolFinder-példányok és vázlatok megszűnnek.',
    'Append the expression to your existing program. Editing starts a new World and clears the current ToolFinders and drafts.'),
   L('Hozzáadás','Append'),()=>{dlg.close();loadGraph(next)})
 }
 function useFinder(){
  const id=draft.result.op;
  const ui=session.finderUI??={index:'knowledge',detail:false};
  const item=session.finderInputs.find(i=>i.id===id);
  if(ui.index==='solvers'&&!item.equation)ui.index='knowledge';
  ui.inputs??={};
  ui.inputs[ui.index]=id;
  ui.inputs.knowledge=id;
  delete ui.comparison;showToolFinder()
 }
 tree.onfocusin=e=>{
  const path=e.target.closest('[data-path]')?.dataset.path;
  if(path&&draft.selected!==path)select(path)
 };
 tree.onfocusout=()=>{edited=null};
 tree.oninput=e=>{if(e.target.dataset.literal)updateLiteral(e.target)};
 panel.onchange=e=>{
  const el=e.target,path=draft.selected,{node}=paths.get(path);
  if(el.id==='stSample'&&el.value){
   if(el.value.startsWith('#'))importInput(+el.value.slice(1));
   else change('r',studioSamples(ast)[el.value],true)
  }
  if(el.dataset.type){
   const replacement=fresh(el.value);
   const previous=paths.get(el.dataset.type).node;
   if(isCall(el.value)&&isCall(previous.kind))replacement.args=replacement.args.map((v,i)=>previous.args[i]||v);
   change(el.dataset.type,replacement)
  }
  if(el.id==='stWrap'&&el.value){
   const wrapper=fresh(el.value);
   wrapper.args[0]=node;change(path,wrapper)
  }
  if(el.id==='stLift'&&el.value!=='')change(path,node.args[+el.value])
 };
 function importInput(id){
  try{
   change('r',studioProjection(id),true);
   if(id===inputId&&input.tool)msg.textContent=L('Az eszközleírás paraméterei itt UnknownVar sejtek.','Tool parameters are represented here as UnknownVar cells.')
  }catch(err){msg.textContent=err.message}
 }
 panel.onclick=e=>{
  const b=e.target.closest('button');
  if(!b){
   const path=e.target.closest('[data-path]')?.dataset.path;
   if(path&&draft.selected!==path)select(path);
   return
  }
  const d=b.dataset,path=draft.selected,{node}=paths.get(path);
  if(d.action)return run(d.action);
  if(d.explore)return openExplorer(null,+d.explore);
  if(d.pick)return select(d.pick);
  if(d.fold){
   const item=paths.get(d.fold).node;
   item.folded=!item.folded;draft.selected=d.fold;render();
   return
  }
  if(d.add){
   const copy=structuredClone(paths.get(d.add).node);
   copy.args.push(studioNode(''));change(d.add,copy);
   const child=d.add+'.'+(copy.args.length-1);
   if(paths.has(child)){select(child);tree.querySelector('.stChosen>.stHead').scrollIntoView({block:'nearest',inline:'nearest'})}
   return
  }
  if(d.drop||d.up){
   const key=d.drop||d.up,{parent,index}=paths.get(key),copy=structuredClone(parent);
   if(d.drop)copy.args.splice(index,1);
   else [copy.args[index],copy.args[index-1]]=[copy.args[index-1],copy.args[index]];
   if(!copy.args.length&&parent.kind==='Block')copy.args.push(studioNode(''));
   return change(key.slice(0,key.lastIndexOf('.')),copy)
  }
  switch(b.id){
   case 'stAst':case 'stOp':state.mode=b.id==='stAst'?'ast':'op';render();break;
   case 'stNew':change('r',studioNode(''),true);break;
   case 'stUndo':history(false);break;
   case 'stRedo':history(true);break;
   case 'stSwap':change(path,studioNode(node.kind,...node.args.slice().reverse()));break;
   case 'stRoot':select('r');tree.querySelector('.stHead').scrollIntoView({block:'nearest',inline:'nearest'});break;
   case 'stClear':change(path,studioNode(''));break;
   case 'stMinus':zoom(draft.scale-.1);break;
   case 'stPlus':zoom(draft.scale+.1);break;
   case 'stScale':zoom(1);break;
   case 'stFit':fit();break;
   case 'stFinder':useFinder();break;
   case 'stCanvas':addToProgram();break;
   case 'stImport':importInput(inputId);break
  }
 };
 panel.onkeydown=e=>{
  if((e.ctrlKey||e.metaKey)&&['z','y'].includes(e.key.toLowerCase())){
   e.preventDefault();history(e.shiftKey||e.key.toLowerCase()==='y')
  }
 };
 if(root&&state.records.has(root)){
  const record=state.records.get(root);
  state.mode=record.mode;
  const target=state[state.mode];
  if(target.result!==record.result){
   save(target);
   Object.assign(target,{tree:structuredClone(record.tree),selected:'r',result:record.result})
  }
 }
 render(true)
}
