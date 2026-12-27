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
for style in range(3):
 # Hollow segmented chest plates with two reactor banks. Origin at chest center.
 loft(1,[(-14,10,10,13),(-6,14,12,17),(6,14,13,19),(11,10,11,14)],.4,14)
 loft(0,[(-9,13,11,14),(-3,16,15,18),(7,15,15,20),(10,11,13,15)],.35,14)
 loft(4,[(-13,11,11,12),(-10,13,12,15),(-9,13,12,15)],.23,14)
 for s in (-1,1):
  box(0,(13,s*8,2),(5.6,14,11),.95,(s*.28,.12,-s*.24))
  box(1,(15,s*9,2.8),(1.8,10,2.5),.35,(s*.25,.12,-s*.24))
  box(3,(15.95,s*9,2.9),(.25,7,.7),.09,(s*.25,.12,-s*.24))
  box(4,(0,s*13.5,9),(19,5.6,3),.7,(s*.36,0,0))
  box(1,(-15,s*9,0),(11,13,27),1.8,(s*.11,-.09,0))
  box(0,(-18.3,s*9,3),(8,11.5,22),1.35,(s*.11,-.09,0))
  box(4,(-22.1,s*8.7,2),(1.5,8,14),.54,(s*.11,-.09,0))
  for k in range(4):
   box(1,(-23.+k*.21,s*(8.3+k*.26),6-k*2.45),(.75,6.2,1.38),.18,(s*.11,-.09,0))
  box(3,(-22.9,s*8.3,8.6),(.48,6,.85),.12,(s*.11,-.09,0))
  box(4,(-16,s*10,-10),(10,10,6),1,(s*.11,-.09,0))
  box(3,(-16,s*10,-13.2),(6,6,.8),.35)
 box(4,(16,0,0),(3,5,9),.7)
 box(3,(17.5,0,0),(.5,1,4),.19)
 if style==1:
  for t in (-1,1):
   box(1,(-14,t*15,0),(9,7,33),1.4,(t*.21,-.17,0))
   box(0,(-16,t*15,4),(8,7.6,22),1,(t*.21,-.17,0))
   box(3,(-20,t*15,4),(1,1.2,18),.22,(t*.21,-.17,0))
   box(4,(13,t*6,-8),(5,11,6),.75,(-t*.44,.1,-t*.24))
   box(3,(15.6,t*6,-8),(.46,9,.84),.1,(-t*.44,.1,-t*.24))
  box(1,(15.8,0,2),(4,6.8,16),1)
  box(3,(17.9,0,2),(.45,1.5,12),.14)
 if style==2:
  loft(4,[(7,15,14,19),(11,14,14,18),(14,10,12,15)],.45,12)
  loft(0,[(-16,12,12,14),(-12,14,13,15),(-8,15,13,16)],.4,12)
  for t in (-1,1):
   box(0,(11,t*11,9),(9,13,7),1,(t*.12,.26,-t*.38))
   box(1,(15,t*11,9),(2,10,4),.52,(t*.12,.26,-t*.38))
   for j in (-1,0,1):box(3,(16.15-j*.6,t*(10+j*2),9),(.62,1.1,2.5),.14,(t*.12,.26,-t*.38))
   box(4,(-17,t*14,0),(9,7,25),1,(0,.14,0))
   box(0,(-19,t*14,0),(9,8,19),1,(0,.14,0))
   box(3,(-23.6,t*14,0),(.75,4,8),.28,(0,.14,0))
 save(('SM_CarbineVest','SM_Strider','SM_Bastion')[style])
loft(1,[(-9,8,8,8),(1,10,10,10),(7,7,7,8)],.22,12)
loft(0,[(-7,9,9,9),(-3,11,11,11),(4,11,11,11),(9,7,7,7)],.43,10)
loft(4,[(-5,10.4,10.4,10.4),(-4,11,11,11)],.14,10)
for s in (-1,1):
 box(0,(0,s*9,.7),(14,5,12),1.15,(-s*.21,0,0))
 box(1,(0,s*11.4,1.2),(8,1.4,3.7),.43,(-s*.21,0,0))
 box(3,(0,s*12.2,1.2),(5,.2,.82),.08,(-s*.21,0,0))
save('SM_CarbinePauldron')
loft(1,[(-9,7,6,6),(1,9,7,8),(8,6,7,7)],.25,10)
box(0,(7.7,0,.4),(6.8,13,15),1.55,(0,.13,0))
box(4,(10.6,0,1),(2.6,10,9),1,(0,.13,0))
box(1,(11.7,0,2),(1,7,2),.38,(0,.13,0))
save('SM_CarbineKnee')

for style in (0,1):
 loft(1,[(-13,9,8,7),(-6,12,11,10),(4,12,12,11),(11,7,9,7)])
 loft(0,[(-12,12,7,7),(-8,14,11,10),(-4,12,11,11)],.34,12)
 if not style:
  loft(0,[(3,15,11,11),(8,12,13,11),(12,6,11,7)],.31,12)
  loft(2,[(-7,12,5,6),(-1,15,6,10),(4,14,7,11)],.23,14)
  box(1,(12,0,-9),(6,5,5),.8,(0,-.27,0))
  for s in (-1,1):
   box(0,(-6,s*10,3),(8,4,21),.8,(0,-.47,0))
   box(4,(-6,s*12,3),(5,1,15),.44,(0,-.47,0))
   box(3,(13.75,s*5,1.3),(1.5,10,1),.22,(s*.31,.1,-s*.27))
   box(0,(10,s*8,-6),(11,4,5),.55,(0,.45,-s*.42))
 else:
  loft(0,[(-5,13,12,11),(7,13,12,11),(11,9,11,10)],.25,12)
  box(4,(11,0,2),(6,21,10),1.1)
  box(1,(13,0,1.5),(4,20,7),1)
  for k in (-1,1):
   box(3,(15,k*5,2),(1,7,1.25),.24)
   box(0,(-2,k*11,0),(12,4,14),1.25)
   box(4,(0,k*13,0),(7,1,8),.41)
   box(4,(11,k*5,-6),(5,6,9),.6,(0,.2,-k*.23))
   for j in range(3):box(1,(13.85-j*.28,k*5,-4-j*1.5),(1,4,.79),.17,(0,.2,-k*.23))
   box(3,(0,k*4,10.8),(16,1,1.1),.18)
 save(('SM_Talon','SM_Cipher')[style])
for style in range(3):
 box(1,(0,0,0),(1.1,7.2,6),.48)
 if style==0:
  for s in (-1,1):
   for j in (-1,1):box(3,(.6,s*1.22,j*1),( .25,3,.83),.1,(-s*.45,0,0))
 if style==1:
  for k in range(5):
   a=k*2*pi/5
   box(3,(.61,1.1*sin(a),1.1*cos(a)),(.27,.89,2.71),.11,(-a,0,0))
 if style==2:
  box(3,(.63,0,-.5),(.33,.69,3.6),.1)
  for s in (-1,1):
   for k in (0,1):box(3,(.6,s*1.64,1.2-k*1.3),(.25,3.1-k,.74),.1,(s*.58,0,0))
 save(('SM_Chevron','SM_Nova','SM_Wings')[style])
