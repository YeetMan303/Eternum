import bpy, os, math
from math import sin,cos,pi
bpy.ops.wm.read_factory_settings(use_empty=True)
base=os.path.dirname(__file__)
mats=[]
for n in ['A_Armor','B_Seals','C_Glass','D_Light','E_Titanium']:
 m=bpy.data.materials.new(n)
 mats.append(m)
def finish(o,i,b=.15):
 bpy.context.view_layer.objects.active=o
 o.select_set(True)
 bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
 o.data.materials.append(mats[i])
 if b:
  k=o.modifiers.new('Edge','BEVEL');k.width=b;k.segments=2;k.harden_normals=True
  bpy.ops.object.modifier_apply(modifier=k.name)
  k=o.modifiers.new('Polish','WEIGHTED_NORMAL');k.keep_sharp=True
  bpy.ops.object.modifier_apply(modifier=k.name)
 o.select_set(False)
def box(i,pos,size,b=.15,r=(0,0,0)):
 bpy.ops.mesh.primitive_cube_add(size=1,location=pos,rotation=r)
 o=bpy.context.object;o.dimensions=size;finish(o,i,b)
def loft(i,rows,b=.15,n=20):
 v=[];f=[]
 for z,front,back,w in rows:
  for a in range(n):
   t=(a+.5)*2*pi/n
   v.append(((front+back)*.5*math.copysign(abs(cos(t))**.77,cos(t))+(front-back)*.5,w*math.copysign(abs(sin(t))**.78,sin(t)),z))
 for j in range(len(rows)-1):
  for a in range(n):
   k=n*j+a;h=n*j+(a+1)%n;f.append((k,h,h+n,k+n))
 f+=[tuple(reversed(range(n))),tuple(range(len(v)-n,len(v)))]
 mesh=bpy.data.meshes.new('Plates');mesh.from_pydata(v,[],f);mesh.update()
 o=bpy.data.objects.new('Armor',mesh);bpy.context.collection.objects.link(o);finish(o,i,b)
def save(name):
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.join()
 bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
 o=bpy.context.object;o.name=name
 bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
 bpy.ops.export_scene.fbx(filepath=os.path.join(base,name+'.fbx'),use_selection=True,axis_forward='-Y',axis_up='Z',global_scale=.01,add_leaf_bones=False,mesh_smooth_type='FACE',bake_anim=False)
 bpy.ops.object.delete()
box(4,(0,0,0),(100,100,100),5)
save('SM_Chamfer')
bpy.ops.mesh.primitive_cylinder_add(vertices=12,radius=50,depth=100)
finish(bpy.context.object,4,3)
save('SM_Turbine')
