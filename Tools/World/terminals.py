"""Dress the four existing city stations. X outwards from the lintel, floor at Z=0.
Only the launch uses world axes. Its origin is at the deck centre, bow to the north.
The hull, cabin and single-car rail service keep separate pivots for departure."""
from pathlib import Path
import math, sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import box, beam, pipe, face, sign, export, X, Y, Z, Vector
from Cabin.launch import sections
from World.south_train import shuttle

tar='182529'; steel='728084'; cream='e8e4cf'; gold='e9b858'; tide='23615a'
rust='9a4830'; ice='cff7e2'; lamp='fff1bd'; wood='765f49'

def label(text,p,w,h,axis=Y,material='Enamel'):
    sign(text,p,w,h,cream,axis,Z,material,'DispatchHeavy')

def landing():
    # Reuse the coast hull sections. Tidal sheet at -136, top edge just below the planks.
    hull=sections((0,0,-148),-90,1480,502,216)
    for j,color in enumerate((tar,tide)):
        for i in range(13):
            k=(i+1)%13
            face([hull[j][k],hull[j][i],hull[j+1][i],hull[j+1][k]],color,'Enamel')
    head=hull[-1]
    for i,a in enumerate(head):
        b=head[(i+1)%13]
        # The coast grid winds clockwise when viewed from above.
        assert b.cross(a).z>0
        face([(0,0,-7.6),b,a],wood,'Wood')
        beam(a,b,13,16,tar,'Rubber')
        beam(a-Z*18,b-Z*18,6,7,gold)
        if min(a.x,b.x)>0 and max(a.y,b.y)>-200 and min(a.y,b.y)<200:continue
        for z in (37,82):pipe(a+Z*z,b+Z*z,3,cream)
        pipe(a,a+Z*82,4,steel)
    # Keep the centre aisle level with the gangway. Two mooring bitts, inboard seats.
    for s in (-1,1):
        for x in (-76,76):
            pipe((x,s*448,-9),(x,s*448,38),11,tar)
            pipe((x,s*448,37),(x,s*448,44),15,tar)
        for y in (325,394):
            box((-12,s*y,11),(125,24,38),steel)
            box((-12,s*y,35),(163,33,11),wood,'Wood')
        box((25,538*s,9),(148,65,32),cream)
        box((25,538*s,26),(156,69,6),gold)
    # Extend the pier shelter profile along both seating bays, clear of the centre ramp.
    for s in (-1,1):
        box((-10,330*s,245),(302,194,13),tide)
        box((-10,330*s,253),(310,199,5),cream)
        box((141,330*s,244),(6,195,14),gold)
        for x in (-136,108):
            pipe((x,411*s,-9),(x,411*s,243),5.2,tar)
            pipe((x,411*s,96),(x,411*s,175),5.6,cream)
            pipe((x,411*s,177),(x,356*s,240),4,tar)
        for j in range(4):
            box((-6,s*(267+39*j),257),(297,4,4),steel)
        for x in (-58,58):pipe((x,275*s,0),(x,275*s,245),4,steel)
        # Retroreflective bands interrupt the orange rescue ring on both sides.
        box((111,331*s,122),(6,146,67),tide)
        for j in range(20):
            a=math.pi*j/10;b=math.pi*(j+1)/10
            pipe((119,331*s+30*math.cos(a),123+30*math.sin(a)),
                 (119,331*s+30*math.cos(b),123+30*math.sin(b)),7,
                 'ec6334' if j%5 else cream,n=9)
        for y in (268,382):
            p=Vector((111,s*y,124))
            pipe(p,p+Vector((93,0,-154)),1.9,tar)
            pipe(p+Vector((93,0,-154)),p+Vector((93,0,-209)),14,tar,'Rubber')
    # Antenna and white riding light over the passenger cabin.
    pipe((-54,0,351),(-54,0,473),4,steel)
    pipe((-54,0,472),(-54,0,489),7,ice,'Glow')
    pipe((-54,-72,436),(-54,72,436),4,tar)
    export('SM_BayFerry')

def lane():
    # The yard shuttle uses the same return saloon as the ridge gates.
    for s in (-1,1):
        box((350,s*278,166),(222,59,210),tide)
        box((350,s*281,283),(218,69,38),steel)
        box((350,s*308,186),(207,8,127),tar)
        for x in (298,402):
            box((x,s*314,186),(98,5,115),'345460','Glass')
            box((x,s*317,221),(97,2,11),'839594')
            beam((x-35,s*319,132),(x+27,s*319,174),4,3,tar)
            box((x,s*315,93),(41,9,16),lamp if s<0 else 'e14635','Glow')
        box((350,s*312,115),(219,9,8),gold)
        box((350,s*295,55),(233,53,23),tar,'Rubber')
        box((350,s*322,60),(109,4,17),steel)
        for x in (230,470):
            box((x,s*264,183),(9,35,116),tar,'Glass')
            box((x,s*264,112),(11,47,9),gold)
        for x in (281,419):
            pipe((x-23,s*178,48),(x+23,s*178,48),46,tar,'Rubber',18)
            pipe((x-25,s*178,48),(x+25,s*178,48),26,steel,n=14)
    box((350,0,53),(147,511,36),tar)
    export('SM_YardLane')

