// Specializations can be registered by full label or by the name of a template.
const viewRegistry=new Map();
function registerView(types,draw){for(const name of types)viewRegistry.set(name,draw)}
function jump(id,text=nameOf(id)){
 return ptr(id)?'<button class="jump" data-jump="'+id+'">'+esc(text)+(text==='#'+id?'':' <small>#'+id+'</small>')+'</button>':'—'
}
function props(id,names){
 return names.map(k=>[k,getEdge(id,k)]).filter(([,v])=>v).map(([k,v])=>'<span class="prop">'+esc(k)+' '+jump(v)+'</span>').join('')
}
function summaryView(id){
 return '<b>'+esc(label(typeOf(id))||'Index')+'</b> · '+edgesOf(id).length+L(' kapcsolat',' connections')
}
function collectionView(id){
 const list=getEdge(id,'list')||getEdge(id,'value')||id;
 const items=listValues(list,40);
 return props(list,['size','first','last'])+'<div class="items">'+items.map((v,i)=>'<div><small>'+i+'</small> '+(label(typeOf(v))==='op::SavedState'?jump(v,'SavedState')+' '+typeView(v):getEdge(v,'key')?props(v,['key','value']):jump(v))+'</div>').join('')+'</div>'
}
registerView(['List','Map','Set'],collectionView);
registerView(['TrieMap'],id=>props(id,['rootNode','list'])+collectionView(id));
registerView(['ToolFinder'],id=>props(id,['tools',...finderIndexes]));
registerView(['TrieMapNode'],id=>props(id,['parent','children','data'])||L('Üres gyökér','Empty root'));
registerView(['ToolEntry'],id=>props(id,['tool','effect','builders','solver']));
function matchBindings(id){
 return listValues(getEdge(id,'bindings'),Infinity).map(pair=>({
  pair,key:getEdge(pair,'key'),value:getEdge(pair,'value')
 })).sort((a,b)=>nameOf(a.key).localeCompare(nameOf(b.key))||a.key-b.key)
}
registerView(['KVPair'],id=>props(id,['key','value']));
registerView(['MatchResult'],id=>{
 const bindings=matchBindings(id),entries=listValues(getEdge(id,'entries'),Infinity);
 return props(id,['input','bindings'])+
  '<div class="items">'+(bindings.map(({pair,key,value})=>
   '<div class="matchBinding">'+jump(key)+' = '+jump(value)+' '+jump(pair,'KVPair')+'</div>').join('')||
   L('Nincs konkrét kötés','No concrete binding'))+'</div>'+
  props(id,['entries'])+'<div class="items">'+entries.map(entry=>'<div>'+jump(entry,'ToolEntry')+'</div>').join('')+'</div>'
});
registerView(['ListNode'],id=>props(id,['previous','value','next']));
registerView(['op::SavedState'],id=>props(id,['target','key'])+
 (getEdge(id,'value')?props(id,['value']):'<span class="prop">'+L('Hiányzó él','Absent edge')+'</span>'));
