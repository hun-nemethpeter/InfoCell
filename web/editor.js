
'use strict';
let englishUI=document.documentElement.lang==='en';
const L=(hu,en)=>englishUI?en:hu;
// Capture the original UI strings before rendering the editable graph.
const switchLabels=(()=>{
 const translations=new Map([
 [
  "InfoCell · Sejtaktiválás",
  "InfoCell · Cell activation"
 ],
 [
  "Get – érték kiolvasása",
  "Get – Read a value"
 ],
 [
  "Aktiválás visszaállítása (R)",
  "Reset activation (R)"
 ],
 [
  "Aktiválás visszaállítása",
  "Reset activation"
 ],
 [
  "Egy lépés (jobbra nyíl)",
  "Step forward (Right arrow)"
 ],
 [
  "Lépés",
  "Step"
 ],
 [
  "Aktiválás vagy szünet (szóköz)",
  "Activate or pause (Space)"
 ],
 [
  "Aktiválás",
  "Activate"
 ],
 [
  "Súgó",
  "Help"
 ],
 [
  "Súgó és billentyűparancsok (?)",
  "Help and keyboard shortcuts (?)"
 ],
 [
  "Gráf mentése és betöltése",
  "Save or load graph"
 ],
 [
  "Sejtkészlet szélessége",
  "Cell library width"
 ],
 [
  "Húzd a méretezéshez. Dupla kattintás az alapmérethez.",
  "Drag to resize. Double-click to reset the size."
 ],
 [
  "Sejtkészlet",
  "Cell library"
 ],
 [
  "Bezárás",
  "Close"
 ],
 [
  "Keresés…",
  "Search…"
 ],
 [
  "Sejttípus keresése",
  "Search cell types"
 ],
 [
  "Új gráf",
  "New graph"
 ],
 [
  "Sejt",
  "Cell"
 ],
 [
  "Tulajdonságok",
  "Properties"
 ],
 [
  "Interaktív sejtgráf",
  "Interactive cell graph"
 ],
 [
  "Kijelölés (V)",
  "Select (V)"
 ],
 [
  "Kijelölés",
  "Select"
 ],
 [
  "Vászon mozgatása (H)",
  "Pan canvas (H)"
 ],
 [
  "Mozgatás",
  "Pan"
 ],
 [
  "Sejtek automatikus elrendezése",
  "Arrange cells automatically"
 ],
 [
  "Sejtek elrendezése",
  "Arrange cells"
 ],
 [
  "Visszavonás",
  "Undo"
 ],
 [
  "Visszavonás (Ctrl+Z)",
  "Undo (Ctrl+Z)"
 ],
 [
  "Újra",
  "Redo"
 ],
 [
  "Újra (Ctrl+Shift+Z)",
  "Redo (Ctrl+Shift+Z)"
 ],
 [
  "A __type__ élek megjelenítése",
  "Show __type__ edges"
 ],
 [
  "Típusélek",
  "Type edges"
 ],
 [
  "Gráf",
  "Graph"
 ],
 [
  "Kicsinyítés",
  "Zoom out"
 ],
 [
  "100% méret",
  "Reset zoom to 100%"
 ],
 [
  "Nagyítás",
  "Zoom in"
 ],
 [
  "Gráf középre illesztése (F)",
  "Fit graph to view (F)"
 ],
 [
  "Gráf középre illesztése",
  "Fit graph to view"
 ],
 [
  "Diagram nagyítása a teljes munkaterületre",
  "Expand graph to fill the workspace"
 ],
 [
  "Diagram nagyítása a teljes munkaterületre (Shift+F)",
  "Expand graph to fill the workspace (Shift+F)"
 ],
 [
  "Üres gráf",
  "Empty graph"
 ],
 [
  "Válassz egy sejttípust a sejtkészletből.",
  "Choose a cell type from the library to get started."
 ],
 [
  "Példák betöltése",
  "Browse examples"
 ],
 [
  "Napló és C++ kód magassága",
  "Height of the log and C++ panel"
 ],
 [
  "Aktiválási napló",
  "Activation log"
 ],
 [
  " kód",
  " code"
 ],
 [
  "Egy lépést vissza (balra nyíl)",
  "Step back (Left arrow)"
 ],
 [
  "Előző lépés",
  "Step back"
 ],
 [
  "Lejátszási sebesség",
  "Playback speed"
 ],
 [
  "Panel mérete",
  "Toggle log panel"
 ],
 [
  "Napló összecsukása",
  "Collapse log"
 ],
 [
  "Tulajdonságok szélessége",
  "Properties panel width"
 ],
 [
  "Kijelölt sejt törlése (Delete)",
  "Delete selected cell (Delete)"
 ],
 [
  "Sejt törlése",
  "Delete cell"
 ]
].map(pair=>[L(...pair),pair]));
 const bindings=[];
 for(const element of document.querySelectorAll('title,header *,main *')){
  for(const attr of ['title','aria-label','placeholder']){
   const words=translations.get(element.getAttribute(attr));
   if(words)bindings.push(()=>element.setAttribute(attr,L(...words)));
  }
  for(const node of element.childNodes){
   if(node.nodeType!==Node.TEXT_NODE)continue;
   const words=translations.get(node.data);
   if(words)bindings.push(()=>{node.data=L(...words)});
  }
 }
 return ()=>bindings.forEach(update=>update());
})();
// The keys and targets in every links map are cell IDs, including built-in keys.
const kinds={}, groups={}, colors={
 blue:['#2c62ee','#e8f0ff'],green:['#059970','#dff7ef'],teal:['#0093a7','#def6f8'],orange:['#dd810e','#fff2db'],purple:['#8054dc','#f0e9ff'],pink:['#c74992','#fde7f3'],slate:['#5c7195','#edf2fa'],red:['#df5064','#ffe9ef']
};
function define(group,kind,name,icon,color,help,formula='',args=[],line=0){
  kinds[kind]={kind,name,icon,color,help,formula,args,line,type:args.length||kind.endsWith('Var')?'op::'+kind:name};
  if(group)(groups[group]??=[]).push(kind);
}
const ck=['cell','key'],lr=['lhs','rhs'];
let demos;
function localizeCatalog(){
 for(const key of Object.keys(groups))delete groups[key];
const data=L('Adatok','Data'),vars=L('Változók','Variables'),ops=L('Utasítások','Instructions');
define(data,'Number',L('Szám','Number'),'hash','green',L('Egész érték. A szám aktiváláskor változatlan marad. Az Add bemenetéhez egy változó value élén át kapcsolódik.','An integer stays unchanged when activated. To use it as an input to Add, point the value edge of a Var or ConstVar at it.'));
define(data,'Object',L('Objektum','Object'),'box','teal',L('Az objektum éleit kulcs–érték párok alkotják. A kulcs és a cél is egy-egy sejt. Saját élt az „Él hozzáadása” gombbal vehetsz fel.','Each edge on an object stores a key–value pair. Both the key and the target are cells. Select “Add edge” to create a pair.'),L('objektum[kulcs] → cél','object[key] → target'));
define(data,'Key',L('Kulcs','Key'),'key','orange',L('Egy él kulcsaként bármelyik sejt használható. A kulcsot az azonosítója határozza meg, akkor is, ha nincs neve.','Any cell can serve as an edge key. The graph identifies the key by its cell ID, even when the cell has no name.'));
define(vars,'Var','Var','var','purple',L('A változó value éle egy másik sejtre mutat. A változó aktiváláskor azonnal visszaadja a vezérlést. A Set átirányíthatja ezt az élt.','A variable points to another cell through its value edge. Activating the variable immediately returns control to the caller. Set can redirect the edge.'),L('változó.value → sejt','variable.value → cell'));
define(vars,'ConstVar','ConstVar','lock','purple',L('Passzív sejt. A value él célját az őt aktiváló utasítás olvassa ki. Az aktiválás nem követi tovább ezt az élt.','ConstVar is passive. The calling instruction reads the target of its value edge. Activating ConstVar leaves that target untouched.'),L('konstans.value → sejt','constant.value → cell'));
define(ops,'Get','Get','get','blue',L('Először a cell, majd a key bemenetet aktiválja. A kiolvasott sejtre a Get saját value éle mutat.','Get activates cell first, then key. It looks up the key on the object and points its own value edge to the cell it finds.'),'value = cell.value[key.value]',ck,606);
define(ops,'Set','Set','set','blue',L('A cell, a key és a value aktiválása után a célsejt élét írja át. A Set saját value éle a bemenet marad.','Set activates cell, key and value in order, then updates the edge on the target cell. Its own value edge still points to the input.'),'cell.value[key.value] =\n  value.value',[...ck,'value'],1019);
define(ops,'Add','Add','plus','blue',L('Balról jobbra aktiválja a bemeneteket. A két szám összegére a saját value éle mutat.','Add activates the left input, then the right input. Its value edge points to the sum of the two numbers.'),'value = lhs.value + rhs.value',lr,153);
define(ops,'Same','Same','same','blue',L('A két value céljának azonosságát vizsgálja. Két különböző sejt azonos névvel is különböző marad.','Same checks whether both value edges point to the same cell. Two cells can have identical names and still have different IDs.'),'value = (&lhs.value ==\n         &rhs.value)',lr,994);
define(ops,'Subtract','Subtract','minus','blue',L('A bal oldali számból kivonja a jobb oldalit.','Subtract takes the right number away from the left number.'),'value = lhs.value − rhs.value',lr,1049);
define(ops,'Multiply','Multiply','close','blue',L('A két szám szorzatát adja vissza.','Multiply returns the product of the two numbers.'),'value = lhs.value × rhs.value',lr,826);
define(ops,'Divide','Divide','divide','blue',L('Egész osztás a C++ szabályai szerint. A hányadost nulla felé csonkítja.','Divide performs C++ integer division, truncating the quotient toward zero.'),'value = lhs.value / rhs.value',lr,422);
define(ops,'Has','Has','check','blue',L('Megvizsgálja, van-e ilyen kulcsú él az objektumon.','Has checks whether the object has an edge with the specified key.'),'value = cell.value.has(key.value)',ck,682);
define(ops,'Missing','Missing','help','blue',L('Igazat ad vissza, ha a megadott kulcs hiányzik.','Missing returns true if the object has no edge with the specified key.'),'value = cell.value.missing(key.value)',ck,801);
define(ops,'Erase','Erase','trash','red',L('Törli a megadott kulcsú élt a célsejtről.','Erase removes the edge with the specified key from the target cell.'),'cell.value.erase(key.value)',ck,512);
define(ops,'NotSame','NotSame','neq','blue',L('Igazat ad vissza, ha a két value különböző sejtekre mutat.','NotSame returns true when the two value edges point to different cells.'),'value = (&lhs.value !=\n         &rhs.value)',lr,923);
define(data,'Bool',L('Logikai érték','Boolean'),'bool','green',L('A true és a false a két logikai érték. Az összehasonlítás eredménye egy ilyen sejtre mutat.','A Boolean holds true or false. A comparison points its value edge to one of these cells.'));
define(null,'Type',L('Típus','Type'),'layers','slate',L('A __type__ él célja határozza meg, hogyan reagál a sejt az aktiválásra.','The target of the __type__ edge determines what happens when the cell is activated.'));
define(null,'System',L('Rendszerkulcs','System key'),'key','orange',L('A beépített kulcsok a rendszer egyedi sejtjei. Egy ugyanolyan nevű kézzel felvett kulcsnak más az azonosítója.','Each built-in key is a unique system cell. A key you create with the same name has a different ID.'));
demos={
 get:[L('Get – érték kiolvasása','Get – Read a value'),'Get',L('A csúcs1 érték kulcsa az 1 számra mutat.','The amount edge on object1 points to the number 1.')],
 set:[L('Set – érték beállítása','Set – Write a value'),'Set',L('A csúcs1.érték hivatkozás 1-ről 5-re változik.','Redirect the amount edge on object1 from 1 to 5.')],
 add:['BasicControlAddTest','Add',L('42 + 10 = 52. Az összeadás két ConstVar bemenetet kap.','Add 42 and 10 using two ConstVar inputs. The expected sum is 52.'),1231],
 same:['BasicControlOpTest','Same',L('Két Same utasítás. Az első eredménye true, a másodiké false.','Compare cell identities twice. The first Same returns true and the second returns false.'),1206],
 nested:[L('Get és Add – változóval','Get and Add – Use a variable'),'Var',L('Az Add először aktiválja a Get utasítást, majd hozzáadja a változó értékét.','Add activates Get first, then adds the value of a variable to the result.')],
 write:[L('Set – változó felülírása','Set – Update a variable'),'Var',L('A Set a változó value élét az 5 számra irányítja.','Set redirects the value edge of variable1 to the number 5.')],
 blank:[L('Új gráf','New graph'),'Object',L('Üres vászon saját kísérletekhez.','Start with a blank canvas and build your own graph.')]
};
expandCatalog();
}
const sourceLines=@@LINES@@;
function expandCatalog(){
 const data=L('Adatok','Data');
 const control=L('Vezérlés','Control flow'),alloc=L('Élettartam','Lifetime'),logic=L('Logika és összehasonlítás','Logic and comparison'),callGroup=L('Függvények és verem','Functions and stack');
 const op=(group,k,icon,args,hu,en,formula)=>define(group,k,k,icon,group===control?'orange':group===callGroup?'purple':group===alloc?'teal':'blue',L(hu,en),formula,args,sourceLines[k]);
 op(callGroup,'Function','code',['op','stack','localVars'],
  'Az op élre kapcsolt törzset futtatja. A stack a verem tetejére mutat. A localVars index kulcsai hívásonként külön Var sejtet kapnak.',
  'Runs the body connected to op. The stack edge points to the top list node. Each localVars key gets a fresh Var in every call.','stack.value.input[key]');
 op(callGroup,'Call','play',['method','parameters','parentFunction'],
  'Aktiválja a metódus hivatkozását és sorban a paramétereket. Új veremkeretet hoz létre, meghívja a függvényt, majd átveszi az eredményét.',
  'Activates the method reference and arguments in order. Pushes a new frame, invokes the function and takes its return value.','value = method.value(parameters)');
 op(callGroup,'Return','back',['result'],
  'Aktiválja az opcionális result utasítást, majd jelzi a visszatérést. A fordító egy Set utasítással írja a függvény value élét. Közvetlen kifejezés is beköthető.',
  'Activates the optional result and signals a return. The compiler uses Set to write the value edge of the function. You can also connect an expression directly.','return result');
 for(const [k,icon,hu,en] of [
  ['Parameters','sliders','A Call argumentumai. A kulcs a paraméter neve, a cél egy aktiválandó kifejezés.','Call arguments. Each key names a parameter and points to an expression to activate.'],
  ['Index','layers','Kulcsokhoz rendelt sejtek. A keret input indexe már kiértékelt értékeket tárol.','A set of keyed cells. The input index of a frame holds evaluated values.'],
  ['StackFrame','box','Egyetlen hívás metódusát, bemeneteit és saját lokális változóit tartalmazza.','Holds the method, input index and local variables for one invocation.'],
  ['ListNode','link','A value a keretre, a previous az előző, a next a következő veremelemre mutat. Az alsó őrszemnek nincs value éle.','The value edge points to a frame. The previous and next edges link the stack. The bottom sentinel has no value edge.']
 ])define(callGroup,k,k,icon,'purple',L(hu,en));
 define(data,'String',L('Szöveg','String'),'code','green',L('Szöveges érték. A Call a self típusán is kereshet ilyen nevű metódust.','Text value. Call can look up this method name on the type of self.'));
 define(data,'Class',L('Saját típus','Custom type'),'layers','slate',L('A methods indexben szöveges kulcsokhoz rendelhetsz függvényeket. A New létrehozza e típus egy példányát.','Use the methods index to map string keys to functions. New creates an instance of this type.'));
 op(control,'If','network',['condition','then','else'],'Csak a kiválasztott ágat aktiválja. Az else elhagyható.','Activates only the selected branch. The else branch is optional.','if (condition.value) then else …');
 op(control,'While','reset',['condition','statement'],'Minden ismétlés előtt kiértékeli a feltételt.','Checks the condition before each iteration.','while (condition.value) statement');
 op(control,'Do','reset',['statement','condition'],'Először végrehajtja a törzset, utána vizsgálja a feltételt.','Runs the body once before checking the condition.','do statement while (condition.value)');
 op(control,'Block','layers',['input'],'Az input él indítja a blokkot. Az Activate sejtek next élei adják a sorrendet.','The input edge starts the block. The next edges of Activate cells define the order.','input → next → …');
 op(control,'Activate','step',['input','next','parent'],'Aktiválja az input sejtet, majd a next elemet. Visszatérés, break vagy continue esetén visszaadja a vezérlést a szülőnek.','Activates input, then follows next. A return, break or continue transfers control back to the parent.','input() → next / parent');
 op(alloc,'New','blank',['objectType'],'Új, önálló sejtet hoz létre. A típust az objectType.value adja meg.','Creates a fresh cell of the type specified by objectType.value.','value = new objectType.value');
 op(alloc,'Delete','trash',['input'],'Törli az input.value célját és a rá mutató éleket. A rendszersejtek védettek.','Deletes the input.value target and clears references to it. System cells are protected.','delete input.value');
 op(logic,'Not','neq',['input'],'Megfordítja a logikai értéket.','Negates the input.','value = !input.value');
 op(logic,'And','same',lr,'Hamis bal oldal esetén a jobb oldalt kihagyja.','Skips the right input when the left input is false.','value = lhs.value && rhs.value');
 op(logic,'Or','plus',lr,'Mindkét oldalt aktiválja, akkor is, ha a bal oldal igaz.','Activates both sides even when the left input is true.','value = lhs.value || rhs.value');
 for(const [k,sign,hu,en] of [
  ['Equal','==','Az értékeket hasonlítja össze. Objektumoknál a típust és a tagok céljait nézi.','Compares values. For objects it compares the type and member references.'],
  ['NotEqual','!=','Az Equal eredményének ellentettjét adja.','Returns the inverse of Equal.'],
  ['LessThan','<','Kisebb-e a bal oldali szám a jobb oldalinál?','Is the left number smaller than the right number?'],
  ['LessThanOrEqual','<=','A bal oldal kisebb vagy egyenlő a jobb oldallal?','Is the left number less than or equal to the right number?'],
  ['GreaterThan','>','Nagyobb-e a bal oldali szám a jobb oldalinál?','Is the left number greater than the right number?'],
  ['GreaterThanOrEqual','>=','A bal oldal nagyobb vagy egyenlő a jobb oldallal?','Is the left number greater than or equal to the right number?']
 ])op(logic,k,k==='NotEqual'?'neq':'same',lr,hu,en,'value = lhs.value '+sign+' rhs.value');
 Object.assign(demos,{
  recursion:['RecursiveCall · factorial(5)','Call',L('Kövesd a faktoriális számítását 5-től 0-ig, majd a visszatéréseket 120-ig.','Follow factorial from 5 down to 0 and the returns back to 120.'),745],
  call:[L('Call – függvényhívás','Call – Function call'),'Function',L('A twice függvény a veremből olvassa a 7-et, majd 14-et ad vissza.','The twice function reads 7 from its stack frame and returns 14.')],
  loop:[L('While – számláló','While – Counter'),'While',L('A blokk 0-tól 3-ig növeli a számlálót.','A block increments a counter from 0 to 3.')],
  memory:[L('New és Delete','New and Delete'),'New',L('Egy blokk létrehoz, majd töröl egy objektumot.','A block allocates an object and then deletes it.')]
 });
 define(data,'StdIndex','std::Index','layers','teal',L('A StdLib Index objektuma. A bejegyzéseket az insert metódus hozza létre a típusleírással együtt.','A StdLib Index. The insert method creates each entry and its type metadata.'));
 const first=demos.get,blank=demos.blank;
 demos={get:first,recursion:demos.recursion,call:demos.call,...demos};
 delete demos.blank;demos.blank=blank;
}
const fixedSlots={ListNode:['value','previous','next'],StackFrame:['method','input','localVars'],Class:['methods'],Var:['value'],ConstVar:['value']};
const slotsFor=n=>fixedSlots[n.kind]||kinds[n.kind].args;
const fields=n=>Object.keys(n.links).filter(k=>k!==K.__type__);
const acceptsValue=(n,key)=>n.kind==='Parameters'||active(n)&&(
 ['Get','Set','Has','Erase','Missing'].includes(n.kind)&&kinds[n.kind].args.some(s=>K[s]===key)||
 kinds[n.kind].args===lr&&[K.lhs,K.rhs].includes(key)||
 [K.method,K.objectType,K.condition,K.result].includes(key)||
 ['Delete','Not'].includes(n.kind)&&key===K.input);

