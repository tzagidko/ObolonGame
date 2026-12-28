"""DA_Prices_MinskyMarket, DA_Stock_MinskyMarket, DA_Vendor_MinskyMarket and BP_Vendor_MinskyMarket from Tools/Interiors/vendor.py. Run by Tools/Interiors/Import.ps1 -Step Vendor.
Later they are tuned in the editor; running this step again writes the tables of vendor.py over them."""
import json, os
import unreal as u
LOG, DST = 'Obolon env: ', '/Game/Obolon/Interiors/Vendor'
E = u.EditorAssetLibrary; tools = u.AssetToolsHelpers.get_asset_tools()
D = json.load(open(os.path.join(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())), 'Saved', 'Env', 'Vendor.json'), encoding='utf8'))


def data(name, cls):
    if E.does_asset_exist(DST + '/' + name): return E.load_asset(DST + '/' + name)
    f = u.DataAssetFactory(); f.set_editor_property('data_asset_class', cls); return tools.create_asset(name, DST, cls, f)


def fill(o, **k): [o.set_editor_property(a, b) for a, b in k.items()]; return o


try:
    items = {str(q.get_editor_property('item_id')) for q in E.load_asset('/Game/Obolon/Interiors/Data/DA_Items').get_editor_property('items')}; bad = []
    prices = fill(data('DA_Prices_MinskyMarket', u.ObolonVendorPrices), prices={k: float(v) for k, v in D['prices'].items()}, share=D['share'], share_of=D['share_of'], refuses=D['refuses']); E.save_loaded_asset(prices, False)
    rows = []
    for r in D['stock']:
        if r['kind'] not in ('WEAPON', 'BACKPACK', 'GEAR') and r['id'] not in items: bad.append(r['id'])
        rows.append(fill(u.ObolonStockRow(), kind=getattr(u.ObolonGoodsKind, r['kind']), id=r['id'], count=r['count'], pack=r['pack'], durability=float(r['durability']), places=[u.Transform(location=u.Vector(*p[:3]), rotation=u.Rotator(yaw=p[3])) for p in r['places']]))
    stock = fill(data('DA_Stock_MinskyMarket', u.ObolonVendorStock), rows=rows); E.save_loaded_asset(stock, False)
    look = []
    for mesh, point in D['look']:
        m = E.load_asset('/Game/Weapons/Meshes/Gear/' + mesh)
        if not m: bad.append(mesh); continue
        look.append(fill(u.ObolonGearPart(), mesh=m, point=point))
    body = E.load_asset(D['body'])
    if not body: bad.append(D['body'])
    who = fill(data('DA_Vendor_MinskyMarket', u.ObolonVendorProfile), title=D['title'], hello=D['hello'], stock=stock, prices=prices, body=body, look=look, wears=D['wears'], counter=u.Vector(*D['counter'])); E.save_loaded_asset(who, False)
    path = DST + '/BP_Vendor_MinskyMarket'
    if E.does_asset_exist(path): bp = E.load_asset(path)
    else: f = u.BlueprintFactory(); f.set_editor_property('parent_class', u.ObolonVendor); bp = tools.create_asset('BP_Vendor_MinskyMarket', DST, None, f)
    u.BlueprintEditorLibrary.compile_blueprint(bp); u.get_default_object(E.load_blueprint_class(path)).set_editor_property('profile', who); u.BlueprintEditorLibrary.compile_blueprint(bp); E.save_asset(path, False)
    got = u.get_default_object(E.load_blueprint_class(path)).get_editor_property('profile')
    if got != who: bad.append('profile is not kept')
    if bad: raise RuntimeError(str(bad))
    u.log(LOG + 'vendor: rows %d, prices %d, pieces of clothes %d' % (len(rows), len(D['prices']), len(look)))
except Exception as e: u.log_error(LOG + 'FAILED ' + repr(e)); raise
