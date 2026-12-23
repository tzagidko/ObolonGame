"""Small compositions as data. A row: (model or a choice of models, forward, left, turn, chance). Forward is the open side of the kit.
lay() turns a kit into models: the box of the kit must be free, every model is checked on its own, places and turns vary a little, the seed is fixed."""
from layer import *
from street import rng

BAGS = ('SM_Trash_Bags', 'SM_Trash_Bag_A', 'SM_Trash_Bag_B', 'SM_Trash_Pile'); BINS = ('SM_Street_Bin_A', 'SM_Street_Bin_B', 'SM_Street_Bin_Tipped'); BARRELS = ('SM_Ind_Barrel_A', 'SM_Ind_Barrel_B', 'SM_Ind_Barrel_Tipped')
LITTER = ('SM_Trash_Litter_L', 'SM_Trash_Litter_M', 'SM_Trash_Plastic', 'SM_Trash_Newspapers'); CRATES = ('SM_Comm_Crates_A', 'SM_Comm_Crates_B', 'SM_Trash_Carton_Stack'); SHIELDS = ('SM_Barr_Shield_A', 'SM_Barr_Shield_B', 'SM_Barr_Shield_C')
BLOCKS = ('SM_Barr_Block_B', 'SM_Barr_Jersey', 'SM_Barr_Jersey_Striped'); WOODS = ('SM_Barr_Wood_A', 'SM_Barr_Wood_B', 'SM_Barr_Wood_C'); RUBBLE = ('SM_Debris_Rubble_M', 'SM_Debris_BrickHeap', 'SM_Debris_Chunk_D'); BENCHES = ('SM_Street_Bench_A', 'SM_Street_Bench_B', 'SM_Street_Bench_Broken')
BEDS = ('SM_Yard_Flowerbed_Round', 'SM_Yard_Flowerbed_Bricks'); OLD = ('SM_Home_Fridge', 'SM_Home_Stove', 'SM_Home_Washer', 'SM_Home_TV', 'SM_Home_Fridge_Open')