localizeCatalog();
// Only built-in names are localized. Names typed by a user or imported from JSON stay untouched.
function nodeLabel(n){
 if(n.live)return n.label;
 if(n.sampleNames)return L(...n.sampleNames);
 if(n.sys&&n.kind==='Type')return kinds[n.typeKey].type;
 return n.label;
}
const title=n=>n?(nodeLabel(n)||n.id):'∅', typeName=n=>n.live?n.liveType:n.links[K.__type__]!==T[n.kind]&&g.nodes[n.links[K.__type__]]?title(g.nodes[n.links[K.__type__]]):kinds[n.kind].type, active=n=>kinds[n.kind].args.length>0;
const int32=x=>Number.isInteger(x)&&x>=-2147483648&&x<=2147483647;
const fail=msg=>{throw Error(msg)};
const cap=s=>s[0].toUpperCase()+s.slice(1);
const hex=i=>'0x'+i.toString(16).toUpperCase().padStart(4,'0');
const keyNames=['__type__','cell','key','value','lhs','rhs','state','previous','input','next','parent','status','process','return','break','continue','condition','statement','then','else','result','op','stack','method','parameters','parentFunction','localVars','self','objectType','methods','ops','lastOp','currentParam','hasMember','removeMember'];
const K=Object.fromEntries(keyNames.map((s,i)=>[s,hex(i<8?16+i*8:2048+i*8)]));
const T=Object.fromEntries(Object.keys(kinds).map((s,i)=>[s,hex(256+i*8)]));
function graph(){
 const g={nodes:{},next:4096,example:'blank',start:null};
 function system(id,label,kind){g.nodes[id]={id,label,kind,sys:true,x:0,y:0,links:{[K.__type__]:T[kind]}}}
 for(const s of keyNames)system(K[s],s,'System');
 for(const k in T){system(T[k],kinds[k].type,'Type');g.nodes[T[k]].typeKey=k}
 return g;
}
const users=g=>Object.values(g.nodes).filter(n=>!n.sys&&!n.temp);
function make(g,kind,x,y,label,num){
 const id=hex(g.next);g.next+=16;
 const base={Object:L('objektum','object'),Key:L('kulcs','key'),Var:L('változó','variable'),ConstVar:L('konstans','constant')}[kind]||kind[0].toLowerCase()+kind.slice(1);
 if(label===undefined){
  let j=1;while(users(g).some(n=>nodeLabel(n)===base+j))j++;
  label=base+j;
 }
 if(kind==='Number'||kind==='Bool')label=String(num??(kind==='Number'?0:false));
 const n={id,kind,label,x,y,links:{[K.__type__]:T[kind]}};
 if(kind==='Number'||kind==='Bool')n.num=num??(kind==='Number'?0:false);
 g.nodes[id]=n;g.start??=id;return n;
}
function slot(n,s,t){n.links[K[s]]=t.id}
function target(g,n,s){return g.nodes[n.links[K[s]]]}
function pooled(g,val,source){
 const kind=typeof val==='boolean'?'Bool':'Number';
 const prior=users(g).find(n=>!n.allocated&&n.kind===kind&&n.num===val);
 if(prior)return prior;
 const p=g.example==='nested'&&source.id===g.start?space(g,source.x,source.y+144):
         g.portrait&&g.example==='add'?space(g,153,465):space(g,source.x+546,source.y);
 return make(g,kind,p.x,p.y,'',val);
}
function space(g,x,y){
 const all=users(g);
 for(let d=0;d<200;d++){
  for(let i=-d;i<=d;i++)for(let j of (Math.abs(i)===d?Array.from({length:2*d+1},(_,k)=>k-d):[-d,d])){
   const pos={x:x+j*273,y:y+i*150};
   if(!all.some(n=>Math.abs(n.x-pos.x)<212&&Math.abs(n.y-pos.y)<114))return pos;
  }
 }
 return {x,y};
}
function demo(key,portrait=false){
 if(['recursion','call','loop','memory'].includes(key))return programDemo(key);
 const g=graph();g.example=key;
 function add(k,x,y,l,v){
  if(!Array.isArray(l))return make(g,k,x,y,l,v);
  const n=make(g,k,x,y,L(...l),v);
  n.sampleNames=l;
  return n;
 }
 function ref(x,y,l,n,k='ConstVar'){const r=add(k,x,y,l);slot(r,'value',n);return r}
 function binary(n,l,r){slot(n,'lhs',l);slot(n,'rhs',r)}
 if(key==='blank')return g;
 if(key==='add'){
  const n=add('Add',0,144,'add10');
  binary(n,ref(273,0,['bal','left'],add('Number',546,0,'',42)),ref(273,288,['jobb','right'],add('Number',546,288,'',10)));
 }else if(key==='same'){
  const eq=add('Same',0,0,'sameOpEq'),ne=add('Same',0,288,'sameOpNe');
  const a=ref(273,0,'testValue1',add('Object',546,0,'std.Char'));
  const b=ref(273,288,'testValue2',add('Object',546,288,'arc.Color'));
  binary(eq,a,a);binary(ne,a,b);g.second=ne.id;
 }else{
  const assign=key==='set'||key==='write',write=key==='write',nested=key==='nested';
  const n=add(assign?'Set':'Get',0,144,assign?'set1':'get1');
  const obj=add(write?'Var':'Object',546,0,write?['változó1','variable1']:['csúcs1','object1']);
  const k=write?g.nodes[K.value]:add('Key',546,assign?144:288,['érték','amount']);
  if(write){k.x=546;k.y=144}
  const num=add('Number',assign?819:546,assign?0:144,'',1);
  obj.links[k.id]=num.id;
  slot(n,'cell',ref(273,0,write?['változóRef','varRef']:'objRef',obj));
  slot(n,'key',ref(273,assign?144:288,['kulcsRef','keyRef'],k));
  if(assign)slot(n,'value',ref(273,288,['újÉrték','newValue'],add('Number',819,288,'',5)));
  if(nested){
   const sum=add('Add',-273,288,'add1');g.start=sum.id;
   binary(sum,n,ref(0,432,['változó1','variable1'],add('Number',273,432,'',10),'Var'));
  }
 }
 if(portrait&&['get','add'].includes(key)){
  g.portrait=true;
  const n=g.nodes[g.start];
  n.x=153;n.y=0;
  kinds[n.kind].args.forEach((s,i)=>{
   const operand=target(g,n,s),value=target(g,operand,'value');
   operand.x=value.x=i*306;
   operand.y=155;value.y=310;
  });
  if(key==='get'){
   const num=users(g).find(t=>t.kind==='Number');
   num.x=153;num.y=465;
  }
 }
 return g;
}
// One call to advance corresponds to one iteration of OpActivator::activate.
function near(g,n,kind,label,dx=275,dy=0,num){
 const p=space(g,n.x+dx,n.y+dy);
 return make(g,kind,p.x,p.y,label,num);
}
function refCell(g,n,t,label){
 const v=near(g,n,'ConstVar',label);slot(v,'value',t);return v;
}
function makeStack(g,fn,inputs={}){
 const index=near(g,fn,'Index','inputs',0,450);
 Object.assign(index.links,inputs);
 const frame=near(g,fn,'StackFrame','frame₀',0,300);
 const node=near(g,fn,'ListNode','stack₀',0,150);
 const sentinel=near(g,node,'ListNode','bottom',-275,0);
 slot(sentinel,'next',node);slot(node,'previous',sentinel);slot(node,'value',frame);
 slot(frame,'method',fn);slot(frame,'input',index);slot(fn,'stack',node);
 ensureLocals(g,fn,frame,(k,name)=>near(g,frame,k,name));
 return {node,frame,index,sentinel};
}
function ensureLocals(g,fn,frame,allocate){
 const spec=target(g,fn,'localVars');
 if(!spec)return;
 let index=target(g,frame,'localVars');
 if(!index){index=allocate('Index','locals');slot(frame,'localVars',index)}
 for(const k of fields(spec))if(!index.links[k]){
  const v=allocate('Var',title(g.nodes[k]));index.links[k]=v.id;
 }
}
function stackInput(g,fn,key,locals=false){
 // Expand the same stack access path as Compiler::compile for ast::Parameter.
 let arg=refCell(g,fn,fn,'fnRef'),out;
 const ids=[K.stack,K.value,locals?K.localVars:K.input,key];
 for(const [i,id] of ids.entries()){
  const label=i===3?(locals?'local':'arg')+'('+title(g.nodes[id])+')':['getStack','getFrame',locals?'getLocals':'getInputs'][i];
  out=near(g,arg,'Get',label);slot(out,'cell',arg);
  slot(out,'key',refCell(g,out,g.nodes[id],title(g.nodes[id])+'Ref'));
  arg=out;
 }
 return out;
}
function addStatement(g,block,stmt){
 let parent=block,key='input',next=target(g,block,key);
 const seen=new Set();
 while(next){
  if(seen.has(next.id))fail(L('A next lánc körkörös.','The next chain is cyclic.'));
  seen.add(next.id);
  if(next.kind!=='Activate'){
   const wrap=near(g,parent,'Activate');slot(wrap,'input',next);slot(wrap,'parent',block);
   slot(parent,key,wrap);parent=wrap;key='next';break;
  }
  parent=next;key='next';next=target(g,parent,key);
 }
 const chain=near(g,parent,'Activate');slot(chain,'parent',block);slot(chain,'input',stmt);slot(parent,key,chain);
 return chain;
}
function discard(g,ids){
 const dead=new Set(ids);
 for(const id of dead)delete g.nodes[id];
 for(const node of Object.values(g.nodes)){
  for(const [key,dest] of Object.entries(node.links)){
   if(dead.has(key)||dead.has(dest)){
    if(key===K.__type__)node.links[key]=T[node.kind];
    else delete node.links[key];
   }
  }
 }
}
function ensure(x,d){if(!x)fail(d());return x}
function framesIn(g,r,selected){
 let fn=r?.fn&&g.nodes[r.fn]||g.nodes[selected];
 if(fn?.kind==='Call')fn=target(g,fn,'parentFunction');
 if(fn?.kind!=='Function')fn=g.nodes[g.start];
 if(fn?.kind!=='Function')fn=users(g).find(n=>n.kind==='Function'&&n.links[K.stack]);
 const list=[],seen=new Set();
 let node=fn&&target(g,fn,'stack');
 while(node&&!seen.has(node.id)){
  seen.add(node.id);
  const frame=target(g,node,'value');
  if(!frame||frame.kind!=='StackFrame')break;
  list.push({node,frame,fn:target(g,frame,'method'),inputs:target(g,frame,'input'),locals:target(g,frame,'localVars'),saved:r?.calls.find(c=>c.frame===frame.id)});
  node=target(g,node,'previous');
 }
 return list;
}
function programDemo(id){
 const g=graph();g.example=id;
 const cell=(kind,label,x,y,val)=>make(g,kind,x*300,y*165,label,val);
 const num=(v,x,y)=>cell('Number','',x,y,v);
 function feed(n,args){for(const [k,v] of Object.entries(args))slot(n,k,v);return n}
 const ref=(label,t,x,y)=>feed(cell('ConstVar',label,x,y),{value:t});
 if(id==='loop'){
  const loop=cell('While','while1',0,1),block=cell('Block','body',1,2),node=cell('Activate','step',2,2);
  const i=cell('Var','i',2,0),test=cell('LessThan','i < 3',1,0),inc=cell('Add','i + 1',4,1),set=cell('Set','update',3,2);
  slot(i,'value',num(0,3,0));feed(test,{lhs:i,rhs:ref('limit',num(3,3,-1),2,-1)});
  feed(inc,{lhs:i,rhs:ref('one',num(1,6,1),5,1)});
  feed(set,{cell:ref('iRef',i,4,2),key:ref('valueKey',g.nodes[K.value],4,3),value:inc});
  feed(node,{input:set,parent:block});slot(block,'input',node);
  feed(loop,{condition:test,statement:block});return g;
 }
 if(id==='memory'){
  const block=cell('Block','block1',0,0),a=cell('Activate','allocate',1,0),b=cell('Activate','free',2,0);
  const create=cell('New','new1',2,1),del=cell('Delete','delete1',2,2);
  const save=cell('Set','store',1,1),v=cell('Var','temp',1,2);
  slot(create,'objectType',ref('objectType',g.nodes[T.Object],3,1));
  feed(save,{cell:ref('ref',v,0,2),key:ref('valueKey',g.nodes[K.value],0,1),value:create});
  slot(del,'input',v);slot(block,'input',a);
  feed(a,{parent:block,input:save,next:b});feed(b,{parent:block,input:del});return g;
 }
 const recur=id==='recursion';
 const root=recur?null:cell('Call','call1',0,0);
 const fn=cell('Function',recur?'factorial':'twice',0,1);
 const input=num(recur?5:7,0,3);
 const arg=stackInput(g,fn,K.input);
 g.argument=input.id;g.entryFn=fn.id;
 function result(value,label,x,y){
  const n=cell('Return',label,x,y),setter=near(g,n,'Set','writeResult');
  feed(setter,{cell:refCell(g,setter,fn,'fn'),key:refCell(g,setter,g.nodes[K.value],'valueKey'),value});
  slot(n,'result',setter);return n;
 }
 if(!recur){
  const p=cell('Parameters','arguments',1,0),body=feed(cell('Add','x + x',2,1),{lhs:arg,rhs:arg});
  slot(fn,'op',result(body,'return',1,1));
  slot(p,'input',ref('seven',input,1,3));
  feed(root,{method:ref('twiceRef',fn,0,-1),parameters:p});
  g.focus=[root,fn,p,arg,body,target(g,fn,'op'),input,target(g,p,'input'),target(g,root,'method')].map(n=>n.id);
  g.plan=[[root,0,1],[target(g,root,'method'),0,0],[fn,1,0],[target(g,fn,'op'),2,0],[body,3,0],[arg,3,1],[p,1,2],[target(g,p,'input'),2,2],[input,3,2]].map(([n,x,y])=>[n.id,x,y]);
  g.paths=[[target(g,fn,'op').id,K.result,body.id]];
 }else{
  // TestLib.cc: input >= 1 ? input * self.factorial(input - 1) : 1
  const cls=cell('Class','TestStruct',-1,2),obj=cell('Object','testNumber',-1,3);
  const name=cell('String','factorial',-1,4),methods=cell('Index','methods',-1,5);
  obj.links[K.__type__]=cls.id;slot(cls,'methods',methods);methods.links[name.id]=fn.id;
  const stack=makeStack(g,fn,{[K.input]:input.id,[K.self]:obj.id});
  const selfRead=stackInput(g,fn,K.self);
  const one=ref('one',num(1,6,0),5,0);
  const cond=feed(cell('GreaterThanOrEqual','n ≥ 1',1,0),{lhs:arg,rhs:one});
  const dec=feed(cell('Subtract','n − 1',5,2),{lhs:arg,rhs:one});
  const params=feed(cell('Parameters','arguments',4,2),{self:selfRead,input:dec});
  const call=feed(cell('Call','factorial',3,2),{method:ref('name',name,3,3),parameters:params,parentFunction:fn});
  const mult=feed(cell('Multiply','n × f(n−1)',2,2),{lhs:arg,rhs:call});
  const yes=result(mult,'return ×',2,1),no=result(one,'return 1',2,0);
  const branch=feed(cell('If','if',1,1),{condition:cond,then:yes,else:no});slot(fn,'op',branch);
  // A compact projection is only a view. Every Get and Set still runs.
  g.plan=[[fn,0,1],[branch,1,1],[cond,1,0],[yes,2,1],[no,1,2],[mult,3,1],[call,3,2],[arg,3,0],[dec,2,2],[stack.node,0,2],[one,0,0]];
  g.focus=g.plan.map(([n])=>n.id);
  g.plan=g.plan.map(([n,x,y])=>[n.id,x,y]);
  g.paths=[[yes.id,K.result,mult.id],[call.id,K.parameters,dec.id]];
  g.recurCall=call.id;
 }
 // Separate the underlying cells into a grid so all are editable in the full view.
 const all=users(g),cols=Math.ceil(Math.sqrt(all.length*1.25));
 all.forEach((n,i)=>{n.x=(i%cols)*292;n.y=Math.floor(i/cols)*168});
 g.compact=true;
 return g;
}
function assignInput(g,v){
 const fn=g.nodes[g.entryFn],root=fn&&target(g,fn,'stack'),frame=root&&target(g,root,'value'),idx=frame&&target(g,frame,'input');
 if(!idx)return false;
 const n=pooled(g,v,fn);idx.links[K.input]=n.id;g.argument=n.id;return true;
}
const $=id=>document.getElementById(id), q=sel=>document.querySelector(sel);
const esc=s=>String(s??'').replace(/[<>&"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const paths={
 fast:'M3 5l9 7-9 7zM12 5l9 7-9 7z',
 maximize:'M9 10 3 4m0 6V4h6m6 10 6 6m0-6v6h-6M15 10l6-6m-6 0h6v6M9 14l-6 6m6 0H3v-6',
 shrink:'M3 4l6 6M3 10h6V4m12 16-6-6m6 0h-6v6M21 4l-6 6m0-6v6h6M3 20l6-6m0 6v-6H3',
 book:'M12 6C9 4 5 4 2 5v14c3-1 7-1 10 1 3-2 7-2 10-1V5c-3-1-7-1-10 1v14',
 chevron:'M6 9l6 6 6-6',reset:'M3 11a9 9 0 1 1 2 7M3 4v7h7',
 step:'M5 5l10 7-10 7zM19 5v14',play:'M6 4.7Q6 3.2 7.5 4l12 7q1.5 1 0 2l-12 7Q6 21 6 19z',
 pause:'M7 5h3v14H7zM14 5h3v14h-3z',help:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M9 9a3 3 0 1 1 5 2.2Q12 12 12 14M12 17v.1',
 more:'M12 5h.01M12 12h.01M12 19h.01',close:'M6 6l12 12M18 6 6 18',search:'M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0M15 15l6 6',
 blank:'M13 21H6q-2 0-2-2V5q0-2 2-2h7l6 6v3m-6-9v6h6M18 14v8m-4-4h8',plus:'M5 12h14M12 5v14',minus:'M5 12h14',
 sliders:'M3 6h4m4 0h10M3 18h10m4 0h4M7 3h4v6H7zM13 15h4v6h-4z',
 pointer:'M4 3l16 8-7 1.8 5 6-2.8 2.2-5-6.2L7 21z',
 hand:'M8 11V5a1.7 1.7 0 1 1 3.4 0v5-7a1.7 1.7 0 0 1 3.4 0v7-5a1.7 1.7 0 0 1 3.4 0v6-3a1.6 1.6 0 1 1 3.2 0v6a8 8 0 0 1-14.6 4.5l-4.1-6Q2 10 4 10q1 0 4 4z',
 undo:'M9 5l-6 6 6 6M3 11h12a6 6 0 0 1 6 6v2',redo:'M15 5l6 6-6 6m6-6H9a6 6 0 0 0-6 6v2',
 layers:'M2 7l10-5 10 5-10 5zM2 12l10 5 10-5M2 17l10 5 10-5',
 fit:'M3 9V4h5M16 4h5v5M3 15v5h5m8 0h5v-5',
 network:'M9 2h6v6H9zM2 16h6v6H2zM16 16h6v6h-6zM12 8v4M5 16v-4h14v4',
 pulse:'M2 12h5l3-9 4 18 3-9h5',code:'M7 6l-6 6 6 6M17 6l6 6-6 6M14 4l-4 16',
 back:'M19 5 9 12l10 7zM5 5v14',trash:'M3 6h18M10 10v7m4-7v7M5 6l1 14q0 1 2 1h8q2 0 2-1l1-14M9 6V3h6v3',
 hash:'M10 3 6 21M18 3l-4 18M4 9h17M3 15h17',
 box:'M12 2 3 7v10l9 5 9-5V7zM3 7l9 5 9-5m-9 5v10M7.5 4.5l9 5',
 key:'M21 8a6 6 0 0 1-8 5.7L10 17H7v3H3v-4l6.3-6.3A6 6 0 1 1 21 8M16 7h.15',
 var:'M8 4H6Q4 4 4 7v2q0 3-2 3 2 0 2 3v2q0 3 2 3h2M16 4h2q2 0 2 3v2q0 3 2 3-2 0-2 3v2q0 3-2 3h-2M9 9l6 6M15 9l-6 6',
 lock:'M6 10h12q2 0 2 2v7q0 2-2 2H6q-2 0-2-2v-7q0-2 2-2zM7 10V7a5 5 0 1 1 10 0v3M12 14v3',
 get:'M10 4H5q-2 0-2 2v12q0 2 2 2h5M21 12H8m5-5-5 5 5 5',
 set:'M14 4h5q2 0 2 2v12q0 2-2 2h-5M3 12h13m-5-5 5 5-5 5',
 same:'M5 9h14M5 15h14',neq:'M5 9h14M5 15h14M17 4 7 20',divide:'M5 12h14M12 6v.3m0 11.4v.3',
 check:'M4 12l5 5L20 6',bool:'M8 6h8a6 6 0 0 1 0 12H8A6 6 0 1 1 8 6M18 12a2 2 0 1 1-4 0 2 2 0 1 1 4 0',
 bulb:'M9 17c0-4-4-4-4-9a7 7 0 1 1 14 0c0 5-4 5-4 9zM10 21h4',
 external:'M14 4h6v6M20 4 10 14M10 5H5q-2 0-2 2v12q0 2 2 2h12q2 0 2-2v-5',
 edit:'M4 16 17 3q1-1 2 0l2 2q1 1 0 2L8 20l-5 1zM14 6l4 4',
 save:'M12 3v12m-5-5 5 5 5-5M3 15v5h18v-5',load:'M12 15V3m-5 5 5-5 5 5M3 15v5h18v-5',
 arrow:'M4 12h16m-6-6 6 6-6 6',link:'M9 15l6-6M11 6l2-2a5 5 0 1 1 7 7l-2 2M6 11l-2 2a5 5 0 1 0 7 7l2-2'
};
function icon(i,size=18,x=0,y=0){
 return '<svg class="svg" aria-hidden="true" x="'+x+'" y="'+y+'" width="'+size+'" height="'+size+'" viewBox="0 0 24 24" fill="'+(['pause','play'].includes(i)?'currentColor':'none')+'" stroke="currentColor" stroke-width="'+(i==='more'?3.5:1.85)+'" stroke-linecap="round" stroke-linejoin="round"><path d="'+paths[i]+'"/></svg>';
}
document.querySelectorAll('i[data-i]').forEach(i=>i.outerHTML=icon(i.dataset.i));
const tone=k=>colors[kinds[k].color];
function badge(k){const [c,t]=tone(k);return '<span class="badge" style="--accent:'+c+';--tint:'+t+'">'+icon(kinds[k].icon,18)+'</span>'}
const graphEl=$('graph'), board=$('board'), world=$('world'), dlg=$('dialog');
const portrait=()=>board.clientWidth<535&&board.clientHeight>board.clientWidth;
const initialExample=({'#RecursiveCall':'recursion','#Call':'call'})[location.hash]||'get';
let g=demo(initialExample,portrait()),selected=g.start, types=false, mode='cursor',camera={x:0,y:0,s:1},autoFit=true;
let runtime=null,logs=[],before=null,timer=null,speed=1,undoList=[],redoList=[],drag=null,wire=null,toastTimer,tab='log';
const displayed=id=>g.nodes[id]||session?.pins?.get(id)|| (runtime?.cursor?.id===id?runtime?.cursor:null);
const current=()=>displayed(selected),last=()=>logs[logs.length-1],pending=()=>runtime&&!runtime.done,copy=o=>structuredClone(o);
const W=178,H=78;
function overview(){
 const fn=g.nodes[g.entryFn],head=fn&&target(g,fn,'stack');
 const nodes=g.plan.filter(([id])=>g.nodes[id]).map(([id,x,y])=>{
  const n=g.nodes[id];
  return {...(n.kind==='ListNode'&&head?head:n),x:x*309,y:y*163};
 });
 const byId=Object.fromEntries(nodes.map(n=>[n.id,n])),links=[];
 for(const a of nodes){
  for(const [key,id] of Object.entries(a.links)){
   if([K.value,K.parentFunction,K.parent,K.status,K.__type__].includes(key)&&!(a.kind==='ConstVar'&&key===K.value))continue;
   if(g.example==='recursion'&&a.kind==='Subtract')continue;
   const b=byId[id];
   if(b)links.push({a,b,key});
  }
 }
 for(const [id,key,dest] of g.paths)if(byId[id]&&byId[dest])links.push({a:byId[id],b:byId[dest],key,summary:true});
 return {nodes,links};
}
function visible(){
 const scene=editorScene();
 if(stackView)return scene;
 if(runtime?.cursor&&g.compact&&!types)scene.nodes.push(runtime.cursor);
 return withPins(scene)
}
function editorScene(){
 if(stackView){
  const scene=stackGraph();
  if(scene)return scene;
  stackView=false;
 }
 if(g.compact&&!types)return overview();
 const nodes=users(g),set=new Set(nodes.map(n=>n.id));
 const links=[];
 for(const n of [...nodes]){
  for(const [key,dest] of Object.entries(n.links)){
   if(key===K.__type__&&!types||key===K.status||!g.nodes[dest]||g.nodes[dest].temp)continue;
   if(!set.has(dest)){nodes.push(g.nodes[dest]);set.add(dest)}
   links.push({a:n,b:g.nodes[dest],key});
  }
 }
 const obstacles=nodes.filter(n=>!n.sys||n.placed);
 for(const n of nodes.filter(n=>n.sys&&!n.placed)){
  const from=links.filter(l=>l.b===n).map(l=>l.a);
  const a=from[0];
  const options=[];
  const dir=a.x>=273?1:-1;
  for(let i=1;i<=nodes.length;i++){
   options.push([a.x+dir*280*i,a.y],[a.x,a.y+(a.y<144?-1:1)*i*154],[a.x-dir*280*i,a.y],[a.x,a.y+(a.y<144?1:-1)*i*154]);
  }
  if(g.example==='write'&&n.id===K.value)options.unshift([546,144]);
  const [x,y]=options.find(([x,y])=>!obstacles.some(o=>Math.abs(o.x-x)<226&&Math.abs(o.y-y)<118))||[a.x,a.y-155];
  Object.assign(n,{x,y,placed:true});obstacles.push(n);
 }
 links.sort((l,r)=>(r.key===K.__type__)-(l.key===K.__type__));
 return {nodes,links};
}
function transform(){
 const {x,y,s}=camera;
 world.setAttribute('transform','translate('+x+' '+y+') scale('+s+')');
 $('percent').textContent=Math.round(100*s)+'%';
 board.style.backgroundPosition=x+'px '+y+'px';
}
function fit(){
 const {nodes}=visible(),w=board.clientWidth,h=board.clientHeight,small=w<530;
 const x=nodes.map(n=>n.x),y=nodes.map(n=>n.y);
 const left=Math.min(...x),right=Math.max(...x)+W,top=Math.min(...y),bottom=Math.max(...y)+H;
 const s=nodes.length?Math.max(.06,Math.min(maximized?2:1.55,(w-(small?30:72))/(right-left),Math.max(h*.58,h-(small?116:155))/(bottom-top))):1;
 camera={x:nodes.length?w/2-(right+left)*s/2:0,y:nodes.length?h/2-(bottom+top)*s/2:0,s};
 autoFit=true;transform();
}
function zoom(s,x=board.clientWidth/2,y=board.clientHeight/2){
 s=Math.min(3,Math.max(.06,s));autoFit=false;
 camera={x:x+(camera.x-x)*s/camera.s,y:y+(camera.y-y)*s/camera.s,s};transform();
}
function local(e){
 const r=graphEl.getBoundingClientRect();
 return {x:(e.clientX-r.left-camera.x)/camera.s,y:(e.clientY-r.top-camera.y)/camera.s};
}
function curve(a,b,index,count,nodes){
 let x=a.x+W/2,y=a.y+H/2,u=b.x+W/2,v=b.y+H/2;
 const dx=u-x,dy=v-y,sep=(index-(count-1)/2)*Math.min(25,60/count),bend=sep*2.9;
 let m,f,p,h;
 if(a===b){
  x+=W/2;u+=W/2;y-=16;v+=16;m=p=x+100+index*50;f=y-35;h=v+35;
 }else if(Math.abs(dy)<30&&nodes.some(t=>t!==a&&t!==b&&Math.abs(t.y-a.y)<55&&(t.x-a.x)*(t.x-b.x)<0)){
  const dir=a.y>215?1:-1;
  y+=dir*H/2;v+=dir*H/2;x+=sep;u+=sep;
  m=x;f=y+dir*60;p=u;h=v+dir*60;
 }else if(Math.abs(dx)<40&&nodes.some(t=>t!==a&&t!==b&&Math.abs(t.x-a.x)<110&&(t.y-a.y)*(t.y-b.y)<0)){
  const dir=a.x>270?1:-1;
  x+=dir*W/2;u+=dir*W/2;y+=sep;v+=sep;
  m=x+dir*95;f=y;p=u+dir*95;h=v;
 }else if(Math.abs(dx)<W+6&&Math.abs(dy)>H){
  const direction=Math.sign(dy),length=Math.max(30,(Math.abs(dy)-H)*.51);
  y+=direction*H/2;v-=direction*H/2;
  x+=sep;u+=sep;m=x+bend;f=y+direction*length;p=u+bend;h=v-direction*length;
 }else{
  const side=Math.sign(dx)||1,offset=Math.max(45,Math.abs(dx)-W);
  x+=side*W/2;u-=side*W/2;
  const shift=Math.abs(dy)>85?Math.sign(dy)*12:0;
  y+=sep+shift;v+=sep-shift;
  m=x+side*offset*.51;f=y+bend;p=u-side*offset*.51;h=v+bend;
 }
 const angle=Math.atan2(v-h,u-p),endX=u-7*Math.cos(angle),endY=v-7*Math.sin(angle);
 return {d:'M'+x+' '+y+'C'+m+' '+f+' '+p+' '+h+' '+endX+' '+endY,
  x,y,u,v,tx:(x+3*m+3*p+u)/8,ty:(y+3*f+3*h+v)/8,angle:angle*180/Math.PI};
}
function short(s,len){return s.length>len?s.slice(0,len-1)+'…':s}
function card(n,ports){
 const [c,t]=tone(n.kind),sel=n.id===selected,live=pending()&&(runtime.current===n.id||runtime.cursor?.id===n.id);
 const edit=last()?.changed?.[0]===n.id,name=title(n),sub=n.kind==='Type'?L('Típus','Type'):typeName(n);
 const port=(x,y)=>'<g class="port" transform="translate('+x+' '+y+')"><circle class="socket" r="11" fill="transparent"/><circle class="dot" r="5.6" fill="'+c+'" stroke="white" stroke-width="2"/></g>';
 return '<g data-n="'+n.id+'" role="button" aria-label="'+esc(name+' · '+sub)+'" tabindex="0" transform="translate('+n.x+' '+n.y+')" class="node'+(sel?' selected':'')+(live?' live':'')+(edit?' edited':'')+'" style="--c:'+c+';color:'+c+'"><title>'+esc(name+' · '+sub+' · '+n.id)+'</title>'+
 ((sel||live||edit)?'<rect class="halo" x="-6" y="-6" width="190" height="90" rx="20" style="fill:'+(edit?'#079669':live?'#255df5':c)+'"/>':'')+
 '<rect class="card" width="178" height="78" rx="14"/><rect x="14" y="19" width="40" height="40" rx="11" fill="'+t+'"/>'+icon(kinds[n.kind].icon,23,22.5,27.5)+
 '<text x="66" y="35" font-size="'+(name.length>9?15:18)+'" font-weight="650" fill="#192740" letter-spacing="-.45">'+esc(short(name,12))+'</text>'+
 (sub.length>13&&sub.startsWith('op::')&&sub.includes('Or')?'<text x="66" y="51" font-family="var(--mono)" font-size="12.2" fill="#697992">'+esc(sub.slice(0,sub.lastIndexOf('Or')))+'<tspan x="66" dy="14">'+esc(sub.slice(sub.lastIndexOf('Or')))+'</tspan></text>':
 '<text x="66" y="56" font-family="var(--mono)" font-size="'+(sub.length>10?13.1:14)+'" fill="#697992">'+esc(short(sub,13))+'</text>')+
 (n.sys||liveView?'':ports.length?ports.map(p=>port(p.x-n.x,p.y-n.y)).join(''):port(W,H/2))+'</g>';
}
function paint(refit=false){
 const {nodes,links}=visible(),byPair={},ports={},lines=[],labels=[];
 for(const l of links)(byPair[l.a.id+l.b.id]??=[]).push(l);
 for(const l of links){
  const {a,b,key}=l,pair=byPair[a.id+b.id],geo=curve(a,b,pair.indexOf(l),pair.length,nodes);
  const {x,y,u,v,tx,ty,d,angle}=geo,isType=key===K.__type__;
  const eq=z=>z&&z[0]===a.id&&z[1]===key;
  const on=eq(last()?.edge),changed=eq(last()?.changed);
  const c=isType?'#8597b4':changed?'#039963':tone(a.kind)[0];
  const label=short(l.summary&&key===K.parameters?'input':l.pinName||title(g.nodes[key]),16),w=Math.max(44,label.length*8.6+21);
  const desc=esc(title(a)+' — '+(l.pinName||title(g.nodes[key]))+' → '+title(b));
  const dim=nodes.length>24&&!stackView&&a.id!==(runtime?.current||selected)&&b.id!==(runtime?.current||selected)&&!on&&!changed;
  const attr='class="link" style="--c:'+c+(dim?';opacity:.4':'')+'" data-from="'+a.id+'" data-key="'+key+'"';
  const sw=on||changed?3.5:isType?1.7:2.35;
  lines.push('<g '+attr+'><title>'+desc+'</title><path d="'+d+'" stroke="transparent" stroke-width="14" fill="none"/><path class="curve'+(on?' flow':'')+'" d="'+d+'" stroke="'+c+'" fill="none" stroke-width="'+sw+'" '+(isType||l.summary?'stroke-dasharray="5 5"':'')+'/><path d="M0 0L-10 -5.2L-10 5.2Z" fill="'+c+'" transform="translate('+u+' '+v+') rotate('+angle+')"/></g>');
  if(!isType)(ports[a.id]??=[]).push({x,y});
  labels.push('<g '+attr+' tabindex="0" role="button" aria-label="'+desc+'" transform="translate('+tx+' '+ty+')"><title>'+desc+'</title><rect class="tag" x="'+(-w/2)+'" y="-13" width="'+w+'" height="26" rx="8" fill="white" stroke="'+c+'" stroke-opacity=".35" stroke-width="1.2"/><text text-anchor="middle" y="4.8" fill="'+c+'" font-family="var(--mono)" font-weight="600" font-size="14">'+esc(label)+'</text></g>');
 }
 world.innerHTML=lines.join('')+labels.join('')+nodes.map(n=>card(n,ports[n.id]||[])).join('')+'<path id="rubber" stroke="#2862f1" stroke-width="2.4" fill="none" stroke-dasharray="6 5" pointer-events="none"/>';
 if(refit)fit();else transform();
 $('counts').textContent=L(nodes.length+' sejt  ·  '+links.length+' él',nodes.length+(nodes.length===1?' cell':' cells')+'  ·  '+links.length+(links.length===1?' edge':' edges'));
 $('empty').hidden=!!nodes.length;
}
const cpp=@@CPP@@;
const srcBase='https://github.com/hun-nemethpeter/InfoCell/blob/cce837cb42e8efb3437e66df95976c4ff6e45f2f/src/cells/';
function source(file,line,text){
 return '<a class="source" href="'+srcBase+file+'#L'+line+'" target="_blank" rel="noopener">'+esc(text)+icon('external',14)+'</a>';
}
function notify(text){
 $('toast').textContent=text;$('toast').hidden=false;
 clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('toast').hidden=true,3600);
}
function modal(name,body){
 $('toast').hidden=true;
 dlg.innerHTML='<div class="dhead"><h2 id="modalTitle">'+esc(name)+L('</h2><button class="icon" aria-label="Bezárás" id="cancel">','</h2><button class="icon" aria-label="Close" id="cancel">')+icon('close')+'</button></div><div class="scroll">'+body+'</div>';
 dlg.setAttribute('aria-labelledby','modalTitle');$('cancel').onclick=()=>dlg.close();
 if(!dlg.open)dlg.showModal();
 dlg.querySelector('.scroll').scrollTop=0;
}
function confirmAction(head,body,ok,action){
 modal(head,'<p>'+esc(body)+L('</p><div class="actions"><button id="no">Mégse</button><button class="primary" id="yes">','</p><div class="actions"><button id="no">Cancel</button><button class="primary" id="yes">')+esc(ok)+'</button></div>');
 $('no').onclick=()=>dlg.close();$('yes').onclick=()=>{dlg.close();action()};
}
function rail(id){
 for(const i of ['left','right','shade'])$(i).classList.toggle('open',id===i||i==='shade'&&!!id);
}
function library(){
 const filter=$('filter').value.toLowerCase().trim();
 $('library').innerHTML=Object.entries(groups).map(([group,list])=>{
  const items=list.filter(k=>(k+' '+kinds[k].name+' '+kinds[k].type+' '+group).toLowerCase().includes(filter));
  return items.length?'<div class="sub">'+group+'</div>'+items.map(k=>'<button draggable="true" class="part" data-kind="'+k+'" title="'+esc(kinds[k].help)+'">'+badge(k)+kinds[k].name+icon('plus',16)+'</button>').join(''):'';
 }).join('')||L('<p>Nincs ilyen sejttípus.</p>','<p>No matching cell types.</p>');
}
function inspector(){
 const n=current(),box=$('inspector'),pos=box.scrollTop;
 $('remove').disabled=!!liveView||!n||n.sys||!!pending();
 if(n?.live)return inspectPin(n,box);
 if(!n){box.innerHTML=L('<div class="emptymsg">Jelölj ki egy sejtet a gráfon, vagy adj hozzá egyet a sejtkészletből.</div>','<div class="emptymsg">Select a cell on the graph or add one from the cell library.</div>');return}
 const {kind,id}=n,d=kinds[kind],frame=runtime?.frames[id];
 const inputs=displaySlots(n);
 const keys=[...new Set([...inputs.map(s=>K[s]),...Object.keys(n.links).filter(k=>k!==K.__type__)])];
 const locked=liveView||pending()||n.sys?' disabled':'',num=kind==='Number',bool=kind==='Bool';
 const test=g.example==='same'&&g.second&&g.nodes[g.second]&&g.nodes[g.start];
 const rows=keys.map(k=>{
  const key=g.nodes[k],t=g.nodes[n.links[k]],name=title(key),changed=last()?.changed?.[0]===id&&last()?.changed[1]===k;
  return '<div class="linkrow"><button class="key" data-keynode="'+k+'" title="'+esc(L('','Inspect ')+name+' · '+k+L(' megtekintése',''))+'"><span class="bullet" style="--accent:'+tone(kind)[0]+'"></span><span>'+esc(name)+'</span></button><button class="target'+(!t?' na':changed?' res':'')+'" data-slot="'+k+'" title="'+esc(name+' → '+(t?title(t)+' · '+t.id:L('cél kiválasztása','choose target')))+'"><span>'+esc(t?title(t):L('Válassz…','Choose…'))+'</span>'+icon('chevron',15)+'</button></div>';
 }).join('');
 const hint=d.name;
 box.innerHTML='<div class="headcell">'+badge(kind)+'<div><div class="name">'+esc(title(n))+'</div><div class="id">'+id+'</div></div></div>'+
 '<div class="fields">'+(n.sys?'':bool?L('<label class="field"><span class="label">Logikai érték</span><select id="editName"','<label class="field"><span class="label">Boolean value</span><select id="editName"')+locked+'><option>'+n.num+'</option><option>'+!n.num+'</option></select></label>':
 '<label class="field"><span class="label">'+(num?L('Számérték','Number'):L('Sejtnév','Cell name'))+'</span><span class="inputedit"><input id="editName" '+(num?'type="number" step="1" min="-2147483648" max="2147483647" required':'maxlength="60"')+' value="'+esc(nodeLabel(n))+'" placeholder="'+id+'"'+locked+'>'+icon('edit',15)+'</span></label>')+
 L('<div class="fieldrow"><code>__type__</code><button class="vtype" title="Típus megtekintése" data-keynode="','<div class="fieldrow"><code>__type__</code><button class="vtype" title="Inspect type" data-keynode="')+n.links[K.__type__]+'">'+esc(typeName(n))+'</button></div>'+
 (active(n)?'<div class="fieldrow"><code>state</code><span class="state'+(frame?' busy':'')+'">'+esc(frame?.state||'ready')+'</span></div>':'')+
 (frame?'<div class="fieldrow"><code>previous</code><code>'+esc(frame.previous?title(g.nodes[frame.previous]):'emptyObject')+'</code></div>':'')+'</div>'+
 (n.sys?'':L('<div class="links"><div class="linktitle"><h3>Kapcsolatok</h3><span class="linkcount">','<div class="links"><div class="linktitle"><h3>Connections</h3><span class="linkcount">')+(Object.keys(n.links).length-1)+'</span></div>'+rows+'<button class="addedge" id="newLink"'+locked+'>'+icon('plus',16)+L('Él hozzáadása</button></div>','Add edge</button></div>'))+
 '<div class="guide"><h3>'+icon('bulb',18)+(active(n)?L('Hogyan működik?','How it works'):esc(hint))+'</h3><p>'+esc(d.help)+'</p>'+(d.formula?'<pre>'+esc(d.formula)+'</pre>':'')+
 source('OpActivator.cc',d.line||83,'OpActivator.cc')+
 (test?'<button id="runBoth" class="outline" '+(pending()?'disabled':'')+'>'+icon('play',15)+L('Mindkét Same futtatása</button>','Run both comparisons</button>'):'')+
 (demos[g.example]?.[3]?'<div>'+source('tests/CellTest.cc',demos[g.example][3],demos[g.example][0])+'</div>':'')+'</div>';
 if(!liveView)enhanceInspector(n);
 else box.querySelector('.headcell .id').textContent='#'+liveId(id);
 const inspect=document.createElement('button');inspect.className='outline liveLink';
 inspect.textContent=L('Megnyitás a sejtböngészőben','Inspect live C++ cell');
 inspect.onclick=()=>openExplorer(n.id);box.querySelector('.fields').append(inspect);
 if($('runBoth'))box.querySelector('.fields')?.prepend($('runBoth'));
 box.scrollTop=pos;
 const field=$('editName');
 if(field){
  field.onkeydown=e=>{if(e.key==='Enter')field.blur();if(e.key==='Escape'){field.value=nodeLabel(n);field.blur()}};
  field.onchange=()=>{
   if(!field.checkValidity()){notify(L('Adj meg egy 32 bites egész számot.','Enter a signed 32-bit integer.'));field.value=nodeLabel(n);return}
   const value=num?Number(field.value):bool?field.value==='true':field.value.trim();
   if(String(value)===nodeLabel(n))return;
   edit(()=>{delete n.sampleNames;n.label=String(value);if(bool||num)n.num=value},false);
  };
 }
 if($('newLink'))$('newLink').onclick=()=>connect(n);
 if($('runBoth'))$('runBoth').onclick=()=>runTogether();
 box.querySelectorAll('[data-slot]').forEach(b=>b.onclick=()=>{
  const key=b.dataset.slot;
  if(liveView||pending()){if(n.links[key])select(n.links[key]);return}
  pick(n,key);
 });
 box.querySelectorAll('[data-keynode]').forEach(b=>b.onclick=()=>{
  const t=g.nodes[b.dataset.keynode];if(t.sys)systemInfo(t);else select(t.id);
 });
}
function systemInfo(t){
 modal(title(t),'<p><code>'+t.id+'</code> · '+esc(typeName(t))+'</p><p>'+esc(kinds[t.kind].help)+'</p><p><code>__type__ → '+esc(title(target(g,t,'__type__')))+'</code></p>');
}
function showCode(){
 const ev=last(),n=g.nodes[ev?.node]||current();
 const d=kinds[n?.kind],fn=cpp[n?.kind];
 const lines=fn||(!ev&&!n?'void Object::operator()()\n{\n    OpActivator opActivator(*this);\n    opActivator.activate();\n}':'// assuming it is a datacell, so do nothing\nstd::swap(m_currentCell, m_previousCell);');
 const pane=$('codePane');
 pane.innerHTML=source(fn||ev||n?'OpActivator.cc':'Cells.cc',d?.line||(ev||n?83:345),fn?'OpActivator::activateOp'+n.kind:ev||n?'OpActivator::activate':'Object::operator()')+
 '<pre>'+lines.split('\n').map(l=>{
  let lit=false;
  if(ev&&!ev.error){
   if(ev.phase==='push')lit=l.includes('pushStackFrame(');
   else if(ev.phase==='pop')lit=l.includes('popStackFrame(');
   else if(ev.phase==='parameters')lit=l.includes('currentParam');
   else if(ev.phase==='passive')lit=l.includes('swap');
   else if(ev.phase==='result')lit=/self.set\((w\.)?id.value|cell\.(set|erase)\(key/.test(l);
   else lit=l.includes('id.'+ev.phase+']')&&(/m_currentCell|branchPtr|inputCondition|CellI& op/.test(l));
  }
  return lit?'<span class="hot">'+esc(l)+'</span>':esc(l)+'\n';
 }).join('')+'</pre>';
 const hot=pane.querySelector('.hot');pane.scrollTop=hot?hot.offsetTop-pane.offsetTop-pane.clientHeight/2:0;
}
function monitor(){
 const n=current(),entries=$('entries');
 entries.innerHTML=logs.length?logs.slice(-300).map((l,i)=>'<button data-row="'+(logs.length-Math.min(300,logs.length)+i)+'" class="rowlog '+(i===Math.min(logs.length,300)-1?'here ':'')+(l.error||l.test===false?'err':l.ok?'ok':'')+'"><code>'+String(i+1+Math.max(0,logs.length-300)).padStart(2,'0')+'</code><span class="chip">'+esc(l.name)+'</span><span>'+esc(l.text)+'</span></button>').join(''):
 '<div class="rowlog idle"><span class="readyDot"></span><span>'+(n?.live?L('Élő sejt a jelenlegi Worldből.','Live cell in this World.'):n?'<strong>'+esc(title(n))+L('</strong> aktiválásra kész. Indítsd el, vagy haladj lépésenként.','</strong> is ready. Click Activate to run it or Step to advance one step.'):L('Hozz létre vagy jelölj ki egy sejtet az aktiváláshoz.','Create or select a cell to activate it.'))+'</span></div>';
 entries.scrollTop=entries.scrollHeight;
 if(tab==='code')showCode();
}
function controls(){
 $("exampleName").textContent=g.example==='blank'&&users(g).length?L('Saját gráf','My graph'):g.example==='recursion'?'RecursiveCall · factorial('+(g.nodes[g.argument]?.num??'?')+')':demos[g.example][0];
 $('play').innerHTML=timer?icon('pause',16)+L('Szünet','Pause'):icon('play',16)+(pending()?L('Folytatás','Resume'):L('Aktiválás','Activate'));
 $('play').disabled=$('step').disabled=((!current()||current().live)&&!pending())||executing;
 if(timer)$('play').disabled=false;
 engineStatus();updateRunner();liveControls();
 $('reset').disabled=!before||executing;$('arrange').disabled=!!liveView||!users(g).length||!!pending();
 $('undo').disabled=!!pending()||executing||(!liveView&&!undoList.length);
 $('redo').disabled=!!liveView||!redoList.length||!!pending();
 $('library').inert=!!liveView;
 for(const id of ['quickRecursion','blank','examples','openExamples'])$(id).disabled=!!liveView;
 $('types').setAttribute('aria-checked',types);
 $('speed').textContent=L(String(speed).replace('.',',')+'×',String(speed)+'×');
}
function render(refit=false){paint(refit);inspector();monitor();controls()}
function select(id){
 if(!displayed(id))return;
 selected=id;$('inspector').scrollTop=0;render();
}
function stop(){if(timer)clearTimeout(timer);timer=null}
function clearRun(){stop();runtime=null;invalidate();logs=[];before=null}
function snapshot(){return copy({g,selected:current()?.live?g.start:selected})}
function storeUndo(snap=snapshot()){
 undoList.push(snap);if(undoList.length>60)undoList.shift();redoList=[];
}
function edit(fn,refit=true){
 if(liveView)return;
 if(pending())return notify(L('A szerkesztéshez fejezd be vagy állítsd vissza az aktiválást.','Finish or reset the activation before editing the graph.'));
 storeUndo();clearRun();stackView=false;fn();render(refit);
}
function restore(from,to){
 if(liveView)return closeLiveOp();
 if(!from.length||pending())return;
 stop();to.push(snapshot());clearRun();({g,selected}=from.pop());render(true);
}
function reset(){
 if(liveView)return resetLiveOp();
 if(!before)return;
 ({g,selected}=before);clearRun();render(true);
}
@@BRIDGE@@
function setTab(which){
 tab=which;if($('monitor').classList.contains('folded'))togglePanel('monitor');
 for(const t of ['log','code','stack'])$(t+'Tab').classList.toggle('active',t===which);
 $('entries').hidden=which!=='log';$('codePane').hidden=which!=='code';$('stackPane').hidden=which!=='stack';monitor();if(which==='stack')showStack();
}
function choice(k,label,sub,attr,cls=''){
 return '<button class="choice '+cls+'" '+attr+'>'+badge(k)+'<span>'+esc(label)+'<small>'+esc(sub)+'</small></span></button>';
}
function needsRef(n,key,t){return referenceNeeded(n,key,t)}
function linkTo(n,key,t,wrap){
 g.compact=false;
 if(wrap){
  const pos=space(g,(n.x+t.x)/2,(n.y+t.y)/2);
  const mid=make(g,'ConstVar',pos.x,pos.y);slot(mid,'value',t);n.links[key]=mid.id;
  notify(L('A bemenethez létrejött a ','Added a ConstVar named ')+title(mid)+L(' ConstVar. A value éle a kiválasztott sejtre mutat.','. Its value edge points to the selected cell.'));
 }else n.links[key]=t.id;
 selected=n.id;
}
function pick(n,key){
 const id=n.links[key],dest=g.nodes[id],name=title(g.nodes[key]),isInput=kinds[n.kind].args.some(k=>K[k]===key);
 const targets=[...users(g),...keyNames.map(s=>g.nodes[K[s]]),...Object.values(T).map(id=>g.nodes[id])];
 const prioritize=t=>key===K.objectType?t.kind==='Type'||t.kind==='Class':key===K.method?['Function','String'].includes(t.kind):key===K.parameters?t.kind==='Parameters':key===K.stack?t.kind==='ListNode':key===K.op?active(t):false;
 targets.sort((a,b)=>Number(prioritize(b))-Number(prioritize(a)));
 modal(title(n)+'.'+name,
  L('<p>Válassz célsejtet az élhez.','<p>Choose the target of this edge.')+(isInput?L(' A jelölt adatokhoz a szerkesztő egy ConstVar sejtet is létrehoz.',' For entries marked “+ ConstVar”, the editor inserts a ConstVar automatically.'):'')+'</p>'+
  (dest?'<button class="choice" id="toDest">'+icon('link')+L('<span>Célsejt kijelölése<small>','<span>Select target cell<small>')+esc(title(dest)+' · '+dest.id)+'</small></span></button>':'')+
  '<button class="choice" id="drawLink">'+icon('pointer')+L('Kiválasztás a vásznon</button>','Pick on canvas</button>')+
  (dest?'<button class="choice danger" id="unlink">'+icon('trash')+L('Él törlése</button>','Remove edge</button>'):'')+
  L('<div class="sub">Célsejtek</div>','<div class="sub">Target cells</div>')+targets.map((t,i)=>(t.sys&&!targets[i-1]?.sys&&!prioritize(t)?L('<div class="sub">Rendszersejtek</div>','<div class="sub">System cells</div>'):'')+choice(t.kind,title(t),typeName(t)+' · '+t.id+(needsRef(n,key,t)?' · + ConstVar':''),'data-target="'+t.id+'"',id===t.id?'current':'')).join(''));
 if(dest){
  $('toDest').onclick=()=>{dlg.close();if(dest.sys)systemInfo(dest);else select(id)};
  $('unlink').onclick=()=>{dlg.close();edit(()=>{delete n.links[key]})};
 }
 $('drawLink').onclick=()=>{dlg.close();startWire(n,key)};
 dlg.querySelectorAll('[data-target]').forEach(b=>b.onclick=()=>{
  const t=g.nodes[b.dataset.target];
  dlg.close();edit(()=>linkTo(n,key,t,needsRef(n,key,t)));
 });
}
function option(n){return '<option value="'+n.id+'">'+esc(title(n)+' · '+typeName(n)+' · '+n.id)+'</option>'}
function connect(n,dest){
 if(pending()||n.sys)return;
 const slots=displaySlots(n);
 const keys=[...new Set([...slots.map(s=>K[s]),...Object.keys(n.links),...keyNames.map(s=>K[s]),...users(g).map(t=>t.id),...Object.values(T)])]
 .filter(id=>![K.__type__,K.state].includes(id)).map(id=>g.nodes[id]);
 const initial=slots.find(k=>!n.links[K[k]])||slots[0];
 modal(L('Él hozzáadása','Add edge'),
  L('<p>Kiinduló sejt <strong>','<p>Source cell <strong>')+esc(title(n))+'</strong> · '+n.id+'</p>'+
  L('<label class="field"><span class="label">Az él kulcsa</span><select id="linkKey"><option value="">Új kulcs létrehozása…</option>','<label class="field"><span class="label">Edge key</span><select id="linkKey"><option value="">Create a new key…</option>')+keys.map(option).join('')+'</select></label>'+
  L('<label class="field" id="createKey"><span class="label">Az új kulcs neve</span><input maxlength="60" id="keyName" placeholder="pl. érték"></label>','<label class="field" id="createKey"><span class="label">New key name</span><input maxlength="60" id="keyName" placeholder="e.g. amount"></label>')+
  L('<label class="field"><span class="label">Célsejt</span><select id="linkTarget">','<label class="field"><span class="label">Target cell</span><select id="linkTarget">')+[...users(g),...keyNames.map(s=>g.nodes[K[s]]),...Object.values(T).map(id=>g.nodes[id])].map(option).join('')+'</select></label>'+
  L('<label class="checkrow" id="wrapper"><input type="checkbox" id="wrap"> Közbeiktatok egy ConstVar sejtet, amelynek a value éle a célsejtre mutat.</label>','<label class="checkrow" id="wrapper"><input type="checkbox" id="wrap"> Insert a ConstVar whose value edge points to the target cell.</label>')+
  '<div class="actions"><button id="wireInstead">'+icon('pointer')+L('Vásznon</button><button id="applyLink" class="primary">Összekötés</button></div>','Pick on canvas</button><button id="applyLink" class="primary">Connect</button></div>'));
 const key=$('linkKey'),to=$('linkTarget');
 key.value=initial?K[initial]:users(g).find(z=>z.kind==='Key'&&!n.links[z.id])?.id||'';
 to.value=dest?.id||users(g).find(o=>o.id!==n.id&&o.id!==key.value)?.id||n.id;
 function refresh(){
  $('createKey').hidden=!!key.value;
  $('wrapper').hidden=!acceptsValue(n,key.value);
  $('wrap').checked=needsRef(n,key.value,g.nodes[to.value]);
  $('applyLink').textContent=n.links[key.value]?L('Él átírása','Update edge'):L('Összekötés','Connect');
  $('wireInstead').hidden=!!dest||!key.value;
 }
 key.onchange=to.onchange=refresh;refresh();
 $('wireInstead').onclick=()=>{dlg.close();startWire(n,key.value)};
 $('applyLink').onclick=()=>{
  const label=$('keyName').value.trim(),wrap=$('wrap').checked;
  dlg.close();edit(()=>{
   let k=key.value;
   if(!k){
    const p=space(g,n.x,n.y+150);
    k=make(g,'Key',p.x,p.y,label).id;
   }
   linkTo(n,k,g.nodes[to.value],wrap);
  });
 };
}
function startWire(n,key){
 rail();setMode('cursor');wire={n,key};board.classList.add('wiring');
 $('wireTip').innerHTML=L('Válaszd ki a következő él célját – ','Choose the target for ')+esc(title(n)+'.'+title(g.nodes[key]))+L('<button aria-label="Mégse">','<button aria-label="Cancel">')+icon('close')+'</button>';
 $('wireTip').hidden=false;$('wireTip').querySelector('button').onclick=endWire;
}
function endWire(){wire=null;board.classList.remove('wiring');$('wireTip').hidden=true}
function addNode(kind,pos){
 if(!Object.hasOwn(kinds,kind)||['Type','System'].includes(kind))return;
 rail();endWire();
 edit(()=>{
  if(!pos){
   const count=users(g).length;
   const places=[];
   for(let j=0;j<=count+1;j++)for(let i=0;i<3;i++)places.push({x:i*273,y:j*150});
   pos=places.find(p=>!users(g).some(n=>Math.abs(p.x-n.x)<200&&Math.abs(p.y-n.y)<115));
  }
  g.compact=false;selected=make(g,kind,pos.x,pos.y).id;
 });
 if(pending())return;
 $('inspector').scrollTop=0;
 if(window.innerWidth<=1030)rail('right');
 if($('editName')&&kind==='Number'){$('editName').focus();$('editName').select()}
}
function remove(){
 const n=current();if(!n||n.sys||pending())return;
 const id=n.id;
 const action=()=>edit(()=>{
  discard(g,[id]);g.compact=false;if(g.focus){delete g.focus;delete g.entryFn;g.example='blank'}
  selected=users(g)[0]?.id||null;
  if(g.start===id||g.second===id){g.start=selected;g.example='blank';delete g.second}
 });
 if(englishUI){
  if(users(g).some(t=>t.links[id]||Object.values(t.links).includes(id)))confirmAction('Delete cell','Deleting '+title(n)+' also removes edges that point to this cell or use it as a key.','Delete',action);
  else action();
  return;
 }
 if(users(g).some(t=>t.links[id]||Object.values(t.links).includes(id)))confirmAction('Sejt törlése',title(n)+' törlésével a rá hivatkozó és az őt kulcsként használó élek is megszűnnek.','Törlés',action);
 else action();
}
function loadGraph(next,id){
 if(liveView)return notify(L('Előbb térj vissza a programhoz.','Return to the program first.'));
 stop();endWire();rail();stackView=false;if(pending())reset();storeUndo();clearRun();g=next;selected=id||g.start;types=false;setMode('cursor');
 $('filter').value='';library();$('inspector').scrollTop=0;setTab(g.focus?'stack':'log');render(true);
}
function examples(){
 modal(L('Példák és tesztek','Examples and tests'),Object.entries(demos).map(([k,[name,kind,desc]])=>choice(kind,name,desc,'data-demo="'+k+'"',g.example===k?'current':'')).join(''));
 dlg.querySelectorAll('[data-demo]').forEach(b=>b.onclick=()=>{dlg.close();loadGraph(demo(b.dataset.demo,portrait()))});
}
function help(){return englishUI?helpEN():helpHU()}
function helpHU(){
 modal('Sejtaktiválás az InfoCellben',callHelp()+
 '<h3>1. Kövesd a Get működését</h3><p>Az <b>Aktiválás</b> a kijelölt sejtet indítja el. A <b>Lépés</b> az OpActivator ciklusának egyetlen iterációja. A környíl az aktiválás előtti gráfot állítja helyre.</p>'+
 '<p>A kék kiemelés a következő aktiválandó sejtet jelzi. A zöld keret a módosított sejtet mutatja. A napló soraival kijelölheted a résztvevőket. A C++ fülön a végrehajtott művelet forrását láthatod.</p>'+
 '<h3>A munkaterület méretezése</h3><p>Húzd az oldalsávok belső szélét vagy a napló felső szélét. Dupla kattintással visszaáll az alapméret. A kijelölt elválasztót a nyílbillentyűkkel is mozgathatod, az Enter összecsukja vagy kinyitja a panelt. A méreteket a böngésző megjegyzi.</p><p>A bal alsó eszköztár utolsó gombja a teljes munkaterületet a diagramnak adja. Ugyanezzel a gombbal vagy az Esc billentyűvel térhetsz vissza.</p>'+
 '<h3>2. Építs saját gráfot</h3><p>Kattints a sejtkészlet elemére vagy húzd a vászonra. A sejteket áthelyezheted, a felső eszköztár harmadik gombjával pedig automatikusan elrendezheted. A színes pontból húzz vonalat a célsejtre, majd válaszd ki az él kulcsát. Az él feliratára kattintva módosíthatod a kapcsolatot.</p>'+
 '<p>A Kapcsolatok alatt ugyanez kattintással is elvégezhető. Az <b>Él hozzáadása</b> ablakban bármelyik saját sejt lehet kulcs, akár név nélkül is. A nevet kiürítve az azonosító látszik.</p>'+
 '<h3>3. Próbáld ki az összeadást</h3><p>Új gráfon hozz létre két számot, 42-t és 10-et, majd egy Add sejtet. Állítsd az <code>lhs</code> (bal) és <code>rhs</code> (jobb) bemenetet a számokra. A szerkesztő automatikusan beilleszti a ConstVar sejteket. Saját Var vagy ConstVar esetén előbb kösd be annak <code>value</code> élét.</p>'+
 '<p>A példák között a CellTest.cc tesztjeit is megtalálod. A BasicControlOpTest két összehasonlítását a Tulajdonságok panelen együtt is elindíthatod.</p>'+
 '<h3>WebAssembly</h3><p>Az eredeti C++ OpActivator egy Web Workerben fut. A sejtböngésző minden élő sejtet lát, az árvákat is. A szerkesztő saját azonosítót használ. A böngészőben külön látszik az adott Worldön belüli azonosító és a WASM-memóriacím. A gráf átépítése új Worldöt indít.</p>'+
 '<p class="kbd">Szóköz – indítás vagy szünet<br>→ – egy lépés<br>F – illesztés · R – visszaállítás<br>V – kijelölés · H – mozgatás<br>Ctrl+Z – szerkesztés visszavonása</p>'+
 source('Cells.cc',345,'Object::operator()()')+' &nbsp; '+source('OpActivator.cc',15,'OpActivator.cc'));
}
function helpEN(){
 modal('Cell activation in InfoCell',callHelp()+
 '<h3>1. Step through Get</h3><p>Choose the Get example. Click <b>Activate</b> to run the selected cell, or <b>Step</b> to run one iteration of the OpActivator loop. Use the circular arrow to restore the graph to its state before activation.</p>'+
 '<p>Get activates <code>objRef</code>, then <code>keyRef</code>. These two ConstVar cells point to <code>object1</code> and the key <code>amount</code>. Get reads <code>object1[amount]</code> and connects its own <code>value</code> edge to the same number cell, <b>1</b>.</p>'+
 '<p>Blue marks the next cell to activate. A green border marks a cell that changed. Select a log entry to locate its cell. Open the C++ tab to see the source for that step.</p>'+
 '<h3>Resize the workspace</h3><p>Drag the inner edge of either sidebar or the top of the log. Double-click a divider to reset its size. You can also focus a divider and press the arrow keys to move it, or Enter to collapse or expand the panel. The browser remembers the panel sizes.</p>'+
 '<p>Use the last button in the lower-left toolbar or press Shift+F to expand the graph. Press Esc to restore the panels.</p>'+
 '<h3>2. Build your own graph</h3><p>Click a cell type in the library or drag it onto the canvas. Move cells by dragging them, or use the third button on the upper toolbar to arrange them automatically.</p>'+
 '<p>Drag from the colored dot on a cell to a target, then choose the edge key. Click an edge label to edit it. You can also choose <b>Add edge</b> under <b>Connections</b>. Any cell can serve as a key, even one without a name. Clear a name to show the cell ID instead.</p>'+
 '<h3>3. Try addition</h3><p>Start a new graph. Add two Number cells, 42 and 10, and an Add cell. Connect <code>lhs</code> (left-hand side) to 42 and <code>rhs</code> (right-hand side) to 10. The editor inserts the ConstVar cells automatically. If you create a Var or ConstVar yourself, connect its <code>value</code> edge first.</p>'+
 '<p>The examples include tests from CellTest.cc. In BasicControlOpTest, choose <b>Run both comparisons</b> in the Properties panel to run the two Same instructions in sequence.</p>'+
 '<h3>WebAssembly</h3><p>The original C++ OpActivator runs in a Web Worker. Browse all live cells, including orphans. The editor uses local IDs. The browser shows a separate ID for the current World and the WASM address. Rebuilding the graph starts a new World.</p>'+
 '<h3>Keyboard shortcuts</h3><p class="kbd">Space – activate or pause<br>→ – step<br>F – fit graph · R – reset activation<br>Shift+F – expand or restore graph<br>V – select · H – pan<br>Ctrl+Z – undo edit</p>'+
 source('Cells.cc',345,'Object::operator()()')+' &nbsp; '+source('OpActivator.cc',15,'OpActivator.cc'));
}
function importData(data){
 if(data.version!==1||!Array.isArray(data.cells)||data.cells.length>500)fail(L('InfoCell-gráfot tartalmazó JSON-fájlt válassz (legfeljebb 500 sejt).','Choose an InfoCell graph in JSON format with up to 500 cells.'));
 const g=graph();
 for(const n of data.cells){
  const {id,kind,x,y,label,num,links}=n;
  if(!/^0x[0-9A-F]{4,8}$/.test(id)||Number(id)<4096||g.nodes[id]||!Object.hasOwn(kinds,kind)||['System','Type'].includes(kind)||typeof kind!=='string'||typeof id!=='string'||typeof label!=='string'||label.length>60||!Number.isFinite(x)||!Number.isFinite(y)||Math.abs(x)>100000||Math.abs(y)>100000||(!links||typeof links!=='object'||Array.isArray(links)||!links[K.__type__]||kind!=='Object'&&links[K.__type__]!==T[kind]))fail(L('Érvénytelen sejt vagy azonosító.','Invalid cell or cell ID.'));
  if(kind==='Number'&&!int32(num)||kind==='Bool'&&typeof num!=='boolean'||['Number','Bool'].includes(kind)&&label!==String(num))fail(L('Érvénytelen érték.','Invalid value.'));
  g.nodes[id]={id,kind,x,y,label,num,links};if(n.allocated===true)g.nodes[id].allocated=true;g.next=Math.max(g.next,Number(id)+16);
 }
 for(const n of users(g))for(const [k,v] of Object.entries(n.links)){
  if(typeof v!=='string'||!Object.hasOwn(g.nodes,k)||!Object.hasOwn(g.nodes,v)||k===K.__type__&&n.kind==='Object'&&v!==T.Object&&g.nodes[v].kind!=='Class')fail(L('Ismeretlen sejtre mutató él.','An edge refers to an unknown cell.'));
 }
 g.start=users(g).find(n=>n.id===data.start)?.id||users(g)[0]?.id||null;
 return g;
}
function files(){
 modal(L('Gráf mentése és betöltése','Save or load graph'),L('<p>A JSON-fájl a sejteket, a hivatkozásokat és az elrendezést tartalmazza. A futási napló csak az oldalon látható.</p>','<p>The JSON file stores the cells, their connections and the graph layout. The activation log stays in this tab.</p>')+
 '<button class="choice" id="download">'+icon('save')+L('Gráf mentése (.json)</button><button class="choice" id="openFile">','Save graph (.json)</button><button class="choice" id="openFile">')+icon('load')+L('Gráf betöltése (.json)</button>','Load graph (.json)</button>')+
 '<button class="choice" id="newGraph">'+icon('blank')+L('Új gráf</button>','New graph</button>'));
 if(liveView){
  $('openFile').disabled=$('newGraph').disabled=true;
  $('download').textContent=L('Eredeti program mentése (.json)','Save original program (.json)')
 }
 $('download').onclick=()=>{
  const editor=liveView?.editor;
  const snapshotG=editor?editor.before?.g||editor.g:before?.g||g;
  const start=editor?editor.selected:selected;
  const a=document.createElement('a');a.download='infocell.json';
  a.href=URL.createObjectURL(new Blob([JSON.stringify({version:1,start:snapshotG.nodes[start]?start:snapshotG.start,cells:users(snapshotG).map(n=>{const {sampleNames,...cell}=n;cell.label=nodeLabel(n);return cell})},null,2)],{type:'application/json'}));a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);dlg.close();
 };
 $('openFile').onclick=()=>{dlg.close();$('upload').click()};
 $('newGraph').onclick=()=>{dlg.close();loadGraph(demo('blank'))};
}
$('upload').onchange=async e=>{
 const f=e.target.files[0];if(!f)return;
 try{if(f.size>1500000)fail(L('A fájl túl nagy.','The file is too large.'));loadGraph(importData(JSON.parse(await f.text())));notify(L('A gráf betöltődött.','Graph loaded.'))}
 catch(err){notify(L('Nem sikerült betölteni a gráfot. ','Could not load the graph. ')+err.message)}
 e.target.value='';
};
function arrange(){
 if(pending()||!users(g).length)return;
 edit(()=>{
  g.compact=false;const all=users(g),incoming=new Set(all.flatMap(n=>Object.values(n.links)));
  const entry=active(current()||all[0])?current():all.find(n=>active(n)&&!incoming.has(n.id))||all.find(n=>!incoming.has(n.id))||all[0];
  const layers=[],seen=new Set(),outputs=[];
  function walk(root,level){
   const queue=[[root,level]];
   for(let i=0;i<queue.length;i++){
    const [n,d]=queue[i];
    if(!n||n.sys||seen.has(n.id))continue;
    seen.add(n.id);(layers[d]??=[]).push(n);
    for(const [key,id] of Object.entries(n.links)){
     if(key===K.__type__)continue;
     if(active(n)&&n.kind!=='Set'&&key===K.value){outputs.push(g.nodes[id]);continue}
     queue.push([g.nodes[id],d+1]);
    }
   }
  }
  walk(entry,0);
  for(const n of all)if(!seen.has(n.id)&&!outputs.includes(n))walk(n,0);
  outputs.forEach(n=>walk(n,Math.max(1,layers.length-1)));
  const extent=Math.max(...layers.map(l=>l.length));
  layers.forEach((row,i)=>row.forEach((n,j)=>{
   const along=i*(portrait()?166:280),across=(j+(extent-row.length)/2)*(portrait()?275:156);
   n.x=portrait()?across:along;n.y=portrait()?along:across;
  }));
  for(const n of Object.values(g.nodes))if(n.sys)delete n.placed;
 });
}
function setMode(m){
 mode=m;endWire();board.classList.toggle('pan',m==='hand');
 for(const k of ['hand','cursor'])$(k).classList.toggle('chosen',k===m);
}
const pointers=new Map();
let pinch=null;
graphEl.addEventListener('pointerdown',e=>{
 if(e.button!==0&&e.button!==1)return;
 e.preventDefault();graphEl.focus?.({preventScroll:true});
 graphEl.setPointerCapture(e.pointerId);pointers.set(e.pointerId,e);
 if(pointers.size===2){
  const [a,b]=[...pointers.values()];pinch={d:Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY),s:camera.s};
  drag=null;paint();return;
 }
 const node=e.target.closest('[data-n]'),n=displayed(node?.dataset.n),edge=e.target.closest('[data-from]');
 const d={x:e.clientX,y:e.clientY,id:e.pointerId,n,mode:'pan',camera:{...camera}};
 if(mode==='cursor'&&e.button===0){
  if(wire){d.mode='wire'}
  else if(n){
   d.mode=e.target.closest('.port')&&!pending()?'port':'node';d.nx=n.x;d.ny=n.y;if(g.compact&&!types){const item=g.plan.find(([id])=>id===n.id);if(item){d.planX=item[1];d.planY=item[2]}}
  }else if(edge){d.mode='link';d.from=edge.dataset.from;d.key=edge.dataset.key}
 }
 drag=d;
});
graphEl.addEventListener('pointermove',e=>{
 if(!pointers.has(e.pointerId))return;
 pointers.set(e.pointerId,e);
 if(pinch&&pointers.size===2){
  const [a,b]=[...pointers.values()],r=graphEl.getBoundingClientRect();
  zoom(pinch.s*Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY)/(pinch.d||1),(a.clientX+b.clientX)/2-r.left,(a.clientY+b.clientY)/2-r.top);return;
 }
 const d=drag;if(!d||d.id!==e.pointerId)return;
 const dx=e.clientX-d.x,dy=e.clientY-d.y;
 if(!d.moved&&Math.hypot(dx,dy)<4)return;
 if(!liveView&&!d.moved&&d.mode==='node'&&!d.n.live&&!pending()&&!stackView)d.snap=snapshot();
 d.moved=true;
 if(d.mode==='node'&&!pending()&&!stackView){
  autoFit=false;if(g.compact&&!types&&!d.n.live){
   const item=g.plan.find(([id])=>id===d.n.id);
   if(item){item[1]=d.planX+dx/camera.s/309;item[2]=d.planY+dy/camera.s/163}
  }else{d.n.x=d.nx+dx/camera.s;d.n.y=d.ny+dy/camera.s}
  paint();
 }else if(d.mode==='pan'){
  board.classList.add('grabbing');autoFit=false;camera.x=d.camera.x+dx;camera.y=d.camera.y+dy;transform();
 }else if(d.mode==='port'){
  const p=local(e);$('rubber').setAttribute('d','M'+(d.x-graphEl.getBoundingClientRect().left-camera.x)/camera.s+' '+(d.y-graphEl.getBoundingClientRect().top-camera.y)/camera.s+'L'+p.x+' '+p.y);
 }
});
function edgeClick(id,key){
 const n=displayed(id);if(!n)return;
 select(id);
 if(n.live)return;
 if(key===K.__type__)systemInfo(g.nodes[n.links[key]]);
 else if(!liveView&&!pending())pick(n,key);
}
function release(e){
 pointers.delete(e.pointerId);pinch=null;board.classList.remove('grabbing');
 const d=drag;if(!d||e.pointerId!==d.id)return;drag=null;
 $('rubber')?.removeAttribute('d');
 if(e.type==='pointercancel')return;
 if(d.mode==='wire'&&wire){
  const {n,key}=wire;endWire();
  if(d.n&&!d.n.live)edit(()=>linkTo(n,key,d.n,needsRef(n,key,d.n)));
 }else if(d.mode==='node'){
  if(!d.moved){select(d.n.id);if(e.detail===2)rail('right')}
  else if(d.snap){storeUndo(d.snap);controls()}
 }else if(d.mode==='link'&&!d.moved)edgeClick(d.from,d.key);
 else if(d.mode==='port'){
  const id=document.elementFromPoint(e.clientX,e.clientY)?.closest('[data-n]')?.dataset.n;
  select(d.n.id);connect(d.n,d.moved?g.nodes[id]:null);
 }
}
for(const type of ['pointerup','pointercancel'])graphEl.addEventListener(type,release);
graphEl.onwheel=e=>{
 e.preventDefault();const r=graphEl.getBoundingClientRect();zoom(camera.s*Math.exp(-e.deltaY*.0015),e.clientX-r.left,e.clientY-r.top);
};
graphEl.onkeydown=e=>{
 if(e.key!=='Enter')return;
 const el=e.target.closest('[data-n],[data-from]');if(!el)return;
 if(el.dataset.n)select(el.dataset.n);else edgeClick(el.dataset.from,el.dataset.key);
};
$('library').onclick=e=>{const b=e.target.closest('[data-kind]');if(b)addNode(b.dataset.kind)};
$('library').ondragstart=e=>{
 const b=e.target.closest('[data-kind]');if(!b)return;
 e.dataTransfer.setData('application/infocell',b.dataset.kind);e.dataTransfer.effectAllowed='copy';
};
board.ondragover=e=>{if(e.dataTransfer.types.includes('application/infocell'))e.preventDefault()};
board.ondrop=e=>{
 e.preventDefault();const k=e.dataTransfer.getData('application/infocell');if(!k)return;
 const p=local(e);addNode(k,{x:p.x-W/2,y:p.y-H/2});
};
$('filter').oninput=library;
$('entries').onclick=e=>{const b=e.target.closest('[data-row]');if(b){stop();select(logs[b.dataset.row].node)}};
function displaySlots(n){
 return slotsFor(n).filter(s=>!(s==='previous'&&n.kind==='ListNode'&&!n.links[K.value]&&n.links[K.next]));
}
function referenceNeeded(n,key,t){
 if(!acceptsValue(n,key))return false;
 if(t.kind==='Function')return true;
 if(t.kind.endsWith('Var')||active(t))return false;
 return !t.links[K.value]||['ListNode','StackFrame','Index','StdIndex','Parameters','Class'].includes(t.kind);
}
function rowField(label,inner){return '<label class="field"><span class="label">'+esc(label)+'</span>'+inner+'</label>'}
function selectField(id,label,items,chosen,first){
 return rowField(label,'<select id="'+id+'">'+(first?'<option value="">'+esc(first)+'</option>':'')+items.map(n=>option(n).replace('value="'+chosen+'"','value="'+chosen+'" selected')).join('')+'</select>');
}
function allKeys(){
 return ['input','self','value','stack','localVars','status','method','op'].map(k=>g.nodes[K[k]]).concat(users(g).filter(n=>['Key','String'].includes(n.kind)),users(g).filter(n=>!['Key','String'].includes(n.kind)));
}
function confirmForm(name,content,verb,act){
 modal(name,content+'<p id="buildError" role="alert"></p><div class="actions"><button id="submitForm" class="primary">'+esc(verb)+'</button></div>');
 $('submitForm').onclick=()=>{
  const snap=snapshot();
  try{
   act();storeUndo(snap);clearRun();stackView=false;dlg.close();g.compact=false;render(true);
  }catch(err){
   ({g,selected}=snap);dlg.close();render();notify(err.message);
  }
 };
}
function configureStack(fn){
 const old=target(g,fn,'stack'),frame=old&&target(g,old,'value'),idx=frame&&target(g,frame,'input');
 const key=K.input;
 const options=users(g);
 confirmForm(old?L('A verem bemenete','Stack input'):L('Verem létrehozása','Create stack'),
 '<p>'+L('Az alsó őrszemhez egy ListNode kapcsolódik. A value éle egy StackFrame-re mutat, abban található a method és az input index.','A ListNode links to the bottom sentinel. Its value points to a StackFrame holding the method and input index.')+'</p>'+
 '<pre class="syntax">'+esc(title(fn))+'.stack.value.input[key]</pre>'+
 selectField('inputKey',L('Paraméter kulcsa','Parameter key'),allKeys(),key)+
 selectField('inputValue',L('Bemeneti sejt','Input cell'),options,idx?.links[key],L('Új szám vagy üres bemenet','New number or empty input'))+
 rowField(L('Új szám (elhagyható)','New number (optional)'),'<input type="number" step="1" id="inputNumber" placeholder="5">')+
 '<label class="checkrow"><input type="checkbox" id="readAfter">'+L('Készíts Get láncot ehhez a paraméterhez is.','Also create a Get chain for this parameter.')+'</label>',
 old?L('Bemenet mentése','Save input'):L('Verem létrehozása','Create stack'),()=>{
  let t=g.nodes[$('inputValue').value],k=$('inputKey').value;
  if($('inputNumber').value!==''){
   const v=Number($('inputNumber').value);
   ensure(int32(v),()=>L('Egész szám szükséges.','Enter an integer.'));
   t=pooled(g,v,fn);
  }
  if(old&&!idx)fail(L('A meglévő verem hibás. Kösd be a StackFrame.input élt.','The existing stack is incomplete. Connect StackFrame.input first.'));
  const inputs=idx||makeStack(g,fn).index;
  if(t)inputs.links[k]=t.id;
  if($('readAfter').checked)selected=stackInput(g,fn,k).id;
  else selected=fn.id;
  if(g.example==='recursion'&&g.entryFn===fn.id&&k===K.input&&t)g.argument=t.id;
  setTab('stack');
 });
 if(idx)$('inputKey').onchange=()=>{
  $('inputNumber').value='';
  $('inputValue').value=idx.links[$('inputKey').value]||'';
 };
}
function readStackDialog(fn){
 confirmForm(L('Kiolvasás a veremből','Read from stack'),'<p>'+L('A szerkesztő négy valódi Get utasítást kapcsol össze. Az utolsó Get használható kifejezésként.','This builds four connected Get instructions. Use the final Get as an expression.')+'</p>'+
 rowField(L('Forrás','Source'),'<select id="indexName"><option>input</option><option>localVars</option></select>')+
 selectField('stackKey',L('Kulcs','Key'),allKeys(),K.input),L('Get lánc létrehozása','Build Get chain'),()=>{
  const name=$('indexName').value,key=$('stackKey').value;
  if(name==='localVars'){
   const index=target(g,fn,'localVars')||near(g,fn,'Index','localVars');
   slot(fn,'localVars',index);index.links[key]=T.Var;
   const node=target(g,fn,'stack'),frame=node&&target(g,node,'value');
   if(frame)ensureLocals(g,fn,frame,(k,label)=>near(g,frame,k,label));
  }
  selected=stackInput(g,fn,key,name==='localVars').id;
 });
}
function addArgument(n){
 const isBlock=n.kind==='Block',isCall=n.kind==='Call';
 const targets=users(g).filter(t=>t!==n);
 if(!targets.length)return notify(L('Előbb adj hozzá egy célsejtet.','Add a target cell first.'));
 const body=isBlock?'':selectField('paramKey',L('Paraméter kulcsa','Parameter key'),allKeys(),K.input);
 confirmForm(isBlock?L('Utasítás a blokk végére','Append statement'):L('Argumentum hozzáadása','Add argument'),
 body+selectField('paramValue',isBlock?L('Utasítás','Statement'):L('Kifejezés vagy érték','Expression or value'),targets),
 L('Hozzáadás','Add'),()=>{
  const t=g.nodes[$('paramValue').value];
  if(isBlock)addStatement(g,n,t);
  else{
   const params=isCall?(target(g,n,'parameters')||near(g,n,'Parameters','args')):n;
   if(isCall)slot(n,'parameters',params);
   const k=$('paramKey').value;
   params.links[k]=(referenceNeeded({kind:'Parameters'},k,t)?refCell(g,params,t):t).id;
  }
  selected=n.id;
 });
}
function enhanceInspector(n){
 if(!n||n.sys||n.temp)return;
 const box=$('inspector'),boxButtons=document.createElement('div');
 boxButtons.className='builderControls';
 function button(id,text,action){
  const btn=document.createElement('button');btn.className='outline';btn.id=id;btn.textContent=text;btn.disabled=!!pending();btn.onclick=action;boxButtons.append(btn);
 }
 if(n.kind==='Function'){
  button('makeStack',n.links[K.stack]?L('Verem bemenetei','Stack inputs'):L('Verem létrehozása','Create stack'),()=>configureStack(n));
  button('readStack',L('Kiolvasás a veremből','Read from stack'),()=>readStackDialog(n));
 }
 if(['Call','Parameters','Block'].includes(n.kind))button('append',n.kind==='Block'?L('Utasítás hozzáfűzése','Append statement'):L('Argumentum hozzáadása','Add argument'),()=>addArgument(n));
 if(n.kind==='Object'){
  const own=users(g).filter(x=>x.kind==='Class');
  if(own.length){
   boxButtons.innerHTML=selectField('customType','__type__',[g.nodes[T.Object],...own],n.links[K.__type__]);
   const sel=boxButtons.querySelector('select');sel.disabled=!!pending();
   sel.onchange=()=>edit(()=>n.links[K.__type__]=sel.value);
  }
 }
 if(boxButtons.children.length)box.querySelector('.fields').prepend(boxButtons);
 if(n.kind==='String')box.querySelector('.inputedit').parentElement.querySelector('.label').textContent=L('Szöveg','String value');
 if(g.example==='recursion'&&n.id===g.entryFn){
  const el=document.createElement('div');el.className='recursionHint';
  el.innerHTML='<code>n ≥ 1 ? n × factorial(n − 1) : 1</code><p>'+L('Az áttekintésben a szaggatott nyilak több élből álló útvonalakat jelölnek. A teljes gráfon az összes segédsejt szerkeszthető.','In the overview, dashed arrows summarize multi-edge paths. Switch to the full graph to edit every helper cell.')+'</p>';
  box.querySelector('.links').before(el);
 }
}
function frameValues(idx,locals=false){
 if(!idx)return '';
 return fields(idx).map(key=>{
  let value=g.nodes[idx.links[key]];
  if(locals&&value?.kind==='Var')value=target(g,value,'value');
  return esc(title(g.nodes[key]))+' = <b>'+esc(value?title(value):'∅')+'</b>';
 }).join(' · ');
}
function savedEdges(records){
 const rows=records.map(record=>{
  const cell=getEdge(record,'target'),key=getEdge(record,'key'),value=getEdge(record,'value');
  const targetName=label(cell)||label(typeOf(cell));
  const result=value?jump(value,label(value)||label(typeOf(value))):'<small>'+L('Hiányzó él','Absent edge')+'</small>';
  return '<li data-saved="'+record+'"><div>'+jump(cell,targetName)+'<b>·</b>'+jump(key)+'<span>→</span>'+result+'</div>'+
   jump(record,'#'+record)+'</li>';
 }).join('');
 return '<section id="savedEdges"><h3>'+L('Felfüggesztett hívás','Suspended call')+'</h3>'+
  '<p>'+L('Célsejt · kulcs → mentett érték','Target · key → saved value')+'</p><ul>'+rows+'</ul></section>';
}
function showStack(){
 const pane=$('stackPane'),stack=framesIn(g,runtime,selected);
 const entry=g.nodes[runtime?.root||g.entryFn||g.start],output=entry&&target(g,entry,'value');
 const rows=stack.map(({node,frame,fn,inputs,locals,saved},i)=>{
  const args=frameValues(inputs),vars=frameValues(locals,true);
  return '<button class="frameCard'+(i===0?' topFrame':'')+'" data-frame="'+frame.id+'"><strong><span>#'+(stack.length-i)+'</span> '+esc(fn?title(fn):'?')+'</strong><span>'+(args||L('Nincs argumentum','No arguments'))+'</span>'+
   (vars?'<span>localVars · '+vars+'</span>':'')+'<small>'+node.id+' → '+frame.id+(saved?' · '+saved.records.length+' '+L('mentett él','saved edges'):'')+'</small></button>';
 });
 const latest=last();
 pane.innerHTML='<div class="stackSummary"><strong>'+L('Mélység','Depth')+' '+stack.length+'</strong><span>'+L('Csúcs','Peak')+' '+(runtime?.peak||stack.length)+'</span>'+
 (output&&!pending()?'<b>→ '+esc(title(output))+'</b>':'')+'<span class="eventText">'+(latest?esc(latest.text):L('A legfelső keret balra látható.','The top frame appears on the left.'))+'</span></div>'+
 '<div class="frameList">'+(rows.join('')||'<span>'+L('Nincs aktív keret. A Function tulajdonságainál kézzel is létrehozhatsz egy vermet.','No active frame. Create a stack in the properties of a Function cell.')+'</span>')+'</div>';
 pane.querySelectorAll('[data-frame]').forEach(btn=>btn.onclick=()=>{
  stop();controls();
  const d=stack.find(z=>z.frame.id===btn.dataset.frame);
  const fieldsList=(obj)=>obj?fields(obj).map(k=>'<div class="fieldrow"><code>'+esc(title(g.nodes[k]))+'</code><span>'+esc(title(g.nodes[obj.links[k]])+' · '+obj.links[k])+'</span></div>').join(''):'';
  modal('StackFrame · '+d.frame.id,pinButton(liveId(d.frame.id))+'<h3>ListNode · '+d.node.id+'</h3>'+fieldsList(d.node)+'<h3>StackFrame</h3>'+fieldsList(d.frame)+'<h3>input</h3>'+fieldsList(d.inputs)+
   (d.locals?'<h3>localVars</h3><p>'+frameValues(d.locals,true)+'</p>':'')+
   (d.saved?savedEdges(d.saved.records):'')+
   ('<div class="actions"><button class="outline" id="viewFrame">'+L('Keret kijelölése','Select frame')+'</button></div>'));
  if(d.saved)$('savedEdges').onclick=e=>{
   const id=Number(e.target.closest('[data-jump]')?.dataset.jump);
   if(id)openExplorer(null,id);
  };
  if($('viewFrame'))$('viewFrame').onclick=()=>{dlg.close();stackView=true;types=false;select(d.frame.id);fit();if(mobileLayout())rail('right')};
 });
}
async function showTests(){
 try{
  stop();controls();
  modal('RecursiveCall','<p>'+L('A C++ tesztek futnak…','Running C++ tests…')+'</p>');
  const result=await request({tests:true,stability:true});
  if(!result||!dlg.open)return;
  const rows=result.tests.rows,passes=rows.filter(row=>row.pass).length;
  modal('RecursiveCall · '+passes+' / '+rows.length,'<p>'+L('A C++ TestLib fordított factorial metódusa. A teszt minden hívás után törli a vermet, és az utolsó tíz hívásnál a sejtszámot is ellenőrzi.','The compiled C++ TestLib factorial method. The stack is cleared after every call. The last ten calls also check the cell count.')+'</p><p>BasicControlOpTest ✓ · '+stabilityText(result)+'</p>'+
   '<table class="checks"><thead><tr><th>n</th><th>'+L('Várt','Expected')+'</th><th>'+L('Kapott','Actual')+'</th><th>'+L('Mélység','Depth')+'</th><th>'+L('Verem','Stack')+'</th><th>'+L('Teszt','Test')+'</th></tr></thead><tbody>'+
   rows.map(row=>'<tr><td>'+row.input+'</td><td>'+row.expected+'</td><td>'+esc(row.value??'—')+'</td><td>'+row.depth+'</td><td>'+(row.clean?'✓':'×')+'</td><td class="'+(row.pass?'good':'bad')+'">'+(row.pass?'✓':'×')+'</td></tr>').join('')+'</tbody></table>'+source('tests/CellTest.cc',745,'CellTest.cc')+' · '+source('tests/TestLib.cc',47,'TestLib.cc'));
 }catch(e){modal('RecursiveCall','<p>'+esc(e.message)+'</p>')}
}
function updateRunner(){
 const stack=framesIn(g,runtime,selected),recursive=g.example==='recursion';
 $('stackTab').innerHTML=icon('layers',16)+'<span>'+L('Verem','Stack')+'</span><small>'+stack.length+'</small>';
 const hasFn=!!g.focus||recursive||g.example==='call'||stack.length||['Call','Function'].includes(current()?.kind);
 $('runner').hidden=!hasFn;
 $('showStack').hidden=!stack.length;
 $('showStack').textContent=stackView?L('Programgráf','Program graph'):L('Veremgráf','Stack graph');
 $('showStack').title=L('A verem teteje, az előző elemek, a keretek és a bemenetek','Stack top, previous list nodes, frames and inputs');
 $('showStack').setAttribute('aria-pressed',String(stackView));
 $('quickRecursion').textContent='RecursiveCall';
 $('quickRecursion').title=L('Faktoriális és hívási verem','Factorial and call stack');
 const caption=L('Futtatás a végéig','Run to end');
 $('fast').title=caption+' (Shift+Enter)';$('fast').setAttribute('aria-label',caption);
 $('fast').disabled=$('step').disabled;
 $('viewGraph').hidden=!g.focus||stackView;$('viewGraph').textContent=g.compact?L('Teljes gráf','Full graph'):L('Áttekintés','Overview');
 $('nextCall').textContent=L('Keretlépés','Frame step');$('nextCall').title=L('Következő hívás vagy visszatérés','Next call or return');
 $('nextCall').disabled=$('fast').disabled;
 $('runTests').hidden=!recursive;$('runTests').disabled=!!pending()||executing;$('runTests').textContent=L('17 teszt','17 tests');
 $('factorField').hidden=!recursive;$('factorN').disabled=!!pending();
 if(recursive&&document.activeElement!==$('factorN'))$('factorN').value=g.nodes[g.argument]?.num??'';
 const fn=g.nodes[runtime?.root||g.entryFn||g.start],value=fn&&target(g,fn,'value');
 $('runEntry').hidden=!g.focus;
 $('runEntry').disabled=!!pending()||executing;
 $('runEntry').innerHTML=icon('play',13) +esc(recursive?'factorial':g.example==='call'?'twice':title(g.nodes[g.entryFn]));
 $('runEntry').title=L('A példa futtatása a végéig','Run the example to completion');
 $('outcome').textContent=runtime?.done&&value?'= '+title(value):'';
 if(g.methodInput&&runtime?.root===g.entryFn){
  const {receiver,key,initial}=g.methodInput;
  const present=!!g.nodes[receiver]?.links[key];
  $('outcome').textContent=title(g.nodes[key])+' · '+(present?L('jelen van','present'):initial?L('törölve','removed'):L('hiányzik','absent'))
 }
 $('outcome').hidden=!$('outcome').textContent;
 if(tab==='stack')showStack();
}
function applyFactor(){
 const value=$('factorN').valueAsNumber;
 if(!int32(value)||value<0||value>12){
  $('factorN').value=g.nodes[g.argument]?.num??'';
  notify(L('Adj meg egy egész számot 0 és 12 között.','Enter an integer from 0 to 12.'));return;
 }
 if(pending())return;
 edit(()=>{if(!assignInput(g,value))notify(L('Hiányzik az input.','Missing input.'));selected=g.start;delete g.nodes[g.entryFn].links[K.value]});
}
$('quickRecursion').onclick=()=>loadGraph(demo('recursion'));
$('viewGraph').onclick=()=>{g.compact=!g.compact;if(g.compact)types=false;render(true)};
$('runTests').onclick=showTests;
$('nextCall').onclick=()=>runFast(true);
$('runEntry').onclick=()=>{selected=g.start;setTab('stack');runFast()};
$('factorN').onchange=applyFactor;
$('factorN').onkeydown=e=>{if(e.key==='Enter')e.target.blur()};
function callHelp(){
 return '<h3>'+L('Függvények és hívási verem','Functions and the call stack')+'</h3>'+
 L('<p>A <b>RecursiveCall</b> példában állítsd be az n értékét (0–12). A <b>Keretlépés</b> a következő hívásnál vagy visszatérésnél áll meg. A <b>Veremgráf</b> gomb a verem tetejétől mutatja a previous, value és input éleket. A <b>Verem</b> lapon a kártyákra kattintva láthatod az egyes kereteket. A <b>17 teszt</b> az eredeti bemenetekkel ellenőrzi a gráfot.</p>',
 '<p>Open <b>RecursiveCall</b> and set n from 0 to 12. <b>Frame step</b> stops at the next call or return. Choose <b>Stack graph</b> to see the previous, value and input edges from the top of the stack. Click a card in <b>Stack</b> to inspect that frame. <b>17 tests</b> runs the compiled C++ example.</p>')+
 '<pre class="syntax">Function.stack → ListNode\n  .value → StackFrame\n    .method → Function\n    .input → Index\n    .localVars → Index</pre>'+
 L('<p>Kézi építéshez vegyél fel egy <b>Function</b> sejtet. A <b>Verem létrehozása</b> ablakban adj meg bemeneti számot és jelöld be a Get láncot. Az utolsó Get sejtre kösd egy <b>Return</b> result élét. A Function op élét irányítsd a Return sejtre, majd aktiváld a Function sejtet.</p><p>Az elemek külön is létrehozhatók. Az alsó üres ListNode next éle és a felső previous éle egymásra mutat. A felső ListNode value éle a keret. A keret input indexére közvetlenül az értéket kösd.</p>',
 '<p>To build a function, add a <b>Function</b> cell. Choose <b>Create stack</b>, enter a number and check the Get chain option. Connect the result of a <b>Return</b> to the last Get, and the op edge of Function to Return. Activate Function.</p><p>You can also create the components individually. Connect the bottom ListNode to the top ListNode with next, and connect previous back to the bottom. The upper value points to the frame. Use raw values in the input index.</p>')+
 L('<p>A <b>Call</b> method bemenetére válassz függvényt. A szerkesztő ConstVar hivatkozást hoz létre. Az <b>Argumentum hozzáadása</b> a kulcsot és a kiértékelendő kifejezést a parameters sejtbe teszi. A parentFunction a hívó. Önálló Call esetén elhagyható. Szöveges metódusnévnél a self típusának methods indexe adja meg a függvényt.</p>',
 '<p>Choose a function for the <b>Call</b> method input. The editor adds a ConstVar reference. Use <b>Add argument</b> to put a key and an expression in parameters. The parentFunction is the caller. A standalone Call can omit it. A string method name uses the methods index on the type of self.</p>')+
 L('<p>A kettős háromszög (Shift+Enter) a végéig futtat. A bemutató korlátai 500 szerkeszthető sejt, 64 egymásba ágyazott hívás és 20 000 lépés. A napló az utolsó 300 lépést mutatja. Futás közbeni mentéskor a kiinduló gráfot kapod.</p>',
 '<p>The double triangle (Shift+Enter) runs to completion. The editor allows 500 editable cells, 64 nested calls and 20,000 steps. The log shows the last 300 steps. Saving during a run exports the starting graph.</p>')+source('tests/CellTest.cc',745,'RecursiveCall')+' · '+source('Cells.cc',442,'Object::createStack');
}

