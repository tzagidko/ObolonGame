"""Generate a native UE post-process material with editable controls, for an SDR deferred camera."""
import unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
E=u.EditorAssetLibrary
M=u.MaterialEditingLibrary
folder='/Game/CityMaterials'
name='M_ObolonInk'
E.make_directory(folder)
def make():
    code=(root/'SourceArt'/'ObolonInk.hlsl').read_text(encoding='utf8')
    if E.does_asset_exist(folder+'/'+name):
        u.log('Ink already exists. Keeping existing graph and values.')
        return
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Cannot create '+name)
    mat.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location',u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    def expr(cls,x,y,**properties):
        node=M.create_material_expression(mat,cls,x,y)
        for k,v in properties.items():node.set_editor_property(k,v)
        return node
    def scene(ID,y):
        return expr(u.MaterialExpressionSceneTexture,-960,y,scene_texture_id=getattr(u.SceneTextureId,'PPI_'+ID))
    base=scene('POST_PROCESS_INPUT0',-400)
    depth=scene('SCENE_DEPTH',-165)
    normal=scene('WORLD_NORMAL',70)
    shading=scene('SHADING_MODEL_ID',200)
    sources=[('SceneRGB',base,''),('ViewDepth',depth,''),('DepthTexel',depth,'InvSize'),('WNormal',normal,''),('ShadingId',shading,'')]
    for j,(label,value) in enumerate([('InkWidth',1.16),('LineOpacity',.94),('Bands',6.),('Saturation',1.22),('Hatch',.27),('FoliageInk',.3),('FoliageHatch',.35)]):
        node=expr(u.MaterialExpressionScalarParameter,-970,330+170*j,parameter_name=label,default_value=value)
        sources.append((label,node,''))
    inputs=[]
    for key,node,out in sources:
        p=u.CustomInput()
        p.set_editor_property('input_name',key)
        inputs.append(p)
    art=expr(u.MaterialExpressionCustom,-370,-60,inputs=inputs,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,description='Obolon | ink, hatch and value bands',code=code)
    for label,node,out in sources:
        if not M.connect_material_expressions(node,out,art,label):
            if label=='DepthTexel' and M.connect_material_expressions(node,'Inv Size',art,label):continue
            raise RuntimeError('Connect '+label+' to the Custom node. See Docs/Art.md')
    if not M.connect_material_property(art,'',u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Connect Custom to Emissive Color')
    M.recompile_material(mat)
    E.save_loaded_asset(mat,False)
    u.log('Generated M_ObolonInk. Wait for shaders and check Material Stats on SM6.')
make()
