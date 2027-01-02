"""Pack the bilingual editor and its Web Worker into two offline HTML files."""
from pathlib import Path
import argparse, base64, json, re
here=Path(__file__).resolve().parent
def read(name): return (here/name).read_text(encoding="utf-8")
parser=argparse.ArgumentParser()
parser.add_argument("build_dir",type=Path)
parser.add_argument("--out",type=Path,default=here.parent/"doc")
args=parser.parse_args()
args.out.mkdir(parents=True,exist_ok=True)
binary=base64.b64encode((args.build_dir/'infocell.wasm').read_bytes()).decode('ascii')
worker=(args.build_dir/'infocell.js').read_text()+'\n'+read('worker.js').replace('@@WASM@@',binary)
source=read('../src/cells/OpActivator.cc')
ops=list(re.finditer(r'^void OpActivator::activateOp(\w+)\(\).*?^}',source,re.M|re.S))
assert len(ops)>=30
code={m.group(1):m[0] for m in ops}
lines={m.group(1):1+source.count('\n',0,m.start()) for m in ops}
js=read('editor.js').replace('@@CPP@@',json.dumps(code)).replace('@@LINES@@',json.dumps(lines))
js=js.replace('@@BRIDGE@@','\n'.join(read(f) for f in ['model.js','bridge.js','views.js','transfer.js','studio.js','lessons.js','custom-lessons.js','finder.js','arc.js']))
js=js.replace('@@WORKER@@',json.dumps(worker)).replace('</script','<\\/script')
for lang in ['hu','en']:
    page=read(lang+'.html').replace('@@STYLE@@',read('views.css')+'\n'+read('finder.css')+'\n'+read('studio.css')).replace('@@JS@@',js)
    notice=read("NOTICE.txt").replace("--","- -")
    page=page.replace("</html>","<!--\n"+notice+"\n-->\n</html>")
    assert not re.search(r'@@\w+@@',page)
    (args.out/('OpActivator.'+lang+'.html')).write_text(page,encoding='utf-8')
