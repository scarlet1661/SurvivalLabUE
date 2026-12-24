"""Walkable flats between a retired refuelling stop and a dry meander. UE cm.
Assemble existing district, vegetation and finished industrial modules at 1:1.
Run Blender --background --python Tools/District/reach.py -- Saved/District/Reach
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from halls import *
from industrial import splash,gravel
from watershed import tufts,evergreen
from mathutils import Matrix

root=Path(__file__).resolve().parents[2]
r=random.Random(170611)
lo,hi=-1250,16900
bottom,top=-3890,5920

collision(((lo+hi)/2,(bottom+top)/2,-47),(hi-lo+186,top-bottom+170,94),'Flats')
# Graded dirt with mottled high-water lines, shingle and faded tire prints.
def colour(x,y):
    if y<370 and y>-370 and x<5570:return linear('656359')
    if 2000<x<5050 and -1930<y<-270:return linear('766b5a')
    a=sin(y/313+x/1422)+.62*sin((x+y)/172)+.44*sin((y-x)/81)
    v=r.uniform(.946,1.05)+.065*a
    t=sin(x*.002+sin(y*.001))+.2*sin(y*.02)
    if x>9060:
        floor=y-(900*sin(x/1900)-995)
        # Pale coarse silt with darker lines on the outer bends.
        rock='dcbc8b' if t<.1 else 'd0a97f'
        if abs(floor)<637:rock='cab587'
        elif 700<abs(floor)<1010:rock='bb966c'
        return dye(rock,v)
    return dye(('a5946d' if t<.1 else '8a7d5e'),v)
nx,ny=101,55
rows=[[(Vector((lo+(hi-lo)*i/nx,bottom+(top-bottom)*j/ny,0)),None) for i in range(nx+1)] for j in range(ny+1)]
for j in range(ny+1):
    for i in range(nx+1):
        p=rows[j][i][0];rows[j][i]=(p,colour(p.x,p.y))
for j in range(ny):
    for i in range(nx):
        q=[rows[j][i],rows[j][i+1],rows[j+1][i+1],rows[j+1][i]]
        face([p for p,c in q],[c for p,c in q],'FlatsSilt',352)
for i in range(355):
    x,y=r.randrange(lo,hi),r.randrange(bottom,top)
    splash((x,y,.145),r.randint(27,264),'74674d' if x<9000 else '786247')
    if i%5==0:gravel(x,y,98,7)
    if abs(y)>380 and (x<1000 or x>15800 or y<0 or i%5==0):tufts(x,y,-2,r.randint(28,65),True)
for x in range(lo,5400,590):
    box((x+295,0,-9),(590,720,19),'716f67','Asphalt')
    for t in (-1,1):
        box((x+295,323*t,1.25),(579,9,.23),canvas,'RoadPaint')
        if x<4600:track((x,162*t,1.4),(x+590,162*t,1.4))
    box((x+312,0,1.28),(266,8,.18),ochre,'RoadPaint')
# A dark continuous toe behind the ridges closes the ends at oblique angles.
box((7710,1010,-148),(27240,18130,244),'75684d','Peak')
skirt=[]
for i in range(156):
    theta=i*2*math.pi/156
    u,v=cos(theta),sin(theta)
    height=545+75*sin(theta*9)+47*cos(theta*19)+61*sin(theta*13)
    skirt.append([Vector((7850+u*13830*t,1000+v*8650*t,z)) for t,z in [(.89,-92), (1,height),(1.1,0)]])
for j in range(len(skirt)):
    for k in (0,1):
        face([skirt[j-1][k],skirt[j-1][k+1],skirt[j][k+1],skirt[j][k]],'786649','Peak',460)
# One continuous bypass. There is no shortcut through the central cut.
trail=[(5540,0),(6210,-630),(6220,-1940),(6830,-2660),(8100,-2750),(9150,-2610),(9820,-1720),(9940,-596),(10590,-60),(15420,5)]
# Keep an irregular, faded shoulder on each rut. A common polyline and
# the same world-space silt UVs carry the tread pattern around the bend.
def wheel_marks(coords):
    spine=[]
    grain=random.Random(232061)
    for a,b in zip(coords,coords[1:]):
        p=Vector((*a,0)); q=Vector((*b,0))
        n=math.ceil((q-p).length/19)
        spine.extend(p.lerp(q,j/n) for j in range(n))
    spine.append(Vector((*coords[-1],0)))
    for s in (-1,1):
        previous=None
        for i,p in enumerate(spine):
            along=(spine[min(i+1,len(spine)-1)]-spine[max(i-1,0)]).normalized()
            side=Z.cross(along)
            at=p+side*(s*77+sin(i*.101)*2.44)+Z*.18
            strength=.5+.36*sin(i*.143+2*s)+grain.uniform(-.11,.11)
            half=9+grain.uniform(-1.4,1.8)+strength*2.3
            band=[]
            for j,v in enumerate((-1.5,-.65,0,.65,1.5)):
                pt=at+side*(v*half+grain.uniform(-1.7,1.7))
                c=colour(pt.x,pt.y)
                band.append((pt,dye(c,1.-strength*(.04,.44,.34,.48,.02)[j])))
            if previous:
                for a in range(4):
                    strip_points=[previous[a],band[a],band[a+1],previous[a+1]]
                    face([p for p,c in strip_points],[c for p,c in strip_points],'FlatsSilt',352)
            if strength>.31 and grain.random()>.16:
                for j in (-1,1):
                    start=at+side*j+Z*.055
                    end=start+side*j*half-along*4
                    u=along*grain.uniform(1.3,2.6)
                    marks=[start-u,end-u,end+u,start+u]
                    face(marks if j<0 else marks[::-1],dye(band[2][1],.67),'FlatsSilt',352)
            previous=band

wheel_marks(trail)

bank_sites=[]
def bank(a,b,h,out,barrier=True,*,outside=False):
    a,b=Vector((*a,0)),Vector((*b,0))
    d=b-a
    n=math.ceil(d.length/185)
    flat=Vector((*out,0))
    if barrier:collision(list((a+b)/2+flat*48+Z*300),(abs(d.x)+abs(flat.x)*96,abs(d.y)+abs(flat.y)*96,600),'Cut bank')
    last=None
    for i in range(n+1):
        p=a+d*(i/n)
        H=h*(.86+.15*sin(i*.38)+r.uniform(-.085,.09))
        profile=[(-14,-8),(32,H*.32),(75,H*.6),(129,H*.83),(253,H),(641,H*.88),(1444,H*.2)]
        curr=[p+flat*(dd+r.uniform(-9,9))+Z*z for dd,z in profile]
        if last:
            for k in range(len(curr)-1):
                for pts in [(last[k],curr[k],curr[k+1]),(last[k],curr[k+1],last[k+1])]:
                    normal=(pts[1]-pts[0]).cross(pts[2]-pts[0])
                    if normal.z<0:pts=tuple(reversed(pts))
                    face(pts,dye(['786745','77664e','938065','9b9069','887f5d','766c52'][k],r.uniform(.78,1.15)),'Concrete')
        if outside and last:
            bank_sites.append((i,last[4:7],curr[4:7]))
        if i%2==0:tufts(*curr[4],r.randint(59,105),True)
        if i%7==1:evergreen(curr[4]-Z*37,r.randint(620,1170),r.uniform(.19,.32),far=True)
        if i%3==1:tufts(*(p-flat*39),r.randint(39,87),True)
        last=curr

for a,b,normal,h in [((lo-55,bottom),(lo-55,top),(-1,0),415),((hi+55,bottom),(hi+55,top),(1,0),489),
                     ((lo-210,bottom-40),(hi+200,bottom-40),(0,-1),360),((lo-100,top+40),(hi+130,top+40),(0,1),410)]:
    bank(a,b,h,normal,outside=True)
bank((6930,-1710),(6930,top+314),646,(1,0))
bank((9020,-1710),(9020,top+314),688,(-1,0))
bank((6930,-1710),(9020,-1710),554,(0,1))
collision((7975,2105,334),(2090,7630,668),'High ground')
# A broken crest, washed shoulders and shadowed ravines around the existing valley.
# Keep the 284 old bearings as the large-scale envelope. The same three samples
# per bearing ensure the depot and neighbouring plots retain their seeded layout.
def relief(layer):
    poles=284
    n=poles*6
    extent=13000+layer*5800
    height=1960+layer*1940
    coarse=[r.uniform(-.065,.085) for _ in range(poles)]
    bedding=[(r.uniform(.87,1.07),r.uniform(.87,1.07)) for _ in range(poles)]
    strata=random.Random(93542+layer)
    ripples=[[strata.uniform(-1,1) for _ in range(k)] for k in (32,74,163,329,783,1499)]
    def noise(values,t):
        turn=(t%1)*len(values)
        i=math.floor(turn)
        f=turn-i
        return values[i]+(values[(i+1)%len(values)]-values[i])*f*f*(3-2*f)
    cap=[];tones=[]
    # Each spur starts high on the ridge and splits gradually towards the floor.
    sections=(0.,.215,.388,.544,.687,.79,.881,.947,1.)
    foot,high=[(linear(a),linear(b)) for a,b in (
        ('414937','6b704e'),('47534d','888577'),('596869','a1a094'))][layer]
    for j in range(n):
        turn=j/n
        a=2*pi*turn
        row=[];colors=[]
        range_height=.87+.176*sin(7*a+layer)+.084*sin(20*a)
        # Bend the entire contour with elevation. The far rim stays locked.
        # An offset in texture alone would leave vertical bands under low sun.
        bend=.082*sin(4*a+layer*1.27)+.025*cos(10*a-.7*layer)
        scar=.037*sin(a*5+layer*1.78)
        for f in sections:
            t=turn+(.0032*sin(11*a+layer)+.0013*sin(23*a))*(1-f)
            fold=abs(noise(ripples[0],t))
            channel=abs(noise(ripples[1],t+.0011*sin(151*a+f)))
            spur=.65-fold+.33*(.4-channel)
            scale=1-f
            chips=(.043*noise(ripples[2],t)+.019*noise(ripples[3],t)
                   +.011*noise(ripples[4],t)+.006*noise(ripples[5],t))
            # Narrow cuts at the crown spread into a talus apron below.
            shoulder=.034*noise(ripples[2],turn+.011*scale)*sin(f*pi)
            # A narrow broken rim spreads into broader, softer folds below.
            z=height*(range_height+.6*noise(coarse,turn)*f**3+shoulder+
                      (.054+.136*f*f)*spur+chips*f*f-.094*channel)
            z=-140+(z+140)*f*(1-.41*scale)
            theta=a+bend*scale+scar*f*scale*3.4
            rho=sin(f*pi)*(.012*spur+.024*sin(8*a+f*3+layer))
            radius=(extent+600*sin(12*theta))*(.82+.18*f-rho-.015*chips*f)
            row.append(Vector((7700+cos(theta)*(radius+4500),905+sin(theta)*radius,z)))
            tint=bedding[j//6]
            v=max(0,min(1,.47*f+.42*spur+.165-.18*channel+.12*sin(42*a+f*11)))
            gain=(.78+.22*f)*(.48+.52*(tint[0]*scale+tint[1]*f))
            colors.append(tuple((l+(h-l)*v)*gain for l,h in zip(foot,high)))
        assert all(b.z>a.z for a,b in zip(row,row[1:]))
        assert all(not (lo-1000<=p.x<=hi+1000 and bottom-1000<=p.y<=top+1000) for p in row)
        cap.append(row);tones.append(colors)
    # Continue the UV across the closing edge, rather than streaking it over the last column.
    repeats=round(2*pi*extent/2250)
    for j in range(n):
        for k in range(len(sections)-1):
            for ix in (((j-1,k),(j-1,k+1),(j,k)),((j-1,k+1),(j,k+1),(j,k))):
                pts=[cap[q][w] for q,w in ix]
                assert (pts[1]-pts[0]).cross(pts[2]-pts[0]).z>0
                face(pts,[tones[q][w] for q,w in ix],'Peak',
                     [(q*repeats/n+.14*sections[w],cap[q][w].z/1720+q*2/n) for q,w in ix])
for layer in range(3):relief(layer)
# Retired refuelling stop. The full-scale tank is an independently placeable UE mesh.
solid((3510,-2650,16),(1204,1174,32),'808079','Concrete','Tank bed')
# Real footprint of the finished 11.28 x 10.63 m tank, circumscribed by a 16-sided curb.
for i in range(16):
    ang=i*22.5
    collision((3510+495*cos(math.radians(ang)),-2650+495*sin(math.radians(ang)),341),(42,211,624),'Tank rim',yaw=ang)
hall_roof(2130,4860,-1730,-663,486)
for x in (2180,3470,4800):
    for y in (-1650,-740):
        solid((x,y,244),(40,40,488),tide,'Enamel','Canopy')
        box((x,y,52),(55,55,106),ochre)
        box((x,y,124),(42,42,14),canvas)
        strip(x+(-90 if x==4800 else 90),y,458)
for y in (-1718,-670):
    box((3495,y,504),(2755,35,86),oxide)
    box((3495,y,474),(2758,36,9),canvas)
    face_dir=1 if y>-1200 else -1
    decor.enamel(Vector((3510,y+18*face_dir,508)),Y*face_dir,'旧油站','FUEL',497,81,slate,'17',False)
placard(2102,-1190,508,'17  /  FUEL',oxide,1,622)
for x in (2560,4200):
    for y in (-1530,-870):
        guard((x-162,y,0),(x+162,y,0),84)
        collision((x,y,43),(337,13,86),'Pump guard')
    collision((x,-1200,91),(290,146,182),'Transfer pump')
    for j in range(4):box((x+320+j*41,-1190,.55),(14,352,.3),canvas,'RoadPaint',26)
    drain(x+21,-634)
for x in (1660,5140):lamp((x,-413,0))
for x in (6650,9350):lamp((x,-2280,0))
for x,y in ((6040,-1300),(10260,-951)):
    lamp((x+228,y,0))
    # Look back for the route to the station, forward to the dry river.
    p=Vector((x+228,y,241))
    decor.enamel(p-X*7,-X,'干河床','RIVER BED',301,87,oxide,'B',False)
    decor.enamel(p+X*7,X,'旧油站','OLD STATION',301,87,tide,'A',False)
    for s in (-1,1):
        box(p+Y*s*113,(22,9,68),trim)
        beam(p+Y*8*s-Z*73,p+Y*s*118-Z*18,7,7,trim)
for x in range(9930,16400,235):
    for j in range(2):
        y=-1430+j*1124+420*sin(x/1550+j*3)
        splash((x,y,.48),r.uniform(139,411),'baa183')
        gravel(x,y,153,12)
        tufts(x+91,y,-2,r.randint(31,57),True)
# Gravel bars alternate with open shingle. Maintain the graded approaches.
for j in range(45):
    x=9280+j*166
    water=900*sin(x/1900)-995
    for s in (-1,1):
        y=water+s*(510+104*sin(x/245)+77*cos(x/161))
        for k in range(6):
            xx=x+r.uniform(-157,157)
            yy=y+r.uniform(-127,127)
            splash((xx,yy,.54+r.random()*.17),r.uniform(57,115),r.choice(['e3d49b','ac8d67','96765b']))
            if k%2==0:
                gravel(xx,yy,111,9)
                tufts(xx,yy,-1,r.uniform(34,95),True,2)
    for n in range(8):
        splash((x+r.uniform(-86,86),water+r.uniform(-456,456),.22+r.random()*.17),r.uniform(30,126),r.choice(['c5aa84','efe0c0','a49169']))
# Surveyed white corners and a legible stencil at the point of entry. One grid definition drives the game and marking layout.
pitch=1600
for origin,letter in [(1200,'A'),(10800,'B')]:
    for j in range(4):
        for i in range(4):
            x=origin+pitch*i;y=500+pitch*j
            for s in (-1,1):
                box((x+52*s,y,.4),(102,12,.51),'fff4d2','RoadPaint')
                box((x,y+52*s,.4),(12,102,.51),'fff4d2','RoadPaint')
            box((x,y,.42),(17,17,.45),ochre,'RoadPaint')
            if j<3 and i<3:
                sign(letter+str(1+3*j+i),(x+193,y+218,1.25),186,96,'fff4d2',Y,X,'RoadPaint')
                for a in range(1,8):
                    for u,v in ((a*200,0),(0,a*200)):
                        box((x+u,y+v,.27),(28,16,.58),'f3bf65','RoadPaint')
                for a in range(11):
                    side=r.choice((-1,1))
                    tufts(x+r.uniform(80,1520),y+800+side*r.uniform(650,780),-4,r.uniform(21,53),True,2)
# Existing canopy drainage, service bus, steel panels and protective rub strips.
# All footings rest within the six original posts. Leave the lane and pump gaps free.
for side in (-1,1):
    y=-1194+524*side
    for z,c in ((462,trim),(534,canvas),(547,trim)):
        box((3495,y,z),(2758,42,6),c)
    for k in range(24):
        x=2162+117*k
        if abs(x-3510)>272:
            box((x,y+side*18,506),(3.7,2.3,65),trim)
            for z in (476,531):
                a=Vector((x,y+side*18,z))
                pipe(a,a+Y*side*3.7,2,slate,n=6)
    for x in (2480,4500):
        for k,c in enumerate((ochre,canvas,ochre)):
            beam((x+k*52,y+21*side,484),(x+k*52+25,y+21*side,527),29,4,c)
for x in (2130,4860):
    box((x,-1194,510),(48,1079,76),oxide)
    for z in (467,547):box((x,-1194,z),(61,1080,7),slate)
    if x==4860:decor.enamel(Vector((x+24,-1194,510)),X,'燃料站','FUEL',441,73,slate,'17',False)
for x in (2180,3470,4800):
    for y in (-1650,-740):
        s=-1 if y==-1650 else 1
        p=Vector((x,y,0))
        box(p+Z*6,(66,66,12),slate)
        box(p+Z*446,(59,58,22),slate)
        for z in (44,82,141):
            box(p+Z*z,(57,57,19),trim)
        for v in (-1,1):
            a=p+Z*362
            if 2130<x+v*102<4860:
                beam(a,a+X*(v*102)+Z*126,10,13,slate)
            for u in (-1,1):
                foot=p+X*(27*v)+Y*(27*u)
                pipe(foot+Z*11,foot+Z*16,3,trim,n=6)
        pipe(p+Y*(24*s)+Z*34,p+Y*(24*s)+Z*466,5.6,slate,n=9)
        for z in (56,177,339,437):box(p+Y*22*s+Z*z,(22,19,6),trim)
        if x==3470:
            box(p+Z*202+Y*(28*s),(37,26,57),oxide)
            box(p+Z*212+Y*(42*s),(16,4,21),canvas)
            box(p+Z*212+Y*(45*s),(13,4,5),oxide)
for y in (-1490,-887):
    decor.ceiling_race(2160,4830,y,441,41)
for x in (2560,4200):
    # Smooth painted edging under the existing pressure skid.
    box((x,-1200,.54),(355,263,.72),'827c6d','Concrete')
    for u in (-1,1):
        box((x+166*u,-1200,1.19),(11,258,.5),ochre,'RoadPaint')
        for v in (-1,1):
            q=Vector((x+162*u,-1200+330*v,84))
            pipe(q-X*14,q+X*14,4.6,slate)
            box(q-Z*72,(14,14,22),oxide)
    for v in (-1,1):
        q=Vector((x,-1200+330*v,65))
        box(q,(96,9,37),slate)
        decor.letter('17  /  '+('01' if x==2560 else '02'),q+Y*v*5,82,21,canvas,X*v)
for x in (1660,5140):decor.fixture((x,-413,0),1)
for x in (6650,9350):decor.fixture((x,-2280,0),1)
for x,y in ((6268,-1300),(10488,-951)):decor.fixture((x,y,0),1)
# Surveyor's nails and painted L-marks at the 32 actual hard points.
for origin in (1200,10800):
    for j in range(4):
        for i in range(4):
            p=Vector((origin+1600*i,500+1600*j,0))
            pipe(p+Z*.52,p+Z*1.57,11,trim,n=10)
            pipe(p+Z*1.57,p+Z*1.92,7,ochre,n=8)
            for d in (X,Y):beam(p+Z*2-d*4,p+Z*2+d*4,.22,1.46,trim)
# Irregular groups behind the cut, rooted in its actual outer shoulder.
# Keep existing trees, gameplay bounds and all other random streams intact.
grove=random.Random(95792)
roots=[]
for i,left,right in bank_sites:
    t=left[0].x*.0007+left[0].y*.00034
    shelter=.32+.33*sin(i*.45+t)+.23*sin(i*.89+t*2.1)
    if grove.random()>shelter:continue
    for k in range(1+int(grove.random()<shelter*.82)):
        u,v=grove.uniform(.1,.9),grove.uniform(.51,.96) if k==0 else grove.uniform(.12,.52)
        # Barycentric sample using the same diagonal as bank().
        rootpoint=left[k]*(1-max(u,v))+right[k+1]*min(u,v)
        rootpoint+=(right[k] if u>v else left[k+1])*abs(u-v)
        if any((q-rootpoint).to_2d().length<208 for q in roots):continue
        assert not (lo-380<=rootpoint.x<=hi+380 and bottom-380<=rootpoint.y<=top+380)
        h=grove.uniform(296,728) if k==0 else grove.uniform(734,1240)
        evergreen(rootpoint-Z*17,h,grove.uniform(.133,.256),far=True,r=grove)
        roots.append(rootpoint)
print('GROVE_HINTERLAND',len(roots))
export('SM_Reaches')
if '--landscape' not in sys.argv:
    # Read the retained refined mesh directly, with no new reduction or texture bake.
    source=root/'Saved/Finish/P08-Pump.blend'
    with bpy.data.libraries.load(str(source),link=False) as (available,data):
        assert 'WatchPump' in available.objects
        data.objects=['WatchPump']
    pump,=data.objects
    sc.collection.objects.link(pump)
    assert len(pump.data.polygons)==89970 and len(pump.data.uv_layers)==1
    pump.data.uv_layers.active.name='Surface'
    pump.data.materials[0].name='WatchPump'
    bpy.context.view_layer.update()
    world=pump.matrix_world.copy()
    bounds=[world@Vector(v) for v in pump.bound_box]
    lo3=np.min(np.array(bounds),axis=0)
    hi3=np.max(np.array(bounds),axis=0)
    assert np.allclose(hi3-lo3,[2.45,1.11,1.3],atol=.001),(lo3,hi3)
    foot=Vector(((lo3[0]+hi3[0])*.5,(lo3[1]+hi3[1])*.5,lo3[2]))
    pump.parent=None
    pump.matrix_world=Matrix.Identity(4)
    pump.data.transform(Matrix.Translation((0,0,52))@Matrix.Scale(100,4)@Matrix.Translation(-foot)@world)
    pump.data.update()
    assert abs(min(v.co.z for v in pump.data.vertices)-52)<.1
    box((0,0,24),(290,146,48),'807b70','Concrete')
    box((0,0,50),(275,138,4),trim)
    export('SM_ReachPump',[pump])

def triple(x):return 'FVector('+','.join('%.4f'%q for q in x)+')'
lines=['// Generated by Tools/District/reach.py. UE centimetres, half extents.']
for c in colliders:
    assert min(c['size'])>0,c
    lines.append('    {'+triple(c['at'])+', '+triple([q*.5 for q in c['size']])+', %.1ff}, // '%c['yaw']+c['name'])
(dst/'FogReachLayout.inl').write_text('\n'.join(lines)+'\n',encoding='utf8')
print('REACH_LAYOUT_OK',len(colliders),'18 plots')
