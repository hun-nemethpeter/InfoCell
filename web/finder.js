// Both projections read the same worker snapshot as the cell browser.
// Keep only runtime IDs in the selection, scoped to the current session.
const finderIndexes=['consequences','selfBuilders','solvers','knowledge'];

function liveFinders(){
 const {graph,libraries,finderType}=session;
 const names=new Map();
 for(const lib of libraries){
  const finder=getEdge(lib,'toolFinder');
  if(finder)names.set(finder,nameOf(getEdge(lib,'name'))+'.toolFinder');
 }
 // A standalone finder has no incoming Library edge.
 for(let id=1;id<graph[0];id++){
  const p=graph[id];
  if(p&&graph[p+1]===finderType&&!names.has(id))names.set(id,nameOf(id));
 }
 return names
}

function finderTrie(root){
 const nodes=new Map();
 function visit(id,key,parent){
  if(!id||nodes.has(id))return;
  const data=getEdge(id,'data'),pair=getEdge(data,'value');
  const node={id,key,parent,entry:getEdge(pair,'value'),children:[]};
  nodes.set(id,node);
  for(const [token,child] of edgesOf(getEdge(id,'children'))){
   const next=visit(child,token,node);
   if(next)node.children.push(next)
  }
  return node
 }
 visit(root,0,null);
 return nodes
}

async function openToolFinder(){
 stop();controls();
 modal('ToolFinder','<p id="tfLoading">'+L('Gráf beolvasása…','Reading graph…')+'</p>');
 try{
  if(!await ready()||!dlg.open||!$('tfLoading'))return;
  showToolFinder()
 }catch(err){
  if($('tfLoading'))$('tfLoading').textContent=err.message
 }
}

