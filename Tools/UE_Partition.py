"""Optional. Run in a saved, EMPTY OPEN WORLD level /Game/Maps/Obolon_WP."""
import unreal as u, json,os
src=os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
if not world.get_path_name().startswith('/Game/Maps/Obolon_WP.'):
    raise RuntimeError('Save an Empty Open World as /Game/Maps/Obolon_WP first.')
if not u.EditorAssetLibrary.does_asset_exist('/Game/CityMaterials/M_Solid'):
    raise RuntimeError('Run UE_Materials.py first')
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
if any(isinstance(a,u.ObolonCell) for a in actors.get_all_level_actors()):
    raise RuntimeError('There are already cells here. Use an empty level, or remove the old cells first.')
with open(os.path.join(src,'Geo','Cells.json'),encoding='utf8') as f: cells=json.load(f)['cells']
with u.ScopedSlowTask(len(cells),'Оболонь • построение ячеек') as job:
    job.make_dialog(True)
    for i,j,x,y,name,ni,ns in cells:
        if job.should_cancel():break
        job.enter_progress_frame(1,name)
        a=actors.spawn_actor_from_class(u.ObolonCell,u.Vector(x*100,y*100,0))
        a.set_actor_label('OB_%02d_%02d'%(i,j))
        a.set_folder_path('Obolon/Blockout')
        a.set_editor_property('tile_x',i)
        a.set_editor_property('tile_y',j)
        a.populate()
        a.modify()
u.log('Review the new actors and use Save All for the map and external actors.')