def markers(hall,east,campus=False):
    name=('后院车道' if hall else '南线接驳') if east else ('主楼渡口' if hall else '货站栈桥')
    if campus:name='装卸站' if east else '校区西门'
    base=rust if east else tide
    # Face the natural walk-in, repeat on the actual boarding side. Leave headroom.
    for d in (-1,1):
        box((d*28,0,319),(4,444,70),base)
        label(name,(d*30.6,52*d,319),219,44,-Y*d,'Glow' if campus else 'Enamel')
        box((d*31,-153*d,319),(3,88,56),tar)
        label('B' if east else 'A',(d*33,-153*d,319),38,43,-Y*d,'Glow')
        for y in (-207,207):box((d*32,y,319),(3,6,52),ice,'Glow')
        # Waiting area and arrows. Leave the walking side clear.
        for x in (-126,-55,16):
            box((x,d*142,1.28),(50,6,.35),cream,'RoadPaint')
        box((42,d*104,1.35),(8,77,.44),gold,'RoadPaint')
        for row in (-476,-364,-252):
            beam((row,0,1.37),(row-38,53*d,1.37),1,12,cream,'RoadPaint')
        # Repeat the service name on the side posts as seen looking back or across.
        box((0,d*218,169),(79,9,111),tar)
        label('候车' if east or campus else '候船',(0,d*212,195),61,28,-X*d,'Glow')
        label('4 s' if east else '7 s',(0,d*212,149),48,23,-X*d,'Glow' if campus else 'Enamel')
        box((0,d*211,173),(65,2,3),gold)
    if campus:
        # Bay runs parallel to the wall. Both vehicles head for the cross street at
        # local -Y. Arrows on the street make it clear the ride is a side spur.
        wall=744 if east else 494
        for s in (-1,1):
            for y in range(-2040,880,186):
                box((350+s*130,y,1.6),(9,107,.55),cream,'RoadPaint')
            for y in (-1640,-970,-494):
                beam((350,y,1.7),(350+s*51,y+59,1.7),1,13,gold,'RoadPaint')
        # Vehicle destination is legible beyond the posts from the diagonal approaches.
        for y in (-697,697):
            box((wall, y, 181),(16,336,87),tar)
            label('回港接驳',(wall-9,y+32,187),183,38,Y,'Glow')
            box((wall-9,y,151),(3,281,3),gold,'Glow')
            box((wall-10,y-111,187),(3,65,5),ice,'Glow')
            for d in (-1,1):
                beam((wall-10,y-143,187),(wall-10,y-120,187+21*d),5,5,ice,'Glow')
        # Two-sided lightbox. Front posts have a different silhouette in darkness.
        for d in (-1,1):
            box((0,d*216,248),(74,11,41),tar)
            label('B' if east else 'A',(0,d*209,248),22,29,-X*d,'Glow')
            for x in (-34,34):
                box((x,d*211,180),(4,4,119),lamp,'Glow')
        for y in (-48,48):
            box((19,y,277),(26,79,7),steel)
            box((19,y,272),(21,74,4),lamp,'Glow')
        # Keep the car bridge separate from the moving vehicle.
        box((204,0,60),(44,184,8),steel)
        for d in (-1,1):
            box((205,d*88,64),(43,7,2),gold)
    if not east and not campus:
        # West Walk remains a two-way street. These light fittings stop at the chain.
        edge=510 if hall else 570
        for s in (-1,1):
            for k in (124,edge-74):
                pipe((k,156*s,0),(k,156*s,121),5,steel)
                pipe((k,156*s,92),(k,156*s,116),6,ice,'Glow')
            for z in (49,105):pipe((124,156*s,z),(edge-74,156*s,z),3,steel)
            box((edge-32,s*175,187),(13,14,167),tar)
        box((edge-32,0,253),(16,359,53),tar)
        label('西堤渡口',(edge-41,0,253),176,33,Y,'Glow')
        for s in (-1,1):
            box((edge-42,135*s,253),(3,44,6),gold,'Glow')
        # Pier tip is at -6270. Deck edge faces it at -6438.
        for i in range(13):
            x=6192+i*23-5100+edge
            z=-18+1.24*i
            box((x,0,z),(24,172,9),steel if i%3 else gold)
            if i%4==0:
                for d in (-1,1):pipe((x,82*d,z),(x,82*d,z+93),3,tar)
        for s in (-1,1):
            pipe((1092+edge,82*s,75),(1368+edge,82*s,90),4,gold)
        export('SM_HallDock' if hall else 'SM_TigerDock')
    else:
        if not campus:
            for s in (-1,1):
                for y in range(-1570,1000,195):
                    box((375+133*s,y,1.3),(9,190 if not hall else 107,1),steel if not hall else cream)
        # Short rail service shares the original undercarriage spacing.
        if not hall:
            for y in range(-1660,1100,65):
                box((375,y,1.2),(318,18,1.4),tar)
            for x in (242,508):box((x,-290,2.4),(11,2730,2),steel)
        n=3 if hall else 6
        for i in range(n):
            x=(90+37*i if hall else 85+23*i)
            h=(i+1)*(21.5 if hall else 104/6)
            box((x,0,h/2),(37 if hall else 23,184,h),steel,'Concrete')
            box((x-10,0,h),(6,184,2),gold)
        for s in (-1,1):
            for x,z in ((80,100),(196,160 if hall else 196)):
                pipe((x,97*s,0),(x,97*s,z),4,tar)
            pipe((80,97*s,100),(196,97*s,160 if hall else 196),5,gold)
        if campus:export('SM_DockPickup' if east else 'SM_SchoolPickup')
        else:export('SM_HallCourt' if hall else 'SM_TigerRail')

if '--campus' in sys.argv:
    for east in (False,True):markers(True,east,True)
else:
    landing()
    shuttle(city=True)
    lane()
    for hall in (False,True):
        for east in (False,True):markers(hall,east)
print('PIER_KIT_OK')
