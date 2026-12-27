"""Builds the models of the outposts: SourceArt/Outposts/Meshes/<name>.fbx and Tools/Outposts/meshes.json. Works without Blender.
    python Tools/Outposts/meshes.py [part of a name ...] [--sheet FILE.jpg]   --sheet draws the models instead of writing them
"""
import json, os, sys, time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import m_outpost, m_houses, m_yard   # noqa: they register the models
import kit
ROOT = Path(__file__).resolve().parents[2]; OUT = ROOT / 'SourceArt' / 'Outposts' / 'Meshes'


def one(job):
    name, write = job; cat, n, f, i, count, opts = next(r for r in kit.ALL if r[1] == name and r[0] == 'Outposts'); m = kit.build(cat, n, f, i, count, opts); d = m.data()
    if write: import fbx_export; fbx_export.run(('Meshes', n, d, str(OUT.parent), False))
    lo, hi = d['pos'].min(0), d['pos'].max(0); r3 = lambda v: [round(float(q), 3) for q in v]
    return n, dict(cat=cat, size=r3(hi - lo), min=r3(lo), max=r3(hi), tris=int((d['count'] - 2).sum()), hulls=len(m.hulls), mats=[kit.MATS[k] for k in sorted(set(d['mat'].tolist()))])


def main():
    args = sys.argv[1:]; file = Path(__file__).with_name('meshes.json'); sheet = None
    if '--sheet' in args: k = args.index('--sheet'); sheet = args[k + 1]; del args[k:k + 2]
    names = [r[1] for r in kit.ALL if r[0] == 'Outposts' and (not args or any(w.lower() in r[1].lower() for w in args))]
    if sheet: import outlook; outlook.sheet(names, sheet); return
    t = time.time(); info = json.loads(file.read_text(encoding='utf8')) if file.exists() and args else {}
    with ProcessPoolExecutor(min(6, os.cpu_count() // 2)) as pool: info.update(dict(pool.map(one, [(n, True) for n in names])))
    file.write_text(json.dumps(dict(sorted(info.items())), indent=0, ensure_ascii=False), encoding='utf8'); print('%d models, %d triangles, %.0f s' % (len(names), sum(info[n]['tris'] for n in names), time.time() - t))


if __name__ == '__main__': main()
