"""Stage 5: the first armoury - the closed section of the market. Racks, cabinets, panels, a gun table, a workbench, a mannequin with armour, ammunition, medicine.
Weapons are not models of the room: AObolonWeaponRack shows the instance that lies in each place. Docs/Weapons/WeaponStorage.md
"""
from styles import *
from layer import NOCOL
import racks
A_ = lambda name: INFO[name]['path']


def stand(f, id, cls, model, a, b, yaw, z=0., category='Interactable', check=True, **p):
    """An actor on an exact spot; the furniture keeps away from it."""
    got = f.add(model, a, b, z, yaw, check=check)
    if not got: f.S.notes.append('no place for ' + id); return None
    S, R = f.S, f.R; S.items.pop(); f.log.pop(); S.n[model] -= 1; S.obj(id, cls, a, b, R.z + z, yaw, category, Mesh=A_(model), **p); x, y = S.w(a, b); S.spots.append((x, y, S.z0 + R.z, id)); return got


def rack(f, id, model, a, b, yaw, items=(), z=0.): return stand(f, id, 'WeaponRack', model, a, b, yaw, z, **racks.params(model, items))


def room(S, R):
    """R: 6.2 x 7.7 m, the grate door at (a1, 46.6), the roller shutter at (a1, 42.5..44.9)."""
    f = Fit(S, R, 'poor'); R.taken[:] = [t for t in R.taken if t[0].centroid.x > R.a0]   # the knife switch behind the wall does not need room here
    L, B0, B1, X1 = R.a0 + .075, R.b0 + .075, R.b1 - .075, R.a1 - .075; M = 'MKT.Armory.'
    # long wall: cabinet, panel, bench, panel
    rack(f, M + 'Cabinet1', 'SM_Arms_Cabinet', L, 42.2, 0, {1: 'AK47:38:12:PaintSand', 3: 'Hopak:69:10'})
    rack(f, M + 'Panel1', 'SM_Arms_Panel', L, 43.92, 0, {1: 'AK47:72:30', 2: 'Kar98k:64:5:Optic', 5: 'Makarov:81:8', 6: 'Revolver:58:6'})
    stand(f, M + 'Bench', 'Workbench', 'SM_Ind_Workbench', L, 45.88, 0, Name='Верстак зброяра', At='36 14 88', Turn=-90, Repair=25)
    rack(f, M + 'Panel2', 'SM_Arms_Panel', L, 47.84, 0, {1: 'VulkanM:90:30:Collimator+GripVertical', 3: 'Saiga:47:8', 7: 'Beretta:77:15:SilencerPistol'})
    # by the far wall: the homemade stand, the long rack, pistols, the second cabinet
    rack(f, M + 'HomeStand', 'SM_Arms_HomeStand', -54.4, B1, 270, {1: 'Kar98k:41:3', 4: 'SawedOff:52:2'})
    rack(f, M + 'LongRack', 'SM_Arms_WallRack', -53.12, B1, 270, {3: 'VulkanM:33:18', 5: 'AK47:93:30:StockLight+Brake'})
    rack(f, M + 'Pistols', 'SM_Arms_PistolBoard', -51.95, B1, 270, {0: 'C96:66:10', 2: 'Beretta:45:9:Flashlight'})
    rack(f, M + 'Cabinet2', 'SM_Arms_Cabinet', -50.55, B1, 270, {2: 'Saiga:83:8:Collimator'})
    # by the near wall: armour, knives over the ammunition, the glass case, medicine
    stand(f, M + 'Armor', 'WeaponRack', 'SM_Arms_Mannequin', -53.45, R.b0 + .42, 90, **racks.params('SM_Arms_Mannequin', {1: 'VestLight:70', 2: 'Helmet:55', 4: 'Backpack:100'}))
    rack(f, M + 'Knives', 'SM_Arms_KnifeBoard', -52.3, B0, 90, {1: 'ArmyKnife:86', 2: 'KitchenKnife:70'})
    stand(f, M + 'Ammo', 'Storage', 'SM_Arms_AmmoCrate', -52.3, B0 + .22, 90, Name='Ящик із набоями', Ammo=1, Lid=A_('SM_Arms_AmmoCrate_Lid'), LidAt='-21 0 40', LidMove='0 0 0', LidTurn='105 0 0', Sound='Container', Items='AmmoPistol:60 AmmoMagnum:24 AmmoRifle:120 AmmoLight:50 AmmoShell:32 AmmoHeavy:25')
    rack(f, M + 'Showcase', 'SM_Arms_Showcase', -51.1, B0, 90, {2: 'Revolver:97:6'})
    stand(f, M + 'Medicine', 'Storage', 'SM_Arms_MedCabinet', -51.1, B0, 90, 1.72, Name='Шафка з ліками', Lid=A_('SM_Arms_MedCabinet_Lid'), LidAt='20 25 0', LidMove='0 0 0', LidTurn='0 100 0', Sound='Container', Items='Bandage:4 Medkit:1 FirstAid:1 Painkiller:1')
    # the middle: the gun table under a lamp
    rack(f, M + 'Table', 'SM_Arms_Table', -52.2, 45.3, 0, {1: 'AK47:24:0:LookTape'}); f.add('SM_Furn_Rug', -52.2, 45.3, 0, 90, check=False); f.lamp('SM_Light_Pendant', AMBER, 4.2, a=-52.2, b=45.3); f.lamp('SM_Light_Pendant', AMBER, 2.6, a=-53.6, b=42.9)
    q = lambda b, a=.0: (L + .5 + a, b); a, b = q(46.6, .02); S.obj(M + 'Lamp', 'Device', a, b, R.z + .876, 200, Mesh=A_('SM_Arms_DeskLamp'), Name='Настільна лампа', Use=1, On=1, Glow=1, LightAt='14 0 40', Light='2.4', Radius='430', Color='ffd9a0')
    f.S.put('SM_Arms_PartsTray', L + .34, 45.35, R.z + .876, 8, flags=NOCOL)
    # corner by the door: what was here before stays usable
    f.add('SM_Shop_Showcase', X1, 48.0, 0, 180); f.box('MKT.Store.Box.Safe', 'safe', 'Cache', free=(X1 - .02, 41.78, 180), Cache=1); f.box('MKT.Store.Box.Shoes', 'carton', 'Workshop', name='Коробка на полиці')
    stand(f, M + 'Parts', 'Storage', 'SM_Ind_Toolbox', X1 - .3, 47.85, 175, .97, check=False, Name='Скринька з модифікаціями', Lid=A_('SM_Ind_Toolbox_Lid'), LidAt='-12 0 21', LidMove='0 0 0', LidTurn='105 0 0', Sound='Container', Items='Metal:3 Collimator:1 SilencerRifle:1 GripVertical:1 MagExtended:1 Laser:1 StockLight:1 PaintTeal:1')
    f.item('MKT.Store.Item.Watch', 'Watch', a=X1 - .25, b=48.35, z=.97)
    f.wall('SM_Ind_CrateStack', 'b0 a1', off=.42); f.dirt(.5); f.fill(.8); f.clear()
    S.discover('D.MKT.Section', 'HiddenRoom', 'Зброярня в закритій секції', R.a0 + .08, R.b0 + .15, R.a1, R.b1 - .1)
