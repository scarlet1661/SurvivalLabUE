"""Field medical stock, in centimetres. Blender builds both hand props and the
inventory's orthographic captures from these individual, material-coloured parts.
Run with Blender --background --python Tools/remedy_mesh.py -- Import.
"""
from pathlib import Path
import sys
import json
from math import cos, sin, pi
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from field_mesh import dst, box, chamfer, pipe, beam, face, dye, export, files, planes

# Render the exact same issue piece in the bag and in the hands. Spare parts
# stay separate from the 12 stock IDs. Only the pose driver uses these meshes.
open_parts={}


def save_open(name, first, end):
    assert 0 <= first < end <= len(planes)
    open_parts[name]=planes[:first]+planes[end:]

# Shared, low-chroma supply issue. A shape code survives a monochrome capture.
ivory, ink, soot, steel = 'e1dfd3', '292d2c', '191c1c', '929793'
strap, flax, nickel, foil = '4b524c', 'b9b9ab', 'a2a8a6', 'c7cbc5'
cloth, metal = 'Rubber', 'Enamel'


def label(x,y,z,w,h,base,code=0):
    """Fabric batch tag. Keep the large identifying bars readable in the rig."""
    box((x,y,z),(.11,w,h),base,cloth)
    shade=ink if base in (ivory,flax,foil,nickel) else ivory
    for i in range(2):
        box((x-.072,y+w*.127,z+h*(.23-.20*i)),(.044,w*(.48-.13*i),h*.087),shade)
    for i in range(6):
        box((x-.073,y+(.04+.062*i)*w,z-h*.265),(.044,w*(.036 if (5*i+code)%3 else .015),h*.18),shade)
    for i in range(code+1):
        box((x-.077,y-w*.274,z+(.24-.16*i)*h),(.04,w*.2,.092*h),shade)


def stitch(x,y,z,w,c,axis=1):
    count=max(2,int(w/.51))
    for i in range(count):
        d=w*((i+.5)/count-.5)
        box((x,y+axis*d,z+(1-axis)*d),(.07,.056+axis*.26,.056+(1-axis)*.26),c,cloth)


def turn(y,sections,n=24):
    # Profile rings for bottle shoulders, flanges and tamper bands.
    for a,b,r,t,c in sections:
        pipe((0,y,a),(0,y,b),r,c,metal,n,t)


def lid(y,start,r,h,c):
    turn(y,[(start-.31,start-.06,r*.94,r*.94,soot),(start,start+h,r,r,c),
            (start+h,start+h+.15,r,r*.86,c)])
    for i in range(24):
        a=i*pi/12
        pipe((r*cos(a),y+r*sin(a),start+.09),(r*cos(a),y+r*sin(a),start+h-.08),
             .057,dye(c,1.13),cloth,5)


def pack(width,height,thick,shade):
    # Puffed flexible package. Crimps collapse to a sealed edge at the corners.
    for side in (-1,1):
        def sample(i,j):
            y=i/8-1
            z=j/7-1
            belly=max(0,1-abs(y)**6)**.39 * max(0,1-abs(z)**7)**.42
            wrinkle=.084*sin(25*y+10*z)*abs(z)**2+.049*cos(13*z+4*y)*abs(y)
            x=side*belly*thick*(1+wrinkle)*.5
            return (x,y*width*.5,z*height*.5)
        for i in range(16):
            for j in range(14):
                p=[sample(i,j),sample(i+1,j),sample(i+1,j+1),sample(i,j+1)]
                face(p[::side],dye(shade,.95+.052*sin(i*19+j*4)),cloth)
        for n in range(4):
            box((0,0,side*(height*.5+.12*n)),(.13,width-.21*n,.115),dye(shade,.85 if n%2 else 1.17),cloth)


