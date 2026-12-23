"""Optional, after UE_Partition. Use an open WP level with all blockout actors loaded."""
import unreal as u
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
if not w.get_path_name().startswith('/Game/Maps/Obolon_WP.'): raise RuntimeError('Open Obolon_WP.')
dl=u.get_editor_subsystem(u.DataLayerEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
cells=[a for a in actors if isinstance(a,u.ObolonCell)]
if not cells:raise RuntimeError('Load blockout cells first.')
folder='/Game/ObolonLayers'
u.EditorAssetLibrary.make_directory(folder)
for name in ['Blockout','Landscape','Water','Roads','Architecture','Props','Vegetation','Backdrop','Mission']:
    path=folder+'/DL_'+name
    if u.EditorAssetLibrary.does_asset_exist(path):
        asset=u.EditorAssetLibrary.load_asset(path)
        if any(i.get_asset()==asset for i in dl.get_all_data_layers() if hasattr(i,'get_asset')):continue
    else:
        factory=getattr(u,'DataLayerFactory',None) or getattr(u,'DataLayerAssetFactory',None)
        if not factory:raise RuntimeError('Create DL_* assets manually in /Game/ObolonLayers. See Docs/Stages.md.')
        asset=u.AssetToolsHelpers.get_asset_tools().create_asset('DL_'+name,folder,u.DataLayerAsset,factory())
        if not asset:raise RuntimeError('Could not create '+path)
        u.EditorAssetLibrary.save_loaded_asset(asset)
    param=u.DataLayerCreationParameters()
    param.set_editor_property('data_layer_asset',asset)
    inst=dl.create_data_layer_instance(param)
    if name=='Blockout':dl.add_actors_to_data_layer(cells,inst)
u.log('Review Data Layers and Save All. Production categories start empty.')
