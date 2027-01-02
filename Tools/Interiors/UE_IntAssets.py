"""Sounds, walking surfaces, room acoustics, items and loot tables: /Game/Obolon/Interiors/{Audio,Data}. Run by Tools/Interiors/Import.ps1 -Step Assets.
Items and tables are written only when missing, so edits made in the editor stay; delete an asset to get the default back.
"""
import json, os
import unreal as u
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
E = u.EditorAssetLibrary; tools = u.AssetToolsHelpers.get_asset_tools(); LOG = 'Obolon env: '
AUDIO, DATA, MESH = '/Game/Obolon/Interiors/Audio', '/Game/Obolon/Interiors/Data', '/Game/Obolon/Interiors/'
LOOPS = {'LampBuzz', 'Drip', 'CityWind', 'RoofWind', 'Draft', 'RoofCreak', 'MetalCreak', 'Sparks', 'Cables', 'GeneratorRun', 'RadioNoise', 'FanRun'}
INFO = json.load(open(os.path.join(SRC, 'Tools', 'Interiors', 'meshes.json'), encoding='utf8'))
ITEMS = (('Water', 'Питна вода', 'Їжа', 6, 'SM_Item_Water'), ('Canned', 'Консерви «Дніпровські»', 'Їжа', 10, 'SM_Item_Can'), ('Bandage', 'Бинт', 'Медицина', 10, 'SM_Item_Bandage'), ('Battery', 'Батарейки', 'Електрика', 12, 'SM_Item_Batteries'), ('Flashlight', 'Ліхтарик', 'Обладнання', 1, 'SM_Item_Flashlight'),
         ('KeyTech', 'Ключ від техприміщення', 'Ключі', 1, 'SM_Item_Key'), ('Metal', 'Металеві деталі', 'Матеріали', 40, 'SM_Item_Metal'), ('Tools', 'Інструменти', 'Обладнання', 5, 'SM_Item_Tools'), ('Electronics', 'Електронні компоненти', 'Матеріали', 30, 'SM_Item_Electronics'), ('Watch', 'Старовинний годинник', 'Цінне', 5, 'SM_Item_Watch'),
         ('KeyFlat', 'Ключ від квартири 6', 'Ключі', 1, 'SM_Item_Key'), ('KeyHome', 'Ключі від квартири 71', 'Ключі', 1, 'SM_Item_Key'), ('KeyMarket', 'Ключ від складу ринку', 'Ключі', 1, 'SM_Item_Key'), ('KeyPlaza', 'Службовий ключ торгового центру', 'Ключі', 1, 'SM_Item_Key'),
         ('Medkit', 'Аптечка', 'Медицина', 5, 'SM_Item_Medkit'), ('Wires', 'Проводи', 'Матеріали', 20, 'SM_Item_Wires'), ('Tape', 'Ізолента', 'Матеріали', 10, 'SM_Item_Tape'), ('Board', 'Друкована плата', 'Матеріали', 10, 'SM_Item_Board'), ('Canister', 'Каністра з пальним', 'Обладнання', 2, 'SM_Item_Canister'), ('CanisterEmpty', 'Порожня каністра', 'Обладнання', 3, 'SM_Item_Canister'),
         ('Coupon', 'Талон обміну', 'Гроші', 99, 'SM_Item_Coupon'), ('KeyWarehouse', 'Ключ від складу на подвір’ї', 'Ключі', 1, 'SM_Item_Key'),
         ('CigObrii', 'Сигарети «Обрій»', 'Сигарети', 20, 'SM_Cig_Pack_Obrii'), ('CigKashtan', 'Сигарети «Каштан»', 'Сигарети', 20, 'SM_Cig_Pack_Kashtan'), ('CigTuman', 'Сигарети «Туман»', 'Сигарети', 20, 'SM_Cig_Pack_Tuman'), ('Lighter', 'Запальничка', 'Обладнання', 1, 'SM_Lighter'),
         ('Ring', 'Золота каблучка', 'Цінне', 5, 'SM_Item_Ring'), ('Camera', 'Плівковий фотоапарат', 'Цінне', 1, 'SM_Item_Camera'), ('Coins', 'Срібні монети', 'Цінне', 10, 'SM_Item_Coins'))