KITS = {   # name: (box: back, front, right, left), rows
    # ---- courtyards
    'yard_home': ((-2.2, 2.2, -3.2, 3.2), [('SM_Yard_TableSet', 0, 0, 0, 1), (BENCHES, -1.8, 1.9, 0, .9), (BINS, -1.8, .4, 0, .7), ('SM_Yard_CarpetBar', .6, -2.6, 90, .7), (BEDS, 1.0, 2.5, 0, .7), ('SM_Yard_Flowerbed_Tire', -1.6, -1.5, 0, .5), ('SM_Yard_Flowerbed_Tire', -1.6, -2.5, 0, .5)]),
    'yard_dry': ((-1.6, 1.8, -3.4, 3.4), [('SM_Yard_Dryer', 0, 0, 0, 1), ('SM_Yard_CarpetBar', .2, 2.9, 0, .8), (BENCHES, -1.1, -2.7, 0, .7), ('SM_Yard_Flowerbed_Tire', 1.3, -2.6, 0, .6), ('SM_Yard_Flowerbed_Tire', 1.3, -1.7, 0, .6), ('SM_Trash_Litter_M', 1.2, 1.4, 0, .4)]),
    'yard_garden': ((-2, 2, -3.4, 3.4), [('SM_Yard_Flowerbed_Round', 0, 0, 0, 1), ('SM_Yard_Flowerbed_Bricks', -.2, 2.6, 0, .8), ('SM_Yard_Flowerbed_Bricks', -.2, -2.7, 0, .6), ('SM_Yard_Flowerbed_Tire', 1.6, 1.3, 0, .8), ('SM_Yard_Flowerbed_Tire', 1.6, -1.3, 0, .8), ('SM_Street_Fence_B', -1.8, 1.05, 0, .7), ('SM_Street_Fence_C', -1.8, -1.05, 0, .7)]),
    'yard_dump': ((-2.4, 2.4, -3, 3), [('SM_Home_Sofa_Torn', -.8, 1.6, 20, .9), ('SM_Home_Wardrobe_Fallen', -1, -1.4, 70, .8), (OLD, 1.0, .2, 150, .9), (OLD, .5, -2.4, 40, .5), ('SM_Home_Mattress', 1.3, 2.0, 60, .6), (BAGS, .9, -1.0, 0, .9), (LITTER, 1.7, 1.0, 0, .9), ('SM_Home_Chair_Broken', -2, .3, 0, .6)]),
    'yard_ruin': ((-2.4, 2.4, -3, 3), [(('SM_Debris_Rubble_L', 'SM_Debris_PanelCorner', 'SM_Debris_Rubble_M'), -.4, 0, 0, 1), (('SM_Debris_Slab_A', 'SM_Debris_Slab_B', 'SM_Debris_Beam'), 1.2, 2.2, 40, .8), ('SM_Debris_Rebar', .9, -2.1, 100, .7), ('SM_Debris_Bricks_B', 1.9, -.7, 0, .8), ('SM_Debris_Chunk_B', -1.8, 2.4, 0, .6), ('SM_Debris_Metal_A', -1.7, -2.3, 30, .5), ('SM_Debris_Plaster_B', 2.0, .9, 0, .6)]),
    'yard_shelter': ((-3, 3.4, -3.8, 3.8), [('SM_Yard_Shelter', -1.0, 0, 0, 1), ('SM_Home_Supplies', -1.3, 2.7, 0, .9), ('SM_Ind_Barrel_B', 1.7, -.7, 0, .9), ('SM_Home_Chair', 2.4, -.2, 200, .8), (('SM_Home_Armchair', 'SM_Home_Chair'), 2.3, .9, 160, .8), (CRATES, 1.2, 2.5, 0, .8), ('SM_Barr_PalletWall', -.6, -3.0, 90, .9), (SHIELDS, 1.6, -3.1, 90, .8), ('SM_Barr_Sandbags_Line', 3.1, 2.2, 0, .8), ('SM_Ind_Pallet', 0, 3.3, 10, .5), ('SM_Trash_Cans', 2.0, .3, 0, .8)]),
    'yard_store': ((-2.4, 2.4, -2.8, 2.8), [('SM_Yard_Shed', -.8, .9, 0, 1), ('SM_Ind_PalletStack', .2, -1.4, 5, .8), (CRATES, 1.5, -.9, 0, .8), (BARRELS, -1.4, -1.5, 0, .7), ('SM_Ind_PipeStack', -1.7, -2.5, 0, .4)]),
    'yard_sport': ((-2.2, 2.2, -3.8, 3.8), [('SM_Yard_Pullup', -.4, 1.9, 0, 1), ('SM_Yard_Bars', -.2, -1.6, 0, 1), (('SM_Yard_Hoop', 'SM_Street_Bench_Broken'), -1.2, -3.2, 0, .5), (BENCHES, 1.6, 0, 180, .6), ('SM_Barr_Tires', .9, 3.3, 0, .6)]),
    'yard_garages': ((-3, 3.4, -5.2, 5.2), [('SM_Yard_Garage', 0, 1.8, 0, 1), ('SM_Yard_Garage', 0, -1.6, 0, .8), (BARRELS, 2.9, 3.9, 0, .7), ('SM_Barr_Tires_Wall', -1.4, 4.3, 0, .6), ('SM_Ind_Scrap', 1.6, -4.5, 0, .5)]),
    # ---- streets, on the sidewalk side; forward looks at the carriageway
    'street_clean': ((-.8, .8, -2.2, 2.2), [(('SM_Street_Bin_A', 'SM_Street_Bin_B'), 0, 1.2, 0, 1), (('SM_Street_Cabinet_A', 'SM_Street_InfoStand', 'SM_Street_Bench_B'), -.2, -.8, 0, .9)]),
    'street_dirty': ((-1.2, 1.2, -2.6, 2.6), [(BINS, 0, 0, 0, 1), (BAGS, -.3, 1.4, 0, 1), ('SM_Trash_Litter_L', .3, -1.5, 0, .9), ('SM_Trash_Carton_Open', -.6, .7, 20, .6), ('SM_Trash_Bottles', .8, .7, 0, .5)]),
    'street_damaged': ((-1.2, 1.2, -3, 3), [(('SM_Street_Fence_C', 'SM_Street_Railing_Bent'), .5, 1.8, 0, .9), ('SM_Street_CurbBroken', .8, -.2, 0, .9), (('SM_Debris_Chunk_B', 'SM_Debris_Slab_B', 'SM_Debris_Chunk_D'), -.3, -1.4, 0, .9), ('SM_Debris_Bricks_A', .3, .7, 0, .7), ('SM_Debris_Rebar', -.8, 1.0, 80, .4), (('SM_Street_Cabinet_Open', 'SM_Street_Sign_Danger'), -.9, -2.4, 0, .7)]),
    'street_ads': ((-1.1, 1.1, -3.3, 3.3), [(('SM_Street_Billboard', 'SM_Street_Billboard_Torn'), 0, 0, 0, 1)]),
    'street_pillar': ((-1, 1, -2, 2), [('SM_Comm_AdPillar', 0, 0, 0, 1), (BINS, .1, 1.5, 0, .7), ('SM_Trash_Newspapers', .9, -.8, 0, .6)]),
    'street_sign': ((-.5, .5, -.6, .6), [(('SM_Street_Sign_Danger', 'SM_Street_Sign_NoEntry', 'SM_Street_Sign_Walk'), 0, 0, 90, 1)]),
    'street_trade': ((-1.8, 2.4, -4.4, 4.4), [(('SM_Comm_Kiosk_A', 'SM_Comm_Kiosk_B', 'SM_Comm_Kiosk_Ruined'), 0, 1.7, 0, 1), (('SM_Comm_Kiosk_B', 'SM_Comm_Stall_A', 'SM_Comm_Stall_Broken'), 0, -1.7, 0, .7), (CRATES, .4, 3.9, 0, .8), (BINS, 1.8, 0, 0, .7), ('SM_Trash_Litter_L', 2.0, -2.2, 0, .6), ('SM_Trash_Carton_Flat', 1.8, 2.4, 20, .6)]),
    # ---- barricades: one thing, a small set, a line, a corner
    'barr_single': ((-.8, .8, -1.4, 1.4), [((*BLOCKS, 'SM_Barr_Hedgehog', *WOODS), 0, 0, 0, 1)]),
    'barr_small': ((-1.4, 1.4, -2.8, 2.8), [('SM_Barr_Hedgehog', 0, 1.4, 20, 1), (WOODS, .1, -1.0, 0, 1), ('SM_Barr_Tires', -.9, .2, 0, .8), ('SM_Debris_Metal_A', .9, -2.3, 0, .5)]),
    'barr_line': ((-1.2, 1.2, -5.2, 5.2), [(BLOCKS, 0, -3.8, 0, 1), (SHIELDS, 0, -1.4, 0, 1), ('SM_Barr_Sandbags_Line', 0, 1.0, 0, 1), (WOODS, 0, 3.6, 0, 1), ('SM_Barr_Tires', -1.0, 2.2, 0, .7)]),
    'barr_corner': ((-2.8, 1.6, -3.2, 2.2), [('SM_Barr_Sandbags_Corner', 0, 0, 0, 1), (SHIELDS, -.4, -2.3, 0, .9), ('SM_Ind_Barrel_A', -1.3, 1.3, 0, .8), ('SM_Comm_Crates_A', -1.9, -.6, 0, .7)]),
    'checkpoint': ((-2, 2, -3.6, 3.6), [('SM_Barr_Booth', -.6, 2.0, 0, 1), ('SM_Barr_Sandbags_Line', 1.2, 1.9, 0, .9), ('SM_Street_Sign_NoEntry', 1.4, -.4, 0, .9), (BARRELS, -.8, -1.0, 0, .8), ('SM_Barr_Tires_Wall', -.3, -2.6, 0, .8)]),
    # ---- trade
    'trade_row': ((-1.6, 2.2, -5.6, 5.6), [(('SM_Comm_Stall_A', 'SM_Comm_Stall_B'), 0, 4.1, 0, 1), (('SM_Comm_Stall_B', 'SM_Comm_Stall_Broken'), 0, 1.3, 0, 1), (('SM_Comm_Stall_A', 'SM_Comm_Stall_Broken'), 0, -1.6, 0, 1), (('SM_Comm_Stall_B', 'SM_Comm_Crates_B'), 0, -4.4, 0, .8), (CRATES, 1.7, 2.7, 0, .6), ('SM_Trash_Litter_L', 1.9, -.3, 0, .7), ('SM_Trash_Carton_Flat', 1.7, -3, 0, .7)]),
    'trade_stock': ((-1.8, 1.8, -2.8, 2.8), [('SM_Comm_Crates_B', -.6, 1.7, 0, 1), ('SM_Ind_PalletStack', -.7, .1, 0, .9), ('SM_Comm_Crates_A', .4, 1.0, 0, .8), ('SM_Trash_Carton_Stack', -.5, -1.6, 0, .9), ('SM_Trash_Plastic', 1.0, -.6, 0, .7), ('SM_Land_Cart', .9, 2.2, 40, .4)]),
    # ---- works
    'ind_containers': ((-3.6, 3.6, -3.6, 3.6), [(('SM_Ind_Container_A', 'SM_Ind_Container_B'), 0, 1.7, 0, 1), (('SM_Ind_Container_Open', 'SM_Ind_Container_A'), -.4, -1.7, 0, .8)]),
    'ind_barrels': ((-2, 2, -2.6, 2.6), [('SM_Ind_Barrels', 0, .9, 0, 1), (BARRELS, 1.0, -.8, 0, .9), (BARRELS, -.4, -1.5, 0, .7), ('SM_Ind_Pallet', -1.1, -.5, 12, .7), ('SM_Debris_Metal_B', 1.5, -1.9, 0, .6)]),
    'ind_pipes': ((-9.4, 9.4, -1.6, 1.6), [('SM_Ind_PipeRun', -6, 0, 0, 1), ('SM_Ind_PipeRun', 0, 0, 0, 1), ('SM_Ind_PipeRun', 6, 0, 0, 1), ('SM_Ind_Barrel_Tipped', 3, 1.1, 0, .5)]),
    'ind_scrap': ((-2.2, 2.2, -3, 3), [('SM_Ind_Scrap', 0, .9, 0, 1), ('SM_Ind_Reel', -.2, -1.6, 20, .8), ('SM_Debris_Metal_A', 1.6, -.8, 0, .8), ('SM_Debris_Beam', -1.4, 2.4, 80, .6), ('SM_Ind_PipeStack', 1.2, 2.3, 0, .5)]),
    'ind_store': ((-2.2, 2.2, -3.4, 3.4), [('SM_Ind_Crates', -.4, 1.7, 0, 1), ('SM_Ind_PalletStack', -.4, -.5, 0, 1), ('SM_Ind_Crate_B', -.3, -2.0, 0, .8), ('SM_Ind_Crate_A', 1.0, -1.5, 20, .7), ('SM_Ind_Cabinet', -1.6, -3.0, 0, .4), ('SM_Ind_Compressor', 1.2, .6, 0, .5)]),
    'ind_deck': ((-2.6, 2.6, -2.2, 2.2), [('SM_Ind_Platform', 0, .4, 0, 1), ('SM_Ind_Cabinet', .4, -1.4, -90, .8), ('SM_Ind_Barrel_A', -1.6, -1.2, 0, .7)]),
    'ind_tank': ((-1.8, 1.8, -2, 2), [('SM_Ind_Tank', 0, 0, 0, 1), (BARRELS, 1.5, 1.3, 0, .6)]),
    # ---- parks and the bank
    'park_rest': ((-2, 2, -2.6, 2.6), [('SM_Yard_TableSet', 0, 0, 0, 1), (BINS, -1, 1.8, 0, .7), ('SM_Dead_Log', -.6, -1.9, 20, .5), ('SM_Trash_Bottles', 1.1, -.6, 0, .4)]),
    'park_log': ((-1.4, 1.4, -2.2, 2.2), [('SM_Dead_Log', 0, 0, 80, 1), ('SM_Dead_Stump', .6, 1.7, 0, .7), ('SM_Dead_Branches', -.7, -1.2, 0, .8)]),
    'park_gazebo': ((-2.8, 2.8, -2.6, 2.6), [('SM_Land_Gazebo', 0, 0, 0, 1)]),
    'park_camp': ((-2, 2, -2, 2), [('SM_Home_Camp', 0, .3, 0, 1), ('SM_Home_Supplies', -1.2, -1.2, 0, .6), ('SM_Dead_Log', 1.3, 0, 90, .8)]),
    'bank_boat': ((-2, 2, -1.4, 1.4), [('SM_Land_Boat', 0, 0, 20, 1), ('SM_Land_Buoy', -1.4, 1.0, 0, .5)]),
}
SMALL = ('Trash_', 'Debris_Bricks_A', 'Debris_Plaster', 'Debris_Tiles', 'CurbBroken', 'Bricks_B', 'Leaves')


