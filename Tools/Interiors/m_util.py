"""Small buildings of the yards: garages, sheds, transformer houses, ventilation heads. Front at +X, floor z = 0, the plinth goes 0.9 m into the ground.
district.small() fits them to the real outlines (scale 0.6-1.5)."""
from m_market import *
UTL = 'Locations/Industrial'
P.update(garage='7f8a8c', brickred='a4664c', silic='c9b99a', slabgrey='a39c8d', bitumen='4a4744', gate='5f7468', gate2='8a5a43', gate3='4f6472')


def shellbox(m, w, d, h, layer, col, over=.14, roof='bitumen', door=None):
    """Walls on a plinth with a flat slab on top. w along x, d along y. door: (y0, y1, z1) left out of the front wall."""
    m.box((0, 0, -.4), (w + .1, d + .1, 1.), 'concrete', '77705f', b=.02)
    m.box((0, 0, h / 2 + .05), (w, d, h - .1), layer, col, b=.012, solid=True)
    m.box((0, 0, h + .06), (w + over * 2, d + over * 2, .16), 'concrete', 'slabgrey', b=.02, solid=True); m.box((0, 0, h + .16), (w + over * 2 - .2, d + over * 2 - .2, .05), 'rubble', roof, b=0)


def leaf(m, x, y, w, h, col, z=.08, ribs=3, layer='metal'):
    m.box((x + .02, y, z + h / 2), (.05, w, h), layer, col, b=.008)
    for k in range(ribs): m.box((x + .055, y, z + h * (k + .5) / ribs), (.03, w - .08, .06), 'metal', col, b=0)
    for s in (-1, 1): m.box((x + .055, y + s * (w / 2 - .05), z + h / 2), (.03, .06, h - .06), 'metal', col, b=0)


@mesh(UTL, 'SM_Util_Garage_A', 'SM_Util_Garage_B', 'SM_Util_Garage_C')
def garage(m, i):
    """Yard garage 6 x 3.2 m: steel, brick, burnt open."""
    w, d, h = 6., 3.2, 2.5; x = w / 2
    if i == 0:
        m.box((0, 0, -.4), (w + .1, d + .1, 1.), 'concrete', '77705f', b=.02); m.box((0, 0, h / 2), (w, d, h), 'corrugated', 'garage', b=.012, solid=True)
        for s in (-1, 1): m.box((0, s * d / 4, h + .2), (w + .24, d / 2 + .16, .05), 'corrugated', '8b7a6a', roll=-s * 13, b=0)
        m.prism([(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)], h - .02, h + .05, 'metal', 'garage'); m.hull_box((0, 0, h + .2), (w + .2, d + .2, .36))
        for s in (-1, 1): m.face([(s * w / 2, -d / 2, h), (s * w / 2, d / 2, h), (s * w / 2, 0, h + .37)][::s], [(0, 0), (1.6, 0), (.8, -.2)], 'corrugated', 'garage')
    else: shellbox(m, w, d, h, 'brick', 'brickred' if i == 1 else 'silic')
    col = ('gate', 'gate2', 'gate3')[i]; m.box((x + .01, 0, 1.12), (.04, 2.62, 2.2), 'metal', '3c4448', b=0)
    if i < 2:
        for s in (-1, 1): leaf(m, x + .02, s * .64, 1.24, 2.05, col)
        m.box((x + .1, .1, 1.05), (.04, .1, .16), 'rust', 'rust', b=0); m.cyl((x + .08, -.2, 1.2), (x + .08, .3, 1.2), .015, n=6, layer='rust', col='rust')
    else:   # one leaf hangs, black inside
        m.box((x + .032, 0, 1.12), (.01, 2.5, 2.05), 'paint', '1d1a19', b=0); leaf(m, x + .03, -.66, 1.2, 2.05, col, layer='rust')
        with m.at(x + .06, 1.26, 0, 62): leaf(m, 0, -.6, 1.2, 2.0, col, layer='rust')
    if m.lod: return
    r = m.r; m.box((x + .06, 0, 2.3), (.12, 2.8, .1), 'metal', '6b7175', b=0)
    for k in range(4): a = r.uniform(-w / 2, w / 2); m.rock((a, r.choice((-1, 1)) * (d / 2 + .12), .02), (.3, .2, .16), 'rubble', 'slabgrey', 6)
    m.cyl((-w / 4, d / 4, h + .1), (-w / 4, d / 4, h + .75), .06, n=8, col='6b7175'); m.cyl((-w / 4, d / 4, h + .75), (-w / 4, d / 4, h + .86), .12, .02, n=8, layer='rust', col='rust')


