"""Plan of a baked place: surfaces, footprints of models, plants, station openings.   plan.draw(L, M, 'file.png', x0, y0, x1, y1, scale)"""
from layer import *
from PIL import Image, ImageDraw, ImageFont
PAL = [(20, 20, 24), (214, 196, 150), (166, 196, 110), (120, 150, 92), (232, 214, 176), (128, 126, 140), (186, 182, 168), (206, 150, 126), (90, 160, 190), (238, 222, 170), (226, 170, 120), (224, 130, 130), (255, 0, 255), (226, 212, 172)]
COLOR = {'Street': '#1f4e8c', 'Commercial': '#c2410c', 'Barricades': '#b91c1c', 'Debris': '#57534e', 'Garbage': '#854d0e', 'Household': '#7e22ce', 'Industrial': '#0f766e', 'Courtyard': '#be185d', 'Landmarks': '#111827', 'Underpass': '#2563eb'}


def draw(L, m, file, x0, y0, x1, y1, scale=16):
    i0, j0, i1, j1 = (int((v - o) / PITCH) for v, o in ((x0, X0), (y0, Y0), (x1, X0), (y1, Y0)))
    a = np.array(PAL, 'uint8')[m['surface'][j0:j1 + 1, i0:i1 + 1]]; im = Image.fromarray(a).resize((round((i1 - i0 + 1) * PITCH * scale), round((j1 - j0 + 1) * PITCH * scale)), Image.NEAREST); d = ImageDraw.Draw(im); font = ImageFont.load_default(11)
    ox, oy = X0 + i0 * PITCH, Y0 + j0 * PITCH; P = lambda x, y: ((x - ox) * scale, (y - oy) * scale)
    for x in range(int(x0 // 10 * 10), int(x1) + 1, 10): d.line([P(x, y0), P(x, y1)], fill=(255, 255, 255, 60)); d.text(P(x + .1, y0 + .1), str(x), fill='black', font=font)
    for y in range(int(y0 // 10 * 10), int(y1) + 1, 10): d.line([P(x0, y), P(x1, y)], fill=(255, 255, 255, 60)); d.text(P(x0 + .1, y + .1), str(y), fill='black', font=font)
    for q in L.reserved: d.line([P(*p) for p in q.exterior.coords], fill='#ef4444')
    for rows in L.items.values():
        for n, fl, p, r, s in rows:
            if not (x0 < p[0] < x1 and y0 < p[1] < y1) or p[2] < top(p[0], p[1]) - 1: continue
            d.polygon([P(*q) for q in L.footprint(n, p[0], p[1], r[1], s).exterior.coords], outline=COLOR.get(INFO[n]['cat'], 'black'), fill=None if INFO[n]['cat'] == 'Underpass' else COLOR.get(INFO[n]['cat'], 'black') + '66' if False else COLOR.get(INFO[n]['cat'], 'black'))
            c, q = math.cos(math.radians(r[1])), math.sin(math.radians(r[1])); d.line([P(p[0], p[1]), P(p[0] + c * .9, p[1] + q * .9)], fill='white')
    for k in (G / 'Vegetation.csv').read_text().split()[1:]:
        x, y, z, kind, h, osm = k.split(','); x, y = float(x) / 100, float(y) / 100
        if x0 < x < x1 and y0 < y < y1: w = .5 if kind == 'shrub' else 1.4; d.ellipse([P(x - w, y - w), P(x + w, y + w)], outline='#166534', width=2)
    im.save(file)