# what a horse takes from the palm: ObolonHorseMind, Foods in DefaultGame.ini
ITEMS += (('Apple', 'Яблуко', 'Їжа', 6, 'SM_Item_Apple'), ('Carrot', 'Морква', 'Їжа', 6, 'SM_Item_Carrot'), ('Bread', 'Хліб', 'Їжа', 4, 'SM_Item_Bread'))
# the kiosk in the yard: kiosk.py. Beer is heavy, a bottle takes a whole cell
ITEMS += (('Beer', 'Пиво «Чапля»', 'Напої', 6, 'SM_Item_Beer'), ('Ryvok', 'Енергетик «Ривок»', 'Напої', 6, 'SM_Item_Ryvok'), ('BottleEmpty', 'Порожня пляшка', 'Тара', 12, 'SM_Item_BottleEmpty'))
# the outposts: the boss of each one carries the key of its vault
VAULTS = ('Богатирська', 'Героїв Дніпра', 'Івасюка', 'метро «Героїв Дніпра»', 'Прирічна')
ITEMS += tuple(('KeyVault%d' % (k + 1), 'Ключ від сховища: ' + n, 'Ключі', 1, 'SM_Item_Key') for k, n in enumerate(VAULTS))
# id: (weight of one in kg, price in coupons, sound of taking it, description)
MORE = dict(Water=(1., 3, 'TakeBottle', 'Пляшка чистої води.'), Canned=(.4, 4, 'TakeMetal', 'Рибні консерви з хвилею на етикетці. Папір вицвів, але банка ціла.'), Bandage=(.05, 3, 'TakeSoft', 'Стерильний бинт у паперовій обгортці.'), Battery=(.05, 2, 'TakeSoft', 'Пара пальчикових батарейок.'), Flashlight=(.3, 12, 'Take', 'Кишеньковий ліхтарик.'),
            KeyTech=(.03, 0, 'TakeKey', 'Ключ із биркою «Техн.».'), KeyFlat=(.03, 0, 'TakeKey', 'Ключ із номером квартири на бирці.'), KeyHome=(.05, 0, 'TakeKey', 'Зв’язка: домофон, замок, комірка.'), KeyMarket=(.03, 0, 'TakeKey', 'Ключ від закритої секції ринку.'), KeyPlaza=(.03, 0, 'TakeKey', 'Ключ персоналу торгового центру.'), KeyWarehouse=(.04, 0, 'TakeKey', 'Важкий ключ від навісного замка.'),
            Metal=(.3, 1, 'TakeMetal', 'Болти, пластини й уламки, з яких ще можна щось зробити.'), Tools=(1.2, 8, 'TakeMetal', 'Молоток, викрутка й плоскогубці.'), Electronics=(.1, 3, 'Take', 'Резистори, конденсатори та інший дріб’язок.'), Watch=(.08, 25, 'TakeKey', 'Кишеньковий годинник, що досі цокає.'), Medkit=(.8, 14, 'TakeSoft', 'Аптечка з повним набором.'), Wires=(.2, 2, 'TakeSoft', 'Моток мідних проводів.'),
            Tape=(.1, 2, 'TakeSoft', 'Сіра клейка стрічка.'), Board=(.05, 4, 'Take', 'Плата з робочими мікросхемами.'), Canister=(8., 15, 'TakeMetal', 'Повна каністра пального. Вистачить, щоб запустити генератор або залити пів бака машини.'), CanisterEmpty=(1.5, 2, 'TakeMetal', 'Порожня каністра: залишився тільки запах.'), Coupon=(.001, 0, 'Paper', 'Папірці, які беруть за товар на базарі. Перевірочна валюта.'),
            CigObrii=(.001, 0, 'TakeSoft', 'Найдешевші. Міцні й сухі.'), CigKashtan=(.001, 0, 'TakeSoft', 'Звичайні сигарети з фільтром. Пачку відкрито недавно.'), CigTuman=(.001, 0, 'TakeSoft', 'Довоєнна пачка, які тепер бережуть. М’який дим.'), Lighter=(.05, 4, 'TakeKey', 'Бензинова запальничка. Не гасне на вітрі.'),
            Ring=(.01, 40, 'TakeKey', 'Тонка обручка. Торговець на ринку дає за золото добру ціну.'), Camera=(.6, 30, 'Take', 'Важкий механічний фотоапарат у шкіряному футлярі.'), Coins=(.01, 6, 'TakeKey', 'Кілька старих монет зі срібла.'))