def ply_rows(path, across, width, thick):
    """Corner rings of a thin fabric ply along the points of path; across gives the cloth's width direction there."""
    C = [Vector(p) for p in path]; n = len(C); rows = []
    for i, c in enumerate(C):
        tng = (C[min(i + 1, n - 1)] - C[max(i - 1, 0)]).normalized()
        w = Vector(across[i]); w = (w - tng * tng.dot(w)).normalized(); nrm = tng.cross(w)
        rows.append([c - w * width * .5 + nrm * thick * .5, c + w * width * .5 + nrm * thick * .5,
                     c + w * width * .5 - nrm * thick * .5, c - w * width * .5 - nrm * thick * .5])
    return C, rows


def ply(C, rows, colours):
    """Emit the ply: four sides per segment and both ends, each face wound outward."""
    for i in range(len(C) - 1):
        a, b, mid = rows[i], rows[i + 1], (C[i] + C[i + 1]) * .5
        for k in range(4):
            q = (a[k], b[k], b[(k + 1) % 4], a[(k + 1) % 4])
            _quad(q, (q[0] + q[1] + q[2] + q[3]) * .25 - mid, colours[i], cloth)
    _quad(rows[0], C[0] - C[1], colours[0], cloth)
    _quad(rows[-1], C[-1] - C[-2], colours[-1], cloth)


def _quad(p, out, col, mat):
    p = list(p)
    if (p[1] - p[0]).cross(p[2] - p[0]).dot(out) < 0: p.reverse()
    face(p, col, mat)


def arc_slab(r0, r1, y0, y1, z0, z1, c, mat, r=3.42, seg=.3):
    """A curved slab round the Z axis, centred on -X: radii r0..r1, the label's own y0..y1 measured along radius r."""
    n = max(1, int(round((y1 - y0) / seg))); A = [pi - (y0 + (y1 - y0) * i / n) / r for i in range(n + 1)]
    P = lambda rr, a, z: Vector((rr * cos(a), rr * sin(a), z))
    for i in range(n):
        a, b, m = A[i], A[i + 1], (A[i] + A[i + 1]) * .5; rad = Vector((cos(m), sin(m), 0))
        _quad([P(r1, a, z0), P(r1, b, z0), P(r1, b, z1), P(r1, a, z1)], rad, c, mat)
        _quad([P(r0, a, z0), P(r0, b, z0), P(r0, b, z1), P(r0, a, z1)], -rad, dye(c, .7), mat)
        for z, s in ((z0, -1), (z1, 1)):
            _quad([P(r0, a, z), P(r1, a, z), P(r1, b, z), P(r0, b, z)], Vector((0, 0, s)), dye(c, .86), mat)
    for a, s in ((A[0], 1), (A[-1], -1)):
        _quad([P(r0, a, z0), P(r1, a, z0), P(r1, a, z1), P(r0, a, z1)], Vector((-sin(a), cos(a), 0)) * s, dye(c, .8), mat)


def label_wrap(r, z, w, h, base, code=0):
    """label() bent round a roll on the Z axis, centred on -X: the same tag, bars and code, lying on the cloth."""
    shade = ink if base in (ivory, flax, foil, nickel) else ivory
    def part(dx, y, zz, t, wide, tall, c, m='Enamel'):
        arc_slab(r + dx - t * .5, r + dx + t * .5, y - wide * .5, y + wide * .5, zz - tall * .5, zz + tall * .5, c, m, r)
    part(0, 0, z, .11, w, h, base, cloth)
    for i in range(2):
        part(.072, w * .127, z + h * (.23 - .20 * i), .044, w * (.48 - .13 * i), h * .087, shade)
    for i in range(6):
        part(.073, (.04 + .062 * i) * w, z - h * .265, .044, w * (.036 if (5 * i + code) % 3 else .015), h * .18, shade)
    for i in range(code + 1):
        part(.077, -w * .274, z + (.24 - .16 * i) * h, .04, w * .2, .092 * h, shade)

# 01 Folded splint. Ribbed composite strips, padded sides, two retention straps.
for y in (-3.21,-2.14,-1.07,0,1.07,2.14,3.21):
    chamfer((y*y*.047,y,0),(3.36,1.05,18.2-.17*y*y),strap,cloth,.36)
    chamfer((y*y*.047-1.67,y,.02),(.21,.6,17.46-.17*y*y),steel,metal,.095)
