"""Floor plans of the interiors as pictures: walls, things, doors, objects, free way of a person.
    .venv/Scripts/python.exe Tools/Interiors/plans.py OUT.png INTERIOR [INTERIOR ...] [z=height above the floor of the first one]"""
import sys
from nav import *
from PIL import Image, ImageDraw, ImageFont


def draw(out, ids, z=0., k=60):
    S_ = ready(); S = [S_[i] for i in ids]; z += S[0].z0; ok, x0, y0, free, hard = check_space.level(S, z); W, H = int(ok.shape[1] * .05 * k), int(ok.shape[0] * .05 * k); im = Image.new('RGB', (W, H), 'white')
    base = np.full((*ok.shape, 3), 255, 'u1'); base[free] = (226, 220, 200); base[free & ok] = (190, 222, 180); im.paste(Image.fromarray(base).resize((W, H), Image.NEAREST)); d = ImageDraw.Draw(im); f = ImageFont.truetype('arial.ttf', 11); P = lambda x, y: ((x - x0) * k, (y - y0) * k)
    for s in S:
        for it in s.items:
            q = INFO[it[0]]; lo = it[2][2] + q['min'][2] * it[4][2] - z; hi = it[2][2] + q['max'][2] * it[4][2] - z
            if hi < .05 or lo > 2.2 or it[0].startswith(('SM_Int_Floor', 'SM_Int_Ceil', 'SM_Int_Skirt')): continue
            g = check_space.outline(s, it); c = [P(*p) for p in g.exterior.coords]; d.polygon(c, outline='black' if not it[1] & NOCOL else 'gray', fill='dimgray' if 'Wall_Unit' in it[0] else None)
            if 'Int_' not in it[0]: d.text(P(g.centroid.x - .25, g.centroid.y), it[0][3:].split('_', 1)[1][:14], fill='navy', font=f)
        for o in s.objects:
            t = o['Transform']['Translation']
            if abs(t['Z'] / 100 - z) > 1.6: continue
            x, y = P(t['X'] / 100, t['Y'] / 100); c = {'Door': 'red', 'Pickup': 'green', 'LootContainer': 'purple'}.get(o['ActorClass'].split('Obolon')[-1], 'orange'); d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=c); d.text((x + 6, y - 6), o['ObjectId'].split('.', 2)[-1], fill=c, font=f)
        for R in s.rooms:
            if abs(s.z0 + R.z - z) < .3: d.text(P(*s.w(*R.mid)), R.name.split('.')[-1], fill='maroon', font=f)
    im.save(out); print(out, im.size)


if __name__ == '__main__': a = [v for v in sys.argv[2:] if not v.startswith('z=')]; draw(sys.argv[1], a, float(next((v[2:] for v in sys.argv if v.startswith('z=')), 0)))
