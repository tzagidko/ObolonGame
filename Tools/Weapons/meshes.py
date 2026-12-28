"""Builds weapons, attachments and gear and hands them to Blender for shading and FBX export; without Blender Tools/Env/fbx_export.py writes the same files.
    .venv/Scripts/python.exe Tools/Weapons/meshes.py [part of a name ...] [--sheet FILE.jpg]
Result: SourceArt/Weapons/Meshes/<Category>/<name>.fbx and Tools/Weapons/meshes.json (size, triangles, sockets).
--sheet draws side and three-quarter views instead of the export: a quick look without the engine.
--icons draws SourceArt/Weapons/Icons/T_Icon_<weapon>.png from the same models: pictures for the wheel and the lists.
"""
import os, subprocess, tempfile, time
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from wkit import *
import m_guns, m_kits, m_parts
ROOT = HERE.parents[1]
OUT = ROOT / 'SourceArt' / 'Weapons' / 'Meshes'
BLENDER = r'C:\Program Files\Blender Foundation\Blender 5.0\blender.exe'


def whole(base, extra=()):
    """The gun with its usual parts, for the preview."""
    m = Gun('Guns', base); ALL[base][1](m); at = dict(m.sockets)
    for tail, where in (('Mag', 'Magazine'), ('Bolt', 'Action'), ('Slide', 'Action'), ('Barrels', 'Action'), ('Cylinder', 'Action'), ('Clip', 'Magazine'), ('Stock', 'Stock'), *extra):
        n = tail if tail in ALL else f'{base}_{tail}'
        if n not in ALL or where not in at or (tail == 'Mag' and any(w == 'Magazine' for _, w in extra)) or (tail == 'Stock' and any(w == 'Stock' and t != 'Stock' for t, w in extra)): continue
        x, y, z, pitch, yaw, roll = at[where]
        with m.at(x, y, z, yaw, pitch, roll): ALL[n][1](m)
    return m


def main():
    args = sys.argv[1:]; sheet = None
    if '--sheet' in args: i = args.index('--sheet'); sheet = args[i + 1]; args = args[:i] + args[i + 2:]
    icons = '--icons' in args
    if icons:
        import arsenal
        args = [d['mesh'] for d in arsenal.WEAPONS.values() if d.get('mesh')]; sheet = 'icons'; os.environ['OBOLON_ICON'] = '1'
    names = [n for n in ALL if not args or any(w.lower() in n.lower() for w in args)]
    if icons: names = args
    elif sheet: names = [n for n in names if ALL[n][0] != 'Guns' or n.count('_') == 1] + [a for a in args if '+' in a]   # SM_AK47+SM_Att_Optic@Rail+MagLong@Magazine
    file = HERE / 'meshes.json'; info = json.loads(file.read_text(encoding='utf8')) if file.exists() and args else {}
    jobs = []
    for n in names:
        q = n.split('+'); cat = ALL[q[0]][0]
        m = whole(q[0], [tuple(e.split('@')) for e in q[1:]]) if sheet and cat == 'Guns' else build(n)
        d = m.data(); jobs.append((cat, n, d)); lo, hi = d['pos'].min(0) * 100, d['pos'].max(0) * 100
        info[n] = dict(cat=cat, size=[round(float(v), 2) for v in hi - lo], min=[round(float(v), 2) for v in lo], max=[round(float(v), 2) for v in hi], tris=int((d['count'] - 2).sum()), mats=[kit.MATS[k] for k in sorted(set(d['mat'].tolist()))], sockets={k: [round(q, 2) for q in v] for k, v in m.sockets.items()})
    if not sheet: file.write_text(json.dumps(dict(sorted(info.items())), indent=0, ensure_ascii=False), encoding='utf8')
    n = min(6, len(jobs)); t = time.time()
    if not os.path.exists(BLENDER):
        if sheet: sys.exit('--sheet and --icons need Blender: ' + BLENDER)
        import fbx_export
        with ProcessPoolExecutor(max(1, n)) as pool: done = len(list(pool.map(fbx_export.run, [(c, k, d, str(OUT), True) for c, k, d in jobs])))
        print(f'{done} models, {sum(info[k]["tris"] for k in names)} triangles, {time.time() - t:.0f} s, without Blender'); return
    with tempfile.TemporaryDirectory() as tmp:
        def run(k):
            pack = {f'{c}|{name}|{key}': v for c, name, d in jobs[k::n] for key, v in d.items()}
            f = Path(tmp) / f'{k}.npz'; np.savez(f, **pack)
            cmd = ['-P', str(HERE / 'preview.py'), '--', str(f), tmp] if sheet else ['-P', str(HERE.parent / 'Env' / 'blender_export.py'), '--', str(f), str(OUT)]
            p = subprocess.run([BLENDER, '-b', '--factory-startup', '-noaudio', *cmd], capture_output=True, text=True, encoding='utf8', errors='replace', env={**os.environ, 'OBOLON_AIR': '1'})
            return p.returncode, [l for l in (p.stdout + p.stderr).splitlines() if 'Error' in l or 'Traceback' in l or l.startswith('OBOLON')]
        with ThreadPoolExecutor(n) as pool: res = list(pool.map(run, range(n)))
        if icons:
            from PIL import Image
            from scipy.ndimage import distance_transform_edt
            folder = ROOT / 'SourceArt' / 'Weapons' / 'Icons'; folder.mkdir(parents=True, exist_ok=True)
            for i, d in arsenal.WEAPONS.items():
                if not d.get('mesh'): continue
                a = np.array(Image.open(Path(tmp) / (d['mesh'] + '.png')).convert('RGBA')).astype(float) / 255; o = np.clip(8.5 - distance_transform_edt(a[..., 3] < .5), 0, 1); v = np.clip(a[..., :3] * 1.22, 0, 1) * a[..., 3:] + np.array((.075, .066, .09)) * (1 - a[..., 3:])
                Image.fromarray((np.dstack([v, np.maximum(o, a[..., 3])]) * 255).astype('u1')).resize((512, 256), Image.LANCZOS).save(folder / f'T_Icon_{i}.png')
        elif sheet:
            from PIL import Image, ImageDraw
            ims = [(name, Image.open(Path(tmp) / (name + '.png'))) for _, name, _ in jobs if (Path(tmp) / (name + '.png')).exists()]
            cols = 2; w, h = ims[0][1].size; page = Image.new('RGB', (cols * w, -(-len(ims) // cols) * h), (232, 226, 208)); draw = ImageDraw.Draw(page)
            for i, (name, im) in enumerate(ims): page.paste(im, (i % cols * w, i // cols * h), im); draw.text((i % cols * w + 6, i // cols * h + 4), f'{name} {info[name]["tris"]} tri, {info[name]["size"]}', fill=(20, 20, 30))
            page.save(sheet, quality=90)
    bad = [r for r in res if r[0] or any('Error' in l or 'Traceback' in l for l in r[1])]
    for r in bad[:3]: print('\n'.join(r[1][-8:]))
    print(f'{len(jobs)} models, {sum(info[n]["tris"] for n in names)} triangles, {time.time() - t:.0f} s', 'FAILED' if bad else '')
    sys.exit(bool(bad))


if __name__ == '__main__': main()
