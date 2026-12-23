"""What the stage holds, counted from the data of the game, and whether everything in it can be reached on foot.
    .venv/Scripts/python.exe Tools/Interiors/count.py [OUT.json]
Reach: on every floor the free ground is flooded from the doors of the way in; a room, a thing or a container that the flood does not touch is reported."""
import json, sys
from collections import Counter, defaultdict
from nav import *
from scipy.ndimage import label


def reach_all():
    """Every floor: which rooms and objects belong to the largest walkable place (shut doors count as open)."""
    lost, split, seen, floors = [], [], 0, defaultdict(list)
    for S in Space.all:
        for R in S.rooms:
            if 'floor' in R.skip and R.kind != 'mask': continue
            floors[(S.building, round(S.z0 + R.z, 1))].append((S, R))
    for (b, z), rooms in sorted(floors.items(), key=lambda q: str(q[0])):
        spaces = list({id(S): S for S, _ in rooms}.values()); m = check_space.level(spaces, z)
        if m is None: continue
        ok, x0, y0, _, _ = m; lab, n = label(ok); at = lambda x, y, k=0: lab[max(0, int((y - y0) / .05) - k):int((y - y0) / .05) + k + 1, max(0, int((x - x0) / .05) - k):int((x - x0) / .05) + k + 1]
        part = {}
        for S, R in rooms:
            c = Counter()
            for a in np.arange(R.a0 + .2, R.a1 - .1, .1):
                for q in np.arange(R.b0 + .2, R.b1 - .1, .1):
                    v = at(*S.w(a, q)); c[int(v[0, 0]) if v.size else 0] += 1
            c.pop(0, 0); part[(S.id, R.name)] = c; seen += 1
        total = sum(part.values(), Counter()); roots = {k for k, v in total.items() if v > 6}; main_ = max(total, key=total.get) if total else 0
        for k in roots - {main_}: split.append('%s z%.1f: apart from the rest: %s' % (b, z, ', '.join('%s/%s (%d %%)' % (s, r, 100 * c[k] / max(1, sum(c.values()))) for (s, r), c in part.items() if c[k])))
        for (s, r), c in part.items():
            if not c: lost.append('%s z%.1f: %s has no room to stand' % (s, z, r))
        for S in spaces:
            for o in S.objects:
                t = o['Transform']['Translation']; k = o['ActorClass'].split('Obolon')[-1]; h = t['Z'] / 100 - z
                if k not in ('Pickup', 'LootContainer', 'Switch') or not -.3 < h < 2.: continue
                a, q = S.l(t['X'] / 100, t['Y'] / 100)
                if not any(P is S and R.a0 - .3 < a < R.a1 + .3 and R.b0 - .3 < q < R.b1 + .3 for P, R in rooms): continue
                seen += 1
                if not any(v in roots for v in np.unique(at(t['X'] / 100, t['Y'] / 100, 24)) if v): lost.append('%s: nobody can come up to %s' % (S.id, o['ObjectId']))
    return seen, lost, split


def main():
    ready(); import world2; C = world2.CITY; T = Counter(); kinds = Counter(); cont = Counter(); door = Counter(); disc = Counter(); caches = locked = 0
    for S in Space.all:
        for o in S.objects:
            k = o['ActorClass'].split('Obolon')[-1]; p = o['Params']; T[k] += 1
            if k == 'Door': door[p.get('Kind', 'Swing') + ' ' + p['Mesh'].split('.')[-1]] += 1; T['door ' + p.get('State', 'Closed')] += 1
            if k == 'LootContainer': cont[p['Mesh'].split('.')[-1]] += 1; caches += p.get('Cache') in (1, '1'); locked += bool(p.get('Key'))
        for d in S.found: disc[d['Type']] += 1
        kinds[S.kind] += 1
    used = Counter(it[0] for S in Space.all for it in S.items if it); mods = [k for k in INFO if k.startswith('SM_Int_') or k.startswith('SM_Door_')]; furn = [k for k in INFO if INFO[k]['cat'] in ('Furniture', 'Appliances', 'Commercial', 'Residential', 'Office', 'Industrial', 'Electrical', 'Plumbing', 'Lighting', 'Decorations')]; dmg = [k for k in INFO if k.startswith('SM_Dmg_') or k.endswith(('_Broken', '_Ruined', '_Fallen', '_Dead', '_Open', '_Looted', '_Toppled', '_Overturned', '_Collapsed', '_Breach')) and not k.startswith('SM_Fac')]
    B = json.loads((HERE.parents[1] / 'Content/Obolon/Interiors/Data/Runtime/Buildings.json').read_text(encoding='utf8')); rows = B if isinstance(B, list) else B.get('Buildings', list(B.values())[0]); acc = Counter(r['AccessType'] for r in rows); dam = Counter(r['DamageState'] for r in rows)
    seen, lost, split = reach_all()
    out = dict(buildings=len(rows), access=acc, damage=dam, interiors=len(Space.all), kinds=kinds, rooms=sum(len(S.rooms) for S in Space.all), objects=T, doors=door, containers=cont, caches=caches, locked_containers=locked, discoveries=disc, modules=len(mods), modules_used=sum(k in used for k in mods), furniture=len(furn), furniture_used=sum(k in used for k in furn), damage_models=len(dmg), damage_used=sum(k in used for k in dmg), items=sum(used.values()), lights=sum(len(S.lights) for S in Space.all), sounds=sum(len(getattr(S, 'sounds', ())) for S in Space.all), checked=seen, unreachable=lost, separate=split)
    text = json.dumps(out, ensure_ascii=False, indent=1, default=str); print(text)
    if len(sys.argv) > 1: Path(sys.argv[1]).write_text(text, encoding='utf8')
    print('cats', Counter(INFO[k]['cat'] for k in INFO if not k.startswith('SM_Fac')))


if __name__ == '__main__': main()
