// A lesson file describes syntax only. Never persist registry IDs, compiled
// results, UI selections, or a ToolFinder from a particular World.
const lessonPrefix='InfoCell.MatchLesson.v1.';
const maxLessonBytes=1024*1024;
const maxLessonFacts=16;
const studioSyntax=({folded,args,...data})=>({...data,args:args.map(studioSyntax)});
function lessonPart(tree,id){
 return {tree,initial:JSON.stringify(studioSyntax(tree)),id,undo:[],redo:[],selected:'r',scale:1}
}
function lessonDocument(title,note,query,facts){
 return {format:'InfoCell.MatchLesson',version:1,title,note,query,facts}
}
function lessonDraft(book){
 const [query,...facts]=book.parts.map(part=>studioSyntax(part.tree));
 return lessonDocument(book.title,book.note,query,facts)
}

// Validate the entire document before rendering any part of an imported tree.
// Primitive arities come from the same Studio schema as the type picker.
function readLesson(text,schema){
 const malformed=L('Érvénytelen oktatópélda.','Invalid lesson.');
 if(typeof text!=='string'||new TextEncoder().encode(text).length>maxLessonBytes)
  throw Error(L('Legfeljebb 1 MiB-os JSON tölthető be.','The JSON file can be at most 1 MiB.'));
 let data;
 try{data=JSON.parse(text)}catch{throw Error(malformed)}
 const record=(o,keys)=>o&&typeof o==='object'&&!Array.isArray(o)&&Object.keys(o).every(k=>keys.includes(k));
 const line=(s,max)=>typeof s==='string'&&s.length<=max&&!/[\0\r\n]/.test(s);
 if(!record(data,['format','version','title','note','query','facts'])||data.format!=='InfoCell.MatchLesson'||data.version!==1)
  throw Error(L('Ismeretlen példaformátum vagy verzió.','Unknown lesson format or version.'));
 if(!line(data.title,100)||!data.title.trim()||!line(data.note,300))throw Error(L('Adj címet a példának.','Give the lesson a title.'));
 if(!Array.isArray(data.facts)||!data.facts.length||data.facts.length>maxLessonFacts)
  throw Error(L('1–16 tény szükséges.','Provide 1–16 facts.'));
 function validate(tree,part){
  let count=0;
  const fail=(reason=malformed)=>{throw Error((part?L('Tény ','Fact ')+part:L('Kérdés','Query'))+' · '+reason)};
  const constant=n=>['Table','Object','Key','Bool','Number'].includes(n?.kind);
  function visit(node,depth,statement=false,values=false){
   if(++count>256||depth>32||!record(node,['kind','value','slot','args'])||
     typeof node.kind!=='string'||!Array.isArray(node.args))fail();
   const {kind,value,args,slot}=node,n=args.length;
   if(slot!==undefined&&(kind!=='UnknownVar'||![1,2].includes(slot)))fail();
   if(value!==undefined){
    if(n)fail();
    if(kind==='Number'){if(!Number.isInteger(value)||value< -2147483648||value>2147483647)fail()}
    else if(kind==='Bool'){if(typeof value!=='boolean')fail()}
    else if(kind==='Table'){if(value!=='A'&&value!=='B')fail()}
    else if(!['Key','Object','UnknownVar','Var'].includes(kind)||!line(value,128)||!value.trim()||
     new TextEncoder().encode(value).length>128)fail();
    return
   }
   if(Object.hasOwn(schema,kind)){
    if(n!==schema[kind].length)fail()
   }else if(kind==='Block'&&statement&&n){
    for(const child of args)visit(child,depth+1,true);
    return
   }else if(kind==='For'&&statement&&args[0]?.kind==='Var'){
    const defaults=args[2]?.kind==='Values';
    if(n!==3&&!(defaults&&n===4))fail();
    visit(args[0],depth+1);
    visit(args[1],depth+1);
    if(defaults)visit(args[2],depth+1,false,true);
    if(defaults&&n===3){
     if(!constant(args[1])||!args[2].args.every(constant))fail()
    }else visit(args.at(-1),depth+1,true);
    return
   }else if(!(kind==='Values'&&values)&&!(kind==='VarDecl'&&statement&&args[0]?.kind==='Var'&&n<=2))fail();
   for(const child of args)visit(child,depth+1)
  }
  visit(tree,1,true);
  const loop=tree.kind==='For';
  if(!Object.hasOwn(schema,tree.kind)&&!(part?loop&&tree.args.length===3&&tree.args[2].kind==='Values':loop||tree.kind==='Block'))
   fail(part?L('Egy állítás vagy ciklusfejléc szükséges.','Expected one fact or a loop header.'):
    L('Feltétel, blokk vagy ciklus szükséges.','Expected a condition, block or loop.'));
  const issue=studioLocals(tree).issue;
  if(issue)fail(issue)
 }
 validate(data.query,0);
 data.facts.forEach((fact,i)=>validate(fact,i+1));
 return data
}