MORE.update(Apple=(.15, 2, 'TakeSoft', 'Яблуко з саду на Прирічній. Коні такі люблять.'), Carrot=(.1, 2, 'TakeSoft', 'Солодка морквина. Кінь візьме просто з долоні.'), Bread=(.4, 3, 'TakeSoft', 'Кругла хлібина, ще м’яка. Стане і людині, і коневі.'))
MORE.update(Beer=(.95, 4, 'TakeBottle', 'Світле, з чаплею на етикетці. Варять десь за дамбою, розливають у довоєнні пляшки.'), Ryvok=(.35, 7, 'TakeMetal', 'Алкогольний енергетик. Хвилину здається, що ти тверезий і бігаєш як кінь.'), BottleEmpty=(.4, 1, 'TakeBottle', 'Приймають у ларку. Або кинути подалі: дзвону на весь двір.'))
UNIQUE = {'Ring', 'Camera', 'KeyWarehouse', 'KeyTech', 'KeyFlat', 'KeyHome', 'KeyMarket', 'KeyPlaza', 'Watch', 'Flashlight'}
# Stage 7. id: (cells one stack takes, how many in a stack, only in a backpack, fits the chest rig). 0 cells: money, keys and the hero's own torch lie apart
CELLS = dict(Water=(2, 1, 0, 0), Canned=(1, 2, 0, 0), Bandage=(1, 3, 0, 1), Medkit=(2, 1, 0, 0), FirstAid=(2, 1, 0, 0), Painkiller=(1, 5, 0, 1), Battery=(1, 4, 0, 1), Flashlight=(0, 1, 0, 0), Coupon=(0, 9999, 0, 0), Watch=(1, 1, 0, 0), Lighter=(1, 1, 0, 0), Ring=(1, 5, 0, 0), Camera=(1, 1, 0, 0), Coins=(1, 10, 0, 0), CigObrii=(1, 20, 0, 0), CigKashtan=(1, 20, 0, 0), CigTuman=(1, 20, 0, 0),
             Metal=(1, 5, 0, 0), Tools=(4, 1, 1, 0), Electronics=(1, 5, 0, 0), Wires=(1, 3, 0, 0), Tape=(1, 3, 0, 0), Board=(1, 4, 0, 0), Canister=(4, 1, 1, 0), CanisterEmpty=(4, 1, 1, 0), TinCan=(1, 2, 0, 0),
             GrenadeFrag=(1, 1, 0, 1), GrenadeSmoke=(1, 1, 0, 1), GrenadeFlash=(1, 1, 0, 1), ChargeRemote=(1, 1, 0, 1), **{k: (0, 1, 0, 0) for k in ('KeyTech', 'KeyFlat', 'KeyHome', 'KeyMarket', 'KeyPlaza', 'KeyWarehouse')})
