"""Re-fit only the ground floors of the two existing O03 Tripo row houses.
Run with Blender 5.2 from the project, -- Saved/EastTrades [folder holding Row.npz].
All coordinates are Unreal cm, relative to the building centre, street at +Y.
"""
from pathlib import Path
import math,sys,random
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,box,beam,pipe,sign,export,dye,dst,bpy
from WatchCraft.assembly import prop
import bmesh
args=sys.argv[sys.argv.index('--')+1:]
source=Path(args[1]) if len(args)>1 else dst.parent/'EastStreet'
row=prop(source,'Row',(900,850,1150),(-425,0,-5))
# Trim the original textured house at a mortar joint tucked inside the new fascia.
mesh=row.data
bm=bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),
    plane_co=(0.,0.,275.),plane_no=(0.,0.,1.),dist=.002,clear_inner=True)
bmesh.ops.triangulate(bm,faces=list(bm.faces))
bm.to_mesh(mesh);bm.free();mesh.update()
assert min(v.co.z for v in mesh.vertices)>274.9 and len(mesh.polygons)>3000
row.select_set(True);bpy.context.view_layer.objects.active=row
assert 'FINISHED' in bpy.ops.export_scene.fbx(filepath=str(dst/'SM_EastUpper.fbx'),use_selection=True,
    object_types={'MESH'},bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
    mesh_smooth_type='FACE',colors_type='SRGB',axis_forward='-Y',axis_up='Z')
row.select_set(False)

ash='c6bca6'; dark='1e292a'; trim='415552'; stone='afa994'; pine='936744'; copper='ba7544'
brass='d6a75d'; paper='f0e7cb'; iron='505a60'; zinc='98a7a8'; ink='212629'; gold='d9bb76'
brick='8a5038'; mint='516b66'; lamp='fef3c9'; coal='303435'
rng=random.Random(60533)
# Load-bearing masonry and the lintel. Leave the original rain hood above.
box((0,-8,273),(875,825,30),ash,'Concrete')
box((0,-12,0),(843,788,1.1),stone,'Concrete')
for x in range(-375,385,50):box((x,-10,.64),(.55,772,.12),iron,'Concrete')
for y in range(-380,375,50):box((0,y,.67),(840,.58,.1),iron,'Concrete')
for x in (-418,418):
    box((x,-7,131),(28,808,262),ash,'Concrete')
    box((x*.964,-8,58),(4,756,116),trim,'Wood')
    box((x*.96,-8,118),(5,755,6),dark,'Wood')
    box((x*.957,-10,10),(5,760,19),dark,'Wood')
box((0,-285,129),(845,9,260),stone,'Concrete')
box((0,-280,58),(820,2,116),trim,'Wood')
for x,w in [(-398,56),(182,48),(377,87)]:
    box((x,371,130),(w,33,260),stone,'Concrete')
    for z in (9,249):box((x,372,z),(w+3,36,18),ash,'Concrete')
# +206..334 entry, sill and four clear panes. The original low lock rail seats on the sill.
box((-106,367,34),(528,29,68),trim,'Wood')
box((-106,368,68),(537,35,7),ash,'Concrete')
box((-106,367,159),(527,1,176),'91b5b7','Glass')
for x in (-370,-238,-106,26,158):
    box((x,367,161),(6,13,186),dark)
    box((x,374,161),(2.1,1.8,186),zinc)
for z in (74,211,248):
    box((-106,367,z),(534,12,6),dark)
    box((-106,374,z),(535,2,1.7),zinc)
box((0,368,254),(827,34,10),dark)
for x in (206,334):box((x,369,126),(5.8,26,252),trim)
box((270,372,3),(122,22,4),zinc)
# A public room, a rear opening on the right, and an enclosed bench room.
box((-127,-102,129),(552,15,259),ash,'Concrete')
box((-127,-92,61),(552,5,122),trim,'Wood')
box((-127,-90,121),(552,5,4),dark,'Wood')
box((385,-102,129),(38,15,259),ash,'Concrete')
box((259,-102,244),(225,16,33),ash,'Concrete')
for x in (150,365):box((x,-102,113),(7,21,227),dark,'Wood')
box((257,-102,228),(225,23,6),dark,'Wood')
# Hanging strip fixtures and conduit.
for x,y in ((-116,116),(240,88),(-80,-176),(225,-193)):
    for dx in (-54,54):pipe((x+dx,y,258),(x+dx,y,242),.95,dark,n=6)
    box((x,y,241),(130,19,6),iron)
    for d in (-1,1):pipe((x-60,y+d*4,237),(x+60,y+d*4,237),2.2,lamp,'Glow')
