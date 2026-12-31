"""Every number of the arsenal in one place: weapons, attachments, gear, items. Read by UE_Arsenal.py (assets) and docs.py (tables).
Game values only: the starting balance of Stage 5, not real specifications.
After the import the numbers live in the data assets and can be changed in the editor; Import.ps1 -Step Data -Reset writes these again.
"""
G = '/Game/Weapons/'
# What every gun shares unless it says otherwise
GUN = dict(head_multiplier=2., pellets=1, range=20000, automatic=False, durability_max=100, durability_cost=.05, accuracy=50, base_spread=.9, spread_per_shot=.25, max_shot_spread=3., spread_recovery=7., move_spread=1., air_spread=3.5,
           crouch_multiplier=.6, aim_multiplier=.12, recoil_return=.7, aim_recoil_multiplier=.65, aim_fov=60, aim_speed=300, aim_time=.18, kick_back=3.5, flash_size=1., noise=100, tracer=(30, 17, 5))
PISTOL = dict(GUN, range=9000, base_spread=1.1, aim_multiplier=.2, aim_fov=66, aim_speed=360, aim_time=.13, equip_time=.28, kick_back=3, flash_size=.7)

# Slots: (type, socket, offset (x, y, z), scale (x, y, z), allowed)
def slots(sight=None, muzzle='Muzzle', mag=True, under=None, barrel=False, stock=False, device=True, look=(1, 1, 1), look_turn=0):
    out = []
    if sight: out.append(('SIGHT', sight, (0, 0, 0), (1, 1, 1)))
    if barrel: out.append(('BARREL', 'MuzzleMount', (0, 0, 0), (1, 1, 1)))   # before the muzzle: its device moves out with the barrel
    if muzzle: out.append(('MUZZLE', muzzle, (0, 0, 0), (1, 1, 1)))
    if mag: out.append(('MAGAZINE', 'Magazine', (0, 0, 0), (1, 1, 1)))
    if under: out.append(('GRIP', under, (0, 0, 0), (1, 1, 1)))
    if stock: out.append(('STOCK', 'Stock', (0, 0, 0), (1, 1, 1)))
    if device: out.append(('DEVICE', 'Device', (0, 0, 0), (1, 1, 1)))
    out.append(('LOOK', 'Wrap', (0, 0, 0), look))
    return out