CELLS.update(Apple=(1, 3, 0, 0), Carrot=(1, 3, 0, 0), Bread=(1, 2, 0, 0))
CELLS.update(Beer=(1, 1, 0, 0), Ryvok=(1, 2, 0, 0), BottleEmpty=(1, 2, 0, 0))
# Rounds are things now: id: (name, in one cell, kg of one, coupons for one, picture)
ROUNDS = dict(AmmoPistol=('Пістолетні набої', 30, .010, 1, 'SM_AmmoBox'), AmmoMagnum=('Револьверні набої', 30, .020, 2, 'SM_AmmoBox'), AmmoRifle=('Автоматні набої', 30, .016, 1, 'SM_AmmoBox'), AmmoLight=('Малокаліберні набої', 30, .011, 1, 'SM_AmmoBox'),
              AmmoShell=('Набої для дробовика', 10, .040, 2, 'SM_AmmoShells'), AmmoHeavy=('Гвинтівкові набої', 20, .026, 2, 'SM_AmmoBox'))
MORE.update({'KeyVault%d' % (k + 1): (.05, 0, 'TakeKey', 'Важкий ключ зі знаком «Рейджленду». Такий носить тільки старший.') for k in range(5)})
CELLS.update({'KeyVault%d' % (k + 1): (0, 1, 0, 0) for k in range(len(VAULTS))})
UNIQUE.update('KeyVault%d' % (k + 1) for k in range(len(VAULTS)))
# (item, weight, from, to); what a place would really hold
LOOT = dict(Flat=(1, 3, (('Canned', 3, 1, 2), ('Water', 3, 1, 1), ('Bandage', 1, 1, 1), ('Battery', 2, 1, 2), ('Electronics', .6, 1, 1), ('Watch', .06, 1, 1))), Kitchen=(1, 3, (('Canned', 5, 1, 3), ('Water', 4, 1, 2), ('Battery', .5, 1, 1))), Pharmacy=(1, 3, (('Bandage', 6, 1, 3), ('Water', 2, 1, 1), ('Battery', .5, 1, 1))),
            Grocery=(1, 3, (('Canned', 6, 1, 3), ('Water', 5, 1, 2), ('Battery', 1, 1, 2))), Electro=(1, 3, (('Electronics', 5, 1, 3), ('Battery', 4, 1, 3), ('Metal', 1, 1, 1))), Hardware=(1, 3, (('Metal', 5, 1, 4), ('Tools', 3, 1, 1), ('Battery', 2, 1, 2), ('Electronics', 1, 1, 1))), Office=(1, 2, (('Battery', 3, 1, 2), ('Electronics', 2, 1, 1), ('Water', 2, 1, 1))),
            Workshop=(1, 3, (('Tools', 4, 1, 1), ('Metal', 5, 1, 5), ('Electronics', 1, 1, 2))), Clothes=(1, 2, (('Bandage', 2, 1, 1), ('Metal', 1, 1, 1), ('Battery', 1, 1, 1))), Guard=(1, 2, (('Battery', 4, 1, 2), ('Bandage', 2, 1, 1), ('Water', 2, 1, 1), ('Tools', 1, 1, 1))), Cache=(3, 4, (('Canned', 4, 2, 4), ('Water', 4, 1, 3), ('Bandage', 3, 1, 3), ('Battery', 3, 2, 4), ('Tools', 1, 1, 1), ('Electronics', 1, 1, 3))))

# Stage 3: what the new things add to the tables
EXTRA = dict(Grocery=(('Beer', 1, 1, 2), ('Ryvok', .6, 1, 1), ('Apple', 2, 1, 2), ('Carrot', 2, 1, 3), ('Bread', 2, 1, 1)), Flat=(('Apple', .8, 1, 2), ('Bread', .6, 1, 1), ('Coupon', 1.5, 1, 5), ('Tape', .7, 1, 1), ('CigObrii', .5, 3, 9), ('Coins', .25, 1, 3), ('Ring', .08, 1, 1), ('Camera', .06, 1, 1)), Kitchen=(('Beer', .8, 1, 2), ('BottleEmpty', 1, 1, 2), ('Apple', 2, 1, 2), ('Carrot', 2, 1, 3), ('Bread', 2, 1, 1), ('Coupon', 1, 2, 6), ('CigObrii', .3, 2, 6)), Clothes=(('CigKashtan', .5, 2, 8), ('Lighter', .15, 1, 1)), Pharmacy=(('Medkit', 1.5, 1, 1),), Electro=(('Wires', 3, 1, 3), ('Board', 2.5, 1, 2)), Hardware=(('Tape', 2, 1, 2), ('Wires', 2, 1, 3), ('CanisterEmpty', .7, 1, 1)), Office=(('Coupon', 2, 2, 8), ('Tape', 1, 1, 1), ('CigKashtan', .5, 3, 10)),
             Workshop=(('Wires', 2, 1, 3), ('Tape', 1.5, 1, 1), ('CanisterEmpty', .8, 1, 1)), Guard=(('Coupon', 1.5, 2, 8), ('CigKashtan', 1, 4, 12), ('Lighter', .3, 1, 1)), Cache=(('Medkit', 1.5, 1, 1), ('Coupon', 3, 5, 15), ('CigTuman', .6, 5, 20), ('Coins', .8, 2, 6)))