# Rear rack clears the yard containers (inner limit y=-290.5) and leaves a 104 cm aisle.
for x in (-373,-212,-52,108):
    for y in (-279,-218):box((x,y,107),(4,4,214),dark)
for z in (12,58,103,172,212):
    box((-132,-248,z),(488,63,4),pine,'Wood')
    box((-132,-215,z),(488,3,4),iron)
# Display plinth beneath the window, z=94. Keep the left landing clear for loose items.
box((-95,310,45),(482,70,90),trim,'Wood')
box((-95,310,91),(486,72,6),pine,'Wood')
for x in range(-319,142,59):box((x,274,48),(2,3,78),iron)
for x in (-285,-162,-39,84):box((x,271,65),(17,2.8,2),brass)
export('SM_EastTrades')

def cabinetry(x,y,w,h,paint,count):
    box((x,y,h/2),(w,65,h-2),paint,'Wood')
    for j in range(count):
        a=x-w/2+(j+.5)*w/count
        for k in range(3):
            z=7+(k+.5)*(h-11)/3.
            box((a,y+32,z),(w/count-1.6,3,(h-11)/3-1.7),dye(paint,.93+.12*rng.random()),'Wood')
            box((a,y+34.6,z+3),(13,2.3,2.8),brass)
            box((a,y+33.9,z-2),(9,.6,3),paper)
    box((x,y,h-2),(w+6,72,5),pine,'Wood')
    box((x,y+36,h-3),(w+5,2,3),brass)

def timepiece(x,y,z,r,hour,red=False):
    # Separate bezel, dial, cardinal markers, minute and second hands.
    def disk(d,radius,col):
        pipe((x,y+d,z),(x,y+d+1.4,z),radius,col,n=30)
    disk(-3,r+3,brick if red else dark);disk(-1.5,r+1.3,gold);disk(0,r,paper)
    for k in range(12):
        a=k*math.pi/6
        def at(t,d):return (x+math.sin(a)*t*r,y+d,z+math.cos(a)*t*r)
        beam(at(.74 if k%3==0 else .83,1.6),at(.94,1.6),1.72 if k%3==0 else .94,.68,ink)
    for angle,t,d,col,w in ((hour*30,.56,1.95,ink,1.7),(64,.82,2.28,dark,1.35),(193,.82,2.8,brick,.54)):
        a=math.radians(angle)
        beam(at(-.13,d),at(t,d),w,.49,col)
    pipe((x,y+1.5,z),(x,y+3.2,z),1.75,brass,n=12)

def handtools(x,y,z,variant):
    if variant%3:
        beam((x,y,z-17),(x+4,y,z+14),3,2,copper if variant%2 else zinc)
        box((x+4,y,z+14),(15,4.2,6),iron)
        box((x+11,y,z+14),(3,5,7),zinc)
    else:
        for d in (-1,1):
            beam((x+d*5,y,z-17),(x,y,z+4),3,3,brick)
            beam((x,y,z+4),(x+d*4,y,z+13),2,2,zinc)
        pipe((x,y-3,z+2),(x,y+3,z+2),3,iron)
    pipe((x+2,y-6,z+10),(x+2,y+1,z+10),.86,brass,n=6)

def desk_lamp(x,y):
    pipe((x,y,104.5),(x,y,109),13,iron,n=18)
    for shift in (-2,2):
        z=y+shift
        pipe((x,z,109),(x-13,z,155),1.38,trim)
        pipe((x-13,z,155),(x+32,z,177),1.38,trim)
    for a,h in ((x-13,155),(x+32,177)):pipe((a,y-5,h),(a,y+5,h),3.1,brass)
    pipe((x+32,y,177),(x+40,y,161),6,trim,n=22,r2=15)
    pipe((x+40,y,161),(x+40.2,y,160.4),13,lamp,'Glow',n=22)