function showToolFinder(){
 const state=session.finderUI??={index:finderIndexes[0],detail:false};
 const live=liveFinders(),lessons=matchLessons();
 if(!live.has(state.finder))state.finder=live.keys().next().value;
 const indexes=[
  L('Következmények','Consequences'),L('Önépítők','Self-builders'),
  L('Megoldók','Solvers'),L('Tudás','Knowledge')
 ];
 modal('ToolFinder',`
  <div id="finderPanel">
   <div class="tfBar">
    <label for="tfInstance">${L('Példány','Instance')}</label>
    <select id="tfInstance"></select>
    <button class="primary" id="tfNew">${icon('plus',16)}${L('Új üres ToolFinder','New empty ToolFinder')}</button>
    <select id="tfLesson" aria-label="${L('Oktatópéldák','Guided examples')}">
     <option value="0">${lessons.length} ${L('oktatópélda…','guided examples…')}</option>
    </select>
    <div class="spacer"></div>
    <div class="tfModes">
     <button id="tfLogical">${icon('network',16)}${L('Logikai nézet','Logical view')}</button>
     <button id="tfDetail">${icon('box',16)}${L('Részletes sejtnézet','Cell detail')}</button>
    </div>
   </div>
   <div id="tfIndexes"></div>
   <section id="tfGuide" hidden></section>
   <div id="tfOps">
    <div class="tfSource">
     <label for="tfInput">${L('Bemenet','Input')}</label>
     <select id="tfInput"></select>
     <button id="tfEdit" class="outline">${icon('edit',15)}AST / OP</button>
     <button id="tfInputCell" class="outline" aria-label="${L('Bemeneti sejt','Input cell')}">${icon('box',16)}</button>
    </div>
    <div class="tfCommands">
     <button id="tfSerialize" class="outline" data-action="serialize">Serialize</button>
     <button id="tfRegister" class="primary" data-action="register">Register</button>
     <button id="tfMatch" class="outline" data-action="match">Match</button>
    </div>
    <div class="tfModes" id="tfWhen">
     <button id="tfBefore">${L('Előtte','Before')}</button>
     <button id="tfAfter">${L('Utána','After')}</button>
    </div>
    <small id="tfHint"></small>
   </div>
   <div class="tfWorkspace">
    <div class="tfLeft">
     <div id="tfPath"></div>
     <div id="tfResult" role="status" hidden></div>
     <div id="tfSolutions" hidden></div>
     <div id="tfCanvas" tabindex="0" role="region" aria-label="${L('ToolFinder gráf','ToolFinder graph')}">
      <div id="tfTree"></div>
     </div>
     <div class="tfFoot">
      <span id="tfStatus" role="status"></span>
      <div class="spacer"></div>
      <button id="tfMinus" aria-label="${L('Kicsinyítés','Zoom out')}">${icon('minus',16)}</button>
      <button id="tfScale" title="${L('Eredeti méret','Actual size')}">100%</button>
      <button id="tfPlus" aria-label="${L('Nagyítás','Zoom in')}">${icon('plus',16)}</button>
      <button id="tfFit" aria-label="${L('Gráf igazítása','Fit graph')}">${icon('fit',16)}</button>
     </div>
    </div>
    <section id="tfInspector"></section>
   </div>
   <small class="tfNotice">${L('Az élő OP futtatása és visszaállítása megőrzi a saját keresőket. A szerkeszthető program átépítése új Worldöt indít.','Running or resetting a live OP keeps your custom finders. Rebuilding the editable program starts a new World.')}</small>
  </div>`);
 const panel=$('finderPanel'),tree=$('tfTree'),canvas=$('tfCanvas'),inspector=$('tfInspector');
 const back=[];
 let trie,root,index,folded,scale=1;
 // Inputs stay in the same World as the target, including descriptions that
 // belong to a library other than the selected finder.
 const input=$('tfInput'),resultBar=$('tfResult');
 const guide=$('tfGuide'),lessonMenu=$('tfLesson'),solutions=$('tfSolutions');
 const topics=[L('Alapok','Basics'),L('Közös változók','Shared variables'),
  L('Összetett lekérdezések','Compound queries'),L('Ciklusok és azonosság','Loops and identity')];
 topics.forEach((topic,i)=>{
  const group=document.createElement('optgroup');
  group.label=topic;
  lessons.slice(4*i,4*i+4).forEach(([title],j)=>{
   const n=4*i+j+1;
   group.append(new Option(n+'. '+title,n))
  });
  lessonMenu.append(group)
 });
 const customGuide=()=>session.studio?.guides?.get(state.finder);
 const lessonQuery=()=>customGuide()||session.finderInputs.find(i=>i.source==='lesson'&&i.finder===state.finder&&i.query);
 let before=false,marked=new Set(),busy=false;
 state.inputs??={};
 const currentInput=()=>session.finderInputs.find(item=>item.id===+input.value&&(!item.tool||item.source===state.index));
 const draw=fn=>withGraph(before?state.comparison.before:session,fn);
 function populateInputs(){
  const kind=state.index;
  input.replaceChildren();
  const inputs=session.finderInputs;
  function group(title,items){
   if(!items.length)return;
   const el=document.createElement('optgroup');
   el.label=title;
   for(const item of items){
    const text=item.tool?nameOf(item.tool)+' · '+nameOf(typeOf(item.id)):session.studio?.titles.get(item.id)||nameOf(item.id);
    el.append(new Option(text+'  #'+item.id,item.id))
   }
   input.append(el)
  }
  if(kind==='knowledge')group(L('Oktatópélda','Guided example'),
   inputs.filter(i=>i.source==='lesson'&&i.finder===state.finder).sort((a,b)=>b.query-a.query));
  group(L('Eszközleírások','Tool descriptions'),inputs.filter(i=>i.source===kind));
  group('AST / OP',inputs.filter(i=>i.source==='studio'&&(!(i.knowledgeOnly||i.queryOnly)||kind==='knowledge')&&(kind!=='solvers'||i.equation)));
  group(L('Példák','Examples'),inputs.filter(i=>i.source==='sample'&&(kind!=='solvers'||i.equation)));
  if(kind!=='solvers')group(L('Szerkesztett program','Editor program'),inputs.filter(i=>i.source==='editor'));
  const preferred=kind==='consequences'?'op::Set':'op::Get';
  const fallback=inputs.find(i=>i.source===kind&&nameOf(i.tool)===preferred);
  const lesson=kind==='knowledge'&&lessonQuery();
  const id=lesson?(state.lessonInput||lesson.id):state.inputs[kind]||fallback?.id;
  if(id&&input.querySelector('option[value="'+id+'"]'))input.value=id;
  updateActions()
 }
 function updateActions(){
  const item=currentInput(),solver=state.index==='solvers',fact=state.index==='knowledge';
  const noTool=!item?.tool&&!solver&&!fact;
  const empty=solver&&sizeOf(getEdge(state.finder,'tools'))==='0';
  $('tfInputCell').dataset.jump=input.value;
  $('tfInputCell').title=L('Bemeneti sejt','Input cell')+' #'+input.value;
  const lesson=lessonQuery();
  lessonMenu.disabled=before;
  lessonMenu.value=lesson?.lesson||0;
  input.title=input.selectedOptions[0]?.text||'';
  $('tfMatch').disabled=before||!item;
  $('tfSerialize').disabled=before||!item||!!item.queryOnly;
  $('tfRegister').disabled=before||!item||noTool||empty||!!item.queryOnly||!!lesson;
  $('tfBefore').disabled=$('tfAfter').disabled=!state.comparison;
  $('tfBefore').setAttribute('aria-pressed',before);
  $('tfAfter').setAttribute('aria-pressed',!!state.comparison&&!before);
  input.disabled=before;
  $('tfEdit').disabled=before||!item;
  $('tfEdit').title=item?.lesson?L('Szerkesztés az AST nézetben','Edit in AST view'):'';
  const hint=before?L('Az előző állapotot látod. Az Utána gombbal térhetsz vissza.','Viewing the previous state. Select After to return.') :
   customGuide()?L('A saját példa tényeit az AST nézetben szerkesztheted.','Edit facts for this lesson in AST view.') :
   lesson?L('A példa tényei rögzítettek. Saját tények felvételéhez nyiss új, üres ToolFindert.','Lesson facts are fixed. Create an empty ToolFinder to register your own facts.') :
   item?.queryOnly?L('A blokk feltételeit a Match együtt vizsgálja.','Match evaluates all the conditions in the block together.') :
   empty?L('Előbb regisztrálj eszközöket a Következmények vagy az Önépítők fülön.','Register tools under Consequences or Self-builders first.') :
   solver?L('A Register a felvett eszközökből állítja elő a megoldókat. A Match a kiválasztott egyenletet keresi.','Register derives solvers from the registered tools. Match looks up the selected equation.') :
   fact?L('A Register a kiválasztott állítást a Tudás indexbe írja.','Register adds the selected statement to Knowledge.') :
   noTool?L('Regisztráláshoz válassz eszközleírást. Az állításokat a Tudás fülön veheted fel.','Select a tool description to register it. Use Knowledge to register statements.') :
   L('A Register az eszköz összes következményét és önépítőjét felveszi.','Register adds all consequences and self-builders of the tool.');
  $('tfHint').textContent=hint;
  $('tfRegister').title=hint
 }
 function showGuide(){
  const lesson=lessonQuery(),r=state.comparison?.result;
  guide.hidden=!lesson||state.index!=='knowledge';
  if(guide.hidden){guide.replaceChildren();return}
  const n=lesson.lesson,[title,question,answer]=n?lessons[n-1]:[lesson.title,lesson.note,lesson.note];
  const solved=!before&&r?.action==='match'&&r.input===lesson.id;
  const facts=lesson.facts||session.finderInputs.filter(i=>i.finder===state.finder&&!i.query).map(i=>i.id);
  guide.innerHTML='<div><b>'+esc(title)+'</b> '+esc(solved?answer:question)+'</div>'+
   '<div class="tfFacts"><strong>'+L('Tények','Facts')+'</strong>'+
   facts.map(id=>'<button data-jump="'+id+'" title="#'+id+'">'+esc(session.studio?.titles.get(id)||nameOf(id))+'</button>').join('')+'</div>'+
   '<div class="tfQuery">'+jump(lesson.id)+(solved?'':
    +input.value===lesson.id?' → Match':before?'':'<button data-use="'+lesson.id+'">'+L('Kérdés visszaállítása','Restore query')+'</button>')+'</div>'+
   (n<lessons.length?'<button id="tfNext" '+(before?'disabled':'')+'>'+L('Következő','Next')+' '+icon('arrow',14)+'</button>':'')
 }
 function showSolutions(r){
  const ids=listValues(r.results,Infinity);
  solutions.hidden=false;
  const buttons=ids.map(id=>{
   const bindings=matchBindings(id);
   const names=bindings.map(b=>nameOf(b.key));
   const text=bindings.map(({key,value},i)=>{
    const name=names[i],duplicate=names.indexOf(name)!==names.lastIndexOf(name);
    return name+(duplicate?' #'+key:'')+' = '+nameOf(value)
   }).join(' · ')||L('Nincs konkrét kötés','No concrete binding');
   return '<button data-solution="'+id+'" aria-pressed="'+(state.comparison.solution===id)+'" title="MatchResult #'+id+'">'+esc(text)+' <small>#'+id+'</small></button>'
  });
  solutions.innerHTML=jump(r.results,L('Megoldások','Solutions')+' · '+ids.length)+
   (ids.length>1?'<button data-solution="0" aria-pressed="'+!state.comparison.solution+'">'+L('Mind','All')+'</button>':'')+buttons.join('')
 }
 function report(){
  showGuide();
  solutions.hidden=true;
  solutions.replaceChildren();
  marked.clear();
  resultBar.hidden=!state.comparison;
  if(!state.comparison){resultBar.replaceChildren();return}
  const {result:r,before:old}=state.comparison;
  const action={serialize:'Serialize',register:'Register',match:'Match'}[r.action];
  const prefix='<b>'+action+'</b>'+jump(r.input,L('Bemenet','Input'));
  if(before){
   resultBar.innerHTML=prefix+'<span>'+L('Művelet előtt','Before operation')+'</span>';
   return
  }
  const values=r.list?listValues(r.list,Infinity):[];
  if(r.results)showSolutions(r);
  let info='',items='';
  if(r.action==='serialize'){
   info=jump(r.list,L('Kulcs','Key')+' · '+values.length);
   items=values.map(id=>'<button data-jump="'+id+'" title="#'+id+'">'+esc(nameOf(id))+'</button>').join('');
  }else{
   const matches=new Set(state.comparison.solution?listValues(getEdge(state.comparison.solution,'entries'),Infinity):values);
   const added=n=>n.entry>=old.graph[0]||!old.graph[n.entry];
   const nodes=Array.from(trie.values()).filter(n=>{
    if(!n.entry)return false;
    if(r.action==='match')return matches.has(n.entry);
    return added(n)||getEdge(n.entry,'effect')===r.input||(r.tool&&getEdge(n.entry,'tool')===r.tool)
   });
   if(r.action==='register'){
    const oldSize=withGraph(old,()=>sizeOf(index));
    info=(r.tool?jump(r.tool):'')+'<strong>'+oldSize+' → '+sizeOf(index)+'</strong>';
    if(!nodes.some(added))info+='<span>'+L('Nincs új bejegyzés','No new entries')+'</span>'
   }else{
    const count=state.comparison.solution?matches.size+'/'+values.length:values.length;
    info=jump(r.list,L('Találatok','Matches')+' · '+count);
    if(!values.length)info+='<strong>'+L('Nincs találat','No match')+'</strong>';
    else if(r.index!==state.index)info+=esc(r.index)
   }
   for(const node of nodes){
    marked.add(node.id);
    for(const n of pathOf(node))folded.delete(n.parent.id);
    const tool=getEdge(node.entry,'tool'),effect=getEdge(node.entry,'effect');
    const text=tool?nameOf(tool):session.studio?.titles.get(effect)||label(effect)||'ToolEntry';
    items+='<button data-hit="'+node.id+'" title="ToolEntry #'+node.entry+'">'+esc(text)+' <small>#'+node.entry+'</small></button>'
   }
  }
  resultBar.innerHTML=prefix+icon('arrow',15)+info+'<div class="tfFlow">'+items+'</div>';
  resultBar.scrollTop=resultBar.scrollLeft=0
 }
 function present(earlier){
  before=earlier;
  draw(()=>{
   selectIndex(state.index);
   const id=marked.values().next().value;
   if(id){
    state.node=state.cell=id;
    render()
   }
  })
 }
 function resetComparison(){
  before=false;
  delete state.comparison;
  marked.clear()
 }
 function lock(value){
  busy=value;
  panel.inert=value;
  panel.setAttribute('aria-busy',value)
 }
 async function operate(action){
  if(busy||before)return;
  const finder={finder:state.finder,index:state.index,action,input:+input.value};
  const {graph,labels,typeKey}=session;
  lock(true);
  resultBar.hidden=false;
  resultBar.textContent=L('Művelet és gráffrissítés…','Running and refreshing graph…');
  try{
   const r=await request({finder});
   if(!r)return;
   state.comparison={before:{graph,labels,typeKey},result:r.finderResult};
   if(panel.isConnected&&dlg.open)present(false)
  }catch(err){
   resultBar.textContent=L('Sikertelen művelet. ','Operation failed. ')+err.message
  }finally{lock(false)}
 }
 input.onchange=()=>{
  if(state.index==='knowledge'&&lessonQuery())state.lessonInput=+input.value;
  else state.inputs[state.index]=+input.value;
  resetComparison();
  updateActions();report();render(false)
 };
 function instances(){
  $('tfInstance').replaceChildren(...Array.from(live,([id,name])=>new Option((session.studio?.guides?.get(id)?.title||name)+'  ·  #'+id,id)));
  $('tfInstance').value=state.finder
 }
 function sizeOf(id){return label(getEdge(id,'size'))||'0'}
 function selectIndex(key,keep=false){
  state.index=key;
  index=getEdge(state.finder,key);
  root=getEdge(index,'rootNode');
  trie=finderTrie(root);
  folded=new Set();
  // Start with the first branching level. The standard library has long runs
  // of common tokens and hundreds of intermediate nodes.
  for(const node of trie.values()){
   if(node.children.length>1&&pathOf(node).some(n=>n.parent.children.length>1))folded.add(node.id)
  }
  if(!keep)back.length=0;
  if(!keep||!trie.has(state.node))state.node=root;
  if(!keep||!ptr(state.cell))state.cell=root;
  $('tfIndexes').innerHTML=finderIndexes.map((name,i)=>`<button data-index="${name}" title="${name}" aria-pressed="${key===name}">${indexes[i]}<b>${esc(sizeOf(getEdge(state.finder,name)))}</b></button>`).join('')+
   '<div class="spacer"></div><button id="tfTools" data-jump="'+getEdge(state.finder,'tools')+'">'+icon('layers',15)+L('Eszközök','Tools')+' <b>'+esc(sizeOf(getEdge(state.finder,'tools')))+'</b></button>';
  populateInputs();report();render()
 }
 function pathOf(node){
  const result=[];
  for(let n=node;n?.parent;n=n.parent)result.push(n);
  return result.reverse()
 }
 function branch(card,children){
  return '<div class="tfBranch">'+card+(children.length?'<div class="tfChildren">'+children.join('')+'</div>':'')+'</div>'
 }
 // Compress single-child runs, but never hide a terminal at a shared prefix.
 function logical(node,trail){
  const tokens=[];
  while(node.parent){
   tokens.push(nameOf(node.key));
   if(node.entry||node.children.length!==1||node.id===state.node||folded.has(node.id))break;
   node=node.children[0]
  }
  const text=tokens.join(' · ')||'rootNode';
  const fact=node.entry&&!guide.hidden&&label(getEdge(node.entry,'effect'));
  const tool=getEdge(node.entry,'tool'),closed=folded.has(node.id);
  const style=node.entry?'terminal':node.parent?'split':'root';
  const count=node.children.length;
  const sub=node.entry?'→ '+(tool?nameOf(tool):'ToolEntry #'+node.entry):
   '#'+node.id+'  ·  '+count+L(' ág',count===1?' branch':' branches');
  const toggle=closed?L('Kibontás','Expand'):L('Összecsukás','Collapse');
  const card=`<div class="tfCard ${style}${marked.has(node.id)?' marked':''}${trail.has(node.id)?' onPath':''}${node.id===state.node?' chosen':''}">
    <button data-node="${node.id}" title="${esc(text)} · #${node.id}">
     <strong>${esc(fact||text)}</strong><small>${esc(sub)}</small>
    </button>
    ${node.children.length?'<button class="tfToggle" data-fold="'+node.id+'" aria-expanded="'+!closed+'" aria-label="'+toggle+'">'+icon(closed?'plus':'minus',13)+'</button>':''}
   </div>`;
  return branch(card,closed?[]:node.children.map(child=>logical(child,trail)))
 }
 function cellCard(id,edge,style=''){
  const type=label(typeOf(id))||'Index',name=label(id)||type;
  return `<div class="tfCard raw ${style}${marked.has(id)?' marked':''}"><button data-jump="${id}" title="${esc(name)} · #${id}">
   <span>${esc(edge)}</span><strong>${esc(name)}</strong><small>#${id}${type===name?'':' · '+esc(type)}</small>
  </button></div>`
 }
 // Show actual edges around the focus. Only unfold children and data one
 // additional level, so parent links and recursive type edges stay finite.
 function detailed(id){
  const node=trie.has(id);
  const links=edgesOf(id).map(([key,to])=>{
   const name=nameOf(key);
   const more=node&&(name==='children'||name==='data')?
    edgesOf(to).map(([k,v])=>branch(cellCard(v,nameOf(k)),[])):[];
   return branch(cellCard(to,name,name==='data'?'terminal':''),more)
  });
  links.push(branch(cellCard(typeOf(id),'__type__','type'),[]));
  return branch(cellCard(id,L('Kijelölt sejt','Selected cell'),'chosen'),links)
 }
 function showSelection(node,trail){
  const path=pathOf(node),entry=node.entry,effect=getEdge(entry,'effect');
  const use=!before&&effect&&input.querySelector('option[value="'+effect+'"]');
  const rows=path.map(n=>'<button data-node="'+n.id+'" title="#'+n.key+' → TrieMapNode #'+n.id+'">'+esc(nameOf(n.key))+'</button>').join('');
  inspector.innerHTML=`
   <div class="tfSub">${L('Kijelölt csomópont','Selected node')}</div>
   <h3>${node.parent?esc(nameOf(node.key)):'rootNode'} <small>#${node.id}</small></h3>
   <button class="outline" data-jump="${node.id}">${icon('box',15)}TrieMapNode ${icon('arrow',15)}</button>
   ${before?'':pinButton(node.id)}
   ${path.length?'<div class="tfSub">'+(entry?L('Regisztrált kulcs','Registered key'):L('Útvonal','Path'))+' · '+path.length+'</div><div class="tfTokens">'+rows+'</div>':''}
   ${entry?'<div class="tfSub">ToolEntry '+jump(entry,'#'+entry)+'</div><div class="tfEntry">'+props(entry,['tool','effect','builders','solver'])+'</div>':''}
   ${use?'<button class="outline" data-use="'+effect+'">'+icon('arrow',15)+L('Leírás bemenetként','Use as input')+'</button>':''}
   <div class="tfSub">${L('Közvetlen ágak','Child branches')} · ${node.children.length}</div>
   ${node.children.map(n=>'<button class="tfChild" data-node="'+n.id+'">'+icon('arrow',15)+'<span>'+esc(nameOf(n.key))+'</span><small>#'+n.id+'</small></button>').join('')}
   ${!node.parent&&!node.children.length&&!entry?'<p>'+L('Az üres indexnek csak gyökércsomópontja van.','This empty index contains only its root node.')+'</p>':''}`;
  const graph=logical(trie.get(root),trail);
  tree.innerHTML=trie.size===1?
   branch(cellCard(state.finder,'ToolFinder'),[branch(cellCard(index,'TrieMap'),[graph])]):graph
 }
 function zoom(value){
  scale=Math.max(.15,Math.min(1.8,value));
  tree.style.zoom=scale;
  $('tfScale').textContent=Math.round(scale*100)+'%';
  $('tfMinus').disabled=scale<=.15;$('tfPlus').disabled=scale>=1.8
 }
 function fit(){
  zoom(Math.min(1,(canvas.clientWidth-4)/tree.offsetWidth,(canvas.clientHeight-4)/tree.offsetHeight))
 }
 function render(reset=true){
  $('tfLogical').setAttribute('aria-pressed',!state.detail);
  $('tfDetail').setAttribute('aria-pressed',state.detail);
  const current=state.detail?state.cell:root;
  const crumb=(id,text)=>'<button data-jump="'+id+'" title="#'+id+'" aria-current="'+(id===current)+'">'+esc(text)+'</button>';
  $('tfPath').innerHTML=(state.detail?'<button id="tfBack" aria-label="'+L('Vissza','Back')+'" '+(back.length?'':'disabled')+'>'+icon('undo',16)+'</button>':'')+
   crumb(state.finder,'ToolFinder')+icon('chevron',13)+crumb(index,state.index)+icon('chevron',13)+crumb(root,'rootNode')+(before?'':pinButton(state.finder));
  if(state.detail){
   tree.innerHTML=detailed(state.cell);
   inspector.innerHTML=viewDetail(state.cell);
   const count=edgesOf(state.cell).length;
   $('tfStatus').textContent='#'+state.cell+' · '+count+L(' tag + típusél',count===1?' member + type edge':' members + type edge')
  }else{
   const node=trie.get(state.node),path=pathOf(node);
   for(const n of path)folded.delete(n.parent.id);
   showSelection(node,new Set([root,...path.map(n=>n.id)]));
   const size=sizeOf(index);
   $('tfStatus').textContent=trie.size+L(' csomópont · ',trie.size===1?' node · ':' nodes · ')+size+L(' bejegyzés',size==='1'?' entry':' entries')
  }
  inspector.scrollTop=0;
  if(reset){
   if(!guide.hidden&&canvas.clientWidth>500){
    fit();
    if(scale>=.8)return;
    zoom(.8)
   }else zoom(1);
   // Scroll only the graph, keeping the controls in place on a narrow screen.
   const selected=tree.querySelector('.chosen').getBoundingClientRect();
   const box=canvas.getBoundingClientRect();
   canvas.scrollTop+=selected.top-box.top+(selected.height-box.height)/2;
   canvas.scrollLeft+=selected.left-box.left+(selected.width-box.width)/2
  }
 }
 function focus(id){
  if(!ptr(id))return;
  if(state.detail&&state.cell!==id)back.push({index:state.index,cell:state.cell,node:state.node});
  state.cell=id;
  state.detail=true;
  // A link on the ToolFinder cell can take us to another index.
  const target=finderIndexes.find(name=>getEdge(state.finder,name)===id);
  if(target&&target!==state.index)return selectIndex(target,true);
  if(trie.has(id))state.node=id;
  render()
 }
 panel.onclick=e=>draw(()=>{
  const b=e.target.closest('button');
  if(!b||busy)return;
  const d=b.dataset;
  if(b.id==='tfEdit')openStudio(currentInput());
  else if(d.action)operate(d.action);
  else if(b.id==='tfBefore'||b.id==='tfAfter')present(b.id==='tfBefore');
  else if(b.id==='tfNext')loadLesson(+lessonMenu.value+1);
  else if(d.solution){
   state.comparison.solution=+d.solution;
   const index=state.comparison.result.index;
   if(index!==state.index)selectIndex(index);
   else report();
   state.node=marked.values().next().value||root;
   if(state.comparison.solution)focus(state.comparison.solution);
   else{state.cell=state.node;state.detail=false;back.length=0;render()}
  }
  else if(d.use){
   input.value=d.use;
   input.onchange()
  }else if(d.hit){
   state.node=state.cell=+d.hit;
   render()
  }
  else if(d.index)selectIndex(d.index);
  else if(d.jump)focus(+d.jump);
  else if(d.node){
   state.node=+d.node;
   folded.delete(state.node);
   render(false);
   tree.querySelector('.chosen')?.scrollIntoView({block:'nearest',inline:'nearest'})
  }else if(d.fold){
   const id=+d.fold;
   if(folded.has(id))folded.delete(id);
   else{
    folded.add(id);
    if(pathOf(trie.get(state.node)).some(n=>n.parent.id===id))state.node=id
   }
   render(false);
   tree.querySelector('[data-fold="'+id+'"]')?.focus({preventScroll:true});
   tree.querySelector('[data-node="'+id+'"]')?.scrollIntoView({block:'nearest',inline:'nearest'})
  }else if(b.id==='tfBack'&&back.length){
   const previous=back.pop(),changed=previous.index!==state.index;
   Object.assign(state,previous);
   if(changed)selectIndex(state.index,true);else render()
  }
  else if(b.id==='tfDetail'&&!state.detail)focus(state.node);
  else if(b.id==='tfLogical'&&state.detail){state.detail=false;back.length=0;render()}
  else if(b.id==='tfMinus')zoom(scale-.1);
  else if(b.id==='tfPlus')zoom(scale+.1);
  else if(b.id==='tfScale')zoom(1);
  else if(b.id==='tfFit')fit()
 });
 function selectLesson(query){
  resetComparison();
  state.detail=false;
  state.finder=query.finder;
  state.lessonInput=query.id;
  instances();selectIndex('knowledge')
 }
 async function loadLesson(number){
  if(!number||before||busy)return;
  const existing=session.finderInputs.find(i=>i.lesson===number&&i.query);
  if(existing)return selectLesson(existing);
  lock(true);
  try{
   const r=await request({finderLesson:number});
   if(!r||!panel.isConnected||!dlg.open)return;
   live.set(r.lesson.finder,nameOf(r.lesson.finder));
   selectLesson({finder:r.lesson.finder,id:r.lesson.input})
  }catch(err){
   lessonMenu.value=lessonQuery()?.lesson||0;
   $('tfStatus').textContent=err.message
  }finally{lock(false)}
 }
 lessonMenu.options[0].disabled=true;
 lessonMenu.onchange=()=>loadLesson(+lessonMenu.value);
 $('tfInstance').onchange=e=>{
  resetComparison();
  state.finder=+e.target.value;
  const lesson=lessonQuery();
  if(lesson)selectLesson({finder:state.finder,id:lesson.id});
  else selectIndex(state.index)
 };
 $('tfNew').onclick=async()=>{
  lock(true);
  $('tfStatus').textContent=L('Példány létrehozása…','Creating instance…');
  try{
   const r=await request({createToolFinder:true});
   if(!r||!panel.isConnected||!dlg.open)return;
   resetComparison();
   state.finder=r.createdFinder;
   live.set(state.finder,nameOf(state.finder));
   instances();selectIndex(state.index)
  }catch(err){
   if(panel.isConnected)$('tfStatus').textContent=err.message
  }finally{lock(false)}
 };
 instances();selectIndex(state.index,true)
}