TABLES = os.environ.get('OBOLON_TABLES') == '1'   # only the item and loot tables: the sounds stay as they are

# The outposts: what a place gives depends on its kind. Ammo goes to the pouches, not to the bag
AMMO = (('AmmoShell', 4, 2, 6), ('AmmoPistol', 4, 6, 14), ('AmmoRifle', 3, 6, 15), ('AmmoLight', 2, 8, 20))
LOOT.update(OutBarrack=(1, 3, (*AMMO, ('Bandage', 3, 1, 2), ('Canned', 2, 1, 2), ('Medkit', .6, 1, 1), ('Coupon', 1.5, 2, 8))), OutConcrete=(1, 3, (*AMMO, ('Bandage', 2, 1, 2), ('Metal', 1, 1, 3), ('GrenadeFrag', .4, 1, 1), ('Coupon', 1.5, 3, 10))),
            OutYard=(2, 4, (*AMMO, ('AmmoHeavy', 1, 3, 8), ('Medkit', 1, 1, 1), ('Bandage', 2, 1, 3), ('GrenadeFrag', .7, 1, 1), ('GrenadeSmoke', .7, 1, 1), ('Coupon', 2, 5, 15))), OutMed=(1, 3, (('Bandage', 6, 1, 3), ('Medkit', 1.6, 1, 1), ('Water', 2, 1, 1))))


def asset(name, where, cls, factory):
    path = where + '/' + name
    return (E.load_asset(path), False) if E.does_asset_exist(path) else (tools.create_asset(name, where, cls, factory), True)


def data(name, cls):
    f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', cls); return asset(name, DATA, cls, f)


def sounds():
    src = os.path.join(SRC, 'SourceArt', 'Interiors', 'Sounds'); names = sorted(f[:-4] for f in os.listdir(src) if f.endswith('.wav')); tasks = []
    for n in names:
        t = u.AssetImportTask()
        for k, v in dict(filename=os.path.join(src, n + '.wav'), destination_path=AUDIO, automated=True, save=False, replace_existing=True).items(): t.set_editor_property(k, v)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    for n in names:
        s = E.load_asset(AUDIO + '/' + n)
        if not s: raise RuntimeError('no sound ' + n)
        s.set_editor_property('looping', n[2:] in LOOPS); E.save_loaded_asset(s, False)
    return len(names)


def main():
    n = 0
    if not TABLES: n = sounds(); rooms()
    tables(n)