// A projection of the live stack. It uses the same IDs and links as the inspector.
// Keep shared values and methods unique, even when recursion reuses their cells.
let stackView=false;
function stackGraph(){
 const stack=framesIn(g,runtime,selected);
 if(!stack.length)return null;
 const projection=new Map(),edges=[];
 function place(n,x,y){
  if(n&&!projection.has(n.id))projection.set(n.id,{...n,x:x*295,y:y*155});
 }
 function edge(a,k,b){
  if(a&&b&&a.links[k]===b.id)edges.push([a.id,k,b.id]);
 }
 const top=stack[0];
 place(top.fn,0,0);
 edge(top.fn,K.stack,top.node);
 let y=0;
 for(const {node,frame,inputs} of stack){
  place(node,1,y);place(frame,2,y);place(inputs,3,y);
  edge(node,K.value,frame);edge(frame,K.input,inputs);
  const keys=inputs?fields(inputs):[];
  // A shared receiver is shown in the frame cards and in the inputs inspector.
  const params=keys.filter(k=>k!==K.self||keys.length===1);
  let dy=0;
  for(const key of params){
   const value=g.nodes[inputs.links[key]];
   if(!value)continue;
   if(!projection.has(value.id))place(value,4,y+dy++);
   edge(inputs,key,value);
  }
  y+=Math.max(dy,1);
 }
 const sentinel=target(g,stack.at(-1).node,'previous');
 place(sentinel,1,y);
 for(const {node} of stack)edge(node,K.previous,target(g,node,'previous'));
 const links=edges.map(([a,key,b])=>({a:projection.get(a),b:projection.get(b),key})).filter(l=>l.a&&l.b);
 return {nodes:[...projection.values()],links};
}
$('showStack').onclick=()=>{
 stackView=!stackView;
 if(stackView){types=false;setTab('stack')}
 render(true);
};