WEAPONS = {
 'Revolver': dict(PISTOL, name='Револьвер', cat='PISTOL', damage=55, head_multiplier=2.2, rounds_per_minute=105, magazine_size=6, ammo='AmmoMagnum', start_reserve=18, max_reserve=60, reload_time=3.1, equip_time=.46, weight=1.1, accuracy=66,
    spread_per_shot=1.5, max_shot_spread=3.2, spread_recovery=4.5, recoil_up=3.3, recoil_side=.7, recoil_return=.8, durability_cost=.07, kick_back=4.8, flash_size=1.1, noise=108,
    mesh='SM_Revolver', mag='SM_Revolver_Round', act='SM_Revolver_Cylinder', travel=(0, 0, 0), turn=(0, 0, 60), open=(0, 0, -68), pivot=(0, -1.2, -3.4), kit_sounds=True,
    slots=slots('Rail', None, False, look=(.8, 1.7, 2.1)), hold=dict(hold='PISTOL', stock=45, blade=-38, one_hand=True, reload='CYLINDER', cycle_time=.24, holster_time=.46)),
 'Makarov': dict(PISTOL, name='Макаров', cat='PISTOL', damage=23, rounds_per_minute=270, magazine_size=8, ammo='AmmoPistol', start_reserve=40, max_reserve=120, reload_time=3.13, equip_time=.38, weight=.73, accuracy=48, spread_per_shot=.5, max_shot_spread=2.6,
    recoil_up=1.05, recoil_side=.3, kick_back=2.2, durability_cost=.03, noise=92, mesh='SM_Makarov', mag='SM_Makarov_Mag', act='SM_Makarov_Slide', travel=(-2.9, 0, 0), kit_sounds=True,
    slots=slots(None, look=(.85, 1.75, 1.9)), hold=dict(hold='PISTOL', stock=45, blade=7, reload='SLIDE', cycle_time=.07, holster_time=.4)),
 'C96': dict(PISTOL, name='Маузер', cat='PISTOL', damage=30, head_multiplier=2.1, range=12000, rounds_per_minute=260, magazine_size=10, ammo='AmmoPistol', start_reserve=40, max_reserve=120, reload_time=2.98, equip_time=.48, weight=1.2, accuracy=64, base_spread=.8, spread_per_shot=.6,
    max_shot_spread=2.6, recoil_up=1.7, recoil_side=.4, kick_back=3.4, durability_cost=.045, noise=98, mesh='SM_C96', mag='SM_C96_Clip', act='SM_C96_Bolt', travel=(-4, 0, 0), kit_sounds=True,
    slots=slots(None, mag=False, look=(.8, 1.8, 1.9)), hold=dict(hold='PISTOL', stock=45, blade=-38, one_hand=True, reload='CLIP', cycle_time=.07, holster_time=.48)),
 'Beretta': dict(PISTOL, name='Beretta', cat='PISTOL', damage=27, rounds_per_minute=390, magazine_size=15, ammo='AmmoPistol', start_reserve=45, max_reserve=120, reload_time=1.95, equip_time=.4, weight=.95, accuracy=56, spread_per_shot=.62, max_shot_spread=3.,
    recoil_up=1.65, recoil_side=.45, kick_back=3, durability_cost=.035, noise=96, mesh='SM_Beretta', mag='SM_Beretta_Mag', act='SM_Beretta_Slide', travel=(-4.2, 0, 0),
    slots=slots('Rail', look=(.8, 1.9, 2.2)), hold=dict(hold='PISTOL', stock=45, blade=7, cycle_time=.06, holster_time=.42)),
 'AK47': dict(GUN, name='АК-47', cat='AUTOMATIC', damage=31, rounds_per_minute=600, automatic=True, magazine_size=30, ammo='AmmoRifle', start_reserve=120, max_reserve=240, reload_time=1.9, equip_time=.8, weight=3.9, accuracy=50, recoil_up=.62, recoil_side=.3,
    durability_cost=.03, kick_back=4, noise=110, mesh='SM_AK47', mag='SM_AK47_Mag', act='SM_AK47_Bolt', travel=(-6, 0, 0), stock_mesh='SM_AK47_Stock',
    slots=slots('Rail', barrel=True, under='Under', stock=True, look=(1.05, 2.5, 2.4)), hold=dict(hold='LONG', stock=30.5, blade=32, reload='ROCK', cycle_time=.07, holster_time=.64)),
 'VulkanM': dict(GUN, name='Вулкан-М', cat='AUTOMATIC', damage=27, rounds_per_minute=660, automatic=True, magazine_size=30, ammo='AmmoLight', start_reserve=120, max_reserve=240, reload_time=2.15, equip_time=.72, weight=3.7, accuracy=60, recoil_up=.4, recoil_side=.18,
    aim_time=.15, aim_speed=330, durability_cost=.035, kick_back=2.8, noise=102, mesh='SM_VulkanM', mag='SM_VulkanM_Mag', act='SM_VulkanM_Bolt', travel=(-5, 0, 0),
    slots=slots('Rail', barrel=True, under='Under', look=(.75, 2.5, 6.6)), hold=dict(hold='BULLPUP', stock=37, ready_offset=(-2, 0, 0), blade=26, reload='REAR', cycle_time=.06, holster_time=.6)),
 'SawedOff': dict(GUN, name='Обрез', cat='SHOTGUN', damage=12, pellets=9, head_multiplier=1.6, range=3200, rounds_per_minute=140, magazine_size=2, ammo='AmmoShell', start_reserve=16, max_reserve=48, reload_time=2.3, equip_time=.6, weight=2.1, accuracy=50, base_spread=4.6,
    spread_per_shot=1.2, max_shot_spread=2.4, spread_recovery=3, move_spread=.5, air_spread=1.5, crouch_multiplier=.85, aim_multiplier=.72, recoil_up=6.4, recoil_side=1.5, recoil_return=.78, aim_recoil_multiplier=.85, aim_fov=70, durability_cost=.12, kick_back=11, flash_size=2.1, noise=122,
    mesh='SM_SawedOff', mag='SM_SawedOff_Shells', act='SM_SawedOff_Barrels', travel=(0, 0, 0), open=(-38, 0, 0), slots=slots(None, None, False, look=(.55, 2.7, 1.5)), hold=dict(hold='SHORT', stock=24, ready_offset=(4, 0, -6), blade=20, reload='BREAK', cycle_time=.1, holster_time=.5)),
 'Saiga': dict(GUN, name='Сайга', cat='SHOTGUN', damage=9, pellets=8, head_multiplier=1.8, range=5200, rounds_per_minute=190, magazine_size=8, ammo='AmmoShell', start_reserve=24, max_reserve=48, reload_time=2.2, equip_time=.82, weight=3.6, accuracy=54, base_spread=3.1,
    spread_per_shot=.7, max_shot_spread=1.8, spread_recovery=3.4, move_spread=.6, air_spread=1.5, crouch_multiplier=.8, aim_multiplier=.65, recoil_up=2.9, recoil_side=.8, recoil_return=.75, aim_recoil_multiplier=.8, aim_fov=68, aim_time=.22, durability_cost=.08, kick_back=8, flash_size=1.6, noise=116,
    mesh='SM_Saiga', mag='SM_Saiga_Mag', act='SM_Saiga_Bolt', travel=(-6, 0, 0), stock_mesh='SM_Saiga_Stock', slots=slots('Rail', barrel=True, under='Under', stock=True, look=(1.2, 2.6, 2.75)), hold=dict(hold='LONG', stock=31, blade=30, reload='ROCK', cycle_time=.1, holster_time=.66)),
 'Hopak': dict(GUN, name='Гопак', cat='RIFLE', damage=65, head_multiplier=2.4, rounds_per_minute=85, magazine_size=10, ammo='AmmoRifle', start_reserve=30, max_reserve=240, reload_time=2.3, equip_time=.86, weight=4.0, accuracy=88, base_spread=1.6, spread_per_shot=1.1, max_shot_spread=2.6,
    spread_recovery=3.6, move_spread=1.6, aim_multiplier=.03, recoil_up=1.7, recoil_side=.35, aim_fov=48, aim_speed=250, aim_time=.27, durability_cost=.05, kick_back=4.5, flash_size=.15, noise=26, tracer=(5, 6, 4),
    mesh='SM_Hopak', mag='SM_Hopak_Mag', act='SM_Hopak_Bolt', travel=(-6, 0, 0), stock_mesh='SM_Hopak_Stock', slots=slots('Rail', None, under='Under', stock=True, look=(1.05, 2.4, 2.95)), hold=dict(hold='LONG', stock=32, blade=34, reload='ROCK', cycle_time=.09, holster_time=.7)),
 'Kar98k': dict(GUN, name='Kar98k', cat='RIFLE', damage=90, head_multiplier=2.5, range=30000, rounds_per_minute=42, magazine_size=5, ammo='AmmoHeavy', start_reserve=20, max_reserve=60, reload_time=2.9, equip_time=.9, weight=3.9, accuracy=90, base_spread=2., spread_per_shot=2., max_shot_spread=3,
    spread_recovery=3, move_spread=1.8, aim_multiplier=.02, recoil_up=4.3, recoil_side=.6, recoil_return=.82, aim_fov=46, aim_speed=240, aim_time=.3, durability_cost=.08, kick_back=9, flash_size=1.3, noise=118,
    mesh='SM_Kar98k', mag='SM_Kar98k_Clip', act='SM_Kar98k_Bolt', empty='SM_Kar98k_Strip', travel=(-8.6, 0, 0), turn=(0, 0, -75), slots=slots('Rail', barrel=True, mag=False, look=(1.0, 2.0, 2.9)), hold=dict(hold='LONG', stock=33, blade=36, reload='CLIP', cycle_time=.95, hand_cycle=True, holster_time=.72)),
 # Melee. Reach is measured from the fist
 'ArmyKnife': dict(name='Армейский нож', cat='MELEE', damage=35, head_multiplier=1.6, weight=.35, noise=20, equip_time=.3, durability_cost=.25, aim_speed=420, mesh='SM_ArmyKnife', slots=[], hold=dict(hold='KNIFE', hand_turn=(62, 0, 0), blade=24, holster_time=.32),
    melee=dict(reach=23, radius=6, light_time=.5, heavy_time=.92, heavy_scale=2.1, light_stamina=8, heavy_stamina=20, block=.55, bleed=1., combo=3)),
 'KitchenKnife': dict(name='Кухонный нож', cat='MELEE', damage=25, head_multiplier=1.6, weight=.22, noise=16, equip_time=.28, durability_cost=.5, aim_speed=430, mesh='SM_KitchenKnife', slots=[], hold=dict(hold='KNIFE', hand_turn=(56, 0, 0), blade=20, holster_time=.3),
    melee=dict(reach=25, radius=6, light_time=.4, heavy_time=.8, heavy_scale=1.9, light_stamina=6, heavy_stamina=15, block=.35, bleed=1., combo=4)),
 'CardKnife': dict(name='Нож-кредитка', cat='MELEE', damage=18, head_multiplier=1.8, weight=.05, noise=8, equip_time=.2, durability_cost=.9, aim_speed=450, mesh='SM_CardKnife', slots=[], hold=dict(hold='KNIFE', hand_turn=(48, 0, 0), blade=16, holster_time=.22),
    melee=dict(reach=11, radius=6, light_time=.28, heavy_time=.6, heavy_scale=1.8, light_stamina=3.5, heavy_stamina=9, block=.15, bleed=.5, combo=5, thrust=True)),
 'Fists': dict(name='Кулаки', cat='FISTS', damage=12, head_multiplier=1.5, weight=0, noise=14, equip_time=.16, durability_cost=0, aim_speed=450, slots=[], hold=dict(hold='FISTS', blade=18, holster_time=.1),
    melee=dict(reach=6, radius=9, light_time=.38, heavy_time=.82, heavy_scale=2.2, light_stamina=5, heavy_stamina=16, block=.6, bleed=0., combo=4)),
 # Thrown things and devices: abstract game effects
 'GrenadeFrag': dict(name='Осколочная граната', cat='THROWABLE', damage=130, weight=.4, noise=150, equip_time=.22, mesh='SM_GrenadeFrag', slots=[], hold=dict(hold='THROW', blade=20, holster_time=.18), throw=dict(effect='BLAST', delay=3., radius=620, speed=1350, bounce=.32)),
 'GrenadeSmoke': dict(name='Дымовая граната', cat='THROWABLE', damage=0, weight=.45, noise=30, equip_time=.22, mesh='SM_GrenadeSmoke', slots=[], hold=dict(hold='THROW', blade=20, holster_time=.18), throw=dict(effect='SMOKE', delay=1.5, radius=430, duration=15, speed=1300, bounce=.3)),
 'GrenadeFlash': dict(name='Светошумовая граната', cat='THROWABLE', damage=4, weight=.35, noise=140, equip_time=.22, mesh='SM_GrenadeFlash', slots=[], hold=dict(hold='THROW', blade=20, holster_time=.18), throw=dict(effect='FLASH', delay=1.7, radius=950, duration=4, speed=1400, bounce=.38, stun=3.5)),
 # Not a weapon: it rattles where it falls, and people go to look. It can be picked up again
 'TinCan': dict(name='Жестяная банка', cat='THROWABLE', damage=0, weight=.1, noise=45, equip_time=.18, mesh='SM_TinCan', slots=[], hold=dict(hold='THROW', blade=20, holster_time=.18), throw=dict(effect='NONE', delay=0., radius=60, speed=1300, bounce=.42)),
 # Breaks where it falls, louder than the can, but only once
 'BottleEmpty': dict(name='Пустая бутылка', cat='THROWABLE', damage=0, weight=.4, noise=80, equip_time=.18, mesh='SM_BottleEmpty', slots=[], hold=dict(hold='THROW', blade=20, holster_time=.18), throw=dict(effect='NONE', delay=0., radius=60, speed=1350, bounce=.3, breaks=True)),
 'ChargeRemote': dict(name='Дистанционный заряд', cat='DEVICE', damage=170, weight=.9, noise=150, equip_time=.3, mesh='SM_ChargeRemote', slots=[], hold=dict(hold='THROW', blade=16, holster_time=.24), throw=dict(effect='REMOTE', delay=0., radius=720, speed=760, bounce=.05)),
}
BUTT = -20   # on the back every long gun hangs with its butt this far above the point, cm along the barrel