registerView(['StackFrame'],id=>props(id,['method','input','localVars','ops']));
registerView(['Number','Boolean','String','Char'],id=>'<strong class="scalar">'+esc(nameOf(id))+'</strong> '+props(id,['size','sign','value']));
registerView(['Struct','Enum','Class','Type'],id=>props(id,['name','members','methods','values','fullyQualifiedName']));
registerView(['Index'],id=>edgesOf(id).slice(0,30).map(([k,v])=>'<span class="prop">'+esc(nameOf(k))+' '+jump(v)+'</span>').join(''));
registerView(['arc::Pixel'],id=>pixelView(id));
registerView(['arc::Grid'],id=>gridView(id));
registerView(['arc::Task'],id=>props(id,['examples','tests','solution']));
registerView(['arc::Example'],id=>'<div class="pair">'+gridView(getEdge(id,'input'))+gridView(getEdge(id,'output'))+'</div>');
for(const op of Object.keys(kinds)){
 if(kinds[op].args.length||op==='Var'||op==='ConstVar')
  registerView(['op::'+op],id=>'<b>op::'+esc(op)+'</b><div class="formula">'+esc(kinds[op].formula||kinds[op].help)+'</div>'+props(id,[...new Set(['state',...kinds[op].args,'value','stack'])]))
}
function typeView(id){
 const tid=typeOf(id),type=label(tid),base=type.split('<')[0].replace(/^std::/,'');
 const registry=readGraph().views??=new Map();
 if(!registry.has(tid)){
  // Generate a separate member view for runtime types from their actual schema.
  const schema=getEdge(tid,'members');
  const keys=listValues(getEdge(schema,'list')).map(m=>getEdge(m,'key')).filter(Boolean);
  const automatic=cell=>keys.length?'<b>'+esc(type||'Index')+'</b><div>'+keys.map(k=>
    '<span class="prop">'+esc(nameOf(k))+' '+jump(getEdge(cell,k))+'</span>').join('')+'</div>':summaryView(cell);
  registry.set(tid,viewRegistry.get(type)||viewRegistry.get(base)||automatic)
 }
 return registry.get(tid)(id)||summaryView(id)
}
function stabilityText(r){
 return (r.stable&&!r.stats.errors&&!r.stats.missing?L('Két azonos beolvasás ✓','Two identical snapshots ✓'):L('Eltérés vagy hibás él','Mismatch or broken edge'))+
 ' · '+r.stats.errors+L(' hiba',' errors')+' · '+r.stats.missing+L(' hiányzó cél',' missing targets')
}
function viewDetail(id){
 if(!ptr(id))return '';
 const address=readGraph().graph[ptr(id)].toString(16).toUpperCase(),type=typeOf(id);
 return '<div class="entity">'+pinButton(id)+'<small>#'+id+' · WASM 0x'+address+'</small><h2>'+esc(nameOf(id))+'</h2>'+jump(type,label(type)||L('Névtelen típus','Unnamed type'))+
 '</div><div class="previewBox">'+typeView(id)+'</div><h3>'+L('Kulcs és célsejt','Key and target cell')+'</h3>'+
 '<div class="memberList">'+[[readGraph().typeKey,type],...edgesOf(id)].map(([k,v])=>'<div>'+jump(k)+'<span>→</span>'+jump(v)+'</div>').join('')+'</div>'
}
function incomingCounts(){
 const a=session.graph,refs=new Uint32Array(a[0]);
 for(let id=1;id<a[0];id++){
  const p=a[id];if(!p)continue;
  const type=a[p+1];if(type!==id)refs[type]++;
  for(let i=p+4,end=i+2*a[p+3];i<end;i++)if(a[i]!==id)refs[a[i]]++
 }
 return refs
}
async function openExplorer(local,requested){
 stop();controls();
 modal(L('Sejtböngésző','Cell browser'),'<p>'+L('A teljes C++ gráf beolvasása…','Reading the full C++ graph…')+'</p>');
 try{
  if(!await ready()||!dlg.open)return;
  let id=requested||liveId(local)||session.taskRoot||1;
  let offset=0,matches=[],back=[],refs,delay;
  modal(L('Sejtböngésző','Cell browser'),
   '<div id="explorer"><div class="browserHead"><b id="totals"></b><div class="spacer"></div><button id="refreshAll" class="outline">'+L('Frissítés','Refresh')+'</button><button id="verify" class="outline">'+L('Stabilitásteszt','Stability test')+'</button></div><div id="stability" role="status"></div>'+
   '<div class="browserGrid"><div class="listCol"><input type="search" id="searchCells" placeholder="'+L('Név, típus, #ID vagy 0x…','Label, type, #ID or 0x…')+'">'+
   '<select id="scope"><option value="all">'+L('Összes élő sejt','All live cells')+'</option><option value="program">'+L('Szerkesztett sejtek','Editor cells')+'</option><option value="orphan">'+L('Külső hivatkozás nélkül','No external references')+'</option><option value="alone">'+L('Csak típuséllel','Only a type edge')+'</option></select>'+
   '<div id="cellList"></div><div class="browserHead"><button id="pagePrev" class="outline">‹</button><small id="range"></small><button id="pageNext" class="outline">›</button></div></div>'+
   '<section class="detailCol"><button id="prior" class="outline">← '+L('Előző sejt','Previous cell')+'</button><div id="cellDetail"></div></section></div></div>');
  const totals=()=>{$('totals').textContent=numberText(session.stats.cells)+L(' sejt · ',' cells · ')+numberText(session.stats.edges)+L(' él',' edges')};
  function show(){
   $('cellDetail').innerHTML=viewDetail(id);
   if(session.studio?.records.has(id)){
    const edit=document.createElement('button');
    edit.id='editStudioCell';edit.className='outline';
    edit.innerHTML=icon('edit',15)+'AST / OP';
    edit.onclick=()=>openStudio(null,id);
    $('cellDetail').querySelector('.entity').append(edit)
   }
   $('prior').disabled=!back.length;
   $('cellDetail').scrollTop=0;
   for(const b of dlg.querySelectorAll('[data-list]'))b.classList.toggle('picked',Number(b.dataset.list)===id)
  }
  function page(){
   $('pagePrev').disabled=!offset;$('pageNext').disabled=offset+36>=matches.length;
   $('range').textContent=(matches.length?offset+1:0)+'–'+Math.min(offset+36,matches.length)+' / '+numberText(matches.length);
   $('cellList').innerHTML=matches.slice(offset,offset+36).map(i=>'<button data-jump="'+i+'" data-list="'+i+'" class="'+(id===i?'picked':'')+'"><strong>'+esc(nameOf(i))+'</strong><small>#'+i+' · '+esc(nameOf(typeOf(i)))+'</small></button>').join('');
   $('cellList').scrollTop=0
  }
  function search(){
   if(!$('scope'))return;
   const a=session.graph,scope=$('scope').value,term=$('searchCells').value.trim().toLowerCase();
   const named=session.labels.map(s=>s.toLowerCase().includes(term)),single=term.startsWith('#')?Number(term.slice(1)):0,addr=/^0x[0-9a-f]+$/.test(term)?Number(term):0;
   const program=new Set(Object.values(session.aliases));
   if(scope==='orphan')refs??=incomingCounts();
   matches=[];offset=0;
   for(let i=1;i<a[0];i++){
    const p=a[i];if(!p||scope==='program'&&!program.has(i)||scope==='orphan'&&refs[i]||scope==='alone'&&a[p+3])continue;
    if(single?single!==i:addr?addr!==a[p]:term&&!named[a[p+2]]&&!named[a[a[p+1]+2]])continue;
    matches.push(i)
   }
   page()
  }
  $('explorer').onclick=e=>{
   const to=Number(e.target.closest('[data-jump]')?.dataset.jump);
   if(to&&to!==id){back.push(id);id=to;show()}
  };
  $('prior').onclick=()=>{if(back.length){id=back.pop();show()}};
  $('pageNext').onclick=()=>{offset+=36;page()};$('pagePrev').onclick=()=>{offset=Math.max(0,offset-36);page()};
  $('searchCells').oninput=()=>{clearTimeout(delay);delay=setTimeout(search,120)};
  $('scope').onchange=search;
  async function refresh(stability){
   $('stability').textContent=L('Beolvasás…','Reading…');
   $('refreshAll').disabled=$('verify').disabled=true;
   try{
    const r=await request(stability?{stability:true}:{});
    if(!$('stability')||!r)return;
    $('stability').textContent=(stability?stabilityText(r):L('Frissítve','Updated'))+' · '+Math.round(r.read.millis)+' ms · '+(r.read.bytes/1048576).toFixed(1)+' MiB '+r.stats.diagnostics.join(' · ');
    refs=null;totals();search();show()
   }catch(e){if($('stability'))$('stability').textContent=e.message}
   finally{if($('verify'))$('refreshAll').disabled=$('verify').disabled=false}
  }
  $('refreshAll').onclick=()=>refresh(false);$('verify').onclick=()=>refresh(true);
  $('stability').textContent=session.stats.diagnostics.join(' · ');
  totals();search();show()
 }catch(e){modal('C++', '<p>'+esc(e.message)+'</p>')}
}