const actions={
 fast:()=>runFast(),stackTab:()=>setTab('stack'),
 step:()=>{endWire();stop();tick()},play:()=>autoplay(),reset,
 undo:()=>restore(undoList,redoList),redo:()=>restore(redoList,undoList),
 arrange,hand:()=>setMode('hand'),cursor:()=>setMode('cursor'),fit,
 plus:()=>zoom(camera.s*1.17),minus:()=>zoom(camera.s/1.17),percent:()=>zoom(1),
 types:()=>{stackView=false;types=!types;if(types)g.compact=false;if(current()?.sys)selected=g.start;render(true)},
 examples,openExamples:examples,files,help,remove,blank:()=>loadGraph(demo('blank')),
 leftOpen:()=>rail('left'),rightOpen:()=>rail('right'),shade:()=>rail(),
 logTab:()=>setTab('log'),codeTab:()=>setTab('code'),fold:()=>togglePanel('monitor'),maximize,
 speed:()=>{speed=({0.5:1,1:2,2:4,4:0.5})[speed];controls()}
};
for(const [id,fn] of Object.entries(actions))$(id).onclick=()=>fn();
document.querySelectorAll('.closeRail').forEach(b=>b.onclick=()=>rail());
document.addEventListener('keydown',e=>{
 if(dlg.open||e.target.matches('input,select,textarea'))return;
 const key=e.key.toLowerCase();
 if(key==='escape'){if(!wire&&!q('aside.open')&&maximized)maximize();endWire();rail();return}
 if(key==='enter'&&e.shiftKey){e.preventDefault();runFast();return}
 if(key==='f'&&e.shiftKey){e.preventDefault();maximize();return}
 if(key===' '&&e.target.closest('button'))return;
 const action=e.ctrlKey||e.metaKey?(key==='z'?e.shiftKey?'redo':'undo':key==='y'?'redo':null):
 ({' ':'play',arrowright:'step',f:'fit',h:'hand',v:'cursor',delete:'remove',r:'reset','?':'help','+':'plus','-':'minus'})[key];
 if(action&&Object.hasOwn(actions,action)){e.preventDefault();if(!$(action).disabled)actions[action]()}
});
// Dimensions are preferences. Clamp the displayed sizes to the available space
// without losing the user's choice on smaller screens or when rotating a phone.
const main=q('main'),work=q('.work'),panelIds=['left','right','monitor'];
const storageKey='InfoCell.panels.v1';
let maximized=false,panelDrag=null;
const panelPrefs={desktop:{},mobile:{}};
try{
 const saved=JSON.parse(localStorage.getItem(storageKey));
 for(const mode of ['desktop','mobile'])for(const id of panelIds){
  const v=saved?.[mode]?.[id];
  if(Number.isFinite(v)&&v>=0)panelPrefs[mode][id]=v;
  if(saved?.[mode]?.[id+'Closed']===true)panelPrefs[mode][id+'Closed']=true;
 }
}catch{}
function savePanels(){try{localStorage.setItem(storageKey,JSON.stringify(panelPrefs))}catch{}}
const mobileLayout=()=>innerWidth<=1030;
const prefs=()=>mobileLayout()?panelPrefs.mobile:panelPrefs.desktop;
const clamp=(v,lo,hi)=>Math.min(hi,Math.max(lo,v));
let bounds={};
function sizePanels(){
 const mobile=mobileLayout(),cfg=prefs(),w=innerWidth,h=innerHeight;
 const available=work.clientHeight-q('.mobilebar').offsetHeight-$('engineBar').offsetHeight-$('runner').offsetHeight;
 const bar=w<=750?44:50;
 const logMax=Math.max(bar+24,available-Math.min(245,Math.ceil(available*.59)));
 const logMin=Math.min(92,logMax);
 const logDefault=h<=540?95:w<=750?clamp(.19*h,126,180):h<=740?126:clamp(.18*h,146,224);
 const space=w-455;
 const leftMin=166,rightMin=225;
 const leftDefault=w<=1190?182:clamp(w*.16,196,242),rightDefault=w<=1190?251:clamp(w*.216,264,340);
 const drawerMax=Math.round(w*.92),drawerDefault=Math.min(310,w*.88);
 const closed=id=>!!cfg[id+'Closed']&&(!mobile||id==='monitor');
 let left=closed('left')?0:clamp(cfg.left??(mobile?drawerDefault:leftDefault),leftMin,mobile?drawerMax:space-(closed('right')?0:rightMin));
 let right=closed('right')?0:clamp(cfg.right??(mobile?drawerDefault:rightDefault),rightMin,mobile?drawerMax:space-left);
 const monitor=closed('monitor')?bar:clamp(cfg.monitor??logDefault,logMin,logMax);
 bounds={
  left:{min:leftMin,max:mobile?drawerMax:space-right,now:left,base:0},
  right:{min:rightMin,max:mobile?drawerMax:space-left,now:right,base:0},
  monitor:{min:logMin,max:logMax,now:monitor,base:bar}
 };
 for(const id of panelIds){
  const element=$(id),handle=$(id+'Resize'),b=bounds[id];
  element.classList.toggle('folded',closed(id));
  main.style.setProperty('--'+(id==='monitor'?'log':id),Math.round(b.now)+'px');
  handle.setAttribute('aria-valuemin',mobile&&id!=='monitor'?b.min:b.base);
  handle.setAttribute('aria-valuemax',Math.round(b.max));
  handle.setAttribute('aria-valuenow',Math.round(b.now));
  handle.setAttribute('aria-valuetext',closed(id)?L('Összecsukva','Collapsed'):Math.round(b.now)+L(' képpont',' pixels'));
  handle.title=closed(id)?L('Kattints a panel kinyitásához, vagy húzd a szélét.','Click to open the panel or drag its edge.'):L('Húzd a méretezéshez. Dupla kattintás az alapmérethez.','Drag to resize. Double-click to reset the size.');
 }
 const folded=closed('monitor');
 $('fold').setAttribute('aria-expanded',!folded);
 $('fold').title=folded?L('Napló kinyitása','Expand log'):L('Napló összecsukása','Collapse log');
}
function setPanel(id,px){
 const cfg=prefs(),b=bounds[id];
 const close=(!mobileLayout()||id==='monitor')&&px<(b.min+b.base)/2;
 cfg[id+'Closed']=close;
 if(!close)cfg[id]=Math.round(clamp(px,b.min,b.max));
 sizePanels();
}
function togglePanel(id){
 if(mobileLayout()&&id!=='monitor'){rail();return}
 const cfg=prefs();cfg[id+'Closed']=!cfg[id+'Closed'];sizePanels();savePanels();
}
function defaultPanel(id){
 const cfg=prefs();delete cfg[id];delete cfg[id+'Closed'];sizePanels();savePanels();
}
function maximize(){
 maximized=!maximized;rail();main.classList.toggle('maximized',maximized);
 updateMaximizeButton();fit();
}
function updateMaximizeButton(){
 const b=$('maximize');
 b.setAttribute('aria-pressed',maximized);
 b.innerHTML=icon(maximized?'shrink':'maximize');
 b.title=maximized?L('Panelek visszaállítása (Esc)','Restore panels (Esc)'):L('Diagram nagyítása a teljes munkaterületre (Shift+F)','Expand graph to fill the workspace (Shift+F)');
 b.setAttribute('aria-label',b.title);
}
for(const id of panelIds){
 const handle=$(id+'Resize'),vertical=id!=='monitor',sign=id==='left'?1:-1;
 const axis=e=>vertical?e.clientX:e.clientY;
 handle.addEventListener('pointerdown',e=>{
  if(e.button!==0||panelDrag)return;
  e.preventDefault();handle.focus({preventScroll:true});handle.setPointerCapture(e.pointerId);
  panelDrag={id,pointer:e.pointerId,start:axis(e),size:bounds[id].now,moved:false,wasClosed:$(id).classList.contains('folded')};
  handle.classList.add('dragging');document.body.style.cursor=vertical?'col-resize':'row-resize';
  document.body.classList.add('resizing');
 });
 handle.addEventListener('pointermove',e=>{
  const d=panelDrag;
  if(!d||d.id!==id||d.pointer!==e.pointerId)return;
  const delta=sign*(axis(e)-d.start);
  if(!d.moved&&Math.abs(delta)<3)return;
  d.moved=true;
  setPanel(id,d.size+delta);
 });
 function finish(e){
  const d=panelDrag;
  if(!d||d.id!==id||d.pointer!==e.pointerId)return;
  panelDrag=null;handle.classList.remove('dragging');document.body.style.cursor='';
  document.body.classList.remove('resizing');
  if(d.wasClosed&&!d.moved&&e.type==='pointerup')togglePanel(id);
  else savePanels();
 }
 for(const type of ['pointerup','pointercancel','lostpointercapture'])handle.addEventListener(type,finish);
 handle.addEventListener('dblclick',e=>{e.preventDefault();defaultPanel(id)});
 handle.addEventListener('keydown',e=>{
  const b=bounds[id],neg=vertical?'ArrowLeft':'ArrowUp',pos=vertical?'ArrowRight':'ArrowDown';
  if(!['ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Enter','Home','End',' '].includes(e.key))return;
  e.preventDefault();e.stopPropagation();
  if(e.key==='Enter'||e.key===' ')return togglePanel(id);
  if(e.key==='Home')setPanel(id,b.base);
  if(e.key==='End')setPanel(id,b.max);
  if(e.key===neg||e.key===pos){
   const delta=(e.key===neg?-1:1)*sign*(e.shiftKey?48:12);
   let size=b.now+delta;
   if(b.now===b.base&&delta>0)size=b.min;
   if(b.now===b.min&&delta<0)size=b.base;
   setPanel(id,size);
  }
  savePanels();
 });
}

