"""Generate the Helios hard-surface set. Use Blender in background mode."""
from pathlib import Path
exec(Path(__file__).with_name('Armor.py').read_text(encoding='utf-8-sig').split('for style in range(3):')[0])

def plate(i,shape,depth,thick,b=.16,s=1,slope=0,back=False):
    # Build a contoured extrusion in frontal projection. Each panel can
    # wrap around the rib cage by a different angle.
    n=len(shape)
    verts=[((depth-abs(y)*slope+t)*(-1 if back else 1),y*s,z) for t in (-thick,0) for y,z in shape]
    faces=[tuple(range(n)),tuple(range(n,n*2))]
    faces.extend((a,(a+1)%n,(a+1)%n+n,a+n) for a in range(n))
    import bmesh
    data=bpy.data.meshes.new('Shell')
    data.from_pydata(verts,[],faces)
    bm=bmesh.new()
    bm.from_mesh(data)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(data)
    bm.free()
    obj=bpy.data.objects.new('Milled',data)
    bpy.context.collection.objects.link(obj)
    finish(obj,i,b)

def hexcap(x,y,z,r,back=False):
    for t,m,rad in [(.05,1,1),(.14,4,.68),(.21,1,.36)]:
        bpy.ops.mesh.primitive_cylinder_add(vertices=6,radius=rad*r,depth=.17,
            location=((x+t)*(-1 if back else 1),y,z),rotation=(0,pi*.5,0))
        finish(bpy.context.object,m,.02)

def thread(i,a,b,w,h=.15):
    from mathutils import Vector
    a,b=Vector(a),Vector(b)
    box(i,(a+b)*.5,(h,w,(a-b).length+w*.3),min(w*.2,.05,h*.3),(b-a).to_track_quat('Z','X').to_euler())

loft(1,[(-19,11,10,11),(-10,13,13,16),(5,14,14,18),(11,10,11,16)],.33,16)
loft(4,[(7,13,14,18),(10,12,14,18),(13,10,12,14)],.26,16)
loft(1,[(11,12,13,17),(12,11,13,16),(14,10,10,14)],.24,16)
# Split sternum bridge and segmented abdominal guards.
for j in range(3):
    z=-12-3.4*j
    w=13.75-j
    plate(4 if j==1 else 0,[(-w,z+3.5),(0,z+1.1),(w,z+3.5),(w-2,z), (3,z-2.3),(-3,z-2.3),(-w+2,z)],15.25-j*.6,4,.27,slope=.22)
    for s in (-1,1):
        thread(1,(13.05-j*.44,10*s,z+.8),(14.75-j*.6,2*s,z-.93),.33,.27)
plate(4,[(-4,8),(4,8),(5,1),(2,-10),(-2,-10),(-5,1)],16.7,5,.3)
plate(1,[(-3,6),(3,6),(3,0),(1,-8),(-1,-8),(-3,0)],17,1,.19)
for j in range(5):
    box(4,(17.25,0,3.8-j*1.48),(.75,4.6-j*.55,.64),.09,(0,-.21,0))
