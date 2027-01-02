// Drafts contain syntax. Reference and FunctionRef point into the live World.
// A zero FunctionRef denotes the enclosing function of a new OP draft.
const studioLeaf=(kind,value)=>({kind,value,args:[]});
const studioNode=(kind,...args)=>({kind,args});
function indexMethod(body){
 return {kind:'Function',owner:'Index',name:'remove',parameter:'key',args:[body]}
}
const inputPath=['stack','value','input'];
function argumentName(node){
 if(node.kind!=='Get'||node.args[1].kind!=='Key')return;
 let source=node.args[0];
 for(let i=inputPath.length-1;i>=0;i--){
  if(source.kind!=='Get'||source.args[1].kind!=='Key'||source.args[1].value!==inputPath[i])return;
  source=source.args[0]
 }
 if(source.kind==='FunctionRef')return node.args[1].value
}
function studioArgument(name,fn=0){
 const node=[...inputPath,name].reduce((cell,key)=>studioNode('Get',cell,studioLeaf('Key',key)),studioLeaf('FunctionRef',fn));
 node.folded=true;
 return node
}
function memberCall(method,ast,parameter='key',fn=0){
 const owner=ast?studioLeaf('Member','__type__'):studioNode('Get',studioArgument('self',fn),studioLeaf('Key','__type__'));
 const key=ast?studioLeaf('Parameter',parameter):studioArgument(parameter,fn);
 return {kind:'Call',method,args:[owner,key]}
}
function studioSamples(ast){
 const leaf=studioLeaf,node=studioNode,n=v=>leaf('Number',v),x=()=>leaf('UnknownVar','X');
 const pixel=()=>leaf('Object','pixel'),key=()=>leaf('Key','green'),get=()=>node('Get',pixel(),key());
 const parameter=name=>leaf('Parameter',name),index=()=>parameter('index'),k=()=>parameter('key');
 return {
  fact:node('Equal',get(),n(5)),query:node('Equal',get(),x()),
  ...(ast?{common:node('Block',node('Equal',get(),x()),node('Equal',node('Get',pixel(),leaf('Key','blue')),x()))}:{}),
  equation:node('Equal',node('Add',x(),n(2)),n(5)),sum:node('Add',n(1),n(2)),
  set:node('Set',pixel(),key(),n(7)),
  remove:indexMethod(node('Block',
   node('If',node('Not',memberCall('hasMember',ast)),node('Return')),
   node('Erase',ast?node('Self'):studioArgument('self'),ast?k():studioArgument('key')),
   memberCall('removeMember',ast))),
  guard:ast?node('Block',node('If',node('Not',node('Has',index(),k())),node('Return')),
   node('Erase',index(),k())):node('Block',node('If',node('Not',node('Has',pixel(),key())),node('Return')),
   node('Erase',pixel(),key()))
 }
}
function studioExpression(node,brief=false){
 const {kind,value,args}=node;
 const param=brief&&argumentName(node);
 if(param)return brief==='statement'?(param==='self'?'self':'$'+param):'input.'+param;
 const a=args.map(child=>studioExpression(child,brief));
 if(!kind)return '…';
 if(kind==='Function')return 'fn Index::'+node.name+'('+node.parameter+': Cell) '+a[0];
 if(kind==='Self')return 'self';
 if(kind==='Member')return 'self.'+value;
 if(kind==='Call')return a[0]+'.'+node.method+'('+a[1]+')';
 if(kind==='FunctionRef')return value?'fn #'+value:'fn';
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
function studioProjection(root,ids){
 const {types,studioTypes,trueId,falseId}=session;
 let count=0;
 function read(id,depth){
  const node=decode(id,depth);
  ids?.set(node,id);
  return node
 }
 function decode(id,depth){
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
  if(type===types.Function){
   const parameters=getEdge(id,'parameters');
   const param=edgesOf(parameters).find(([key])=>key!==session.keys.self);
   return {...indexMethod(child('op')),name:label(getEdge(id,'name')),parameter:param?label(param[0]):'key'}
  }
  if(type===types.Call){
   const params=getEdge(id,'parameters'),index=getEdge(params,'index');
   const operand=key=>read(getEdge(getEdge(getEdge(index,session.keys[key]),'value'),'value'),depth+1);
   return {kind:'Call',method:label(getEdge(getEdge(id,'method'),'value')),args:[operand('self'),operand('key')]}
  }
  if(label(type)==='ast::Block')return studioNode('Block',...listValues(getEdge(id,'asts')).map(v=>read(v,depth+1)));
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
   <div id="stBindings" hidden>
    <strong>self · std::Index</strong>
    <label><span id="stArgName">key</span><input id="stArg" maxlength="60" value="green" spellcheck="false"></label>
    <label><input id="stPresent" type="checkbox" checked>${L('A kulcs szerepel az Indexben','Key exists in the index')}</label>
    <code id="stData"></code>
   </div>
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
 const binding=state.binding??={key:'green',present:true};
 $('stArg').value=binding.key;$('stPresent').checked=binding.present;
 const isMethod=()=>draft.tree.kind==='Function';
 function inputs(){
  const show=!ast&&isMethod();
  $('stBindings').hidden=!show;
  if(!show)return;
  $('stArgName').textContent=draft.tree.parameter;
  $('stData').textContent='{ '+(binding.present?binding.key+' → 5, ':'')+'other → 7 }'
 }
 $('stArg').oninput=e=>{binding.key=e.target.value;refresh()};
 $('stPresent').onchange=e=>{binding.present=e.target.checked;refresh()};
 let draft,ast,paths,edited;
 const isCall=kind=>Object.hasOwn(schema,kind);
 function typeName(kind){
  if(ast&&isCall(kind))return 'ast::Call';
  const constant=kind==='FunctionRef'||Object.hasOwn(values,kind)&&!['UnknownVar','Parameter'].includes(kind);
  return state.mode+'::'+(constant?'ConstVar':kind)
 }
 function fresh(kind){
  if(kind==='Function')return indexMethod(studioNode('Block',studioNode('')));
  if(kind==='Self')return studioNode('Self');
  if(kind==='Member')return studioLeaf('Member','__type__');
  if(kind==='Call')return memberCall('hasMember',ast,draft.tree.parameter,draft.result?.function);
  if(kind==='Parameter'&&isMethod())return studioLeaf(kind,draft.tree.parameter);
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
 function choices(wrap,path){
  const group=(title,kinds)=>'<optgroup label="'+title+'">'+kinds.map(k=>option(k)).join('')+'</optgroup>';
  const method=path==='r'?['Function']:[];
  if(isMethod()&&path!=='r')method.push(...(ast?['Self','Member']:[]),'Call');
  return (method.length&&!wrap?group(L('Metódus','Method'),method):'')+
   (wrap?'':group(L('Értékek','Values'),Object.keys(values).filter(k=>ast||k!=='Parameter')))+
   group(L('Műveletek','Operations'),Object.keys(schema))+group(L('Vezérlés','Control flow'),flow)
 }
 function slots(node){
  const {kind,args}=node;
  if(kind==='Function')return [ast?'instructions':'op'];
  if(kind==='Call')return ['self','key'];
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
  const visual=studioVisual(kind);
  const [ink,tint]=tone(visual);
  const toggle=args.length?'<button data-fold="'+path+'" aria-expanded="'+!node.folded+'" title="'+L('Ág nyitása vagy zárása','Expand or collapse branch')+'">'+icon(node.folded?'plus':'minus',14)+'</button>':
   '<button data-pick="'+path+'" title="'+L('Kijelölés','Select cell')+'">'+icon('edit',14)+'</button>';
  const select=`<select class="stType" data-type="${path}" aria-label="${edit} · ${esc(header)}">
   ${option('',empty)}${kind==='FunctionRef'?option(kind):''}${choices(false,path)}</select>`;
  let html=`<div class="stCell" data-path="${path}"><div class="stHead" style="--opInk:${ink};--opTint:${tint}">
   <label title="${edit}">${icon(kinds[visual].icon,16)}<span>${esc(header)}</span>${icon('chevron',14)}${select}</label>
   ${toggle}</div>`;
  if(node.folded)return html+'<button class="stSummary" data-fold="'+path+'">'+esc(studioExpression(node,true))+'</button></div>';
  if(kind==='Function')html+=`
   <div class="stMethod"><span>structType</span><b>Index</b></div>
   <label class="stValue"><span>name</span><input data-signature="name" maxlength="40" value="${esc(node.name)}" aria-label="${L('Függvénynév','Function name')}"></label>
   <label class="stValue"><span>param</span><input data-signature="parameter" maxlength="40" value="${esc(node.parameter)}" aria-label="${L('Paraméternév','Parameter name')}" ${ast?'':'readonly'}><b>Cell</b></label>`;
  if(kind==='Call')html+='<label class="stValue"><span>method</span><select data-method="'+path+'">'+
   ['hasMember','removeMember'].map(m=>'<option'+(m===node.method?' selected':'')+'>'+m+'</option>').join('')+'</select></label>';
  if(ast&&isCall(kind))html+='<div class="stMethod"><span>method</span><b>op::'+kind+'</b></div>';
  if(leaf){
   const data='data-literal="'+path+'" aria-label="'+kind+'"';
   const input=kind==='Number'?'type="number" step="1"':'type="text" maxlength="60"';
   const field=kind==='Bool'?'<select '+data+'>'+option('true')+option('false')+'</select>':
    kind==='Reference'?'<select '+data+'>'+session.studioRefs.map(id=>option(id,nameOf(id)+' #'+id)).join('')+'</select>':
    kind==='Member'?'<b>__type__</b>':
    kind==='FunctionRef'?(value?'<button data-explore="'+value+'">fn #'+value+'</button>':'<b>fn</b>'):
    '<input '+data+' '+input+' value="'+esc(value)+'" spellcheck="false">';
   const key=kind==='Parameter'||kind==='Member'?'key':kind==='UnknownVar'?'name':kind==='FunctionRef'?'value':kind==='Reference'?'ref':kind;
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
   (node.kind==='Function'?'':'<select id="stWrap" aria-label="'+L('Köré építés','Wrap in')+'">'+option('',L('Köré építés…','Wrap in…'))+choices(true)+'</select>')+
   (node.args.length>0&&node.kind!=='Function'?'<select id="stLift" aria-label="'+L('Kiemelés','Keep child')+'">'+option('',L('Kiemelés…','Keep child…'))+slots(node).slice(0,node.args.length).map((s,i)=>option(i,s)).join('')+'</select>':'')+
   (node.args.length===2&&node.kind!=='Call'?'<button id="stSwap">'+L('Csere','Swap')+'</button>':'')+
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
 // Keep each statement reachable even when its operands extend off screen.
 function expression(){
  const root=draft.tree,body=root.args[0],line=$('stExpr');
  if(!isMethod()||body.kind!=='Block'){
   line.textContent=studioExpression(root);return
  }
  const jump=(node,path,text)=>{
   const kind=studioVisual(node.kind),[ink,tint]=tone(kind);
   return '<button data-statement="'+path+'" style="--opInk:'+ink+';--opTint:'+tint+'" title="'+
    esc(L('Ugrás a sejthez','Go to cell')+' · '+studioExpression(node))+'">'+icon(kinds[kind].icon,15)+esc(text)+'</button>'
  };
  line.innerHTML=jump(root,'r','Index::'+root.name+'('+root.parameter+': Cell)')+' { '+
   body.args.map((node,i)=>jump(node,'r.0.'+i,studioExpression(node,'statement'))).join(' · ')+' }'
 }
 function refresh(){
  const nodes=Array.from(paths.values(),v=>v.node);
  inputs();
  const invalidKey=!ast&&isMethod()&&(!binding.key.trim()||['other','__type__'].includes(binding.key));
  const invalidMethod=isMethod()&&(!draft.tree.name.trim()||!draft.tree.parameter.trim()||
   ['self','__type__'].includes(draft.tree.parameter)||nodes.some(n=>
    n.kind==='Parameter'&&n.value!==draft.tree.parameter||ast&&n.kind==='Call'&&n.args[0].kind!=='Member'));
  const invalid=invalidMethod||nodes.some(n=>!isMethod()&&['Self','Member','Call'].includes(n.kind)||!n.kind||n.kind==='Number'&&(!Number.isInteger(n.value)||n.value< -2147483648||n.value>2147483647)||
   typeof n.value==='string'&&(!n.value.trim()||new TextEncoder().encode(n.value).length>128)||
   n.kind==='Parameter'&&['self','__type__'].includes(n.value));
  const control=isMethod()||nodes.some(n=>flow.includes(n.kind)||n.kind==='Parameter'),unknown=nodes.some(n=>n.kind==='UnknownVar');
  $('stUndo').disabled=!draft.undo.length;
  $('stRedo').disabled=!draft.redo.length;
  $('stCompile').disabled=invalid||unknown;
  const requiresFunction=Array.from(paths.values()).some(({node,parent})=>
   node.kind==='Parameter'||flow.slice(1).includes(node.kind)||node.kind==='Block'&&parent&&parent.kind!=='Block');
  $('stPrompt').disabled=invalid||isMethod()||requiresFunction;
  $('stBuild').disabled=invalid;
  $('stCount').textContent=nodes.length+L(' sejt',' cells');
  expression();
  const r=draft.result;
  msg.className=invalid?'stWarning':'';
  msg.textContent=invalidKey?L('A próbakulcs nem lehet üres, „other” vagy „__type__”.','Choose a nonempty key other than “other” or “__type__”.'):
   invalidMethod?L('Ellenőrizd a nevet, a paraméterhivatkozásokat és a Call self bemenetét (Member).','Check the name, parameter references and the Call self operand (Member).'):
   invalid?L('Töltsd ki a hiányzó mezőket. A számok 32 bites egészek.','Complete all fields. Numbers must be 32-bit integers.'):
   r?L('Elkészült. A sejteket az azonosítójukra kattintva vizsgálhatod meg.','Ready. Select an ID to inspect its cell.'):
   ast&&unknown&&(isMethod()||requiresFunction)?L('Az UnknownVar csak promptban, a vezérlés és a Parameter csak függvényben fordítható.','UnknownVar needs a prompt. Control flow and Parameter need a function.'):
   ast&&!requiresFunction&&!isMethod()&&draft.tree.kind==='Block'?L('A compileAsPrompt a blokk feltételeit közös ismeretlenekkel illeszti a ToolFinderben.','Use compileAsPrompt to match the block’s conditions with shared unknowns in ToolFinder.'):
   ast&&unknown?L('Az UnknownVar fordításához válaszd a compileAsPrompt gombot.','Use compileAsPrompt for UnknownVar.'):
   ast&&isMethod()?L('Az Index metódusban a Member a self típusát jelöli. A compile után beállíthatod a próbakulcsot.','Member refers to the type of self. After compiling, choose a test key for the Index.'):
   ast&&control?L('A compile függvényt készít. A Parameter neveiből Cell típusú paraméterek lesznek.','compile builds a function with a Cell parameter for each Parameter name.'):
   L('A fejlécben típust válthatsz, az értékeket a gráfon írhatod át.','Change types in the headers and edit values directly on the graph.');
  result.innerHTML=r?[['ast','AST'],['function','op::Function'],['op',r.promptBlock?'Prompt':'OP']].map(([key,title])=>
    r[key]?'<button data-explore="'+r[key]+'">'+title+' #'+r[key]+icon('external',12)+'</button>':'').join('')+
    (ast||unknown||pending()?pinButton(ast?r.ast:r.function||r.op):'')+
    (!ast&&!unknown&&!pending()?
     (!liveView?'<button id="stCopy" title="'+L('Szerkeszthető másolat új Worldben','Editable copy in a new World')+'" '+(invalidKey?'disabled':'')+'>'+L('Másolat…','Copy…')+'</button>':'')+
     '<button id="stCanvas" class="primary" '+(invalidKey?'disabled':'')+'>'+icon('play',14)+L('Főgráfra','To program')+'</button>':'')+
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
   option(key,key==='remove'?'Index::remove(key: Cell)':key==='guard'?'Block · If · Erase':studioExpression(v))).join('');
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
   const syntax=({folded,args,...data})=>({...data,args:args.map(syntax)});
   const response=await request({studio:{action,tree:syntax(draft.tree)}});
   if(!response)return;
   const r=response.studioResult;
   draft.result=r;
   if(r.ast)state.records.set(r.ast,{mode:'ast',tree:structuredClone(draft.tree),result:r});
   if(r.finder)state.titles.set(r.op,studioExpression(draft.tree));
   if(ast&&r.op&&!r.promptBlock){
    const compiled=studioProjection(isMethod()?r.function:r.op);
    // Keep compiler-generated frame access paths legible on first open.
    function compact(n){
     if(argumentName(n))n.folded=true;
     else n.args.forEach(compact)
    }
    compact(compiled);
    save(state.op);
    Object.assign(state.op,{tree:compiled,selected:'r',result:r});
    state.mode='op'
   }
   if(r.promptBlock)state.records.set(r.op,state.records.get(r.ast));
   else if(r.op){
    const record={mode:'op',tree:structuredClone(state.op.tree),result:r};
    state.records.set(r.op,record);
    if(r.function)state.records.set(r.function,record)
   }
   if(panel.isConnected&&dlg.open)render(true)
  }catch(err){
   msg.className='stWarning';
   msg.textContent=err.message==='Unknown char!'?L('A kulcs vagy a paraméternév nem támogatott karaktert tartalmaz.','A key or parameter contains an unsupported character.'):err.message
  }finally{panel.inert=false;panel.setAttribute('aria-busy',false)}
 }
 async function openOnCanvas(){
  panel.inert=true;panel.setAttribute('aria-busy',true);
  msg.textContent=L('Az élő OP megnyitása…','Opening live OP…');
  try{
   await openLiveOp(draft.result.op,binding)
  }catch(err){
   msg.className='stWarning';msg.textContent=err.message
  }finally{panel.inert=false;panel.setAttribute('aria-busy',false)}
 }
 function addToProgram(){
  let next;
  try{
   const wrap=!isMethod()&&Array.from(paths.values()).some(({node})=>node.kind==='FunctionRef'||flow.includes(node.kind));
   next=studioProgram(copy(before?.g||g),draft.tree,schema,session.reverse,
    {...binding,function:wrap?(label(draft.result.function)||'run'):''})
  }catch(err){msg.textContent=err.message;return}
  confirmAction(L('Másolat a főgráfra','Copy to program'),
   L('A sejtek a jelenlegi programhoz kerülnek. A szerkesztés új Worldöt indít, így az aktuális vázlatok, rögzített sejtek és saját ToolFinderek megszűnnek.',
    'Append these cells to the existing program. Editing starts a new World and clears the current drafts, pinned cells and custom ToolFinders.'),
   L('Hozzáadás','Append'),()=>{dlg.close();loadGraph(next)})
 }
 function useFinder(){
  const id=draft.result.op;
  const ui=session.finderUI??={index:'knowledge',detail:false};
  const item=session.finderInputs.find(i=>i.id===id);
  if(item.queryOnly||ui.index==='solvers'&&!item.equation)ui.index='knowledge';
  ui.inputs??={};
  if(ui.index==='knowledge'&&session.finderInputs.some(i=>i.source==='lesson'&&i.finder===ui.finder))ui.lessonInput=id;
  else{
   ui.inputs[ui.index]=id;
   ui.inputs.knowledge=id
  }
  delete ui.comparison;showToolFinder()
 }
 tree.onfocusin=e=>{
  const path=e.target.closest('[data-path]')?.dataset.path;
  if(path&&draft.selected!==path)select(path)
 };
 tree.onfocusout=()=>{edited=null};
 tree.oninput=e=>{
  const el=e.target;
  if(el.dataset.literal)return updateLiteral(el);
  const field=el.dataset.signature;
  if(!field)return;
  if(edited!==el){save(draft);edited=el}
  if(field==='parameter'){
   for(const [path,{node}] of paths)if(node.kind==='Parameter'&&node.value===draft.tree.parameter){
    node.value=el.value;
    const input=tree.querySelector('[data-literal="'+path+'"]');
    if(input)input.value=el.value
   }
  }
  draft.tree[field]=el.value;refresh()
 };
 panel.onchange=e=>{
  const el=e.target,path=draft.selected,{node}=paths.get(path);
  if(el.id==='stSample'&&el.value){
   if(el.value.startsWith('#'))importInput(+el.value.slice(1));
   else change('r',studioSamples(ast)[el.value],true)
  }
  if(el.dataset.method){
   const key=el.dataset.method;
   return change(key,{...paths.get(key).node,method:el.value})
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
  if(d.statement){
   if(d.statement!=='r')draft.tree.folded=draft.tree.args[0].folded=false;
   draft.selected=d.statement;render();
   tree.querySelector('.stChosen>.stHead').scrollIntoView({block:'start',inline:'nearest'});
   return
  }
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
   case 'stCanvas':return openOnCanvas();
   case 'stCopy':addToProgram();break;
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
 installStudioPicker(panel,tree);
 render(true)
}

function studioVisual(kind){
 if(Object.hasOwn(kinds,kind))return kind;
 return ({Member:'Key',Parameter:'Var',FunctionRef:'Function',Reference:'ConstVar',UnknownVar:'Var'})[kind]||'Object'
}

// Keep the native control as a keyboard and older-browser fallback.
function installStudioPicker(panel,tree){
 if(!HTMLElement.prototype.showPopover)return;
 const popup=document.createElement('div');
 popup.id='stPicker';popup.popover='auto';
 const prompt=L('Sejttípus keresése','Find a cell type');
 popup.innerHTML='<input type="search" placeholder="'+prompt+'" aria-label="'+prompt+'"><div></div>';
 panel.append(popup);
 const [search,list]=popup.children;
 let source;
 function open(select){
  source=select;
  const rect=select.getBoundingClientRect();
  search.value='';
  list.innerHTML=Array.from(select.options,o=>{
   const value=o.value;
   return '<button data-choice="'+esc(value)+'" aria-pressed="'+o.selected+'">'+
    (value?badge(studioVisual(value)):icon('edit',16))+esc(o.textContent)+'</button>'
  }).join('');
  popup.showPopover();
  const top=Math.max(8,Math.min(innerHeight-popup.offsetHeight-8,rect.bottom+3));
  popup.style.top=(top<rect.bottom&&rect.top>popup.offsetHeight+6?rect.top-popup.offsetHeight-3:top)+'px';
  popup.style.left=Math.max(8,Math.min(rect.left,innerWidth-popup.offsetWidth-8))+'px';
  list.querySelector('[aria-pressed=true]')?.scrollIntoView({block:'center'});
  search.focus()
 }
 tree.addEventListener('mousedown',e=>{
  if(e.target.matches('.stType')&&!e.button){e.preventDefault();e.target.focus()}
 });
 tree.addEventListener('click',e=>{if(e.target.matches('.stType'))open(e.target)});
 tree.addEventListener('keydown',e=>{
  if(e.target.matches('.stType')&&['Enter',' '].includes(e.key)){e.preventDefault();open(e.target)}
 });
 search.oninput=()=>{
  const text=search.value.toLowerCase().trim();
  for(const item of list.children)item.hidden=!item.textContent.toLowerCase().includes(text)
 };
 popup.onkeydown=e=>{
  const items=Array.from(list.children).filter(b=>!b.hidden);
  const i=items.indexOf(e.target);
  if(e.key==='Escape'){
   e.preventDefault();popup.hidePopover();source.focus()
  }else if(e.key==='ArrowDown'||e.key==='ArrowUp'){
   e.preventDefault();
   const next=i+(e.key==='ArrowUp'?-1:1);
   (items[next]||search).focus()
  }else if(e.key==='Enter'&&i<0)items[0]?.click()
 };
 popup.onclick=e=>{
  e.stopPropagation();
  const b=e.target.closest('button');
  if(!b)return;
  popup.hidePopover();
  source.value=b.dataset.choice;
  source.dispatchEvent(new Event('change',{bubbles:true}));
  tree.querySelector('[data-type="'+source.dataset.type+'"]')?.focus({preventScroll:true})
 }
}