for z in (-5.8,5.8):
    # A webbing band over a darker foam pad, so both edges of each strap show two layers; outer width,
    # depth and height unchanged. The stitch rows lay on the bevel 0.1 to 0.14 cm in the air; now two rows on the flat.
    chamfer((.20,0,z),(4.49,8.42,1.62),ink,cloth,.42)
    chamfer((.20,0,z),(4.17,8.1,2.06),soot,cloth,.71)
    for e in (-1,1):
        stitch(-2.06,0,z+e*.3,7.1,flax)
    chamfer((-2.27,1.55,z),(.68,2.48,2.21),nickel,metal,.21)
    box((-2.59,1.55,z),(.18,1.23,1.57),soot)
    box((-2.68,1.68,z),(.21,.32,1.87),flax,cloth)
label(-1.89,.0,.12,4.9,3.65,ivory,1)
export('SM_SplintRoll')

# 02 Dressing. Exposed winding and loose pull flap on a short fabric roll.
for j in range(21):
    h=-3.67+.351*j
    pipe((0,0,h),(0,0,h+.36),3.32+.026*sin(j),ivory if j%3 else foil,cloth,30)
for j in range(6):
    pipe((0,0,3.702+j*.028),(0,0,3.735+j*.028),3.3-.52*j,flax if j%2 else ivory,cloth,30)
pipe((0,0,3.86),(0,0,3.91),.59,ink,cloth,24)
# The wrapper band gets bound edges at the old radius, the tag lies on the band instead of standing off
# it by up to 0.5 cm at its sides, and the loose end is one thin ply peeling off the roll. Its tip keeps the old corner,
# so the bounds (and with them the hand position and the capture framing) stay the same.
pipe((0,0,-1.80),(0,0,1.82),3.415,strap,cloth,32)
for a,b in ((-1.82,-1.68),(1.70,1.84)):
    pipe((0,0,a),(0,0,b),3.43,dye(strap,1.16),cloth,32)
label_wrap(3.42,.03,3.61,2.49,flax)
def _tail():
    P0,P1,P2=Vector((-2.31,-2.48,.1)),Vector((-2.48,-5.05,-1.28)),Vector((-1.59,-5.89,-2.23))
    def frame(a,b):
        h=b-a;v=Vector((0,0,1)).cross(h).normalized();return v.cross(h).normalized(),v
    f1,_=frame(P0,P1);f2,v2=frame(P1,P2)
    corner=P2-f2*.91-v2*.12                           # the old loose end's outermost corner (lowest y)
    B=[P0,P0+Vector((.732,-.682,0))*1.2+Vector((0,0,-.4)),Vector((-2.2,-5.2,-1.4)),P2-v2*.07]
    n=13;path=[];across=[]
    for i in range(n):
        t=i/(n-1);u=1-t
        path.append(B[0]*u*u*u+B[1]*3*u*u*t+B[2]*3*u*t*t+B[3]*t*t*t);across.append((f1*u+f2*t).normalized())
    C,rows=ply_rows(path,across,1.82,.1)
    for k in range(6):                                # move only the tip region until the lowest corner is the old one
        shift=corner.y-min(p.y for r in rows for p in r)
        path=[p+Vector((0,shift*(i/(n-1))**3,0)) for i,p in enumerate(path)]
        C,rows=ply_rows(path,across,1.82,.1)
    ply(C,rows,[ivory if i<6 else flax for i in range(n-1)])
_tail()
export('SM_Gauze')

# 03 Compression wrap in a square tear-open sleeve. Woven pull loop.
pack(11.4,10.7,3.9,'4d524c')
chamfer((-2.03,0,0),(.4,8.7,6.4),ink,cloth,.12)
for i in (-1,1):
    beam((-2.34,i*3.6,2.41),(-2.34,i*2.04,1.32),.64,.15,ivory,cloth)
    beam((-2.34,i*3.6,.23),(-2.34,i*2.04,1.32),.64,.15,ivory,cloth)
label(-2.29,0,-1.37,6.92,1.8,flax,2)
for j in (-.89,.89):
    beam((0,j,5.41),(-.4,j,7.12),.65,.54,flax,cloth)
