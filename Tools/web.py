from common import *
import base64,subprocess,sys,os
src=ROOT/'Preview'
modules=Path(sys.argv[1] if len(sys.argv)>1 else src/'node_modules').resolve()
esbuild=modules/'.bin'/('esbuild.cmd' if os.name=='nt' else 'esbuild')
js=subprocess.check_output([str(esbuild),str(src/'viewer.js'),'--bundle','--minify','--legal-comments=none'],env={**os.environ,'NODE_PATH':str(modules)}).decode()
lic=(src/'THREE-LICENSE.txt').read_text(encoding='utf8')
def b64(v):return base64.b64encode(v).decode('ascii')
C=city();files=sorted((OUT/'Cells').glob('c*.bin'))
data=b64(gzip.compress(b''.join(f.read_bytes() for f in files)+(OUT/'Runtime'/'Ground.bin').read_bytes(),compresslevel=6))
catalog=read(ROOT/'Modules'/'Catalog.json')
cfg=dict(panelTour=read(G/'PanelTour.json'),catalog=catalog,modules=[b64((ROOT/'Modules'/(m['code']+'.bin')).read_bytes()) for m in catalog],route=read(G/'TestDrive.json'),bound=coords(border().exterior.coords,4),count=len(files),roads=[coords(g.simplify(1).coords,1) for t,g in C if t['group']=='road' and not t['outside'] and t['kind'] in ('primary','secondary','tertiary')],wet=[[coords(r.coords,1) for r in [s.exterior,*s.interiors]] for t,g in C if t['group']=='water' and not t['outside'] for s in [g.simplify(3)]],tex={f.stem[2:]:'data:image/png;base64,'+b64(f.read_bytes()) for f in (ROOT/'SourceArt').glob('T_*.png')})
html=(src/'template.html').read_text(encoding='utf8').replace('__DATA__',data).replace('__CFG__',json.dumps(cfg,ensure_ascii=False,separators=(',',':'))).replace('__JS__','/*'+lic+'*/\n'+js.replace('</script','<\\/script'))
dest=ROOT.parent/'Obolon_Ink.html'
dest.write_text(html,encoding='utf8')
print(dest,dest.stat().st_size)
