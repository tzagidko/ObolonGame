"""Places of the armoury racks: the same numbers build the mounts (m_arms.py) and the slots of AObolonWeaponRack (market.py).
Kit axes: metres, X out of the wall, Y left, Z up. A slot: x, y, z, (pitch, yaw, roll) of the weapon in Unreal, how it is held, what fits.
    Hang  - the receiver is in the point, the barrel goes along the weapon's X;  Stand - the butt is in the point, the barrel is up;  Lay - on its side, the lower side is in the point.
Letters: A automatic, S shotgun, R rifle, P pistol, M knife. Docs/Weapons/WeaponStorage.md
"""
RIGHT, UP, DOWN, FLAT = (0, -90, 0), (90, 0, 0), (-90, -90, 0), (0, -90, -90)     # the barrel to the right of the one who looks at the rack; up; the blade down; flat, the magazine to the player
LONG, SHORT, BLADE = 'ASR', 'P', 'M'

ROWS4 = (.76, 1.13, 1.5, 1.87)
RACKS = dict(
    # name: (title, mark of an empty place, slots)
    SM_Arms_WallRack=('Настінна стійка', (96, 2, 14), [(.125, 0, .62 + .33 * k, RIGHT, 'Hang', LONG) for k in range(5)]),
    SM_Arms_Panel=('Збройна панель', (60, 2, 14), [(.12, .33, z, RIGHT, 'Hang', LONG) for z in ROWS4] + [(.11, -.62, z, RIGHT, 'Hang', SHORT) for z in ROWS4]),
    SM_Arms_PistolBoard=('Пістолетна панель', (24, 2, 14), [(.095, s * .23, z, RIGHT, 'Hang', SHORT) for z in (1.72, 1.42, 1.12) for s in (1, -1)]),
    SM_Arms_KnifeBoard=('Дошка для ножів', (28, 1, 6), [(.062, .27 - .18 * k, 1.5, DOWN, 'Hang', BLADE) for k in range(4)]),
    SM_Arms_Cabinet=('Металева шафа', (90, 5, 16), [(.21, .36 - .18 * k, .13, UP, 'Stand', LONG) for k in range(5)]),
    SM_Arms_HomeStand=('Саморобна стійка', (90, 5, 16), [(.3, .36 - .24 * k, .13, (80, 0, 0), 'Stand', LONG) for k in range(4)]),
    SM_Arms_Table=('Стіл для зброї', (90, 2, 16), [(-.17, .24, .905, FLAT, 'Lay', LONG), (.2, .24, .905, FLAT, 'Lay', LONG), (0, -.62, .905, FLAT, 'Lay', 'PM')]),
    SM_Arms_Showcase=('Вітрина', (26, 2, 12), [(.24, .4 - .4 * k, .872, FLAT, 'Lay', 'PM') for k in range(3)]),
)
STAND = ('Манекен', [('Torso',), ('Head',), ('Face',), ('Back',), ('Hands',), ('Legs',)])


def slots(name):
    if name == 'SM_Arms_Mannequin': return ';'.join('0 0 0 0 0 0|Body|g:' + g for g, in STAND[1])
    return ';'.join('%g %g %g %g %g %g|%s|%s' % (round(x * 100, 1), round(-y * 100, 1), round(z * 100, 1), *r, how, what) for x, y, z, r, how, what in RACKS[name][2])


def params(name, items=()):
    """items: {number of the place: 'AK47:72:30:Collimator+PaintSand'}: weapon, condition %, rounds, attachments."""
    q = dict(Name=STAND[0] if name == 'SM_Arms_Mannequin' else RACKS[name][0], Slots=slots(name))
    if name in RACKS: q['Mark'] = '%g %g %g' % RACKS[name][1]
    if items: q['Items'] = ';'.join(f'{k}={v}' for k, v in sorted(items.items()))
    return q
