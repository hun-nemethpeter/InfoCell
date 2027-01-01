function draft(g){
 const symbols=new Map([...Object.entries(K).map(([k,v])=>[v,'@'+k]),...Object.entries(T).map(([k,v])=>[v,'$'+k])]);
 const ref=id=>symbols.get(id)||id;
 return {keys:Object.keys(K),build:users(g).map(n=>{
   const links={};
   for(const k of fields(n)){
    if(active(n)&&(k===K.state||k===K.previous||k===K.lastOp||k===K.currentParam||(k===K.value&&n.kind!=='Set')))continue;
    links[ref(k)]=ref(n.links[k])
   }
   const customType=n.kind==='Object'&&n.links[K.__type__]!==T.Object?ref(n.links[K.__type__]):undefined;
   return {id:n.id,kind:n.kind,label:nodeLabel(n)||'',num:n.num,links,customType};
 })};
}
