"""BP_Pryrichna19_Building: Pryrichna 19 as one actor to look at in the editor and to put into other maps. Run by Tools/Interiors/Import.ps1 -Step House.
In the game the same models stand in the cells of the city (Content/Obolon/Environment): two copies must not be put into Obolon_Test."""
import json, os
import unreal as u
LOG, DST, NAME = 'Obolon env: ', '/Game/Obolon/Interiors/Locations/Pryrichna19', 'BP_Pryrichna19_Building'
E = u.EditorAssetLibrary
rows = json.load(open(os.path.join(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())), 'Saved', 'Env', 'Pryrichna19.json')))
if E.does_asset_exist(DST + '/' + NAME): E.delete_asset(DST + '/' + NAME)
f = u.BlueprintFactory(); f.set_editor_property('parent_class', u.Actor); bp = u.AssetToolsHelpers.get_asset_tools().create_asset(NAME, DST, None, f)
S = u.get_engine_subsystem(u.SubobjectDataSubsystem); L = u.SubobjectDataBlueprintFunctionLibrary; root = S.k2_gather_subobject_data_for_blueprint(bp)[0]; bad = []
def add(cls, parent, name):
    h, why = S.add_new_subobject(u.AddNewSubobjectParams(parent_handle=parent, new_class=cls, blueprint_context=bp))
    if not why.is_empty(): bad.append(str(why))
    S.rename_subobject(h, u.Text(name)); return h, L.get_object(L.get_data(h))
base, _ = add(u.SceneComponent, root, 'House'); count = {}
for name, p, r, s, path in rows:
    m = E.load_asset(path)
    if not m: bad.append(name); continue
    k = count[name] = count.get(name, 0) + 1; h, c = add(u.StaticMeshComponent, base, name.replace('SM_', '') + ('_%d' % k if k > 1 else ''))
    c.set_editor_property('static_mesh', m); c.set_editor_property('relative_location', u.Vector(*p)); c.set_editor_property('relative_rotation', u.Rotator(pitch=r[0], yaw=r[1], roll=r[2])); c.set_editor_property('relative_scale3d', u.Vector(*s))
u.BlueprintEditorLibrary.compile_blueprint(bp); E.save_asset(DST + '/' + NAME, False)
a = u.EditorAssetLibrary.load_blueprint_class(DST + '/' + NAME); n = len(u.get_default_object(a).get_components_by_class(u.StaticMeshComponent)) if a else -1
(u.log_error if bad else u.log)(LOG + ('FAILED %s' % bad[:5] if bad else 'house of %d models, kinds %d' % (len(rows), len(count))))
