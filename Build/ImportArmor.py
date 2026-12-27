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
for part in ('Vest','Pauldron','Knee','Strider','Bastion','Talon','Cipher','Apex','Helios','HeliosKnee','HeliosShoulder','Greave','Gauntlet','Chevron','Nova','Wings'):
 asset=fetch(('SM_Carbine' if part in ('Vest','Pauldron','Knee') else 'SM_')+part+'.fbx')
 log(asset.get_bounds())
 log([x.material_slot_name for x in asset.static_materials])