def lay(L, name, x, y, yaw, key, paths=False, ban=BUILT | WATER | OUTSIDE | ROAD, note='', grow=.0, check=True):
    """Returns the number of models set, 0 when the box is not free."""
    if L.only is not None and cell_of(x, y) not in L.only: return 0
    (a0, a1, b0, b1), rows = KITS[name]; f = L.at(x, y, yaw); r = rng(name, key); whole = f.box(a0 - grow, a1 + grow, b0 - grow, b1 + grow)
    if check:
        why = L.blocked(whole, ban, paths=paths)
        if why: L.why['kit: ' + why] += 1; return 0
        h = [top(*q) for q in list(whole.exterior.coords)[:4]]
        if max(h) - min(h) > .5: L.why['kit: slope'] += 1; return 0
    n = 0
    for what, a, b, turn, chance in rows:
        what = what if isinstance(what, str) else r.choice(what); go, da, db, dt = r.random() < chance, r.uniform(-.12, .12), r.uniform(-.12, .12), r.uniform(-7, 7); s = r.uniform(.94, 1.06)
        if not go: continue
        small = any(w in what for w in SMALL); exact = name in ('ind_pipes', 'ind_containers') or 'Garage' in what
        n += not f.place(what, a + (0 if exact else da), b + (0 if exact else db), turn + (0 if exact else dt * (6 if small else 1)), s=1. if exact else s, pad=-.04, paths=paths or small, ban=ban, tilt=small or 'Rubble' in what or 'Heap' in what)
    if n: L.journal.append((name, x, y, note, str(n)))
    return n


def scatter(L, poly, names, key, gap=.6, yaw=0., tries=30, step=90, paths=False):
    """Models at free places inside an outline."""
    r = rng('scatter', key); x0, y0, x1, y1 = poly.bounds; n = 0
    for name in names:
        for _ in range(tries):
            x, y = r.uniform(x0, x1), r.uniform(y0, y1); t = yaw + step * r.randrange(int(360 / step)) + r.uniform(-6, 6)
            if not poly.contains(L.footprint(name, x, y, t)) : continue
            if not L.place(name, x, y, t, pad=gap, paths=paths): n += 1; break
    return n
