"""Apex assault helmet. Coordinates in cm, head socket at the origin."""
from pathlib import Path
import bmesh
helpers = Path(__file__).with_name('Armor.py').read_text(encoding='utf-8-sig')
exec(helpers.split('for style in range(3):')[0])

def strip(name, slot, rings, radius):
    # Rings run around the seam, so a single bevel forms the gasket.
    n = len(rings[0])
    vertices = [p for row in rings for p in row]
    faces = [tuple(range(n)), tuple(range(len(vertices)-n,len(vertices)))]
    for row in range(len(rings)-1):
        for a in range(n):
            i = row*n+a
            j = row*n+(a+1)%n
            faces.append((i,j,j+n,i+n))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    mesh.update()
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    part=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(part)
    finish(part,slot,radius)

def cheek(slot, side, y0, y1, contour, radius=.17):
    strip('Side panel', slot, [[(x,side*y,z) for x,z in contour] for y in (y0,y1)],radius)

def disc(slot,x,y,z,r,h):
    bpy.ops.mesh.primitive_cylinder_add(vertices=12,radius=r,depth=h,
        location=(x,y,z),rotation=(pi/2,0,0))
    finish(bpy.context.object,slot,min(.09,h*.18))

# Flexible neck ring, structural shell and overhanging three-facet brow.
loft(1,[(-12,9,7,7),(-8,11,10,9),(1,12,12,10.6),(10,12,12,10.4),
        (15,10,10,9),(18,6,6,5)],.31,18)
loft(0,[(-11,10,7,7),(-8,13,10,9),(-4,13,12,10.5),(-2,11,12,11)],.32,14)
loft(4,[(6,15,12,11),(7.1,15.9,12.5,11.4),(8,14,12,11)],.14,16)
loft(0,[(7,16,12.6,11.6),(9,15.6,13,11.8),(14.5,12.1,12.2,10.4),
        (17.6,8.9,9,8.4),(19,4.8,6.3,5.7)],.34,16)

# Curved shield with a rising outer corner and a recessed lower edge.
def lens(slot,offset,edge):
    rows=[]
    for a in range(-7,8):
        t=a/7
        u=abs(t)
        x=14.9-6.9*u**2+offset
        y=t*10.8
        high=5.55+1.15*u+edge
        low=-4.35+4.3*u**1.65-edge
        rows.append([(x-3,y,high-.25),(x-.23,y,high),(x+.3,y,1.8+u),
                     (x-.18,y,low+.8),(x-.8,y,low),(x-3,y,low+.4)])
    strip('Shield',slot,rows,.095)
lens(1,-.46,.69)
lens(2,0,0)
# Faceted air intake.
strip('Respirator',4,[[(x,-w,z) for x,z in ((13,-10.5),(12,-5.8),(14.3,-4.7),(15.65,-9.8))] if w else []
                     for w in (3.7,-3.7)],.29)
box(1,(15.06,0,-7.22),(1.05,5.6,4.2),.44,(0,-.255,0))
for j in range(4):
    box(4,(15.31+j*.22,0,-5.94-j*.83),(.45,4.42-j*.24,.33),.07,(0,-.255,0))
for s in (-1,1):
    # Armored jaw and ear pivot.
    cheek(0,s,7.1,11.32,[(-9,-4),(-6,7.2),(1,10),(6,8),(8,2),(6,-3),(-1,-8)],.36)
    cheek(4,s,10.85,11.77,[(-8,-3),(-6,6),(0,8),(3,6),(4,1),(1,-5),(-5,-6)],.2)
    disc(1,-2,s*11.83,1.5,4.1,.8)
    disc(0,-2,s*12.28,1.5,3.38,.55)
    disc(4,-2,s*12.63,1.5,1.97,.28)
    disc(1,-2,s*12.84,1.5,1.52,.3)
    box(3,(-2,s*13.01,1.5),(1.86,.19,.48),.07)
    for x,z in ((-6,5),(1.4,-2.9),(4,6.6)):
        disc(1,x,s*11.86,z,.39,.34)
        disc(4,x,s*12.07,z,.22,.14)
    cheek(1,s,8,10.85,[(1,-3.4),(3,8),(7,7.5),(9,1),(7,-2)],.2)
    for j in range(4):
        box(4,(5.25+j*.39,s*11,5.83-j*1.3),(3.16,.51,.63),.12,(0,.12,0))
    cheek(0,s,6.4,10.75,[(0,-5),(6,-1),(10,.5),(12,-2),(10,-6),(5,-8)],.3)
    box(0,(10.8,s*6.9,-5.7),(4.2,8.5,5.5),.68,(s*.43,.19,-s*.63))
    box(1,(12.6,s*8.15,-5.4),(1.28,6.7,2.86),.37,(s*.43,.19,-s*.63))
    box(3,(13.04,s*8.54,-5.52),(.42,4.6,.44),.08,(s*.43,.19,-s*.63))
    # Twin longitudinal crown ribs.
    cheek(4,s,2.25,4.45,[(-10,16),(-7,18.8),(-4,19.48),(5,19.48),
        (9,18.34),(13.75,12.65),(12,12),(6,17),(-6,17)],.19)
    box(1,(12.88,s*4,13.29),(.62,3.26,4.24),.25,(0,-.61,-s*.12))
    for j in range(3):
        box(4,(12.49+j*.62,s*4,14.27-j*.87),(.48,2.49,.39),.08,(0,-.61,-s*.12))
    box(1,(15.28,s*5,8.4),(1.2,6.1,1.68),.28,(s*.07,-.16,-s*.27))
    box(3,(15.89,s*5.14,8.46),(.27,4.87,.44),.08,(s*.07,-.16,-s*.27))
    box(0,(-10,s*6.2,3),(6.1,6.3,13.8),1.02,(0,-.13,s*.31))
    box(1,(-12.8,s*6.97,3.53),(1.05,4.44,8.46),.37,(0,-.13,s*.31))
    for j in range(4):
        box(4,(-13.75+j*.19,s*7.14,5-j*1.44),(.6,3.3,.6),.14,(0,-.13,s*.31))
    box(3,(-13.95,s*7.33,6.56),(.54,2.9,.61),.12,(0,-.13,s*.31))
box(4,(-12.2,0,7),(3.1,7,10),.6,(0,-.15,0))
box(1,(-13.83,0,8),(1.01,5.4,5.8),.35,(0,-.15,0))
box(3,(-14.38,0,8),(.26,3.7,.69),.11,(0,-.15,0))
save('SM_Apex')
