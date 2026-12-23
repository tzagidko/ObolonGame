"""Sounds, walking surfaces, room acoustics, items and loot tables: /Game/Obolon/Interiors/{Audio,Data}. Run by Tools/Interiors/Import.ps1 -Step Assets.
Items and tables are written only when missing, so edits made in the editor stay; delete an asset to get the default back.
"""
import json, os
import unreal as u
SRC = os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
E = u.EditorAssetLibrary; tools = u.AssetToolsHelpers.get_asset_tools(); LOG = 'Obolon env: '
AUDIO, DATA, MESH = '/Game/Obolon/Interiors/Audio', '/Game/Obolon/Interiors/Data', '/Game/Obolon/Interiors/'
LOOPS = {'LampBuzz', 'Drip', 'CityWind', 'RoofWind', 'Draft', 'RoofCreak', 'MetalCreak', 'Sparks', 'Cables'}
INFO = json.load(open(os.path.join(SRC, 'Tools', 'Interiors', 'meshes.json'), encoding='utf8'))
ITEMS = (('Water', 'Питна вода', 'Їжа', 6, 'SM_Item_Water'), ('Canned', 'Консерви', 'Їжа', 10, 'SM_Item_Can'), ('Bandage', 'Бинт', 'Медицина', 10, 'SM_Item_Bandage'), ('Battery', 'Батарейки', 'Електрика', 12, 'SM_Item_Batteries'), ('Flashlight', 'Ліхтарик', 'Обладнання', 1, 'SM_Item_Flashlight'),
         ('KeyTech', 'Ключ від техприміщення', 'Ключі', 1, 'SM_Item_Key'), ('Metal', 'Металеві деталі', 'Матеріали', 40, 'SM_Item_Metal'), ('Tools', 'Інструменти', 'Обладнання', 5, 'SM_Item_Tools'), ('Electronics', 'Електронні компоненти', 'Матеріали', 30, 'SM_Item_Electronics'), ('Watch', 'Старовинний годинник', 'Цінне', 5, 'SM_Item_Watch'),
         ('KeyFlat', 'Ключ від квартири 6', 'Ключі', 1, 'SM_Item_Key'), ('KeyHome', 'Ключі від квартири 71', 'Ключі', 1, 'SM_Item_Key'), ('KeyMarket', 'Ключ від складу ринку', 'Ключі', 1, 'SM_Item_Key'), ('KeyPlaza', 'Службовий ключ торгового центру', 'Ключі', 1, 'SM_Item_Key'))
UNIQUE = {'KeyTech', 'KeyFlat', 'KeyHome', 'KeyMarket', 'KeyPlaza', 'Watch', 'Flashlight'}
# (item, weight, from, to); what a place would really hold
LOOT = dict(Flat=(1, 3, (('Canned', 3, 1, 2), ('Water', 3, 1, 1), ('Bandage', 1, 1, 1), ('Battery', 2, 1, 2), ('Electronics', .6, 1, 1), ('Watch', .06, 1, 1))), Kitchen=(1, 3, (('Canned', 5, 1, 3), ('Water', 4, 1, 2), ('Battery', .5, 1, 1))), Pharmacy=(1, 3, (('Bandage', 6, 1, 3), ('Water', 2, 1, 1), ('Battery', .5, 1, 1))),
            Grocery=(1, 3, (('Canned', 6, 1, 3), ('Water', 5, 1, 2), ('Battery', 1, 1, 2))), Electro=(1, 3, (('Electronics', 5, 1, 3), ('Battery', 4, 1, 3), ('Metal', 1, 1, 1))), Hardware=(1, 3, (('Metal', 5, 1, 4), ('Tools', 3, 1, 1), ('Battery', 2, 1, 2), ('Electronics', 1, 1, 1))), Office=(1, 2, (('Battery', 3, 1, 2), ('Electronics', 2, 1, 1), ('Water', 2, 1, 1))),
            Workshop=(1, 3, (('Tools', 4, 1, 1), ('Metal', 5, 1, 5), ('Electronics', 1, 1, 2))), Clothes=(1, 2, (('Bandage', 2, 1, 1), ('Metal', 1, 1, 1), ('Battery', 1, 1, 1))), Guard=(1, 2, (('Battery', 4, 1, 2), ('Bandage', 2, 1, 1), ('Water', 2, 1, 1), ('Tools', 1, 1, 1))), Cache=(3, 4, (('Canned', 4, 2, 4), ('Water', 4, 1, 3), ('Bandage', 3, 1, 3), ('Battery', 3, 2, 4), ('Tools', 1, 1, 1), ('Electronics', 1, 1, 3))))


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
    n = sounds()
    for k, name in enumerate(('Concrete', 'Wood', 'Metal', 'Tile', 'Glass', 'Linoleum', 'Carpet', 'Debris')):
        p, _ = asset('PM_' + name, AUDIO, u.PhysicalMaterial, u.PhysicalMaterialFactoryNew()); p.set_editor_property('surface_type', getattr(u.PhysicalSurface, 'SURFACE_TYPE%d' % (k + 1))); E.save_loaded_asset(p, False)
    for name, v in dict(Room=dict(density=.9, diffusion=.9, gain=.22, decay_time=.45, late_gain=.5, reflections_gain=.3), Hall=dict(density=1., diffusion=1., gain=.3, decay_time=1.9, late_gain=1., reflections_gain=.12), Stairwell=dict(density=1., diffusion=.75, gain=.34, decay_time=2.6, late_gain=1.3, reflections_gain=.2), Basement=dict(density=1., diffusion=.6, gain=.32, decay_time=1.6, late_gain=1.1, reflections_gain=.3, gain_hf=.6)).items():
        r, _ = asset('RV_' + name, AUDIO, u.ReverbEffect, u.ReverbEffectFactory())
        for a, b in v.items(): r.set_editor_property(a, b)
        E.save_loaded_asset(r, False)
    d, new = data('DA_Items', u.ObolonItemSet)
    if new or len(d.get_editor_property('items')) < len(ITEMS):
        rows = []
        for i, title, cat, stack, mesh in ITEMS:
            m = E.load_asset(MESH + INFO[mesh]['cat'] + '/' + mesh)
            if not m: raise RuntimeError('no mesh ' + mesh)
            q = u.ObolonItemDefinition(); [q.set_editor_property(a, b) for a, b in dict(item_id=i, display_name=title, category=cat, max_stack=stack, mesh=m, unique=i in UNIQUE).items()]; rows.append(q)
        d.set_editor_property('items', rows); E.save_loaded_asset(d, False)
    for name, (lo, hi, rows) in LOOT.items():
        t, new = data('LT_' + name, u.ObolonLootTable)
        if not new and len(t.get_editor_property('rows')): continue
        out = []
        for i, w, a, b in rows: q = u.ObolonLootRow(); [q.set_editor_property(x, y) for x, y in dict(item_id=i, weight=w, min=a, max=b).items()]; out.append(q)
        t.set_editor_property('rows', out); t.set_editor_property('min_rolls', lo); t.set_editor_property('max_rolls', hi); E.save_loaded_asset(t, False)
    u.log(LOG + 'sounds %d, items %d, tables %d' % (n, len(d.get_editor_property('items')), len(LOOT)))


if __name__ == '__main__':
    try: main()
    except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
