"""Editable courier set for Fogline. Units in cm. Rotor, winch and package have their own pivots."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
char='202926'; rubber='131918'; metal='67716d';clay='b04b23';marigold='f59026'
ivory='e8debf'; pale='c0c2a6';jade='97edbc';hot='ff8a31';oxide='6e3725'
# Courier insert. The -X face is the outward face of the rucksack.
chamfer((0,0,0),(9,27,19),rubber,'Rubber',1.8)
chamfer((-1,0,0),(8,25.8,18.2),clay,cut=1.38)
chamfer((-2,0,.1),(7,25.4,16.4),marigold,cut=1.25)
for s in [-1,1]:
    for side in [-1,1]:
        chamfer((-.6,11.88*s,side*8.05),(10.15,4.8,4.45),char,'Rubber',.78)
        pipe((-5.69,11.6*s,7.95*side),(-5.8,11.6*s,7.95*side),.5,metal,n=8)
    chamfer((-5.71,8.2*s,0),(1.04,2,18.5),rubber,'Rubber',.37)
    box((-6.32,8.2*s,0),(.22,1.46,12),ivory)
    for h in [-1,1]:chamfer((-6.25,8.2*s,h*6.16),(1.17,3.07,2.24),char,cut=.23)
    box((-1.4,13.77*s,0),(5,1,11.5),marigold)
    box((-1.4,14.31*s,0),(3,.13,7),hot,'Glow')
    beam((-2.3,5*s,8.95),(-2.3,4.1*s,12.17),1.13,1.3,char)
    box((-2.4,10.7*s,9.66),(4.27,4.1,1.62),metal)
pipe((-2.3,-4.35,12.2),(-2.3,4.35,12.2),.98,rubber,'Rubber')
chamfer((-5.65,0,0),(.72,11.9,9),oxide,cut=.27)
box((-6.1,0,.4),(.48,10.6,7.7),char)
sign('07',(-6.4,0,.7),6.62,4.16,ivory,Y,Z)
box((-5.61,0,6.34),(.6,10.7,1.06),hot,'Glow')
box((-.5,0,9.72),(1.8,6.4,.61),hot,'Glow')
export('SM_PostPack')

def tube(c,x1,x2,r1,r2,color,segments=32,flip=False):
    # A section of a flared impeller shroud.
    for i in range(segments):
        u=2*pi*i/segments;v=u+2*pi/segments
        a=Vector((cos(u),sin(u),0));b=Vector((cos(v),sin(v),0))
        p=[c+a*r1+Z*x1,c+b*r1+Z*x1,c+b*r2+Z*x2,c+a*r2+Z*x2]
        face(p[::-1] if flip else p,dye(color,.93+.07*cos(u*5)),'Enamel')

def nacelle(centre,s):
    layers=[(-22,72,rubber),(-19,79,metal),(-14,81,clay),(3,82,marigold),
            (6,82,ivory),(12,81,clay),(15,78,marigold),(15,72,pale),(12,68,rubber),
            (5,66,char),(-14,67,metal),(-22,69,char),(-22,72,rubber)]
    for (z0,r0,_),(z1,r1,col) in zip(layers,layers[1:]):
        tube(centre,z0,z1,r0,r1,col,40)
    for i in range(4):
        d=X*cos(i*pi/2)+Y*sin(i*pi/2)
        beam(centre-Z*15+d*66,centre-Z*10+d*11,6,5,char)
        box(centre+d*79-Z*5,(12,12,22),metal)
    pipe(centre-Z*21,centre-Z*4,14,char,n=16,r2=17)
    pipe(centre-Z*23,centre-Z*21,8,metal,n=12,r2=11)
    pipe(centre-Z*25,centre-Z*23,4.6,jade if s>0 else hot,'Glow',n=10)
    # Curved lip clearance stripes and an outboard navigation light.
    for i in [-2,-1,0,1,2]:
        a=(pi/2+.087*i)*s
        r=Vector((cos(a),sin(a),0));p=centre+r*82.1
        beam(p+Z*4,p-Z*9,6,2,ivory)
    box(centre+Y*(82*s)+Z*5,(24,5,6),rubber)
    box(centre+Y*(85*s)+Z*5,(17,3,4),jade if s>0 else hot,'Glow')

# Hauler fuselage. Loft with chamfered sections and a raised battery spine.
hull=[(-168,23,31,-12),(-135,49,43,-26),(-83,58,49,-38),
      (-54,62,49,-42),(48,62,51,-42),(92,60,47,-40),(129,52,35,-37),
      (152,36,10,-29),(162,23,0,-20)]
previous=None
for i,(x,w,h,lo) in enumerate(hull):
    ring=[Vector((x,y,z)) for y,z in [(-.74*w,lo),(.74*w,lo),(w,lo+14),(w,h-15),
              (.72*w,h),(-.72*w,h),(-w,h-15),(-w,lo+14)]]
    if previous is not None:
        for k in range(8):
            c=metal if k in (1,7) else char if k==0 else marigold if k in (3,5) else pale
            if i>=7:c=clay if k in (2,3,4,5,6) else char
            if i<=2:c=char if k in (2,4,6) else metal
            face([previous[k],previous[(k+1)%8],ring[(k+1)%8],ring[k]],c,'Enamel')
    else:face(ring[::-1],metal,'Enamel')
    previous=ring
face(previous,char,'Enamel')
chamfer((0,0,52),(133,69,23),char,cut=7)
for i in range(9):box((-53+i*13.3,0,64),(7,58,4),metal)
chamfer((75,0,53),(36,44,18),clay,cut=5)
for s in [-1,1]:
    for a in [-1,1]:
        hub=Vector((a*98,s*155,3))
        nacelle(hub,s)
        beam((a*61,s*36,19),(a*95,s*84,6),26,23,char)
        beam((a*52,s*53,27),(a*90,s*102,14),14,11,clay)
        pipe((a*99,s*52,0),(a*98,s*80,0),8,metal,n=12)
        beam((a*41,s*43,-24),(a*61,s*57,-69),7,9,char)
        pipe((a*40,s*52,-28),(a*56,s*57,-57),4.9,metal,n=10)
        beam((a*59,57*s,-69),(a*93,57*s,-63),5,6,metal)
        box((a*54,57*s,-71),(29,12,7),rubber,'Rubber')
    beam((-65,s*57,-69),(65,s*57,-69),6,7,char)
    chamfer((0,s*61,4),(117,11,59),clay,cut=4)
    chamfer((0,s*67,5),(115,6,43),marigold,cut=3)
    sign('R  /  07',(0,s*70.5,7),81,21,char,X*(-s),Z)
    for i in range(6):
        beam((-125+6.6*i,s*54,18),(-120+6.6*i,s*55,-10),3.4,7,rubber)
    for h in range(4):box((83,s*60.6,h*6-16),(28,4,3),char)
    box((113,s*51,-15),(19,13,16),char)
    box((124,s*51,-15),(5,9,8),'ffebba','Glow')
    box((13,s*34,-42),(152,13,7),metal)
    for x in [-65,65]:
        box((x,s*34,-46),(21,17,7),char)
        pipe((x,s*34,-50),(x,s*34,-51),5.3,'ffcf84','Glow')
    beam((-115,s*29,24),(-173,s*31,99),18,7,clay)
    beam((-170,s*31,96),(-180,s*31,108),16,7,ivory)
    beam((-167,s*31,94),(-113,s*31,44),13,9,marigold)
    box((-176,s*31,108),(7,6,6),hot,'Glow')
chamfer((0,0,-45),(65,48,17),rubber,cut=4)
pipe((0,-24,-51),(0,24,-51),12,metal,n=12)
for i in range(-6,7):pipe((0,i*3,-51),(0,i*3+2,-51),12.7,char,n=12)
box((0,0,-64),(28,27,6),char)
box((0,0,-67),(14,19,2),marigold)
# Recessed observation blister, avionics radiator and locking trunnions.
chamfer((150,0,-12),(28,75,31),char,cut=7)
chamfer((160,0,-11),(15,57,24),rubber,cut=5)
pipe((164,0,-10),(175,0,-10),11,metal,n=18,r2=10)
pipe((175,0,-10),(176,0,-10),8.5,'0a3137','Glass',n=18)
pipe((176,0,-10),(178,0,-10),4.1,'233530','Glass',n=18)
for s in [-1,1]:
    pipe((166,s*20,-12),(170,s*20,-12),4.8,metal,n=12)
    pipe((170,s*20,-12),(171,s*20,-12),3.6,'fff1b5','Glow',n=12)
    chamfer((s*93,0,-38),(47,60,13),metal,cut=3)
    chamfer((s*93,0,-44),(39,52,5),rubber,cut=2)
    for k in range(7):beam((s*(78+k*4.8),-22,-46),(s*(78+k*4.8),22,-46),2,3,pale)
    for j in [-1,1]:
        chamfer((s*47,j*27,-44),(19,12,7),oxide,cut=1.4)
        pipe((s*47,j*27,-47),(s*47,j*27,-50),3.5,metal,n=8)
        cable((s*48,j*32,-42),(s*65,j*56,-63),6,1.65,rubber)
        centre=Vector((s*98,j*155,3))
        for z,r in [(-13,81.4),(3,83.1),(12,81.5)]:
            tube(centre,z-1,z+1,r,r,metal,40)
        for k in range(10):
            d=Vector((cos(pi*k/5),sin(pi*k/5),0))
            pipe(centre+76*d-Z*18,centre+76*d-Z*22,1.6,metal,n=6)
            if k%5 in [2,3]:
                beam(centre+65*d-Z*14,centre+22*d-Z*17,3,4,metal)
    beam((-69,s*56,36),(79,s*56,36),6,9,rubber)
    for k in range(8):
        box((-46+k*13,s*57,39),(5,7,7),metal)
    chamfer((-105,s*19,47),(39,30,9),metal,cut=3)
    for k in range(5):box((-117+k*6,s*19,52),(4,26,3),rubber)
    pipe((-150,s*35,3),(-168,s*39,55),3.3,metal,n=8)
export('SM_Hauler')
# One shared fan at the origin. Airfoils have a swept, tapered leading edge.
for i in range(6):
    a=pi*i/3
    d=Vector((cos(a),sin(a),0));v=Z.cross(d)
    def pt(x,y,z):return x*d+y*v+z*Z
    profile=[(11,-4,5,-2),(33,-5,11,2),(57,-16,1,4),(64,-18,-4,5)]
    for j in range(3):
        x,l,r,z=profile[j];q,m,n,t=profile[j+1]
        poly=[pt(x,l,z),pt(q,m,t),pt(q,n,t-3),pt(x,r,z-3)]
        face(poly,ivory if j==2 else metal,'Enamel')
        face(poly[::-1],marigold if j==2 else char,'Enamel')
pipe((0,0,-6),(0,0,6),15,char,n=20,r2=13)
pipe((0,0,6),(0,0,11),12,marigold,n=20,r2=8)
export('SM_Impeller')
# A scaled vertical winch line with non-scaling end hardware.
pipe((0,0,-100),(0,0,0),1.35,'302c22',n=8)
export('SM_Winch')
chamfer((0,0,0),(18,19,24),marigold,cut=3)
for k in [-1,1]:
    for s in [-1,1]:
        beam((k*4,s*4,-6),(k*25,s*38,-29),3.8,3.5,char)
        box((k*25,s*38,-29),(12,11,7),metal)
    box((0,9.5*k,1),(10,1,11),char)
chamfer((0,0,11),(11,12,6),char,cut=1)
export('SM_Spreader')
(dst/'line.json').write_text(json.dumps(dict(meshes=files)),encoding='utf8')
bpy.context.preferences.filepaths.save_version=0
for a in (-1,1):
    for s in (-1,1):
        ob=bpy.data.objects['SM_Impeller'].copy()
        sc.collection.objects.link(ob)
        ob.location=(a*98,s*155,3)
bpy.data.objects['SM_Impeller'].hide_set(True)
bpy.data.objects['SM_Impeller'].hide_render=True
bpy.data.objects['SM_PostPack'].location=(0,0,-240)
bpy.data.objects['SM_Winch'].location=(0,0,-66)
bpy.data.objects['SM_Spreader'].location=(0,0,-166)
bpy.ops.wm.save_as_mainfile(filepath=str(dst/'Hauler.blend'),compress=True)
print('FOGLINE_LINE_OK',len(files))
