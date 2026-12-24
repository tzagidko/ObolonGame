"""Furniture that opens: some wardrobes, nightstands, fridges and showcases of the finished rooms become containers on the same spot,
and a few containers get locks. Runs after every room is furnished, so nothing has to be fitted again."""
from space import *
from furnish import BOXES

# room set: (model to replace, which one, name, kind, loot table, extra parameters)
TURN = {
    'P9.Flat18': (('SM_App_Fridge_Old', 0, 'Fridge', 'fridge', 'Kitchen', {}), ('SM_Furn_Wardrobe', 0, 'Wardrobe', 'wardrobe', 'Clothes', {}), ('SM_Furn_Nightstand', 0, 'Nightstand', 'nightstand', 'Flat', {})),
    'P9.Flat133': (('SM_Furn_Nightstand', 0, 'Nightstand', 'nightstand', 'Flat', {}),),
    'RES.Flat71': (('SM_Furn_Nightstand', 0, 'Nightstand', 'nightstand', 'Flat', {}), ('SM_Furn_Nightstand', 0, 'Nightstand2', 'nightstand', '', dict(State='Empty'))),
    'RES.Flat72': (('SM_App_Fridge_Old', 0, 'Fridge', 'fridge', 'Kitchen', {}), ('SM_Furn_Wardrobe', 0, 'Wardrobe', 'wardrobe', 'Clothes', {}), ('SM_Furn_Nightstand', 0, 'Nightstand', 'nightstand', 'Flat', {})),
    'PLZ.Shops': (('SM_Shop_Showcase', 0, 'Showcase', 'showcase', 'Electro', {}), ('SM_Shop_Showcase', 1, 'Showcase2', 'showcase', 'Electro', dict(State='Locked', Key='KeyPlaza'))),
    'PLZ.Service': (('SM_App_Fridge_Old', 0, 'Fridge', 'fridge', 'Kitchen', {}),),
    'MKT.Hall': (('SM_Shop_Showcase', 0, 'Showcase', 'showcase', 'Kitchen', {}), ('SM_Shop_Showcase', 2, 'Showcase2', 'showcase', 'Electro', {})),
    'MKT.Store': (('SM_Shop_Showcase', 0, 'Showcase', 'showcase', 'Clothes', dict(State='Locked', Key='KeyMarket')),),
    'BRK.Flat5': (('SM_App_Fridge', 0, 'Fridge', 'fridge', 'Kitchen', {}), ('SM_Furn_Wardrobe', 0, 'Wardrobe', 'wardrobe', 'Clothes', {}), ('SM_Furn_Nightstand', 0, 'Nightstand', 'nightstand', 'Flat', {})),
    'BRN.Flat5': (('SM_Furn_Nightstand', 0, 'Nightstand', 'nightstand', '', dict(State='Empty')), ('SM_Furn_Nightstand', 0, 'Nightstand2', 'nightstand', 'Flat', {})),
    'BRN.Flat6': (('SM_App_Fridge_Old', 0, 'Fridge', 'fridge', 'Kitchen', {}), ('SM_Furn_Wardrobe', 0, 'Wardrobe', 'wardrobe', 'Clothes', {})),
    'OFC.Floor': (('SM_App_Fridge_Old', 0, 'Fridge', 'fridge', '', dict(State='Empty')),),
    'COM.Shop': (('SM_App_Fridge_Old', 0, 'Fridge', 'fridge', 'Kitchen', {}),),
}
LOCKS = {'OFC.Floor.Box.Director': 'KeyTech', 'PLZ.Service.Box.HiddenSafe': 'KeyPlaza', 'MKT.Store.Box.Safe': 'KeyMarket'}   # key found elsewhere


def loot():
    n = 0
    for S in Space.all:
        for model, k, tag, kind, table, more in TURN.get(S.id, ()):
            at = [i for i, it in enumerate(S.items) if it and it[0] == model and tuple(it[4]) == (1., 1., 1.) or it and it[0] == model and tuple(it[4]) == (1, 1, 1)]
            if k >= len(at): S.notes.append('no %s number %d to open' % (model, k)); continue
            _, _, (x, y, z), (_, yaw, _), _, _ = S.items[at[k]]; S.items[at[k]] = None; S.n[model] -= 1; a, b = S.l(x, y); id = '%s.Box.%s' % (S.id, tag)
            body, lid, la, lm, lt, snd, title = BOXES[kind]; q = dict(Mesh=INFO[body]['path'], Lid=INFO[lid]['path'], LidAt=la, LidMove=lm, LidTurn=lt, Table=table, Name=title, Sound=snd, **more)
            S.obj(id, 'LootContainer', a, b, z - S.z0, (yaw - S.yaw) % 360, 'Loot', **{u: v for u, v in q.items() if v != ''}); S.spots.append((x, y, z, id)); n += 1
        S.items[:] = [it for it in S.items if it]   # the actor brings its own body
        for o in S.objects:
            if o['ObjectId'] in LOCKS: o['Params'].update(State='Locked', Key=LOCKS[o['ObjectId']]); n += 1
    print('containers made of furniture and locks', n)
