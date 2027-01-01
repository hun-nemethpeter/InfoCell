// The generated Emscripten factory and the embedded binary are local to this worker.
const engineReady=createInfoCell({wasmBinary:Uint8Array.from(atob('@@WASM@@'),c=>c.charCodeAt(0)),print:()=>{}})
 .then(module=>new module.InfoCellEngine());
self.onmessage=async({data:{seq,req}})=>{
 try{
  const engine=await engineReady;
  const result=JSON.parse(engine.request(JSON.stringify(req)));
  if(result.error||req.snapshot===false)return postMessage({seq,result});
  // Copy before transferring. The WebAssembly heap must remain attached.
  result.graph=engine.snapshot().slice();
  postMessage({seq,result},[result.graph.buffer]);
 }catch(e){postMessage({seq,result:{error:String(e)}})}
};