box(3,(17.05,0,-4.8),(.32,.63,2.9),.07)
for s in (-1,1):
    def panel(i,shape,x,t,b=.16):
        plate(i,shape,x,t,b,s,.25)
    panel(1,[(2,8),(13,12),(19,7),(17,-6),(6,-12),(2,-8)],17.2,8,.43)
    panel(0,[(3,3.6),(14,5),(18,1),(16,-5),(5,-10),(3,-7)],17.65,4,.41)
    panel(4,[(3,4),(17,6),(13,11),(3,9)],17.96,5,.2)
    panel(0,[(2,6),(16,7),(13,12),(7,11),(2,9)],18.2,6,.3)
    panel(1,[(4,6),(14,7),(12,8.6),(4,8)],18.42,1,.15)
    panel(3,[(5,6.5),(12,7.16),(11.4,7.89),(5,7.5)],18.59,.42,.09)
    panel(1,[(13,3),(16,1.4),(14,-4),(12,-5)],17.88,.75)
    for j in range(4):
        y=13.6-.25*j
        thread(4,(17.92-y*.25,y*s,1.7-j*1.43),(17.46-y*.25,(y+1.55)*s,.98-j*1.43),.51,.49)
    for y,z in [(4.5,2.5),(6.1,-7.53),(11,10),(14.9,-4.4)]:
        hexcap((18.19 if z>5 else 17.66)-y*.25,y*s,z,.43)
    panel(4,[(4,-10),(16,-5),(15,-7),(6,-12)],17.13,4,.21)
    panel(3,[(5,-10.2),(12,-7.25),(11.7,-7.95),(5.8,-10.54)],17.25,.45,.055)
    box(0,(1,s*13,10.6),(23,6,5),.93,(s*.38,-.08,0))
    for j in range(6):
        box(1,(-7+j*2.9,s*13,13+j*.23),(1.4,5,.54),.1,(s*.38,-.08,0))
    # Exhaust manifolds and articulated rear spine.
    box(1,(-15,s*9,0),(11,13,31),1.55,(s*.1,0,0))
    box(0,(-18,s*9,2),(10,12,24),1.5,(s*.1,0,0))
    box(4,(-22.6,s*9,2),(2,9,17),.71,(s*.1,0,0))
    box(1,(-23.48,s*9,2),(1.5,8,15),.55,(s*.1,0,0))
    for j in range(6):
        box(4,(-24.28,s*(8.5+j*.21),7-j*2.1),(1.5,7,.82),.16,(s*.1,.42,0))
    for z in (10.2,-6.32):
        box(3,(-23.66,s*(9-z*.1),z),(.35,6,.59),.1,(s*.1,0,0))
    for i,m,r in [(0,4,5.4),(1,1,4.7),(2,3,3.3)]:
        bpy.ops.mesh.primitive_cylinder_add(vertices=12,radius=r,depth=3-i,location=(-16,s*10,-14-i))
        finish(bpy.context.object,m,.15)
for j in range(6):
    box(4,(-15.65,0,10-j*4.1),(5,8,3.51),.54,(0,.13,0))
    box(1,(-18.23,0,10-j*4.1),(1,4,2.3),.38)
save('SM_Helios')

loft(1,[(-10,9,9,9),(1,11,11,11),(8,8,8,9)],.31,12)
loft(4,[(-9,10,10,10),(-6,11,11,11),(-5,11,11,11)],.18,12)
loft(0,[(-6,11,11,11),(3,12,12,12),(9,8,8,9),(10,4,4,4)],.46,12)
for s in (-1,1):
    box(0,(0,s*9,1),(16,6,14),.93,(-s*.25,0,0))
    box(4,(0,s*11.9,.91),(12,1.25,9),.52,(-s*.25,0,0))
    box(1,(0,s*12.5,.8),(10,1.13,7.55),.4,(-s*.25,0,0))
    for j in range(3):
        box(3 if j==0 else 4,(0,s*(12.8+j*.53),3-j*2.2),(8-j*1.1,.92,.73),.15,(-s*.25,.04,0))
    plate(0,[(-9,3),(-4,9),(4,9),(9,3),(7,-5),(0,-7),(-7,-5)],11.98,4,.4,back=s<0)
    plate(1,[(-7,3),(-4,6),(4,6),(7,3),(4,1),(-4,1)],12.2,1,.17,back=s<0)
    for j in range(4):
        box(4,(s*12.31,-3.3+j*2.2,3.5),(.87,1,3.6),.16,(.35,0,0))
    for k in (-1,1):
        hexcap(12,k*5.5,-3,.53,s<0)
        thread(3,(s*12.1,k*4,-1),(s*12.1,0,-2.66),.58,.4)
save('SM_HeliosShoulder')

loft(1,[(-13,6,6,5),(2,9,7,8),(9,6,7,7)],.32,12)
plate(0,[(-8,6),(0,11),(8,6),(6,-8),(0,-14),(-6,-8)],11.8,7,.49,slope=.34)
plate(4,[(-6,4),(0,8),(6,4),(4,-5),(0,-8),(-4,-5)],12.65,4,.36,slope=.28)
plate(1,[(-5,3),(0,5),(5,3),(3,0),(-3,0)],12.95,2,.19,slope=.21)
for s in (-1,1):
    thread(3,(13.18,0,2.68),(12.53,s*3,2),.63,.42)
    hexcap(11.84,s*3,-3,.53)
    box(4,(4,s*7,1),(9,3,12),.68,(0,.16,0))
    for j in range(3):box(1,(4,s*8.5,3-j*2),(6,.69,.84),.15,(0,.16,0))
save('SM_HeliosKnee')