@mesh(UTL, 'SM_Util_Transformer', 'SM_Util_Transformer_Burned')
def transformer(m, i):
    """Transformer house 5 x 4 m with double doors, louvres and insulators."""
    w, d, h = 4., 5., 3.3; x = w / 2; shellbox(m, w, d, h, 'brick' if i else 'plaster', 'silic' if i else 'c5b488', over=.2)
    for y in (-1.2, 1.2):
        m.box((x + .01, y, 1.2), (.03, 1.72, 2.36), 'metal', '3c4448', b=0)
        for s in (-1, 1):
            leaf(m, x + .02, y + s * .41, .8, 2.2, 'gate3' if not i else 'gate2', ribs=2, layer='rust' if i else 'metal')
            if not m.lod: [m.box((x + .075, y + s * .41, 1.75 + k * .07), (.03, .5, .03), 'metal', '39444b', pitch=30, b=0) for k in range(6)]
        if not m.lod: m.box((x + .08, y - .41, 1.35), (.01, .26, .26), 'paint', 'eaa039', b=0, wear=.2); m.prism([(0, 0), (0, 0), (0, 0)], 0, 0) if 0 else None
    for s in (-1, 1):
        m.box((0, s * (d / 2 + .01), 2.55), (1.5, .04, .5), 'metal', '39444b', b=0)
        if not m.lod: [m.box((0, s * (d / 2 + .04), 2.36 + k * .09), (1.4, .06, .03), 'metal', '6b7175', roll=s * 30, b=0) for k in range(5)]
    if i:
        for a, b, v in ((1.2, 1.2, 1.5), (-1.2, 1.2, .9)): m.box((x + .012, a, 2.9), (.012, b * 1.5, v * .8), 'plaster', '2b2624', b=0, wear=0.)
    if m.lod: return
    for y in (-.6, 0, .6): m.cyl((-.6, y, h + .15), (-.6, y, h + .62), .05, n=8, col='6b7175'); [m.cyl((-.6, y, h + .62 + k * .1), (-.6, y, h + .69 + k * .1), .1, n=8, layer='stone', col='8a5a43') for k in range(3)]
    m.tube([(-.6, y, h + .92) for y in (-.7, 0, .7)], .02, 5, 'metal', '39444b')


@mesh(UTL, 'SM_Util_Shed_A', 'SM_Util_Shed_B')
def shed(m, i):
    """Utility building 6 x 9 m: two doors, windows with bars, a chimney."""
    w, d, h = 6., 9., 3.2; x = w / 2; shellbox(m, w, d, h, 'brick' if i == 0 else 'plaster', 'brickred' if i == 0 else 'b9b09a', over=.22)
    m.box((x + .012, -2.8, 1.3), (.03, 2.5, 2.5), 'metal', '3c4448', b=0); [leaf(m, x + .02, -2.8 + s * .6, 1.17, 2.35, 'gate') for s in (-1, 1)]; m.box((x + .012, 2.9, 1.1), (.03, 1.1, 2.15), 'wood', '6b4a38', b=0); leaf(m, x + .02, 2.9, .92, 2., 'gate2', layer='wood')
    m.box((x + .45, 2.9, 2.4), (1., 1.5, .07), 'corrugated', 'rustred', pitch=9, b=0)
    for a in (-.4, 1.3):
        m.box((x + .012, a, 1.75), (.03, 1.1, .95), 'paint', 'd9d3c3', b=0); m.box((x + .03, a, 1.75), (.01, .96, .81), 'plaster', '232b30', b=0, wear=0.); m.box((x + .07, a, 1.22), (.16, 1.25, .06), 'concrete', 'slabgrey', b=0)
        if not m.lod: [m.box((x + .07, a - .4 + k * .2, 1.75), (.016, .016, .9), 'rust', 'rust', b=0) for k in range(5)]
    for a in (-3., 0, 3.): m.box((-x - .012, a, 1.9), (.03, 1.3, .8), 'brick' if a else 'plaster', '232b30' if not a else 'silic', b=0)
    if m.lod: return
    m.box((-1.4, 2.8, h + .75), (.5, .5, 1.2), 'brick', 'brickred', b=.01); m.box((-1.4, 2.8, h + 1.38), (.62, .62, .08), 'concrete', 'slabgrey', b=.01); m.tube([(x + .06, d / 2 - .25, h), (x + .06, d / 2 - .25, .3), (x + .25, d / 2 - .25, .15)], .05, 7, 'metal', '8b9295')
    m.cyl((1.2, -2.5, h + .1), (1.2, -2.5, h + .7), .16, n=10, col='8b9295'); m.cyl((1.2, -2.5, h + .7), (1.2, -2.5, h + .85), .28, .04, n=10, col='8b9295')


@mesh(UTL, 'SM_Util_Vent')
def vent(m):
    """Ventilation head of a cellar or the metro 1.8 x 1.8 x 2.2 m."""
    m.box((0, 0, .1), (1.8, 1.8, 2.), 'concrete', 'slabgrey', b=.03, solid=True); m.box((0, 0, 2.05), (2.05, 2.05, .16), 'concrete', '8f8877', b=.03, solid=True)
    for k in range(4):
        with m.at(0, 0, 0, k * 90):
            m.box((.905, 0, 1.45), (.03, 1.3, .8), 'metal', '2c3338', b=0)
            if not m.lod: [m.box((.93, 0, 1.1 + j * .1), (.07, 1.3, .025), 'metal', '6d8791', pitch=35, b=0) for j in range(8)]