box((-.4,0,7.12),(.68,2.32,.53),flax,cloth)
export('SM_StopCase')

# 04 Perforated foil, one cavity peeled open, scored tablets.
chamfer((0,0,0),(.3,6.46,10.31),nickel,metal,.18)
for i in (-1,1):
    for j in range(4):
        y=i*1.52
        z=j*2.32-3.6
        if i==-1 and j==2: pill_start=len(planes)
        for x,d,r,t,c in ((-.135,-.33,1.13,1.06,foil),(-.33,-.7,1.03,.91,steel),
                          (-.7,-.9,.91,.81,ivory)):
            pipe((x,y,z),(d,y,z),r,c,metal,20,t)
        if i==-1 and j==3:
            pipe((-.9,y,z),(-.96,y,z),.75,ink,metal,12)
            box((-1.03,y,z+.61),(.15,1.26,.37),foil)
        else:
            box((-.932,y,z),(.076,1.44,.092),steel)
        if i==-1 and j==2: pill_end=len(planes)
for i in range(23):
    box((-.21,0,.42*(i-11)),(.065,.073,.233),ink)
save_open('Lozenge',pill_start,pill_end)
export('SM_Lozenge')

# 05 Ship ration. Wide gusseted foil with double edge seals and folding utensil.
pack(17.92,10.23,4.12,'807b69')
label(-2.18,0,-1.12,12.72,3.89,flax,3)
box((-2.20,0,2.12),(.17,12.8,2.1),ink,cloth)
for y in (-1.75,0,1.75):
    beam((-2.33,y-.63,1.54),(-2.33,y+.43,2.74),.47,.31,ivory)
for i in range(13):
    box((-.51,-8.73,i*.68-4.1),(.14,.39,.43),flax)
export('SM_SeaRation')

# 06 Plain deck issue. Creased paper, foil edge and broken top.
chamfer((0,0,0),(2.75,5.94,8.6),flax,cloth,.15)
box((0,0,2.69),(2.96,6.05,1.28),strap)
box((0,0,-3.37),(2.97,6.1,.89),ink)
chamfer((0,0,4.37),(2.52,5.72,.36),foil,metal,.098)
for i in (-1,1):
    for j in range(5):
        y=-2.22+1.11*j
        end=5.+.28*sin(j*8.2+i)
        pipe((i*.54,y,4.46),(i*.54,y,end),.5,'ae9f84',cloth,14)
        pipe((i*.54,y,end),(i*.54,y,end+.08),.43,ivory,cloth,14)
label(-1.47,0,-.39,5.1,3.62,ivory,1)
export('SM_PaperPack')

# 07 Dark narrow-necked bottle, cork ring and canvas sling.
turn(0,[(-9,-8.57,2.97,3.39,'393531'),(-8.57,2.13,3.39,3.39,'4a4034'),
        (2.13,3.3,3.39,2.98,'4d4338'),(3.3,4.6,2.98,1.44,'554939'),
        (4.6,5.,1.44,1.12,'433c31'),(5.,8.8,1.12,1.12,'433c31'),
        (-5.6,.7,3.44,3.44,flax),(-4.16,-2.35,3.47,3.47,strap)])
cap_start=len(planes)
lid(0,8.18,1.29,1.61,ink)
cap_end=len(planes)
label(-3.5,0,-.61,3.62,1.86,ivory,1)
for j in range(4):
    pipe((0,0,-7.8+j*.37),(0,0,-7.6+j*.37),3.46,soot,cloth,28)
save_open('Spirits',cap_start,cap_end)
export('SM_Spirits')

