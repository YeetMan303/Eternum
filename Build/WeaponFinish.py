import unreal as u,os,traceback
root='/Game/Forge'
lib=u.EditorAssetLibrary
ed=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def log(x):u.log('FORGE '+str(x))
def fetch(name):
 f=os.path.join(os.path.dirname(__file__),name)
 if lib.does_asset_exist(root+'/'+name.split('.')[0]):return lib.load_asset(root+'/'+name.split('.')[0])
 task=u.AssetImportTask()
 for k,v in dict(automated=True,save=True,filename=f,destination_path=root,replace_existing=True).items():task.set_editor_property(k,v)
 if name.endswith('fbx'):
  opt=u.FbxImportUI()
  opt.import_materials=False;opt.import_textures=False;opt.import_as_skeletal=False;opt.static_mesh_import_data.combine_meshes=True
  task.options=opt
 tools.import_asset_tasks([task]);log(task.imported_object_paths)
 return lib.load_asset(root+'/'+name.split('.')[0])
def expr(t,x,y,**kw):
 n=ed.create_material_expression(mat,getattr(u,'MaterialExpression'+t),x,y)
 for k,v in kw.items():n.set_editor_property(k,v)
 return n
def wire(a,b,k,out=''):
 if not ed.connect_material_expressions(a,out,b,k):log('wire fail '+k)
def prop(n,p,out=''):
 if not ed.connect_material_property(n,out,getattr(u.MaterialProperty,'MP_'+p)):log('prop fail '+p)
def custom(a,key,code,channels):
 x=u.CustomInput();x.set_editor_property('input_name',key)
 n=expr('Custom',-450,150,code=code,inputs=[x],output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(channels)))
 wire(a,n,key)
 return n
def param(name,value,y):
 return expr('ScalarParameter',-660,y,parameter_name=name,default_value=value)
def binary(op,a,b,y):
 n=expr(op,-180,y);wire(a,n,'A');wire(b,n,'B');return n
def make(name):
 if lib.does_asset_exist(root+'/'+name):
  raise RuntimeError('Preserving existing '+name)
 return tools.create_asset(name,root,u.Material,u.MaterialFactoryNew())
def save():
 lib.save_loaded_asset(mat,False);log('SAVED '+mat.get_name())
# Dark ceramic and blued metal finish using the rifle's own UV maps.
mat=make('M_VectorMk2')
mat.set_editor_property('used_with_skeletal_mesh',True)
def rifle_sample(suffix,y,kind):
 tex=lib.load_asset('/Game/Weapons/Rifle/Textures/T_Rifle_'+suffix)
 log([suffix,tex.get_editor_property('srgb'),tex.get_editor_property('compression_settings')])
 return expr('TextureSample',-920,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
base=rifle_sample('D',-520,'COLOR')
normal=rifle_sample('Combined_N',500,'NORMAL')
orm=rifle_sample('AORM',0,'MASKS')
paint=custom(base,'C','return float3(.011,.014,.019)+C*float3(.072,.083,.105);',3)
prop(paint,'BASE_COLOR')
prop(normal,'NORMAL','RGB')
prop(orm,'AMBIENT_OCCLUSION','R')
rough=custom(orm,'P','return clamp(P.g*.66+.14,.21,.65);',1)
metal=custom(orm,'P','return .34+P.b*.54;',1)
prop(rough,'ROUGHNESS');prop(metal,'METALLIC')
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
pre=expr('PreSkinnedPosition',-940,930)
local=expr('VertexInterpolator',-720,930)
wire(pre,local,'')
keep=custom(local,'P','return (P.z>12.4 && P.y<19.0) ? 0.0 : 1.0;',1)
prop(keep,'OPACITY_MASK')
save()
# Dark ceramic and blued metal finish using the rifle's own UV maps.
mat=make('M_Iris')
mat.set_editor_property('used_with_skeletal_mesh',True)
def rifle_sample(suffix,y,kind):
 tex=lib.load_asset('/Game/Weapons/Pistol/Textures/T_Pistol_'+suffix)
 log([suffix,tex.get_editor_property('srgb'),tex.get_editor_property('compression_settings')])
 return expr('TextureSample',-920,y,texture=tex,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))
base=rifle_sample('D',-520,'COLOR')
normal=rifle_sample('N',500,'NORMAL')
orm=rifle_sample('AORM',0,'MASKS')
paint=custom(base,'C','return float3(.011,.014,.019)+C*float3(.15,.187,.23);',3)
prop(paint,'BASE_COLOR')
prop(normal,'NORMAL','RGB')
prop(orm,'AMBIENT_OCCLUSION','R')
rough=custom(orm,'P','return clamp(P.g*.66+.14,.21,.65);',1)
metal=custom(orm,'P','return .34+P.b*.54;',1)
prop(rough,'ROUGHNESS');prop(metal,'METALLIC')

save()


