"""Separate the original 06 locker fittings, storm pack and parts bench for field use.
Run Blender in the background with -- Saved/FieldFittings. Units are centimetres.
The cabinet fronts originally face -Y. Rotate the whole fixture to face field -X.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode = True
tools = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(tools/'Trail'), str(tools/'Cabin')]

# Use the existing character tailoring pattern before kit resets Blender's scene.
# Cut the two compression straps at the flap, never bisect a buckle or a side pouch.
import trail_fit as cloth
import trail_pack as pack
from mathutils import Vector
panels = [[], []]
def separate(label, binding, verts, faces, shades, slot, *args, **kw):
    cap = label.startswith(('Rucksack cap','Top storm flap','Cap side','Lid piping',
                            'Top seam','Cover binding','Lift handle'))
    if label.startswith('Woven 06'):return  # personal ID belongs to the original operator only
    v = [Vector(p) for p in verts]
    for face in faces:
        mid = sum(v[i].z for i in face)/len(face)
        if label == 'Main sack' and mid > 135.1:
            continue
        moving = cap or ('Adjustable load strap' in label and mid > 131.2)
        panel = panels[int(moving)]
        for j in range(1, len(face)-1):
            tri = (face[0],face[j],face[j+1])
            panel.append(([v[i] for i in tri],[cloth.rgb(shades[i]) for i in tri],slot))
cloth.part = separate
pack.make()
assert all(panels)
from kit import *
import kit
import fittings as cab

# Map the skin onto the unencumbered pack. Keep the fabric seam continuous with
# the flap pivot, add its inside lining where the wearable has a solid cap.
origin = Vector((-19.5,0,99.14))
pin = Vector((-11.90,0,139.82))
def bag(p):
    q = Vector(p) - origin
    return Vector((q.x*1.66,q.y*1.46,q.z*1.42))
def part(name, origin=(0,0,0), turn=False):
    def axis(v):
        return Vector((v.y,-v.x,v.z)) if turn else v
    for idx,(pts,*_) in enumerate(planes):
        for i,p in enumerate(pts):
            pts[i] = axis(p-Vector(origin))
        if turn and idx in soft:
            soft[idx] = [axis(n) for n in soft[idx]]
    low,high = [[round(fn(p[k] for pts,*_ in planes for p in pts),2) for k in range(3)] for fn in (min,max)]
    print('FIT',name,low,high,flush=True)
    assert min(high[k]-low[k] for k in range(3))>.15
    ship('SM_'+name,reach=19,depth=.5)
def fabric(p,tint,m):
    a,b,c=p
    if (b-a).cross(c-a).length<.00003:return
    face(p,tint,'Rubber' if m==cloth.hardware else 'Twill')
    shade.add(len(planes)-1)
for moving in (0,1):
    for pts,tints,slot in panels[moving]:
        fabric([bag(p) for p in pts],tints,slot)
        if moving and slot==cloth.cloth:
            pts = [bag(p)-Vector((-.10 if p.z<139 else 0,0,.15)) for p in pts]
            fabric(pts[::-1],[dye(c,.56) for c in reversed(tints)],slot)
    if not moving:
        mouth = [bag(pack.base(134.91,i*2*pi/60)) for i in range(60)]
        tube(mouth,.56,'504a39','Twill',n=7,closed=True)
        for i,p in enumerate(mouth):
            q = mouth[i-1]
            a,b=(Vector((v.x*.91,v.y*.92,48.)) for v in (q,p))
            face([q,p,b,a],'4e4b3c','Twill')
            face([Vector((0,0,48)),a,b],'4d4b39','Twill')
        # The back edge stays sewn to the bag while the front lip folds clear.
        # Join the actual last ring of the shell to the 22.42 cm flap seam.
        def yoke(u,v):
            foot=bag(pack.base(134.75,(2*u-1)*.79))
            top=bag(pin)+Vector((0,11.21*1.46*(2*u-1),0))
            return foot.lerp(top,v) + X*(.44*sin(v*pi))
        sheet(yoke,32,6,'695e4a','Twill')
        sheet(lambda u,v:yoke(u,v)-X*.25,32,6,'3f3c2e','Twill',flip=True)
        for v in (.22,.87,1.):
            tube([yoke(i/32,v) for i in range(33)],.54 if v==1 else .17,'857959','Twill',n=8)
        part('FieldSatchel')
    else:
        # The turned-back flap exposes the inside. Remove the thin, open edge of the crown.
        print('FLAP PIN',list(bag(pin)))
        part('SatchelCap',bag(pin))

# Existing drawer / locker kit. Complete the normally hidden back and trim for freestanding use.
def carcase(w, f, b, bottom, top, finish, shelves=()):
    cab.carcass(-w,w,f,b,bottom,top,finish,shelves=shelves,t=1.9)
    case((0,b+.35,(top+bottom)/2),(w*2,.8,top-bottom),finish,b=.2,cell=13)
    for sign in (-1,1):
        x=sign*(w-3.)
        for z in (bottom+3,top-3):hexbolt((x,b+.85,z),Y,.5)
def inset(w,y,z,h,finish,number):
    cab.drawer(-w,w,z,z+h,y,1,finish,number)
    case((0,y+.3,z+h/2),(2*w,.8,h),'272e2e',b=.2,cell=14)
def backing(w,y,z,depth,paint):
    case((0,y,z),(w*2,depth,1.3),paint,b=.3,cell=10)
def shell(name,p=(0,0,0)):
    part(name,p,True)

# Aid cupboard on its own mounting board and floor stand. The slim doors
# fold back on the two outside pins. The lower tray and the shelf stay put.
ivory=Paint('dcdece',.14,.13,.08,seed=32)
jade=Paint('25665f',.2,.23,.11,seed=54)
carcase(29,-17,16,39,108,ivory,(72,))
for s in (-1,1):
    case((s*22,16.9,42),(4.5,4.3,83),jade,b=.5)
    case((s*22,-.5,2),(6,47,3.8),jade,b=.7)
    for y in (-21,19):
        case((s*22,y,.52),(6.8,7,1),'2a3937','Rubber',b=.22)
    for z in (48,100):hexbolt((s*25,16.9,z),Y,.67)
backing(26,0,36,38,jade)
for z in (42.6,74.6):
    case((0,-15.9,z),(54,1.2,3.2),jade,b=.25)
for sx in (-1,1):
    case((sx*28,-17.9,73.5),(2.7,2.1,68),jade,b=.4)
case((0,18.5,72),(53,1.9,68),jade,b=.35)
shell('AidStand')
for s,side in ((-1,'Left'),(1,'Right')):
    a,b=(-27.35,-.25) if s<0 else (.25,27.35)
    cab.leaf(a,b,40.45,106.55,-17.65,1,ivory,hinge=s,vents=(0,0),lock=False)
    case((s*13.8,-17.54,73.5),(26.8,.32,65.8),ivory,b=.12)
    # White first-aid sign on green. Keep each half on its moving panel.
    case((s*10.5,-19.61,87),(20.5,.28,27),jade,b=.10)
    for x,z,w,h in ((1.95,87,3.32,20),(7.1,87,7,7)):
        box((s*x,-19.8,z),(w,.15,h),'f1f1dc')
    shell('Aid'+side,(s*26.35,-19.75,0))

# Twin index pedestal. The upper archive box and rails move as a single
# drawer. Its floor is also the reference plane for the actual loose contents.
blue=Paint('485b68',.24,.31,.18,seed=137)
blueface=Paint('77868b',.24,.3,.15,seed=72)
cab.plinth(-27,27,-25,26,1)
carcase(27,-24,26,8,76,blue,(42,))
inset(24.7,-24.5,10.4,30.3,blueface,'02')
for s in (-1,1):
    for z in (47.,58.):
        case((s*24.5,0,z),(1.15,46,1.8),STEEL,b=.28)
    hexbolt((s*25.7,-24.3,66),-Y,.6)
shell('FileStand')
inset(24.7,-24.5,43.4,30.34,blueface,'01')
backing(23.4,-1,44.42,45,blue)
case((0,21,54),(46,1.3,18),blue,b=.25)
for s in (-1,1):
    case((s*22.9,-1.,54),(.96,45.6,18),blue,b=.32)
    case((s*23.53,-1,58),(.53,45,1.2),STEEL,b=.12)
    rod((s*22.9,-23.5,63),(s*22.9,21.6,63),.56,STEEL,n=10)
shell('FileTray')

# Pump bench with a security shutter. This is the same 12 cm articulated
# curtain used by the street shop, refitted in UE to the width between the rails.
red=Paint('833e31',.24,.28,.19,seed=332)
steel=Paint('525d60',.21,.24,.15,seed=78)
cab.plinth(-42,42,-25,25,1)
carcase(42,-24,26,8,77,red)
inset(39.6,-24.2,10.1,15,steel,'03')
backing(40,0,26,48,red)
for s in (-1,1):
    case((s*40.9,-25.75,51),(2.4,4,51),steel,b=.35)
    case((s*39.82,-27.35,51),(.42,2.5,50),STEEL,b=.15)
    rod((s*43,-16,67),(s*43,17,67),1.24,STEEL,n=12)
    for y in (-16,17):rod((s*40.8,y,67),(s*43,y,67),1.,STEEL)
case((0,-17,78),(85,22,14),red,b=1.45,wear=.75)
case((0,0,85.6),(87,57,3.2),steel,b=.7)
for s in (-1,1):
    case((s*42,0,88),(2,55,1.7),'252b2b','Rubber',b=.52)
for x in range(-30,31,10):
    h=15+3*(int(x/10)%3)
    box((x,24,60-h*.5),(2,1.6,h),STEEL)
    for s in (-1,1):box((x+s*2.1,24,61),(1.5,2,4),STEEL)
    box((x,24,59),(5.6,1.8,2),STEEL)
shell('SpareBench')
case((0,0,3),(79,3.2,6),red,b=.65,cell=10)
rod((-11,-3.4,3),(11,-3.4,3),.86,STEEL,n=12)
for x in (-10,10):rod((x,0,3),(x,-3.4,3),.86,STEEL,n=12)
shell('BenchPull')
print('FIELD_FIXTURES_OK',files)
