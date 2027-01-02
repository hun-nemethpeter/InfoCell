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
 const live=liveFinders();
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
    <div class="spacer"></div>
    <div class="tfModes">
     <button id="tfLogical">${icon('network',16)}${L('Logikai nézet','Logical view')}</button>
     <button id="tfDetail">${icon('box',16)}${L('Részletes sejtnézet','Cell detail')}</button>
    </div>
   </div>
   <div id="tfIndexes"></div>
   <div class="tfWorkspace">
    <div class="tfLeft">
     <div id="tfPath"></div>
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
   <small class="tfNotice">${L('A saját példányok a jelenlegi World részei. A program szerkesztése vagy visszaállítása új Worldöt indít.','Your instances belong to this World. Editing or resetting the program starts a new World.')}</small>
  </div>`);
 const panel=$('finderPanel'),tree=$('tfTree'),canvas=$('tfCanvas'),inspector=$('tfInspector');
 const back=[];
 let trie,root,index,folded,scale=1;
 function instances(){
  $('tfInstance').replaceChildren(...Array.from(live,([id,name])=>new Option(name+'  ·  #'+id,id)));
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
  render()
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
  const tool=getEdge(node.entry,'tool'),closed=folded.has(node.id);
  const style=node.entry?'terminal':node.parent?'split':'root';
  const count=node.children.length;
  const sub=node.entry?'→ '+(tool?nameOf(tool):'ToolEntry #'+node.entry):
   '#'+node.id+'  ·  '+count+L(' ág',count===1?' branch':' branches');
  const toggle=closed?L('Kibontás','Expand'):L('Összecsukás','Collapse');
  const card=`<div class="tfCard ${style}${trail.has(node.id)?' onPath':''}${node.id===state.node?' chosen':''}">
    <button data-node="${node.id}" title="${esc(text)} · #${node.id}">
     <strong>${esc(text)}</strong><small>${esc(sub)}</small>
    </button>
    ${node.children.length?'<button class="tfToggle" data-fold="'+node.id+'" aria-expanded="'+!closed+'" aria-label="'+toggle+'">'+icon(closed?'plus':'minus',13)+'</button>':''}
   </div>`;
  return branch(card,closed?[]:node.children.map(child=>logical(child,trail)))
 }
 function cellCard(id,edge,style=''){
  const type=label(typeOf(id))||'Index',name=label(id)||type;
  return `<div class="tfCard raw ${style}"><button data-jump="${id}" title="${esc(name)} · #${id}">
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
  const path=pathOf(node),entry=node.entry;
  const rows=path.map(n=>'<button data-node="'+n.id+'" title="#'+n.key+' → TrieMapNode #'+n.id+'">'+esc(nameOf(n.key))+'</button>').join('');
  inspector.innerHTML=`
   <div class="tfSub">${L('Kijelölt csomópont','Selected node')}</div>
   <h3>${node.parent?esc(nameOf(node.key)):'rootNode'} <small>#${node.id}</small></h3>
   <button class="outline" data-jump="${node.id}">${icon('box',15)}TrieMapNode ${icon('arrow',15)}</button>
   ${path.length?'<div class="tfSub">'+(entry?L('Regisztrált kulcs','Registered key'):L('Útvonal','Path'))+' · '+path.length+'</div><div class="tfTokens">'+rows+'</div>':''}
   ${entry?'<div class="tfSub">ToolEntry '+jump(entry,'#'+entry)+'</div><div class="tfEntry">'+props(entry,['tool','effect','builders','solver'])+'</div>':''}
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
   crumb(state.finder,'ToolFinder')+icon('chevron',13)+crumb(index,state.index)+icon('chevron',13)+crumb(root,'rootNode');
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
   zoom(1);
   const selected=tree.querySelector('.chosen');
   canvas.scrollTop=0;canvas.scrollLeft=0;
   selected?.scrollIntoView({block:'center',inline:'nearest'})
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
 panel.onclick=e=>{
  const b=e.target.closest('button');
  if(!b)return;
  const d=b.dataset;
  if(d.index)selectIndex(d.index);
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
 };
 $('tfInstance').onchange=e=>{state.finder=+e.target.value;selectIndex(state.index)};
 $('tfNew').onclick=async e=>{
  const button=e.currentTarget;
  button.disabled=true;
  $('tfStatus').textContent=L('Példány létrehozása…','Creating instance…');
  try{
   const r=await request({createToolFinder:true});
   if(!r||!panel.isConnected||!dlg.open)return;
   state.finder=r.createdFinder;
   live.set(state.finder,nameOf(state.finder));
   instances();selectIndex(state.index)
  }catch(err){
   if(panel.isConnected)$('tfStatus').textContent=err.message
  }finally{button.disabled=false}
 };
 instances();selectIndex(state.index,true)
}
