"""DT_Grips: хваты из grips.json. Строки, которых в таблице ещё нет, добавляются; остальные перезаписываются только с OBOLON_GRIPS_RESET=1, потому что их правят в редакторе. Запуск: Tools\\Weapons\\Import.ps1 -Step Grips [-Reset]"""
import json, os
import unreal as u
E = u.EditorAssetLibrary; L = u.DataTableFunctionLibrary; LOG = 'Obolon arms: '; WHERE, NAME = '/Game/Weapons', 'DT_Grips'
DIGITS = ('Thumb', 'Index', 'Middle', 'Ring', 'Pinky'); PARTS = ('Base', 'Middle', 'Tip', 'Aside', 'Roll')


def main():
    path = WHERE + '/' + NAME; a = E.load_asset(path) if E.does_asset_exist(path) else None; old = {}
    if a and os.environ.get('OBOLON_GRIPS_RESET') != '1' and os.environ.get('OBOLON_ARMS_RESET') != '1': old = {r['Name']: r for r in json.loads(L.export_data_table_to_json_string(a))}
    if not a: f = u.DataTableFactory(); f.set_editor_property('struct', u.load_object(None, '/Script/Obolon.ObolonGripRow')); a = u.AssetToolsHelpers.get_asset_tools().create_asset(NAME, WHERE, u.DataTable, f)
    rows = []; src = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'grips.json'), encoding='utf8'))
    for name, r in src.items():
        if name in old: rows.append(old.pop(name)); continue
        rows.append(dict(Name=name, At=dict(zip('XYZ', r['At'])), Turn=dict(zip(('Pitch', 'Yaw', 'Roll'), r['Turn'])), From=dict(zip('XYZ', r['From'])), Lift=r.get('Lift', 24), Guard=dict(zip('XYZ', r.get('Guard', (0, 0, 0)))), **{d: dict(zip(PARTS, r[d])) for d in DIGITS + ('Open', 'Trigger')}))
    rows += old.values()
    if not L.fill_data_table_from_json_string(a, json.dumps(rows)): raise RuntimeError('grips.json')
    E.save_loaded_asset(a, False); u.log(LOG + 'grips %d' % len(L.get_data_table_row_names(a)))


try: main()
except Exception as e: u.log_error(LOG + 'FAILED ' + str(e)); raise