for watch in (False,True):
    paint='70442e' if watch else '415752'
    cabinetry(-114,117,395,96,paint,7 if watch else 5)
    cabinetry(-153,-50,418,104,paint,10 if watch else 5)
    box((-112,117,97.5),(118,52,1.4),'345752' if watch else '404b4a','Rubber')
    # Stock boxes sit on the shelves, not on the interaction footprint.
    for z in (14,60,105,174):
        for j in range(8):
            x=-336+j*58
            if z==105 and -251<x<42:continue
            if rng.random()<.19:continue
            h=rng.randrange(17,35)
            box((x,-246,z+h*.5),(52,47,h),rng.choice((paint,stone,pine,trim)),'Wood')
            box((x,-221.8,z+h*.57),(24,1.6,7),paper)
            box((x,-220.7,z+h*.57),(14,.6,1.2),dark)
    if watch:
        for j in range(5):
            x=-315+89*j
            timepiece(x,-80,184+(j%2)*14,29+3*(j%2),j*2+1,j%2)
            box((x,-85,185+(j%2)*14),(10,10,6),iron)
        for i in range(3):
            x=-95+i*84
            box((x,310,101),(66,26,14),paint,'Wood')
            box((x,304,128),(53,18,48),paint,'Wood')
            timepiece(x,316,129,20,i*4+2)
        for x in (-242,0):desk_lamp(x,-40)
        # Service mat, partially opened clock and a pair of movement trays.
        box((-122,-48,105),(80,47,1.2),'33423a','Rubber')
        for a,r in ((-143,12),(-113,7),(-95,5)):
            pipe((a,-47,105.6),(a,-47,108),r,brass,n=24)
            pipe((a,-47,108),(a,-47,108.7),r*.77,ink,n=20)
            pipe((a,-47,108.7),(a,-47,109.9),r*.23,zinc,n=8)
        for j in range(4):
            box((-330,-57,107+4.6*j),(44,36,4.5),trim if j%2 else ash,'Wood')
        for j in range(3):
            x=-120+34*j
            box((x,122,99.8),(23,28,3),paper,'Wood')
            pipe((x,121,101.3),(x,121,102.7),8.5,brass,n=24)
            pipe((x,121,102.7),(x,121,102.92),7.1,ash,n=24)
        # The wheel and lever of the mainspring winder on the end of the bench.
        box((-233,110,105),(40,31,17),mint)
        pipe((-233,110,113),(-233,110,133),5,brass)
        pipe((-233,110,131),(-233,110,136),13,iron,n=24)
        pipe((-233,119,135),(-233,119,144),2.7,brass)
    else:
        box((-140,-83,168),(430,6,126),'805331','Wood')
        for row in range(2):
            for i in range(14):
                if (i+row*5)%6 in (2,3):continue
                x=-339+29*i
                z=137+row*56
                if (i+row)%3==0:handtools(x,-73,z,i+row)
                elif (i+row)%3==1:
                    pipe((x,-73,z-19),(x,-73,z+9),1.6,zinc,n=8)
                    pipe((x,-73,z+9),(x,-73,z+21),4,copper if row else mint,n=10)
                    pipe((x,-78,z+8),(x,-79,z+8),3,ink,n=8)
                else:
                    box((x,-73,z),(5,3,33),zinc)
                    for signum in (-1,1):
                        box((x+signum*5,-73,z+16),(4,3,10),zinc)
                        box((x+signum*4,-73,z-16),(3,3,8),zinc)
                    box((x,-73,z+11),(10,3,4),zinc)
                    box((x,-73,z-11),(9,3,4),zinc)
                pipe((x,-81,z+10),(x,-71,z+10),1.,brass,n=6)
        for y in (144,162):
            box((-264,-75,y),(49,22,3),dark)
            for j in range(4):
                pipe((-282+j*12,-73,y+1.5),(-282+j*12,-73,y+13.5),5,brick if j%3 else mint,n=12)
        for x in (-104,0,105):
            for k in range(3):
                y=292+k*19
                pipe((x-41,y,104),(x+41,y,104),9.9,copper,n=14)
                pipe((x+41,y,104),(x+42,y,104),8,ink,n=14)
            box((x,301,121),(78,36,14),mint)
            for k in range(5):box((x-32+k*16,301,132),(13,33,11),iron)
        for j in range(7):
            x=-275+j*43
            box((x,122,104),(39,44,15),iron)
            box((x,122,112),(35,38,1.2),ink)
            for k in range(5):
                u=x+rng.randrange(-13,14);v=122+rng.randrange(-14,15)
                pipe((u,v,112),(u,v,116),3.3,zinc if j%2 else brass,n=6)
        # A single vice and a stock of cut tubing share the working surface.
        for i in range(2):
            for j in range(4-i):
                y=-70+j*12+i*6
                z=110.4+i*10.5
                pipe((-343,y,z),(-251,y,z),5.9,copper if i else zinc,n=18)
                pipe((-343.1,y,z),(-251,y,z),4,ink,n=14)
        box((-97,-58,112),(80,42,15),mint)
        for j in range(6):
            box((-134+j*13,-55,122),(10,35,7),iron)
        for x in (-196,):
            box((x,-48,111),(41,41,14),brick)
            box((x,-52,125),(18,22,23),iron)
            for d in (-1,1):box((x+11*d,-52,132),(6,39,8),zinc)
            pipe((x-21,-53,120),(x+27,-53,120),3.2,brass)
            pipe((x+23,-53,108),(x+23,-53,132),1.4,zinc)
    export('SM_EastTime' if watch else 'SM_EastIron')
print('EAST_TRADES_OK')
