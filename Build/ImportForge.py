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
for name in ['SM_Counter.fbx','SM_Sentinel.fbx']:
 try:
  asset=fetch(name);log(asset.get_bounds());log([x.material_slot_name for x in asset.static_materials])
 except Exception as err:log(str(err))
try:
 if lib.does_asset_exist(root+'/M_Horizon'): raise StopIteration
 tex=fetch('T_Horizon.png')
 mat=make('M_Horizon');mat.set_editor_property('two_sided',True);mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
 mat.set_editor_property('is_sky',True)
 d=expr('CameraVectorWS',-900,0)
 uv=custom(d,'Ray','float3 v=normalize(-Ray);return float2(frac(0.62+atan2(v.y,v.x)*0.159155),clamp(0.59-asin(clamp(v.z,-1.,1.))*0.37,0.001,0.999));',2)
 sample=expr('TextureSample',-180,0,texture=tex);wire(uv,sample,'UVs')
 mul=expr('Multiply',20,0,const_b=1.26);wire(sample,mul,'A','RGB');prop(mul,'EMISSIVE_COLOR')
 save()
except Exception as err:log(str(err))
try:
 mat=make('M_Deck');mat.set_editor_property('used_with_instanced_static_meshes',True)
 tint=expr('VectorParameter',-950,-380,parameter_name='Color',default_value=u.LinearColor(.13,.17,.21,1))
 wear=param('Wear',.6,410);glow=param('Glow',0,-590);gloss=param('Gloss',.5,640)
 pos=expr('WorldPosition',-940,160)
 grime=custom(pos,'P','float3 a=frac(P*0.1031);a+=dot(a,a.yzx+33.33);float q=frac((a.x+a.y)*a.z);float m=sin(P.x*0.06+P.y*.031+P.z*.07)*cos(P.y*.12+P.z*.03);return 0.18+q*.095+m*.017+0.025*abs(sin(dot(P,float3(.9,1.3,1.1))));',1)
 w=binary('Multiply',grime,wear,160)
 inv=expr('OneMinus',15,150);wire(w,inv,'')
 prop(binary('Multiply',tint,inv,-180),'BASE_COLOR')
 prop(binary('Multiply',tint,glow,-420),'EMISSIVE_COLOR')
 prop(param('Metal',.56,840),'METALLIC')
 invg=expr('OneMinus',-410,640);wire(gloss,invg,'')
 r=expr('Multiply',-195,620,const_b=.46);wire(invg,r,'A')
 prop(binary('Add',w,r,480),'ROUGHNESS')
 save()
except Exception as err:log(str(err))
for path in ['/Game/Characters/Heroes/Mannequin/Meshes/SKM_Manny','/Game/Weapons/Rifle/Mesh/SK_Rifle','/Game/Characters/Heroes/Mannequin/Animations/Locomotion/Rifle/MM_Rifle_Jog_Fwd']:
 try:
  x=lib.load_asset(path);log(x)
  if isinstance(x,u.SkeletalMesh):log(x.get_bounds())
 except Exception as err:log(str(err))


# Dark ceramic and blued metal finish using the rifle's own UV maps.
mat=make('M_Vector')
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
save()