# 08 Tamper-evident twin strip carton. The long capsules read differently to
# the round scored tablets on the uncovered painkiller strip.
chamfer((0,0,0),(3.52,9.74,7.86),ivory,cloth,.23)
chamfer((-.022,-3.42,0),(3.64,2.58,7.95),strap,cloth,.16)
label(-1.82,.71,1.23,5.24,3.16,ivory,2)
box((-1.85,.23,-2.11),(.21,8.84,2.34),steel)
for i in range(3):
    y=-2.48+i*2.7
    if i==0: capsule_start=len(planes)
    for a,b,c in ((-1.07,-.87,ink),(-.87,0,ink),(0,.84,ivory),(.84,1.07,ivory)):
        pipe((-2.01,y+a,-2.09),(-2.01,y+b,-2.09),.28 if a<-1 else .54,c,metal,14,.28 if b>1 else .54)
    if i==0: capsule_end=len(planes)
box((-.096,4.88,.49),(2.29,.15,5.4),flax)
save_open('VialSet',capsule_start,capsule_end)
export('SM_VialSet')

# 09 Auto-injector with retractable safety collar and recessed sight window.
for x0,x1,r,r1,c in ((-8.58,-7.89,1.03,1.58,ink),(-7.89,-6.61,1.58,1.58,ink),
                      (-6.61,-6.13,1.62,1.62,foil),(-6.13,4.83,1.42,1.42,flax),
                      (4.83,5.26,1.54,1.72,steel),(5.26,7.92,1.73,1.73,strap),
                      (7.92,8.44,1.73,1.25,ink)):
    pipe((0,x0,0),(0,x1,0),r,c,metal,24,r1)
for i in range(6):
    pipe((0,5.62+i*.37,0),(0,5.73+i*.37,0),1.79,soot,cloth,24)
box((-1.41,-.72,.06),(.28,7.69,1.12),ink)
box((-1.57,-.21,.06),(.1,3.14,.5),foil)
for i in range(5):box((-1.62,-3.94+i*.49,0),(.1,.13,.76),steel)
beam((0,-1.,1.42),(0,6.22,2.22),.27,.95,steel)
box((0,6.16,1.6),(1.61,.53,1.3),ink)
export('SM_Ampoule')

# 10 Water bottle with pressed-in flank, cap tether and stitched insulating cover.
chamfer((0,0,-1.1),(6.53,10.8,17.6),steel,metal,2.3)
chamfer((0,0,-2.5),(7.11,11.26,14.88),strap,cloth,1.73)
turn(.53,[(7.4,8.53,2.,1.89,steel)])
cap_start=len(planes)
lid(.53,8.28,2.38,2.62,ink)
cap_end=len(planes)
for i in (-1,1):
    chamfer((-3.46,i*3.6,-2.55),(.6,1.4,14.77),ink,cloth,.2)
    stitch(-3.79,i*3.6,-2.7,13.6,flax,0)
box((-3.69,0,-1.23),(.43,9.21,2.48),flax,cloth)
box((-3.97,0,-1.25),(.18,2.19,2.94),ink)
pipe((-4.06,0,-1.23),(-4.36,0,-1.23),.5,nickel,metal,16)
save_open('NavyFlask',cap_start,cap_end)
for a,b in (((0,-3.31,6.9),(0,-4.63,9.4)),((0,-4.63,9.4),(0,-4.21,11.24)),
            ((0,-4.21,11.24),(0,-1.72,10.24))):
    beam(a,b,.41,.64,ink,cloth)
export('SM_NavyFlask')

# 11 Compact aid kit, clamshell webbing, recessed zip, a large double stripe
# and a low-profile grab loop for recognition in the smallest single cell.
chamfer((0,0,0),(7.,12.54,11.13),ink,cloth,1.36)
for x in (-2.26,2.26):
    chamfer((x,0,.04),(3.94,12.98,11.51),strap,cloth,1.61)
for side in (-1,1):
    for j in range(20):
        box((0,side*6.34,4.93-j*.5),(.55,.34,.19),steel)
    box((-4.17,4.4*side,0),(.51,1.45,9.28),ink,cloth)
    stitch(-4.44,4.4*side,0,8.53,flax,0)
chamfer((-4.32,0,.54),(.67,6.41,6.42),flax,cloth,.23)
for side in (-1,1):
    beam((-4.7,side*1.68-1.02,-1.54),(-4.7,side*1.68+1.02,2.71),.79,.6,ink)