def rooms():
    for k, name in enumerate(('Concrete', 'Wood', 'Metal', 'Tile', 'Glass', 'Linoleum', 'Carpet', 'Debris')):
        p, _ = asset('PM_' + name, AUDIO, u.PhysicalMaterial, u.PhysicalMaterialFactoryNew()); p.set_editor_property('surface_type', getattr(u.PhysicalSurface, 'SURFACE_TYPE%d' % (k + 1))); E.save_loaded_asset(p, False)
    for name, v in ({} if TABLES else dict(Room=dict(density=.9, diffusion=.9, gain=.22, decay_time=.45, late_gain=.5, reflections_gain=.3), Hall=dict(density=1., diffusion=1., gain=.3, decay_time=1.9, late_gain=1., reflections_gain=.12), Stairwell=dict(density=1., diffusion=.75, gain=.34, decay_time=2.6, late_gain=1.3, reflections_gain=.2), Basement=dict(density=1., diffusion=.6, gain=.32, decay_time=1.6, late_gain=1.1, reflections_gain=.3, gain_hf=.6))).items():
        r, _ = asset('RV_' + name, AUDIO, u.ReverbEffect, u.ReverbEffectFactory())
        for a, b in v.items(): r.set_editor_property(a, b)
        E.save_loaded_asset(r, False)


def tables(n):
    d, new = data('DA_Items', u.ObolonItemSet)
    rows = list(d.get_editor_property('items')); have = {str(q.get_editor_property('item_id')) for q in rows}; changed = False
    for i, title, cat, stack, mesh in ITEMS:   # rows edited in the editor stay as they are
        if i in have: continue
        m = E.load_asset(MESH + INFO[mesh]['cat'] + '/' + mesh)
        if not m: raise RuntimeError('no mesh ' + mesh)
        q = u.ObolonItemDefinition(); [q.set_editor_property(a, b) for a, b in dict(item_id=i, display_name=title, category=cat, max_stack=stack, mesh=m, unique=i in UNIQUE).items()]; size, stack, bulky, rig = CELLS.get(i, (1, stack, 0, 0)); [q.set_editor_property(a, b) for a, b in dict(item_size=size, max_stack=stack, bulky=bool(bulky), rig=bool(rig)).items()]; rows.append(q); changed = True
    for q in rows:   # what Stage 3 added to an item is filled in once
        w, price, sound, text = MORE.get(str(q.get_editor_property('item_id')), (None,) * 4)
        if w is None or str(q.get_editor_property('description')): continue
        [q.set_editor_property(a, b) for a, b in dict(weight=w, price=price, sound=sound, description=text).items()]; changed = True
    if 'AmmoPistol' not in have:   # Stage 7: sizes are written once, later they are tuned in the editor
        for i, (title, stack, kg, price, mesh) in ROUNDS.items():
            m = E.load_asset('/Game/Weapons/Meshes/Gear/' + mesh)
            if not m: raise RuntimeError('no mesh ' + mesh)
            q = u.ObolonItemDefinition(); [q.set_editor_property(a, b) for a, b in dict(item_id=i, display_name=title, category='Набої', max_stack=stack, mesh=m, weight=kg, price=price, sound='TakeMetal', description='', item_size=1, rig=True).items()]; rows.append(q)
        for q in rows:
            i = str(q.get_editor_property('item_id'))
            if i in ROUNDS: continue
            size, stack, bulky, rig = CELLS.get(i, (1, 1, 0, 0))   # everything else is a weapon part
            [q.set_editor_property(a, b) for a, b in dict(item_size=size, max_stack=stack, bulky=bool(bulky), rig=bool(rig)).items()]
        changed = True
    if changed: d.set_editor_property('items', rows); E.save_loaded_asset(d, False)
    for name, (lo, hi, rows) in LOOT.items():
        t, new = data('LT_' + name, u.ObolonLootTable); rows = rows + EXTRA.get(name, ())
        if not new and len(t.get_editor_property('rows')) >= len(rows): continue
        out = []
        for i, w, a, b in rows: q = u.ObolonLootRow(); [q.set_editor_property(x, y) for x, y in dict(item_id=i, weight=w, min=a, max=b).items()]; out.append(q)
        t.set_editor_property('rows', out); t.set_editor_property('min_rolls', lo); t.set_editor_property('max_rolls', hi); E.save_loaded_asset(t, False)
    u.log(LOG + 'sounds %d, items %d, tables %d' % (n, len(d.get_editor_property('items')), len(LOOT)))


if __name__ == '__main__':
    try: main()
    except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