function layout(){
 const runs=q('.runs');
 if(innerWidth<=750){if(runs.parentNode!==$('mobileRuns'))$('mobileRuns').append(runs)}
 else if(runs.parentNode===$('mobileRuns'))q('.headmain').insertBefore(runs,q('.headmain>.sep'));
 if(innerWidth>1030)rail();
 sizePanels();
 if(autoFit)fit();
}
window.addEventListener('resize',layout);
let lastWidth=board.clientWidth,lastHeight=board.clientHeight,lastRunnerHeight=$('runner').offsetHeight;
const boardObserver=new ResizeObserver(()=>{
 if(lastRunnerHeight!==$('runner').offsetHeight){
  lastRunnerHeight=$('runner').offsetHeight;
  sizePanels();
 }
 const w=board.clientWidth,h=board.clientHeight;
 if(autoFit)fit();
 else{
  // Preserve the graph point in the middle when the user has panned or zoomed.
  camera.x+=(w-lastWidth)/2;camera.y+=(h-lastHeight)/2;transform();
 }
 lastWidth=w;lastHeight=h;
});
boardObserver.observe(board);boardObserver.observe($('runner'));

layout();library();if(g.focus)setTab('stack');render(true);

// The language button works from file:// without fetching another document.
function syncLanguageButton(){
 const b=$('language');
 b.lang=L('en','hu');
 b.textContent=b.lang.toUpperCase();
 b.title=L('Switch to English','Váltás magyarra');
 b.setAttribute('aria-label',b.title);
}
$('language').onclick=()=>{
 englishUI=!englishUI;
 document.documentElement.lang=L('hu','en');
 switchLabels();syncLanguageButton();localizeCatalog();
 $('toast').hidden=true;
 $('speak').textContent=last()?.text||'';
 sizePanels();updateMaximizeButton();library();render();
 if(wire)startWire(wire.n,wire.key);
};
syncLanguageButton();


initEngine();
