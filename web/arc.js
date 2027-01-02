const arcColors=['black','blue','red','green','yellow','grey','fuschia','orange','teal','brown'];
const colorsHex=['#000000','#0074D9','#FF4136','#2ECC40','#FFDC00','#AAAAAA','#F012BE','#FF851B','#7FDBFF','#870C25'];
const arcData={tasks:new Map(),solutions:new Map(),id:''};
function selectedTask(){
 const taskId=arcData.id;
 if(!taskId)return {};
 return {taskId,task:arcData.tasks.get(taskId),outputs:arcData.solutions.get(taskId)}
}
function colorOf(id){
 const name=label(getEdge(id,'color')).split('::').pop();
 return arcColors.indexOf(name)
}
function pixelView(id){
 return '<span class="swatch" style="background:'+colorsHex[colorOf(id)]+'"></span> '+props(id,['x','y','color','left','right','up','down'])
}
function gridView(id){
 if(!id)return '<div class="gridEmpty">'+L('Nincs megadott kimenet','No output provided')+'</div>';
 const width=Number(label(getEdge(id,'width'))),height=Number(label(getEdge(id,'height')));
 const pixels=listValues(getEdge(id,'pixels'));
 if(!width||!height||pixels.length!==width*height)return props(id,['width','height','pixels']);
 return '<div class="gridCard">'+jump(id,width+' × '+height)+pinButton(id)+'<div class="pixels" style="grid-template-columns:repeat('+width+',1fr);max-width:'+Math.min(290,width*42)+'px">'+pixels.map(p=>{
  const color=colorOf(p),text='('+label(getEdge(p,'x'))+', '+label(getEdge(p,'y'))+') · '+color+' · #'+p;
  return '<button style="background-color:'+colorsHex[color]+'" data-jump="'+p+'" title="'+esc(text)+'" aria-label="'+esc(text)+'"></button>'
 }).join('')+'</div></div>'
}
function arcBody(){
 const root=session?.taskRoot;
 if(!root)return '';
 const section=(k,title)=>'<h3>'+title+'</h3>'+listValues(getEdge(root,k)).map((item,i)=>
  '<div class="arcPair">'+jump(item,'#'+(i+1))+'<div class="pair">'+gridView(getEdge(item,'input'))+'<b>→</b>'+(k==='tests'&&getEdge(item,'output')?'<details class="testOutput"><summary>'+L('Megoldás','Solution')+'</summary>'+gridView(getEdge(item,'output'))+'</details>':gridView(getEdge(item,'output')))+'</div></div>').join('');
 return '<div class="browserHead">'+jump(root,arcData.id)+pinButton(root)+'<span>'+L('Bemenet → Kimenet','Input → Output')+'</span></div>'+
 section('examples',L('Tanítópárok','Training pairs'))+section('tests',L('Tesztpárok','Test pairs'))
}
function validateGrid(a){
 if(!Array.isArray(a)||a.length<1||a.length>30||!Array.isArray(a[0])||!a[0].length||a[0].length>30||
 a.some(row=>!Array.isArray(row)||row.length!==a[0].length||row.some(c=>!Number.isInteger(c)||c<0||c>9)))
  throw Error(L('Hibás rács. 1–30 sor és oszlop, 0–9 közötti egész színek szükségesek.','Invalid grid. Use 1–30 rows and columns and integer colors from 0 to 9.'))
}
function readArc(files){
 const tasks=new Map(arcData.tasks),solutions=new Map(arcData.solutions);
 let first;
 for(const [name,data] of files){
  if(!data||typeof data!=='object'||Array.isArray(data)||!Object.keys(data).length)throw Error('ARC-AGI JSON · '+name);
  const items=Array.isArray(data.train)?[[name.replace(/\.json$/i,''),data]]:Object.entries(data);
  for(const [id,item] of items){
   if(!id||!item)throw Error('ARC-AGI · '+name);
   if(Array.isArray(item)){
    if(!item.length)throw Error('ARC-AGI · '+id);
    item.forEach(validateGrid);solutions.set(id,item);
   }else{
    for(const part of ['train','test']){
     if(!Array.isArray(item[part])||!item[part].length)throw Error(id+' · '+part);
     for(const pair of item[part]){
      validateGrid(pair?.input);
      if(part==='train'||'output' in pair)validateGrid(pair.output)
     }
    }
    tasks.set(id,item);first??=id
   }
  }
 }
 for(const [id,outputs] of solutions)if(tasks.has(id)&&tasks.get(id).test.length!==outputs.length)
  throw Error(id+' · '+L('Eltér a tesztek és megoldások száma.','Test and solution counts differ.'));
 arcData.tasks=tasks;arcData.solutions=solutions;
 return first||arcData.id||tasks.keys().next().value||''
}
function openArc(){
 modal('ARC-AGI · TaskSet','<div id="arcPanel"><div class="importRow">'+
  '<button class="primary" id="arcFiles">'+icon('plus',15)+L('JSON betöltése','Load JSON')+'</button>'+
  '<input hidden type="file" id="arcFile" multiple accept=".json,application/json"><button class="outline" id="arcSample">'+L('Példafeladat','Sample task')+'</button>'+
  '<button id="arcClear" class="outline">'+L('Ürítés','Clear')+'</button></div>'+
  '<p>'+L('Válassz egy vagy több feladatot, challenges vagy solutions fájlt. Az azonosító kapcsolja össze a feladatot és a megoldást. A fájlok a böngészőben maradnak.','Choose individual tasks, challenges or solutions files. Tasks and solutions are matched by ID. Files stay in your browser.')+'</p>'+
  '<select id="taskSelect" aria-label="Task"></select><p id="arcCount"></p><div id="arcMsg" role="status"></div><div id="arcBody"></div></div>');
 function refreshSelect(){
  $('taskSelect').innerHTML=Array.from(arcData.tasks.keys(),id=>'<option value="'+esc(id)+'">'+esc(id)+(arcData.solutions.has(id)?' ✓':'')+'</option>').join('');
  $('taskSelect').value=arcData.id;
  $('taskSelect').hidden=!arcData.tasks.size;
  $('arcClear').hidden=!arcData.tasks.size&&!arcData.solutions.size;
  $('arcCount').textContent=arcData.tasks.size+L(' feladat · ',arcData.tasks.size===1?' task · ':' tasks · ')+arcData.solutions.size+L(' megoldás',arcData.solutions.size===1?' solution':' solutions')+
   (arcData.solutions.size&&!arcData.tasks.size?L(' · Töltsd be a feladatokat is.',' · Load matching tasks to continue.'):'')
 }
 async function load(id){
  if(before)reset();
  arcData.id=id;invalidate();render();
  refreshSelect();$('arcBody').innerHTML='';
  if(!id){$('arcMsg').textContent='';return}
  $('arcMsg').textContent=L('A TaskSet betöltése…','Loading TaskSet…');
  try{
   if(!await ready()||!$('arcBody'))return;
   $('arcMsg').textContent=L('Kattints egy pixelre vagy azonosítóra a sejt megnyitásához.','Click any pixel or ID to inspect its cell.');
   $('arcBody').innerHTML=arcBody()
  }catch(e){if($('arcMsg'))$('arcMsg').textContent=e.message}
 }
 $('arcFile').onchange=async e=>{
  try{
   const files=await Promise.all([...e.target.files].map(async f=>[f.name,JSON.parse(await f.text())]));
   if(files.length&&$('arcBody'))await load(readArc(files))
  }catch(e){if($('arcMsg'))$('arcMsg').textContent=e.message}
  finally{if($('arcFile'))$('arcFile').value=''}
 };
 $('arcFiles').onclick=()=>$('arcFile').click();
 $('arcSample').onclick=()=>load(readArc([['mirror.json',{train:[{input:[[0,2,0],[1,1,0],[3,0,0]],output:[[0,2,0],[0,1,1],[0,0,3]]}],test:[{input:[[4,0,0],[0,8,0],[0,0,6]],output:[[0,0,4],[0,8,0],[6,0,0]]}]}]]));
 $('arcClear').onclick=()=>{arcData.tasks.clear();arcData.solutions.clear();load('')};
 $('taskSelect').onchange=e=>load(e.target.value);
 $('arcBody').onclick=e=>{const btn=e.target.closest('[data-jump]');if(btn)openExplorer(null,Number(btn.dataset.jump))};
 refreshSelect();if(arcData.id)ready().then(r=>{if(r&&$('arcBody'))$('arcBody').innerHTML=arcBody()}).catch(e=>{if($('arcMsg'))$('arcMsg').textContent=e.message})
}