box((-4.25,0,-3.97),(.39,6.71,.79),steel)
for a,b in (((0,-3.74,5.38),(0,-2.63,7.11)),((0,-2.63,7.11),(0,2.63,7.11)),
            ((0,2.63,7.11),(0,3.74,5.38))):
    beam(a,b,1.32,.44,ink,cloth)
export('SM_FoldKit')

# 12 Wash flask, pale shoulders, ruled sidewall, off-axis dispensing spout.
chamfer((0,0,-1.77),(4.74,7.7,13.15),foil,cloth,1.37)
turn(0,[(4.72,5.6,1.93,1.78,ivory)])
lid(0,5.37,1.99,1.74,ink)
turn(.13,[(7.16,8.68,.85,.65,ivory),(8.68,9.64,.72,.72,strap)])
pipe((0,.13,9.46),(0,2.79,9.46),.32,strap,metal,14,.24)
box((-2.39,.0,-1.48),(.18,6.05,6.83),ivory)
box((-2.53,1.94,-1.48),(.18,1.61,6.73),strap)
for j in range(7):
    box((-2.69,1.75,-3.91+j*.8),(.1,1.13 if j%2==0 else .61,.14),ivory)
label(-2.55,-1.16,-.75,3.34,4.,ink,3)
for j in (-1,1):
    box((0,0,j*5.27-1.74),(4.93,7.81,.42),steel)
export('SM_WashFlask')

assert len(files)==len(set(files))==12
(dst/'remedies.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf8')
print('REMEDY_MESH_OK',len(files))

for key in ('NavyFlask','Spirits','Lozenge','VialSet'):
    assert not planes
    planes.extend(open_parts[key])
    if key in ('NavyFlask','Spirits'):
        water=key=='NavyFlask'
        y,z,r=(.53,8.53,1.89) if water else (0,8.8,1.12)
        # The cut edge, unlit recess and inner bevel read even at eye distance.
        # Keep the annulus hollow. A capped cylinder here looks like a stopper.
        for j in range(3):
            low=z-.13+j*.29
            pipe((0,y,low),(0,y,low+.15),r+.095,steel,metal,36,caps=False)
        pipe((0,y,z),(0,y,z+.8),r,steel,metal,36,caps=False)
        pipe((0,y,z+.80),(0,y,z+.91),r,nickel,metal,36,r-.084,False)
        pipe((0,y,z+.91),(0,y,z+.94),r-.084,foil,metal,36,r-.25,False)
        pipe((0,y,z+.94),(0,y,z+.77),r-.25,strap,metal,36,r-.3,False)
        pipe((0,y,z+.77),(0,y,z+.05),r-.3,'252824',metal,36,r-.31,False)
        pipe((0,y,z+.02),(0,y,z+.05),r-.31,'0f1211',metal,36)
    elif key=='Lozenge':
        pipe((-.16,-1.52,1.04),(-.44,-1.52,1.04),1.02,foil,metal,20,.92)
        pipe((-.44,-1.52,1.04),(-.48,-1.52,1.04),.80,ink,metal,18)
    else:
        box((-1.98,-2.48,-2.09),(.1,1.93,.86),soot)
    export('SM_'+key+'Open')
    if key=='NavyFlask': lid(0,-1.31,2.38,2.62,ink)
    elif key=='Spirits': lid(0,-.805,1.29,1.61,ink)
    elif key=='Lozenge':
        pipe((-.26,0,0),(.26,0,0),.80,ivory,metal,24)
        box((-.27,0,0),(.041,1.4,.085),steel)
    else:
        for a,b,c in ((-1.07,-.87,ink),(-.87,0,ink),(0,.84,ivory),(.84,1.07,ivory)):
            pipe((0,a,0),(0,b,0),.28 if a<-1 else .54,c,metal,14,.28 if b>1 else .54)
    export('SM_'+key+'Part')
assert len(set(files))==len(files)==20
(dst/'aid_parts.json').write_text(json.dumps({'meshes':files[12:]},indent=2)+'\n',encoding='utf8')
print('AID_MOTION_OK',len(files)-12)
