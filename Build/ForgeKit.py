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
  k=o.modifiers.new('Edge','BEVEL');k.width=b;k.segments=3;k.harden_normals=True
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
loft(1,[(-13,9,8,7),(-6,12,11,10),(4,12,12,11),(11,7,9,7)])
loft(0,[(3,14,13,11),(6,13,13,11.5),(11,8,11,9),(13,4,7,5)])
loft(2,[(-4,11,10,8.6),(-1,14.5,10,10),(3.4,14,11,10.8)],.24)
loft(3,[(2.65,14.38,10,10.9),(2.93,14.35,10,10.9)],.04)
loft(0,[(-13,10,5,6),(-11,13,8,8),(-8,13.5,10,9.4),(-4,11.5,10,10)])
box(1,(13,0,-9),(2,7,4),.5,(0,.12,0))
for a in range(3):box(4,(14,0,-10+a),(0.3,5,.38),.1)
for s in [-1,1]:
 box(0,(-3,s*10,0),(10,3.6,15),.95,(0,.24,0))
 box(1,(-3,s*11.8,.5),(7,.55,10),.23,(0,.24,0))
 box(4,(-3,s*12.1,.6),(6,.5,7),.2,(0,.24,0))
 box(3,(-3,s*12.5,2),(3,.25,.55),.11)
 box(0,(8,s*8,-5),(10,4,4),.55,(0,.55,-s*.38))
 box(1,(9,s*8.5,-6),(8,2,2),.28,(0,.55,-s*.38))
 box(0,(1,s*4.2,11.3),(15,3.7,2.6),.5,(0,.07,0))
 for k in range(4):box(1,(-7+k*1.4,s*8,8.7),(1,2.8,.6),.16,(s*-.57,0,0))
save('SM_Sentinel')
# Six-sided optical housing and a recessed emissive display.
def rail(i,x,length,w,h,b=.14):
 pts=[(-w*.74,-h),(w*.74,-h),(w,-h*.55),(w*.58,h*.78),(w*.38,h),(-w*.38,h),(-w*.58,h*.78),(-w,-h*.55)]
 verts=[(a,y,z) for a in [x,x+length] for y,z in pts]
 faces=[tuple(reversed(range(8))),tuple(range(8,16))]+[(a,(a+1)%8,(a+1)%8+8,a+8) for a in range(8)]
 mesh=bpy.data.meshes.new('Receiver');mesh.from_pydata(verts,[],faces);mesh.update()
 o=bpy.data.objects.new('Receiver',mesh);bpy.context.collection.objects.link(o);finish(o,i,b)
rail(1,0,16,4.6,4.1);rail(4,-.28,.32,4.3,3.85,.1);rail(3,-.34,.09,3.85,3.5,.04);rail(2,-.4,.1,3.63,3.3,.035)
for s in [-1,1]:
 box(4,(7,s*3.55,.2),(10,1.35,5.2),.24,(s*.25,0,0))
 for k in range(5):box(1,(4+k*1.35,s*4.15,.1),(.6,.65,3),.09,(s*.25,-.14,0))
box(1,(7,0,-4.5),(19,7,2),.28)
box(4,(7,0,4.15),(11,3.5,.62),.17)
save('SM_Counter')