LONG = ['AUTOMATIC', 'SHOTGUN', 'RIFLE']
ATTACHMENTS = {
 'Collimator': dict(name='Коллиматор', type='SIGHT', mesh='SM_Att_Collimator', cats=['AUTOMATIC', 'SHOTGUN', 'RIFLE', 'PISTOL'], aim_spread_scale=.78, aim_time_scale=.92, aim_fov_scale=.92, weight=.25),
 'Optic': dict(name='Оптический прицел', type='SIGHT', mesh='SM_Att_Optic', cats=['AUTOMATIC', 'RIFLE'], aim_spread_scale=.45, aim_time_scale=1.35, aim_fov_scale=.42, weight=.6, scope=True),
 'SilencerRifle': dict(name='Глушитель', type='MUZZLE', mesh='SM_Att_Silencer', cats=['AUTOMATIC', 'RIFLE'], damage_scale=.94, range_scale=.9, noise_scale=.3, flash_scale=.12, recoil_scale=.92, equip_scale=1.1, weight=.5, shift=16, suppressed=True),
 'SilencerPistol': dict(name='Пистолетный глушитель', type='MUZZLE', mesh='SM_Att_SilencerPistol', cats=['PISTOL'], damage_scale=.94, range_scale=.85, noise_scale=.26, flash_scale=.1, recoil_scale=.9, equip_scale=1.15, weight=.25, shift=11.6, suppressed=True),
 'Brake': dict(name='Дульный тормоз', type='MUZZLE', mesh='SM_Att_Brake', cats=LONG, recoil_scale=.74, noise_scale=1.12, flash_scale=1.35, weight=.2, shift=7),
 'BarrelLong': dict(name='Удлинённый ствол', type='BARREL', mesh='SM_Att_BarrelLong', cats=LONG, damage_scale=1.05, range_scale=1.3, spread_scale=.86, aim_time_scale=1.12, equip_scale=1.12, weight=.55, shift=11),
 'MagExtended': dict(name='Увеличенный магазин', type='MAGAZINE', mesh='SM_AK47_MagLong', mesh_for={'AK47': 'SM_AK47_MagLong', 'VulkanM': 'SM_VulkanM_MagLong', 'Saiga': 'SM_Saiga_MagLong', 'Hopak': 'SM_Hopak_MagLong', 'Makarov': 'SM_Makarov_MagLong', 'Beretta': 'SM_Beretta_MagLong'},
    weapons=['AK47', 'VulkanM', 'Saiga', 'Hopak', 'Makarov', 'Beretta'], magazine_scale=1.5, reload_scale=1.16, aim_time_scale=1.06, weight=.35),
 'GripVertical': dict(name='Вертикальная рукоятка', type='GRIP', mesh='SM_Att_GripVertical', cats=LONG, recoil_scale=.82, weight=.2),
 'GripAngled': dict(name='Угловая рукоятка', type='GRIP', mesh='SM_Att_GripAngled', cats=LONG, recoil_scale=.93, aim_time_scale=.84, weight=.15),
 'StockLight': dict(name='Облегчённый приклад', type='STOCK', mesh='SM_Att_StockLight', weapons=['AK47', 'Saiga', 'Hopak'], recoil_scale=1.14, equip_scale=.8, aim_time_scale=.88, weight=-.6),
 'Flashlight': dict(name='Фонарик', type='DEVICE', mesh='SM_Att_Flashlight', mesh_for={i: 'SM_Att_FlashlightPistol' for i in ('Makarov', 'Beretta', 'Revolver', 'C96')}, cats=['PISTOL', *LONG], weight=.18, light=True),
 'Laser': dict(name='Лазерный указатель', type='DEVICE', mesh='SM_Att_Laser', mesh_for={i: 'SM_Att_LaserPistol' for i in ('Makarov', 'Beretta', 'Revolver', 'C96')}, cats=['PISTOL', *LONG], spread_scale=.86, weight=.12, laser=True),
 'LookTape': dict(name='Изолента', type='LOOK', mesh='SM_Att_Tape', cats=['PISTOL', *LONG]), 'LookCloth': dict(name='Тканевая обмотка', type='LOOK', mesh='SM_Att_Cloth', cats=['PISTOL', *LONG]), 'LookStickers': dict(name='Наклейки', type='LOOK', mesh='SM_Att_Stickers', cats=['PISTOL', *LONG]),
 'PaintSand': dict(name='Краска: песок', type='LOOK', cats=['PISTOL', *LONG], paint=('c9ad74', .82)), 'PaintTeal': dict(name='Краска: бирюза', type='LOOK', cats=['PISTOL', *LONG], paint=('2f9c93', .8)), 'PaintRust': dict(name='Краска: сурик', type='LOOK', cats=['PISTOL', *LONG], paint=('b5482f', .8)), 'PaintBlue': dict(name='Краска: синяя', type='LOOK', cats=['PISTOL', *LONG], paint=('3f6fb0', .8)),
}
TORSO = ['CHEST', 'ABDOMEN']
SOFT = dict(BLADE=1.1, BLUNT=1.2, BLAST=.6, BULLET=1., PELLET=1.)
GEAR = {
 'Clothes': dict(name='Обычная одежда', slot='TORSO', parts=[], durability=0, protection=0., zones=[], mass=0),
 'Jacket': dict(name='Усиленная куртка', slot='JACKET', extra=2, parts=[('SM_Gear_JacketPlates', 'Armor_Chest'), ('SM_Gear_ShoulderL', 'Shoulder_L'), ('SM_Gear_ShoulderR', 'Shoulder_R')], durability=40, protection=.10, zones=[*TORSO, 'LEFT_ARM', 'RIGHT_ARM'], kinds=dict(SOFT, BLADE=2.2, BLUNT=2.), mass=2.5, move=.99, stamina=1.03, thick=1),
 'VestHomemade': dict(name='Самодельная защита', slot='TORSO', parts=[('SM_Gear_VestHomemade', 'Armor_Chest'), ('SM_Gear_ShoulderL', 'Shoulder_L')], durability=60, protection=.20, zones=TORSO, kinds=dict(SOFT, BULLET=.8), mass=6.5, move=.95, stamina=1.14, carry='Vest'),
 'VestLight': dict(name='Лёгкий бронежилет', slot='TORSO', parts=[('SM_Gear_VestLight', 'Armor_Chest')], durability=80, protection=.30, zones=TORSO, kinds=dict(SOFT, BLUNT=.8), mass=5, move=.97, stamina=1.08, carry='Vest', thick=-1.4),
 'VestHeavy': dict(name='Тяжёлый бронежилет', slot='TORSO', parts=[('SM_Gear_VestHeavy', 'Armor_Chest')], durability=120, protection=.50, zones=[*TORSO, 'PELVIS', 'NECK'], kinds=dict(SOFT, BLUNT=.8), mass=12, move=.88, stamina=1.3, carry='Heavy'),
 'Helmet': dict(name='Защитный шлем', slot='HEAD', parts=[('SM_Gear_Helmet', 'Helmet')], durability=70, protection=.35, zones=['HEAD'], kinds=dict(SOFT, BLUNT=1.4), mass=1.6, move=.99, stamina=1.03),
 'Mask': dict(name='Маска с фильтром', slot='FACE', parts=[('SM_Gear_Mask', 'Mask')], durability=0, protection=0., zones=[], mass=.3, visible=.95),
 'Gloves': dict(name='Кожаные перчатки', slot='HANDS', parts=[('SM_Gear_GloveL', 'Glove_L'), ('SM_Gear_GloveR', 'Glove_R')], durability=30, protection=.10, zones=['HANDS'], kinds=dict(SOFT, BLADE=2.), mass=.3),
 'KneePads': dict(name='Наколенники', slot='LEGS', parts=[('SM_Gear_Knee', 'Knee_L'), ('SM_Gear_Knee', 'Knee_R')], durability=50, protection=.15, zones=['LEFT_LEG', 'RIGHT_LEG'], kinds=dict(SOFT, FALL=2.), mass=1.2, stamina=1.02),
 'BackpackSmall': dict(name='Маленький рюкзак', slot='BACK', parts=[('SM_Gear_BackpackSmall', 'Backpack')], durability=0, protection=0., zones=[], mass=.8, extra=6, carry='Pack', thick=-4.1),
 'BackpackLarge': dict(name='Большой рюкзак', slot='BACK', parts=[('SM_Gear_BackpackLarge', 'Backpack')], durability=0, protection=0., zones=[], mass=3.2, move=.98, stamina=1.05, extra=14, carry='Pack', thick=7),
 'Rig': dict(name='Разгрузочный жилет', slot='RIG', parts=[('SM_Gear_Rig', 'Armor_Chest')], durability=0, protection=0., zones=[], mass=1.1, extra=4, thick=1),
 'Backpack': dict(name='Обычный рюкзак', slot='BACK', parts=[('SM_Gear_Backpack', 'Backpack')], durability=0, protection=0., zones=[], mass=2, move=.99, stamina=1.03, extra=10, carry='Pack'),
 # Приметы типов врагов: по ним роль видно издалека
 'CapKnit': dict(name='Вязаная шапка', slot='HEAD', parts=[('SM_Gear_CapKnit', 'Helmet')], durability=0, protection=0., zones=[], mass=.2),
 'Kerchief': dict(name='Платок', slot='FACE', parts=[('SM_Gear_Kerchief', 'Mask')], durability=0, protection=0., zones=[], mass=.1, visible=.97),
 'WeldMask': dict(name='Сварочная маска', slot='HEAD', parts=[('SM_Gear_WeldMask', 'Helmet')], durability=55, protection=.22, zones=['HEAD'], kinds=dict(SOFT, BLUNT=1.2, BULLET=1.2), mass=1.1, stamina=1.02),
 'CapeHood': dict(name='Плащ с капюшоном', slot='TORSO', parts=[('SM_Gear_Cape', 'Armor_Chest'), ('SM_Gear_Hood', 'Helmet')], durability=0, protection=0., zones=[], mass=1.8, move=.99, visible=.88, thick=2.4),
 'Binoculars': dict(name='Бинокль на ремне', slot='FACE', parts=[('SM_Gear_Binoculars', 'Armor_Chest')], durability=0, protection=0., zones=[], mass=.8),
}
# Cells an empty piece takes in a bag, and its usual price in coupons
GEAR_BAG = {'Clothes': (2, 0), 'Jacket': (3, 60), 'VestHomemade': (6, 55), 'VestLight': (6, 140), 'VestHeavy': (6, 280), 'Helmet': (3, 90), 'Mask': (1, 25), 'Gloves': (1, 12), 'KneePads': (2, 24), 'BackpackSmall': (2, 45), 'Backpack': (3, 110), 'BackpackLarge': (4, 220), 'Rig': (3, 95)}
GEAR_BAG.update(CapKnit=(1, 0), Kerchief=(1, 0), WeldMask=(3, 0), CapeHood=(3, 0), Binoculars=(2, 0))
# Rows of DA_Items: id: (name, kind, in one place, mesh, kg, coupons, sound, text)
MED, KIT, AMMO = 'Медицина', 'Спорядження', 'Набої'
ITEMS = {
 'FirstAid': ('Аптечка', MED, 3, 'SM_FirstAid', .9, 26, 'Bag', 'Відновлює 70 здоров’я, зупиняє будь-яку кровотечу. П’ять секунд.'),
 'Painkiller': ('Знеболювальне', MED, 6, 'SM_Painkiller', .05, 9, 'Bag', 'На дві хвилини зменшує тремтіння рук і втому.'),
 'GrenadeFrag': ('Осколкова граната', KIT, 4, 'SM_GrenadeFrag', .4, 30, 'Metal', 'Кидати й ховатися.'), 'GrenadeSmoke': ('Димова граната', KIT, 4, 'SM_GrenadeSmoke', .45, 18, 'Metal', 'Крізь дим не видно ні вас, ні вам.'),
 'GrenadeFlash': ('Світлошумова граната', KIT, 4, 'SM_GrenadeFlash', .35, 22, 'Metal', 'Засліплює на кілька секунд. Не дивіться.'), 'ChargeRemote': ('Дистанційний заряд', KIT, 3, 'SM_ChargeRemote', .9, 45, 'Metal', 'Поставити, відійти, натиснути R.'),
 'TinCan': ('Порожня бляшанка', KIT, 6, 'SM_TinCan', .1, 1, 'Metal', 'Гримить там, де впаде. Хтось піде подивитися.'),
}
AMMO_NAMES = {'AmmoPistol': 'Пистолетные', 'AmmoMagnum': 'Револьверные', 'AmmoRifle': 'Автоматные', 'AmmoLight': 'Малокалиберные', 'AmmoShell': 'Дробь', 'AmmoHeavy': 'Винтовочные'}
# Sounds: which file plays when. {id} is the weapon's own file
SHOTS = dict(Revolver=2, Makarov=2, C96=2, AK47=4, VulkanM=2, Beretta=3, Saiga=2, SawedOff=2, Kar98k=4, Hopak=3)   # recorded variants of the shot, up to four
FAR = ('AK47', 'VulkanM', 'Beretta', 'Saiga', 'SawedOff', 'Kar98k')   # and the same shot heard from afar
# The whole reload in one recording, from the Fab pack (never edited, only pointed at). marks: second of the recording, how far the motion is by then - read off its waveform, the motion goes to the sound.
# parts: the same recording in four pieces for a slower reload - where each starts in the whole, its main strike from its own start. The reload plays 5 % faster than recorded: reload_time = length / 1.05
RECORDS = dict(
    # hand on the slide, slide on its catch, magazine out, new one at the well, home, hand on the slide, slide lets go, shut
    Makarov=dict(kind=3, length=3.28, volume=2., marks=((.2, .058), (.365, .105), (.8, .165), (1.83, .505), (1.92, .535), (2.66, .705), (2.96, .85), (2.985, .866)), parts=((0, .24), (.564, .234), (1.596, .324), (2.599, .26))),
    # hand on the bolt, bolt back, hand in the pouch, out with the clip, clip at the guide, in it, rounds pressed, all down, hand on the bolt, bolt shut
    C96=dict(kind=2, length=3.12, volume=1.5, marks=((.32, .16), (.475, .21), (.955, .355), (1.37, .385), (1.86, .535), (1.93, .548), (2.04, .556), (2.165, .6), (2.44, .71), (2.68, .785)), parts=((0, .484), (.91, .43), (1.774, .396), (2.634, .057))))


