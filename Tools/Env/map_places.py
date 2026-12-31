"""Places of the map: Content/Obolon/Runtime/MapPlaces.json. Nothing about them is written in the code: every point comes from the data of the project.
    .venv/Scripts/python.exe Tools/Env/map_places.py            after every bake (Tools/Rebuild.ps1 calls it)
Rows: Id, Kind, Name, X, Y (metres; the point a person can walk to), See: always; near:150 the first time closer than that; visit after the first visit; close only on a large scale of the big map.
Zone: the guard zone whose end changes the colour of an outpost. Hiding places, secret rooms and passages are not written: finding them is a part of the game."""
import json, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from common import *
RUN = OUT / 'Interiors' / 'Data' / 'Runtime'
BLOCKED = 0xe000


def main():
    O = {o['ObjectId']: o for o in json.loads((RUN / 'Objects.json').read_text(encoding='utf-8-sig'))}; S = json.loads((G / 'Landmarks/Sites.json').read_text(encoding='utf8'))['sites']; T = city(); out = []
    grid = np.fromfile(OUT / 'Runtime/Ground.bin', '<u2').reshape(4032, 4032)
    def free(x, y, most=60):
        """The nearest open ground: a target inside a house is reached at its wall."""
        i, j = int((x - X0) / .75), int((y - Y0) / .75)
        for r in range(int(most / .75)):
            J, I = np.mgrid[max(0, j - r):min(4032, j + r + 1), max(0, i - r):min(4032, i + r + 1)]; m = (grid[J, I] & BLOCKED) == 0
            if m.any(): k = np.argmin(np.where(m, np.hypot(J - j, I - i), 1e9)); return X0 + (I.ravel()[k] + .5) * .75, Y0 + (J.ravel()[k] + .5) * .75
        return x, y
    def add(id, kind, name, x, y, see='always', **k): x, y = free(x, y); out.append(dict(Id=id, Kind=kind, Name=name, X=round(x, 1), Y=round(y, 1), See=see, **k))
    place = lambda o: (o['Transform']['Translation']['X'] / 100, o['Transform']['Translation']['Y'] / 100); outer = lambda o: tuple(float(v) / 100 for v in o['Params']['Out'].split()[:2])
    add('Home', 'Home', 'Дім, Прирічна, 19', *outer(O['PRY.Entry']))
    v = O['MKT.Vendor']; add('Market', 'Trader', 'Ринок «Мінський»', *min((outer(o) for o in O.values() if o['ActorClass'].endswith('InteriorEntrance') and o['Params'].get('Interior') == 'MKT.Hall' and 'Out' in o['Params']), key=lambda p: np.hypot(p[0] - place(v)[0], p[1] - place(v)[1]), default=place(v)))
    v = O['KSK.Vendor']; a = 2 * np.arctan2(v['Transform']['Rotation']['Z'], v['Transform']['Rotation']['W']); add('Kiosk', 'Trader', 'Кіоск', place(v)[0] + 1.9 * np.cos(a), place(v)[1] + 1.9 * np.sin(a))   # in front of the window
    # An entrance of the underpass, not the middle of the platform: that one is under the road
    stairs = [p for t, p in T if t['group'] == 'subway_entrance']
    for t, p in T:
        if t['group'] == 'station': q = min(stairs, key=p.distance); add('Metro.' + t['osm'], 'Metro', 'Метро «%s»' % t['name'], q.x, q.y)
    add('Sobor', 'Landmark', S['Sobor']['title'], *S['Sobor']['anchor'][:2])
    B = [b for b in json.loads((RUN / 'Buildings.json').read_text(encoding='utf-8-sig'))]
    for id, name, key in (('SmartPlaza', 'ТРЦ Smart Plaza', 'PLZ.Mall'), ('Residences', 'ЖК Obolon Residences', 'RES.Lobby')): add(id, 'Landmark', name, *next(outer(o) for o in O.values() if o['ActorClass'].endswith('InteriorEntrance') and o['Params'].get('Interior') == key and 'Out' in o['Params']))
    big = [p for t, p in T if t['group'] in ('building', 'retail') and 'dream' in (t.get('name') or '').lower()]; assert big, 'no DREAM in the data'; q = max(big, key=lambda p: p.area).representative_point(); add('Dream', 'Landmark', 'DREAM', q.x, q.y)
    park = max((p for t, p in T if t['group'] == 'park' and 'Наталка' in (t.get('name') or '')), key=lambda p: p.area).representative_point(); add('Natalka', 'Landmark', 'Парк «Наталка»', park.x, park.y)
    for id, o in O.items():
        if o['ActorClass'].endswith('GuardZone') and id.startswith('OP'):
            gate = [g for k, g in O.items() if k.startswith(id.split('.')[0] + '.') and g['ActorClass'].endswith('ObolonGate')]; p = place(gate[0]) if gate else place(o); add(id.split('.')[0], 'Outpost', o['Params'].get('Name', 'Застава'), *p, see='near:150', Zone=id)
    benches = {}
    for id, o in O.items():
        if o['ActorClass'].endswith(('ObolonWorkbench', 'ObolonWeaponRack')) and not id.startswith('PRY.'): benches.setdefault(o['InteriorId'], []).append(o)
    for room, os_ in sorted(benches.items()):
        w = next((o for o in os_ if o['ActorClass'].endswith('Workbench')), None); x, y = place(w or os_[0]); out.append(dict(Id='Arms.' + room, Kind='Workbench' if w else 'Armory', Name='Верстак' if w else 'Зброярня', X=round(x, 1), Y=round(y, 1), See='visit'))
    for o in json.loads((OUT / 'Runtime/Stands.json').read_text(encoding='utf8')):
        hitch = 'Hitching' in o['ActorClass']
        if hitch or 'Dock' in o['ActorClass'] or 'Parking' in o['ActorClass']: add(o['ObjectId'], 'Hitch' if hitch else 'Dock', o['Params'].get('Name', 'Конов’язь' if hitch else 'Самокати'), *place(o), see='close')
    (OUT / 'Runtime/MapPlaces.json').write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf8'); n = {}
    for r in out: n[r['Kind']] = n.get(r['Kind'], 0) + 1
    print('places', n); return out


if __name__ == '__main__': [print(r['Id'], r['Kind'], r['Name'], r['X'], r['Y'], r['See']) for r in main() if r['See'] != 'close']
