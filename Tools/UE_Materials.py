"""Run once from UE 5.5 > Tools > Execute Python Script, before Play."""
import unreal as u
import os
SRC=os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DST='/Game/CityMaterials'
E=u.EditorAssetLibrary
M=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
E.make_directory(DST)
def load(name):
    path=DST+'/'+name
    if E.does_asset_exist(path):return E.load_asset(path)
    task=u.AssetImportTask()
    for key,value in dict(filename=os.path.join(SRC,'SourceArt',name+'.png'),destination_path=DST,automated=True,save=True,replace_existing=False).items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    tex=E.load_asset(path)
    if not tex:raise RuntimeError('Texture import failed '+path)
    return tex
def expr(cls,x,y,**kwargs):
    node=M.create_material_expression(mat,getattr(u,'MaterialExpression'+cls),x,y)
    for k,v in kwargs.items():node.set_editor_property(k,v)
    return node
def connect(src,target,pin):
    if not M.connect_material_expressions(src,'',target,pin):raise RuntimeError('Failed input '+pin)
def out(node,k):
    if not M.connect_material_property(node,'',getattr(u.MaterialProperty,'MP_'+k)):raise RuntimeError('Failed output '+k)
def mul(a,b,y):
    f=expr('Multiply',-300,y);connect(a,f,'A');connect(b,f,'B');return f
def sample(name,y):return expr('TextureSample',-740,y,texture=load('T_'+name))
for base in ['Solid','Tint','River','Panels','Glass','Asphalt','Signs','P01','P02','P03','P04','P05','P06','P07']:
    label='M_'+base
    if E.does_asset_exist(DST+'/'+label):
        u.log('Keeping existing '+label)
        continue
    mat=tools.create_asset(label,DST,u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Material creation failed '+label)
    mat.set_editor_property('two_sided',True)
    if base=='Tint':
        try:mat.set_editor_property('used_with_instanced_static_meshes',True)
        except Exception:u.log_warning('Enable Used with Instanced Static Meshes in M_Tint manually.')
        color=expr('VectorParameter',-740,-100,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
    else:color=expr('VertexColor',-740,-300)
    if base not in ('Solid','Tint'):color=mul(color,sample(base,-60),-80)
    out(color,'BASE_COLOR')
    if base=='Signs':
        out(mul(color,expr('Constant',-700,260,r=.52),260),'EMISSIVE_COLOR')
    if base not in ('Solid','Tint','Signs'):
        # sRGB texture to scalar. Power compensates imported sRGB for the packed gray map.
        rough=sample(base+'_R',320)
        inv=expr('Power',-490,390,const_exponent=.455)
        connect(rough,inv,'Base')
        if base=='Asphalt':
            inv=mul(inv,expr('ScalarParameter',-640,670,parameter_name='Wet',default_value=1.0),500)
        out(inv,'ROUGHNESS')
    else:out(expr('Constant',-320,500,r=.76),'ROUGHNESS')
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    E.save_loaded_asset(mat,False)
    u.log('Saved '+label)
import runpy
runpy.run_path(os.path.join(SRC,'Tools','UE_Ink.py'))
u.log('Obolon Ink: wait for shader compilation, then play.')