def record(i):
    r = RECORDS[i]; at = '/Game/MW_Pistol_SK/CUE/Reload/Type_0%d/SQ_Pistol_Reload_Type_%d_%%s_Cue' % (r['kind'], r['kind'])
    return dict(reload_full=at % 'Full', reload_start=at % 'Slide_1', magazine_out=at % 'Eject_Mag', magazine_in=at % 'Insert_Mag', reload_end=at % 'Slide_2', reload_length=r['length'], reload_marks=r['marks'], reload_parts=r['parts'], reload_volume=r['volume'])


def sound_set(i, d):
    return dict(own_sounds(i, d), **record(i) if i in RECORDS else {})


def own_sounds(i, d):
    c = d['cat']
    if c in ('PISTOL', 'AUTOMATIC', 'SHOTGUN', 'RIFLE'):
        big = 'Pistol' if c == 'PISTOL' else 'Shotgun' if c == 'SHOTGUN' else 'Rifle'
        return dict(shot=f'S_{i}_Shot', more_shots=[f'S_{i}_Shot{n}' for n in range(2, SHOTS.get(i, 1) + 1)], far=f'S_{i}_Far' if i in FAR else None, tail_inside=f'S_Tail{big}_Room', tail_outside=f'S_Tail{big}_Street', quiet=None if c == 'SHOTGUN' or i in ('Revolver', 'Hopak') else f'S_Quiet_{big}', empty=f'S_{i}_Dry' if i in ('Revolver', 'AK47') else f'S_Dry_{"Small" if c == "PISTOL" else "Big"}',
                    reload_start=f'S_{i}_Open', magazine_out=f'S_{i}_Out', magazine_in=f'S_{i}_In', reload_end=f'S_{i}_Close', round='S_Revolver_Round' if i == 'Revolver' else None, action=f'S_{i}_Bolt' if d['hold'].get('hand_cycle') else None, draw='S_Revolver_Draw' if i == 'Revolver' else 'S_Draw_Pistol' if c == 'PISTOL' else f'S_{i}_Draw', holster='S_Holster_Pistol' if c == 'PISTOL' else f'S_{i}_Holster')
    if c == 'MELEE': return dict(action=f'S_{i}_Swing', strike=f'S_{i}_Hit', draw=f'S_{i}_Draw', holster='S_Holster_Knife')
    if c == 'FISTS': return dict(action='S_Fists_Swing', strike='S_Fists_Hit')
    return dict(shot={'BLAST': 'S_Blast', 'REMOTE': 'S_Blast_Big', 'SMOKE': 'S_SmokeHiss', 'FLASH': 'S_FlashBang', 'NONE': 'S_Can'}[d['throw']['effect']], action={'REMOTE': 'S_Beep', 'NONE': None}.get(d['throw']['effect'], 'S_Pin'), draw='S_Draw_Pistol', holster='S_Holster_Knife')
SURFACES = ('Concrete', 'Asphalt', 'Metal', 'Wood', 'Glass', 'Ground', 'Sand', 'Water', 'Armor', 'Flesh', 'Cloth')
