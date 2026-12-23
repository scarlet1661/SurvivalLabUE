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

def tube(c,x1,x2,r1,r2,color,segments=32,flip=False,chips=0.):
    # A section of a flared impeller shroud. chips: share of segments worn to bare metal (handled lips).
    for i in range(segments):
        u=2*pi*i/segments;v=u+2*pi/segments
        a=Vector((cos(u),sin(u),0));b=Vector((cos(v),sin(v),0))
        p=[c+a*r1+Z*x1,c+b*r1+Z*x1,c+b*r2+Z*x2,c+a*r2+Z*x2]
        col=dye(color,.93+.07*cos(u*5))
        if chips and (sin(i*12.9898+c.x*.071+c.y*.113)*43758.5453)%1<chips:
            col=tuple(.45*q+.55*m for q,m in zip(col,linear(metal)))
        face(p[::-1] if flip else p,col,'Enamel')

def nacelle(centre,s):
    layers=[(-22,72,rubber),(-19,79,metal),(-14,81,clay),(3,82,marigold),
            (6,82,ivory),(12,81,clay),(15,78,marigold),(15,72,pale),(12,68,rubber),
            (5,66,char),(-14,67,metal),(-22,69,char),(-22,72,rubber)]
    for (z0,r0,_),(z1,r1,col) in zip(layers,layers[1:]):
        tube(centre,z0,z1,r0,r1,col,40,chips=.2 if z0==z1==15 else 0.)
    for i in range(4):
        d=X*cos(i*pi/2)+Y*sin(i*pi/2)
        beam(centre-Z*15+d*66,centre-Z*10+d*11,6,5,char)
        box(centre+d*79-Z*5,(12,12,22),metal)
    # The fixed bearing ends below the rotor's rotating hub. The smaller
    # crown supports the shaft without clipping the six blades or caps.
    pipe(centre-Z*21,centre-Z*8,14,char,n=16,r2=16)
    pipe(centre-Z*8,centre-Z*6.16,9,metal,n=16,r2=8)
    pipe(centre-Z*23,centre-Z*21,8,metal,n=12,r2=11)
    pipe(centre-Z*25,centre-Z*23,4.6,jade if s>0 else hot,'Glow',n=10)
    # Curved lip clearance stripes and an outboard navigation light.
    for i in [-2,-1,0,1,2]:
        a=(pi/2+.087*i)*s
        r=Vector((cos(a),sin(a),0));p=centre+r*82.1
        beam(p+Z*4,p-Z*9,6,2,ivory)
    box(centre+Y*(82*s)+Z*5,(24,5,6),rubber)
    box(centre+Y*(85*s)+Z*5,(17,3,4),jade if s>0 else hot,'Glow')

# The removable housing, hatch and lifting points share one measured PBR shell.
# The four rotating fans, line and lifting block keep their separate pivots.
from Harbour.fit import fitting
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
    pipe((-66,s*57,-69),(66,s*57,-69),3.4,metal,n=10)   # skid tube
    chamfer((0,s*61,4),(117,11,59),clay,cut=4)
    chamfer((0,s*67,5),(115,6,43),marigold,cut=3)
    # Reads left to right from outside, glyphs facing out.
    sign('R  /  07',(0,s*70.5,7),81,21,char,X*s,Z)
    box((13,s*34,-42),(152,13,7),metal)
    for x in [-65,65]:
        box((x,s*34,-46),(21,17,7),char)
        pipe((x,s*34,-50),(x,s*34,-51),5.3,'ffcf84','Glow')
    # Antenna mast: clay tube on a deck foot with a stay, GNSS puck, anti-collision beacon on top.
    chamfer((-138,s*28,51),(18,12,8),clay,cut=1.5)
    pipe((-138,s*28,53),(-174,s*31,98),2.7,clay,n=10)
    pipe((-167,s*31,92),(-133,s*28,52),1.3,marigold,n=8)
    pipe((-176,s*31,98),(-176,s*31,104.6),6.4,ivory,n=14)
    box((-176,s*31,108),(7,6,6),hot,'Glow')
chamfer((0,0,-45),(65,48,17),rubber,cut=4)
pipe((0,-24,-51),(0,24,-51),12,metal,n=12)
for i in range(-6,7):pipe((0,i*3,-51),(0,i*3+2,-51),12.7,char,n=12)
box((0,0,-64),(28,27,6),char)
box((0,0,-67),(14,19,2),marigold)
# Hook bay read from below: roller fairlead round the line, load plate ahead of the drum, hazard stripes behind.
for e in [-1,1]:
    pipe((-5,e*3.6,-69.2),(5,e*3.6,-69.2),1.6,metal,n=8)
    pipe((e*3.6,-5,-70.9),(e*3.6,5,-70.9),1.6,metal,n=8)
box((22,0,-54.1),(15,40,1.2),ivory)
sign('SWL  150 KG',(22,0,-54.75),34,6.4,char,-Y,X)
for k in range(6):box((-22,-17.5+7*k,-54.1),(15,7,1.2),marigold if k%2==0 else char)
# Physical light housings are part of the pod, with emissive centres for night.
for s in [-1,1]:
    for module in [-1,1]:
        box((159,s*21+module*5.2,10),(2.8,7,4.3),'fff1b5','Glow')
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
export('SM_Hauler',[fitting(dst, 'Tug')])
# One shared fan at the origin. Airfoils have a swept, tapered leading edge.
for i in range(6):
    a=pi*i/3
    d=Vector((cos(a),sin(a),0));v=Z.cross(d)
    def pt(x,y,z):return x*d+y*v+z*Z
    profile=[(11,-4,5,-2),(33,-5,11,2),(57,-16,1,4),(62,-17,-4,5)]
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
# Hook block fittings: swivel, fork and pinned rope socket for the line, black bands, a rated-load plate each
# side and an outboard latch lever on every foot. Feet, pivot and line entry are unchanged.
for z in (-7,7.8):box((0,0,z),(18.4,19.4,2.4),char)
pipe((0,0,13.8),(0,0,17.8),3.4,metal,n=12)
for x in (-3.1,3.1):beam((x,0,17.4),(x,0,22.4),4.6,1.2,metal)
pipe((-4.2,0,20.4),(4.2,0,20.4),.9,metal,n=8)
pipe((0,0,18.4),(0,0,26),2.3,metal,n=10,r2=1.75)
for k in [-1,1]:
    box((0,10.15*k,1.6),(8.6,.3,4.4),ivory)
    sign('SWL 150 KG',(0,10.35*k,1.6),7.6,1.9,char,X*k,Z)
    for s in [-1,1]:box((k*31.6,s*38,-28.2),(1.2,4,2.6),marigold)
export('SM_Spreader')
(dst/'line.json').write_text(json.dumps(dict(meshes=files,source_tangents=['SM_Hauler'])),encoding='utf8')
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
