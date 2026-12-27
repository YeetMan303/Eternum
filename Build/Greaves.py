# Source dimensions are centimetres. Local +X faces outward and +Z points
# toward the elbow or knee. Use the same mesh on left and right sockets.
import os
with open(os.path.join(os.path.dirname(__file__),'Armor.py'), encoding='utf-8-sig') as f:
 exec(f.read().split('for style in range(3):')[0])

# Shield profiles with folded faces. Each station gives height, distance
# from the axis to front ridge and half span across the limb.
def shield(i,rows,depth,fold,b=.18):
 points=[]; faces=[]
 for z,x,y in rows:
  for u,v in [(0,0),(-.35,.8),(-1,1),(-depth/fold-1,1),(-depth/fold-1,-1),(-1,-1),(-.35,-.8)]:
   points.append((x+u*fold,v*y,z))
 n=7
 for row in range(len(rows)-1):
  for a in range(n):
   j=row*n+a
   k=row*n+(a+1)%n
   faces.append((j,k,k+n,j+n))
 faces+=[tuple(reversed(range(n))),tuple(range(len(points)-n,len(points)))]
 mesh=bpy.data.meshes.new('Shield')
 mesh.from_pydata(points,[],faces)
 mesh.update()
 obj=bpy.data.objects.new('Shell',mesh)
 bpy.context.collection.objects.link(obj)
 finish(obj,i,b)

def pin(pos,diam):
 bpy.ops.mesh.primitive_cylinder_add(vertices=8,radius=diam*.5,depth=.38,location=pos,rotation=(0,pi/2,0))
 finish(bpy.context.object,4,.055)

# Greave: articulated boot gasket, wrapped tibia shell, pressure vent,
# stacked calf exhaust and two tension rods running down the flanks.
loft(1,[(-16.6,5.7,5.6,5.4),(-9,6.1,6.3,5.7),(5,7.8,8.6,7.4),(15.8,7.4,8,7)],.25,12)
loft(4,[(-15.6,6.6,6,6),(-12.4,6.9,6.5,6.2),(-11.9,6.1,6,5.9)],.15,12)
loft(0,[(-10,6.4,6.6,6),(-5,7.2,7.8,7.2),(7,8.3,9.6,8.2),(13.5,7.8,8.9,7.6)],.32,12)
loft(4,[(12.5,7.8,9.2,7.6),(14.6,7.9,8.9,7.7)],.18,12)
shield(1,[(-14,7.4,3),(-7,8.6,6),(9,9.2,7.2),(15,9,5.8)],2.6,2,.23)
shield(0,[(-13.2,7.8,2.5),(-6,9,5.7),(10,9.9,7),(14,9.7,5)],2.4,2,.22)
shield(4,[(-10.6,8.8,1.7),(-4.5,9.6,2.8),(9,10.6,4.1),(12,10.3,3)],1.1,1,.17)
shield(1,[(2,10.3,2.4),(8,11,3.2),(10,10.9,2.6)],1.1,.66,.15)
for j in range(3):
 box(3 if j==2 else 4,(10.62+.17*j,0,4.3+j*1.68),(.57,3.7+j*.52,.78),.11,(0,.1,0))
for s in (-1,1):
 box(4,(.1,s*7.05,.5),(6.1,2.1,21),.58,(-s*.092,0,0))
 box(1,(.1,s*8,.5),(3.3,1.3,16.5),.34,(-s*.092,0,0))
 box(0,(0,s*8.4,6.3),(6,1.9,9),.51,(-s*.092,0,0))
 box(3,(0,s*8.6,-2.8),(1.1,.47,6.2),.19,(-s*.092,0,0))
 pin((8.95,s*4.3,9.7),.98)
 box(1,(-7.5,s*2.88,4),(4.6,4.8,15.7),.66,(0,-.09,0))
 box(0,(-9,s*2.88,6),(3,4.8,11.2),.58,(0,-.09,0))
 for k in range(3):
  box(4,(-10.3-k*.17,s*2.88,7+k*1.48),(.72,3.35,.69),.12,(0,-.14,0))
save('SM_Greave')

# Gauntlet: cuff with a smooth front recess for optional wrist badge.
loft(1,[(-11.2,4.6,4.8,4.2),(-6,5,5.2,4.9),(4,6,6.2,5.9),(10.9,5.4,5.5,5.4)],.21,12)
loft(4,[(-10.9,5,5.2,4.8),(-8.7,5.3,5.4,5.2)],.16,12)
loft(0,[(-8.2,5.5,5.4,5.1),(2,6.3,6.8,6.4),(7.4,6.75,6.6,6.55),(9.4,6,5.9,5.8)],.27,12)
shield(1,[(-9.4,6.5,3),(-6,6.9,5),(6,7.7,6.2),(10.6,7.2,4.3)],1.9,1.6)
shield(0,[(-8.7,6.9,3),(-6,7.1,4.8),(6,8.1,5.9),(10.4,7.5,3.9)],1.6,1.5)
shield(4,[(.3,7.9,2.5),(3.1,8.65,4.5),(9.3,8.3,3)],1.24,.9)
box(1,(8.27,0,5.24),(1.35,6.1,4.3),.43,(0,-.075,0))
for j in range(3):
 box(3 if j==1 else 4,(8.96-j*.07,0,4+j*1.28),(.33,4.2-j*.31,.59),.11)
for s in (-1,1):
 box(4,(-1,s*5.99,.58),(6,1.7,13.7),.46,(-s*.09,.06,0))
 box(1,(-1,s*6.56,1),(3.1,1.16,10.7),.26,(-s*.09,.06,0))
 box(3,(-1,s*7.19,1),(1,.36,7.2),.12,(-s*.09,.06,0))
 box(0,(-5.3,s*2.36,3.12),(3.58,4.5,11.52),.56,(s*.09,-.07,s*.19))
 pin((6.83,s*3.6,-1.4),.86)
save('SM_Gauntlet')
