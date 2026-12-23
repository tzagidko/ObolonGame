"""Compare two folders of OBL1 cells (Stage 1 J1/J3). Standard library only:
    python -I Tools/stage1_compare_cells.py OLD_DIR NEW_DIR [--slots]

Prints the cells present on one side only, the cells that are byte-identical, the cells that differ only in vertex
alpha (building wear code), and triangle, vertex, instance and spline totals per side, per slot with --slots.
"""
import collections, os, struct, sys

NAMES = {0: 'Solid', 1: 'River', 2: 'Panels', 3: 'Glass', 4: 'Asphalt', 5: 'Signs', 6: 'Markings', 7: 'Walls',
         8: 'P01', 9: 'P02', 10: 'P03', 11: 'P04', 12: 'P05', 13: 'P06', 14: 'P07'}


def read(path):
    data = open(path, 'rb').read()
    magic, i, j, n, k, s = struct.unpack_from('<4siiIII', data, 0)
    assert magic == b'OBL1', path
    at, slots = 24, {}
    for _ in range(n):
        slot, nv, ni = struct.unpack_from('<III', data, at)
        at += 12
        slots[slot] = (data[at:at + 24 * nv], data[at + 24 * nv:at + 24 * nv + 4 * ni])
        at += 24 * nv + 4 * ni
    ins = data[at:at + 36 * k]
    at += 36 * k
    spl = []
    for _ in range(s):
        sid, w, m = struct.unpack_from('<IfI', data, at)
        spl.append((sid, w, data[at + 12:at + 12 + 12 * m]))
        at += 12 + 12 * m
    return data, slots, k, spl


def no_alpha(buf):
    b = bytearray(buf)
    b[23::24] = bytes(len(b) // 24)
    return bytes(b)


def main(old, new, per_slot):
    a = {f for f in os.listdir(old) if f.endswith('.bin')}
    b = {f for f in os.listdir(new) if f.endswith('.bin')}
    print('cells: old', len(a), 'new', len(b))
    for side, names in (('only old', a - b), ('only new', b - a)):
        if names:
            print(' ', side + ':', ' '.join(sorted(names)))
    same = alpha = differ = 0
    tot = {'old': collections.Counter(), 'new': collections.Counter()}
    changed = []
    for name in sorted(a | b):
        got = {}
        for side, folder, names in (('old', old, a), ('new', new, b)):
            if name not in names:
                continue
            data, slots, k, spl = read(os.path.join(folder, name))
            got[side] = (data, slots)
            c = tot[side]
            c['instances'] += k
            c['splines'] += len(spl)
            for slot, (v, ix) in slots.items():
                c['tri', slot] += len(ix) // 12
                c['vert', slot] += len(v) // 24
        if len(got) < 2:
            continue
        if got['old'][0] == got['new'][0]:
            same += 1
            continue
        so, sn = got['old'][1], got['new'][1]
        if so.keys() == sn.keys() and all(so[s][1] == sn[s][1] and no_alpha(so[s][0]) == no_alpha(sn[s][0]) for s in so) \
                and len(got['old'][0]) == len(got['new'][0]):
            alpha += 1
        else:
            differ += 1
            changed.append(name)
    print('identical', same, 'alpha only', alpha, 'different', differ)
    if changed:
        print('  different:', ' '.join(changed[:40]) + (' ...' if len(changed) > 40 else ''))
    for side in ('old', 'new'):
        c = tot[side]
        tris = sum(v for key, v in c.items() if key[0] == 'tri')
        verts = sum(v for key, v in c.items() if key[0] == 'vert')
        print(f'{side}: triangles {tris}, vertices {verts}, instances {c["instances"]}, splines {c["splines"]}')
    if per_slot:
        print('slot      old tris    new tris     change')
        for slot in sorted({key[1] for s in tot.values() for key in s if key[0] == 'tri'}):
            o, n = tot['old']['tri', slot], tot['new']['tri', slot]
            print(f'{slot:2} {NAMES.get(slot, ""):8} {o:10} {n:10} {n / o if o else float("inf"):9.2f}x')


if __name__ == '__main__':
    args = [x for x in sys.argv[1:] if not x.startswith('--')]
    main(args[0], args[1], '--slots' in sys.argv)