function saveLesson(book,schema,download){
 const text=JSON.stringify(lessonDraft(book));
 const data=readLesson(text,schema);
 if(download){
  const a=document.createElement('a');
  a.download=(data.title.replace(/[\\/:*?"<>|]/g,'-').trim()||'InfoCell')+'.lesson.json';
  a.href=URL.createObjectURL(new Blob([text],{type:'application/json'}));
  a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  return
 }
 // Separate keys keep unrelated examples intact on failed writes. A file
 // import has no key and can never silently replace a lesson of the same name.
 const key=book.key||lessonPrefix+crypto.getRandomValues(new Uint32Array(4)).join('-');
 try{
  if(book.key&&localStorage.getItem(key)!==book.saved)
   throw Error('changed');
  localStorage.setItem(key,text)
 }catch(e){
  if(e.message==='changed')throw Error(L('A mentett példa időközben megváltozott. Készíts másolatot.','The saved lesson changed. Make a copy.'));
  throw Error(L('A böngésző nem tudta menteni a példát. Töltsd le JSON-ként.','Browser storage failed. Download the JSON file instead.'))
 }
 book.key=key;book.saved=text;
 for(const part of book.parts)part.initial=JSON.stringify(studioSyntax(part.tree))
}

function openLessonLibrary(state,exercise,schema,select){
 const library=$('stLibrary'),books=state.customBooks??=[];
 const close=L('Bezárás','Close'),copy=L('Másolat készítése','Make a copy');
 library.innerHTML='<div class="dhead"><h2 id="stLibraryTitle">'+L('Saját példák','My lessons')+'</h2>'+
  '<button class="icon" id="stCloseLibrary" aria-label="'+close+'">'+icon('close')+'</button></div>'+
  '<div class="stShelf"><div class="stCreate">'+
  '<button id="stCreate" class="primary">'+icon('plus',16)+L('Új példa','New lesson')+'</button>'+
  (exercise?'<button id="stClone">'+icon('layers',16)+copy+'</button>':'')+
  '<button id="stLoadFile">'+icon('load',16)+L('JSON betöltése','Load JSON')+'</button>'+
  '<input type="file" id="stFile" accept=".json,application/json" hidden></div>'+
  '<p>'+L('A mentett példák ebben a böngészőben maradnak. Másik gépre a JSON-fájllal viheted át őket.',
   'Saved lessons stay in this browser. Download a JSON file to use a lesson on another device.')+'</p>'+
  '<div id="stLibraryError" role="alert"></div><div id="stBooks"></div></div>';
 const error=$('stLibraryError'),list=$('stBooks');
 const finish=book=>{library.close();select(book)};
 function create(data,key,saved){
  const book={custom:books.length+1,title:data.title,note:data.note,key,saved,part:0,
   parts:[data.query,...data.facts].map(tree=>lessonPart(tree))};
  books.push(book);
  finish(book)
 }
 $('stCloseLibrary').onclick=()=>library.close();
 $('stCreate').onclick=()=>{
  const {query,fact}=studioSamples(true);
  create(lessonDocument(L('Saját példa ','My lesson ')+(books.length+1),'',query,[fact]));
  $('stTitle').select()
 };
 if(exercise)$('stClone').onclick=()=>{
  const [title,note]=exercise.custom?[exercise.title,exercise.note]:matchLessons()[exercise.number-1];
  const [query,...facts]=exercise.parts.map(p=>studioSyntax(p.tree));
  create(lessonDocument((title+L(' – másolat',' – copy')).slice(0,100),note,query,facts));
  $('stTitle').select()
 };
 $('stLoadFile').onclick=()=>$('stFile').click();
 $('stFile').onchange=async e=>{
  const file=e.target.files[0];e.target.value='';
  if(!file)return;
  try{
   if(file.size>maxLessonBytes)throw Error(L('A fájl nagyobb 1 MiB-nál.','File exceeds 1 MiB.'));
   const data=readLesson(await file.text(),schema);
   if(library.open&&error.isConnected)create(data)
  }catch(err){error.textContent=err.message}
 };
 function row(data,open,remove){
  const item=document.createElement('div'),button=document.createElement('button');
  item.className='stBook';
  button.innerHTML='<b>'+esc(data.title||L('Névtelen','Untitled'))+'</b><small>'+data.facts.length+
   L(' tény',' fact'+(data.facts.length===1?'':'s'))+' · '+esc(studioExpression(data.query))+'</small>';
  button.onclick=open;item.append(button);
  if(remove){
   const del=document.createElement('button');
   del.className='icon';del.title=L('Mentés törlése','Delete saved lesson');del.setAttribute('aria-label',del.title);
   del.innerHTML=icon('trash',16);del.onclick=remove;item.append(del)
  }
  list.append(item)
 }
 const dirty=book=>JSON.stringify(lessonDraft(book))!==book.saved;
 function populate(){
  list.replaceChildren();
  const heading=text=>{const h=document.createElement('h3');h.textContent=text;list.append(h)};
  const drafts=books.filter(dirty);
  if(drafts.length)heading(L('Nem mentett vázlatok','Unsaved drafts'));
  for(const book of drafts)row(lessonDraft(book),()=>finish(book));
  heading(L('Mentett példák','Saved lessons'));
  let count=0;
  try{
   for(let i=0;i<localStorage.length;i++){
    const key=localStorage.key(i);
    if(!key?.startsWith(lessonPrefix))continue;
    const text=localStorage.getItem(key);
    let data;
    try{data=readLesson(text,schema)}catch{
     error.textContent=L('Egy sérült mentést kihagytunk.','Skipped a damaged lesson.');continue
    }
    count++;
    const active=books.find(book=>book.key===key);
    row(data,()=>{
     if(active&&active.saved===text&&!dirty(active)){active.part=0;return finish(active)}
     // Keep any unsaved changes as an independent draft.
     if(active){delete active.key;delete active.saved}
     create(data,key,text)
    },()=>{
     if(!confirm(L('Törlöd a böngészőből? ','Delete from browser? ')+data.title))return;
     try{
      localStorage.removeItem(key);
      if(active){delete active.key;delete active.saved}
      populate()
     }catch{error.textContent=L('Sikertelen törlés.','Deletion failed.')}
    })
   }
   if(!count)list.append(L('Még nincs mentett példád.','No saved lessons yet.'))
  }catch{error.textContent=L('A böngészőtár nem érhető el. Használj JSON-fájlt.','Storage is unavailable. Use a JSON file.')}
 }
 populate();library.showModal()
}
