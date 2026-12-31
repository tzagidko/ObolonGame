"""Builds every model of the environment stage and hands them to Blender for shading and FBX export; without Blender fbx_export.py writes the same files.
    .venv/Scripts/python.exe Tools/Env/meshes.py [part of a name ...]
Result: SourceArt/Env/Meshes/<Category>/<name>.fbx and Tools/Env/meshes.json (size, triangles, collision hulls, materials).
"""
import hashlib, os, subprocess, sys, tempfile, time
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from kit import *
if __name__ in ('__main__', '__mp_main__'): import m_station, m_street, m_things, m_plants, m_landmarks, m_stage4   # Tools/Interiors/meshes.py brings its own models
ROOT = HERE.parents[1]
OUT = ROOT / 'SourceArt' / 'Env' / 'Meshes'
BLENDER = r'C:\Program Files\Blender Foundation\Blender 5.0\blender.exe'


def blender(jobs, n, OUT):
    with tempfile.TemporaryDirectory() as tmp:
        def run(k):
            pack = {}
            for j, (cat, name, d) in enumerate(jobs[k::n]):
                for key, v in d.items(): pack[f'{cat}|{name}|{key}'] = v
            file = Path(tmp) / f'{k}.npz'; np.savez(file, **pack)
            p = subprocess.run([BLENDER, '-b', '--factory-startup', '-noaudio', '-P', str(HERE / 'blender_export.py'), '--', str(file), str(OUT)], capture_output=True, text=True, encoding='utf8', errors='replace')
            return p.returncode, [l for l in (p.stdout + p.stderr).splitlines() if 'Error' in l or 'Traceback' in l or l.startswith('OBOLON')]
        with ThreadPoolExecutor(n) as pool: res = list(pool.map(run, range(n)))
    return [r for r in res if r[0] or any('Error' in l or 'Traceback' in l for l in r[1])]


def about(cat, m, d, opts):
    lo, hi = getattr(m, 'plan', (d['pos'].min(0), d['pos'].max(0)))
    return dict(cat=cat, size=[round(float(v), 3) for v in hi - lo], min=[round(float(v), 3) for v in lo], max=[round(float(v), 3) for v in hi], tris=int((d['count'] - 2).sum()), hulls=len(m.hulls), mats=[MATS[k] for k in sorted(set(d['mat'].tolist()))], lods=opts.get('lods', 0), **(dict(drawn=round(float(np.ptp(d['pos'][:, 2])), 3)) if 'tall' in opts else {}))   # drawn: the height of the model itself, when the rooms think it taller


def made(job):
    """One model with all its levels, in a process of its own. A file is written again only when the model or the exporter has changed."""
    import fbx_export
    name, out, was = job; cat, name, f, i, count, opts = next(r for r in ALL if r[1] == name); told, marks = None, {}; code = Path(fbx_export.__file__).read_bytes()
    for lod in range(1 + opts.get('lods', 0)):
        m = build(cat, name, f, i, count, opts, lod); d = m.data(); full = name + ('_LOD%d' % lod if lod else ''); h = hashlib.sha1(code)
        for k in sorted(d): a = np.asarray(d[k]); h.update(f'{k}{a.dtype}{a.shape}'.encode()); h.update(a.tobytes())
        marks[full] = h.hexdigest()
        if marks[full] != was.get(full) or not (Path(out) / cat / (full + '.fbx')).exists(): fbx_export.run((cat, full, d, out, False))
        if lod == 0: told = about(cat, m, d, opts)
    return name, told, marks


def main(OUT=OUT, info_file=HERE / 'meshes.json', want=None):
    want = sys.argv[1:] if want is None else want
    rows = [r for r in ALL if not want or any(w.lower() in r[1].lower() for w in want)]
    assert len({r[1] for r in ALL}) == len(ALL), 'duplicate names'
    info = json.loads(info_file.read_text(encoding='utf8')) if info_file.exists() and want else {}
    if not Path(BLENDER).exists():
        os.environ.setdefault('OPENBLAS_NUM_THREADS', '1'); t = time.time(); kept = ROOT / 'Saved' / 'Models' / ('fbx_%s.json' % info_file.parent.name); was = json.loads(kept.read_text()) if kept.exists() else {}; jobs = [(r[1], str(OUT), {k: v for k, v in was.items() if k.startswith(r[1])}) for r in rows]; new = {}
        if len(jobs) > 12:
            with ProcessPoolExecutor(min(8, len(jobs))) as pool: res = list(pool.map(made, jobs, chunksize=2))
        else: res = [made(j) for j in jobs]
        for name, told, marks in res: info[name] = told; new.update(marks)
        info_file.write_text(json.dumps(dict(sorted(info.items())), indent=0, ensure_ascii=False), encoding='utf8'); kept.parent.mkdir(parents=True, exist_ok=True); kept.write_text(json.dumps(was | new))
        print(f'{len(new)} files, {sum(was.get(k) != v for k, v in new.items())} of them changed, {len(info)} models in the library, {sum(v["tris"] for v in info.values())} triangles, {time.time() - t:.0f} s'); return
    jobs = []
    for cat, name, f, i, count, opts in rows:
        for lod in range(1 + opts.get('lods', 0)):
            m = build(cat, name, f, i, count, opts, lod)
            d = m.data(); full = name + ('_LOD%d' % lod if lod else '')
            jobs.append((cat, full, d))
            if lod == 0: info[name] = about(cat, m, d, opts)
    n = min(8, len(jobs)); t = time.time(); bad = blender(jobs, n, OUT)
    for r in bad[:3]: print('\n'.join(r[1][-12:]))
    info_file.write_text(json.dumps(dict(sorted(info.items())), indent=0, ensure_ascii=False), encoding='utf8')
    done = [j for j in jobs if (OUT / j[0] / (j[1] + '.fbx')).exists()]
    print(f'{len(done)} of {len(jobs)} files, {len(info)} models in the library, {sum(v["tris"] for v in info.values())} triangles, {time.time() - t:.0f} s', 'FAILED' if bad else '')
    sys.exit(bool(bad))


if __name__ == '__main__': main()
