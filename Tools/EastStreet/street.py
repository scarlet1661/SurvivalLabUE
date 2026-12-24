"""Assemble the two East Yard connections in North Ridge centimetres."""
from field_mesh import *
from industrial import drain, residue, splash, track
from WatchCraft.assembly import prop
from Finish.market import clock_annex,finish_front,heading,viaduct_trim

ink='282f31'; zinc='6e7978'; ivory='e8dec0'; teal='285953'; orange='a9512e'
yellow='d1a152'; stone='918e82'; indigo='465865'
places=[]


def instance(model, x, y, angle):
    places.append(dict(mesh=model,at=[x,y,0],yaw=angle))


def frontage(x,y,angle):
    instance('Field/SM_StreetRow',x,y,angle)
    # Ground floor depth, offset toward the back wall. The awning projects
    # 51 cm beyond the shutters and should never block a passing capsule.
    axis=Vector((cos(math.radians(angle)),sin(math.radians(angle)),0))
    finish_front(x,y,axis)
    for offset,w,z,h in [(22,792,560,1120),(-393,62,278,60)]:
        p=Vector((x,y,z))+axis*offset
        collision(tuple(p),(w,881 if offset>0 else 730,h),'Shops',yaw=angle)


def road(x0,x1,y0,y1):
    collision(((x0+x1)/2,(y0+y1)/2,-19),(x1-x0,y1-y0,38),'Street bed')
    for a in range(x0,x1,400):
        for b in range(y0,y1,400):
            w=min(400,x1-a);d=min(400,y1-b)
            box((a+w/2,b+d/2,-14),(w,d,28),dye('676866',rng.uniform(.94,1.04)),'Asphalt')


def lintel(y,key,tint,x0=5390,reverse='02   /   EAST'):
    for s in [-1,1]:
        # Footings cover the exposed end cap of the old barrier.
        point=(x0,y+s*237,178)
        box(point,(79,32,356),ink)
        collision(point,(79,32,356),'Passage pier')
        for z in [55,91,125]:box((x0,point[1],z),(81,34,12),yellow)
    head=(x0,y,319)
    box(head,(54,462,74),tint)
    collision(head,(54,462,74),'Passage beam')
    for s in [-1,1]:
        heading(Vector((x0+28*s,y,319)),-Y*s,X*s,reverse if s>0 else key,tint)
        box((x0+23*s,y,357),(29,465,8),ink)
        box((x0+33*s,y,352),(10,192,4),'ffefd0','Glow')
    for x in range(x0-180,x0+160,50):
        box((x,y,.55),(31,350,.45),ivory,'RoadPaint')


def counter(x,y):
    # Reuse the depot's loading plinth. Supply display origin is on its top.
    box((x,y,43),(186,80,86),stone,'Concrete')
    box((x,y,87),(190,82,6),ink)
    box((x,y,90.5),(188,80,1),yellow)
    collision((x,y,45.5),(188,82,91),'Parcel counter')


def cut_through(freight):
    road(5600,7900,-1400,1400)
    frontage(6680,-105,0)
    for side,prefix,col in [(-1,'E1  /  MARKET',teal),(1,'E2  /  DOCKS',orange)]:
        lintel(side*920,prefix,col)
        for i in range(4):
            for k in (0,1):
                freight(5722+i*623,side*1445,[zinc,teal,indigo,orange][(i+side*k)%4],622,246,261,k)
        for i in range(6):
            x=5870+i*369
            box((x,side*1110,.26),(237,8,.29),ivory,'RoadPaint')
            box((x,side*683,.26),(367,7,.31),yellow,'RoadPaint')
            if i%2:drain(x,side*1220,6)
        track((5545,side*868,.18),(7760,side*900,.18))
        splash((5860,side*1114,.2),126)
        residue(7090,side*1080,102)
        sign('02',(5770,side*916,.45),132,85,ivory,-Y,X,'RoadPaint')
    freight(7590,259,indigo,373,282,241)
    # First measure the entry street independently. The shop must interrupt
    # sight between the two approaches while both passages reach the yard.
    for y in (-920,920,0):
        hits=[]
        for item in colliders:
            x0,y0,z0=item['at'];w,d,h=item['size']
            if z0+h*.5<25 or z0-h*.5>180:continue
            if abs(y0-y)<d*.5+48 and 4940-w*.5-48<x0<7920+w*.5+48:hits.append(item['name'])
        if y:assert not hits,(y,hits)
        else:assert 'Shops' in hits and 'Security rail' in hits,hits
    print('STREET_MEASURE gates=2 clearance=96cm shop_sight=closed return=02',flush=True)


def viaduct(guard):
    # Service crossing: two 1:2 flights, an open route below and a parapet
    # high enough for a crouched player, interrupted by two viewing bays.
    y=260
    z=306
    box((9600,y,z-12),(1420,246,24),zinc)
    collision((9600,y,z-12),(1420,246,24),'Bridge')
    for x in range(8890,10310,71):
        box((x+34,y,z+.1),(2,235,.2),ink)
    for direction,start in [(1,8278),(-1,10922)]:
        for j in range(18):
            x=start+direction*(j+.5)*34
            h=(j+1)*17
            box((x,y,h/2),(34,230,h),stone,'Concrete')
            collision((x,y,h/2),(34,230,h),'Footway step')
            box((x-13*direction,y,h+.25),(6,228,.5),yellow)
        for s in (-1,1):
            ry=y+s*116
            a=Vector((start,ry,13));b=a+Vector((direction*612,0,z))
            for h in (56,102):pipe(a+Z*h,b+Z*h,3,yellow if h>80 else zinc,n=8)
            for j in range(7):
                p=a.lerp(b,j/6)
                pipe(p-Z*12,p+Z*102,4,ink,n=7)
                collision(tuple(p+Z*46),(9,9,111),'Rail post')
            beam(a-Z*9,b-Z*9,22,11,ink)
        for s in (-1,1):
            x=start+direction*650
            box((x,y+s*95,146),(45,42,292),ink)
            collision((x,y+s*95,146),(45,42,292),'Bridge support')
            for h in (48,85,122):box((x,y+s*95,h),(48,45,16),yellow)
    for s in (-1,1):
        ry=y+s*114
        guard((8890,ry,z),(10310,ry,z),109)
        box((9600,ry,z-8),(1420,17,51),ink)
        for i,span in enumerate((360,280,360)):
            x=(9100,9600,10100)[i]
            box((x,ry,z+55),(span,13,108),teal if s<0 else orange)
            collision((x,ry,z+55),(span,14,110),'Bridge parapet')
            sign(('E1  /  02' if s<0 else 'E2  /  02') if i==0 else ('NORTH  RIDGE' if i==1 else '09'),
                 (x,ry+s*8,z+64),span*.77 if i<2 else 65,34,ivory,X*s,Z)
        for x in (9350,9850):collision((x,ry,z+54),(6,8,108),'Rail post')


def yard(freight,guard,lamp):
    road(7900,12300,-3100,3100)
    # An elbow at either end of the existing warehouses, closed on the tracks.
    for s in (-1,1):
        for x in range(8180,12300,560):
            for n in range(2):
                freight(x,3010*s,(teal,orange,zinc,indigo)[(x//560+s*n)%4],560,239,265,n)
        for px in (7930,12270):
            opening='--freight-pilot' in sys.argv
            y0=(320 if opening else -3040) if px>11000 else 1320
            if px>11000 and s<0 and not opening:continue
            cy=(y0+3040)/2*s
            box((px,cy,285),(56,3040-y0,570),zinc,'Concrete')
            collision((px,cy,285),(56,3040-y0,570),'Line retaining wall')
            for z in (63,260,519):box((px,cy,z),(67,3040-y0,15),ink)
            for i in range(y0,3030,310):
                box((px,i*s,285),(79,22,570),stone,'Concrete')
        for x in range(8150,12100,348):
            box((x,874*s,.25),(165,7,.25),ivory,'RoadPaint')
        for x in (8610,10260,11640):
            drain(x,1152*s,8)
            residue(x,1210*s,132)
        track((7970,933*s,.17),(11970,972*s,.17))
        for x in (8110,12070):lamp((x,1260*s,0),-s)
        # Alternate routes use the same color on the bridge, street and return.
        tint=teal if s<0 else orange
        for x in (8220,9910,11630):
            box((x,s*700,.36),(183,92,.42),tint,'RoadPaint')
            sign('E1' if s<0 else 'E2',(x,s*700,.8),57,42,ivory,-Y,X,'RoadPaint')
            for j in (-1,1):box((x-42,s*700+j*11,.85),(37,8,.3),ivory,'RoadPaint',j*38)
    # Retail row, broad clock square and staggered cargo court.
    for x in (8520,9430,10340):frontage(x,-2600,-90)
    frontage(11810,-2250,0)
    frontage(11810,2180,0)
    for x,col in [(9130,orange),(10435,teal)]:
        freight(x,-1330,col,391,252,229)
    freight(8550,1830,teal,575,261,250)
    freight(8950,2635,indigo,568,242,245)
    freight(11130,2350,zinc,387,277,268)
    freight(11040,1220,orange,466,241,206)
    for x,y,w,c in [(8480,-1750,226,teal),(11510,730,298,orange),(9350,805,260,stone),(10000,-555,316,zinc)]:
        box((x,y,62),(w,120,124),c,'Concrete')
        collision((x,y,62),(w,120,124),'Loading screen')
        box((x,y,113),(w+3,122,9),yellow)
    viaduct(guard)
    viaduct_trim(260,306)
    instance('RepairRoom/SM_RepairShed',9870,1790,0)
    # Reuse the same measured shed shell (no rack, bench or other stock).
    import re
    src=Path(__file__).resolve().parents[2]/'Source/SurvivalLab/FogRoomLayout.inl'
    counters=re.findall(r'StreetTable\(EPlace::\w+,(\d+),(-?\d+),-?1\)',src.with_name('FogStreetTables.inl').read_text('utf8'))
    assert len(counters)==3
    for x,y in counters:counter(int(x),int(y))
    rows=src.read_text('utf8').split('const FRoomBox Solids[]={')[1].split('};')[0]
    walls=0
    for p,h in re.findall(r'FVector\(([^)]+)\), FVector\(([^)]+)\), 0}',rows):
        x,y,z=map(float,p.split(','))
        collision((9870+x,1790+y,z),tuple(2*float(v) for v in h.split(',')),'South shed')
        walls+=1
    assert walls>=30
    instance('Field/SM_StreetClock',11015,-557,0)
    clock_annex(11015,-557)
    collision((11015,-562,900),(686,684,1800),'Clock house')


def street(freight,guard,lamp):
    starts=len(colliders)
    cut_through(freight)
    if '--measure-only' in sys.argv:return
    yard(freight,guard,lamp)
    if '--freight-pilot' in sys.argv:
        from World.span import crossing
        crossing()
    export('SM_EastStreet')
    if '--freight-pilot' in sys.argv:
        from World.span import shutter
        shutter()
        export('SM_FreightShutter')
        return  # Reuse the installed shop and clock models without reimporting.
    # A single origin-centred instance is shared by all the frontages.
    box((20,0,6),(800,884,15),ink,'Concrete')
    export('SM_StreetRow',[prop(dst,'Row',(900,850,1150),(-425,0,-5))])
    box((0,0,5),(644,644,14),ink,'Concrete')
    export('SM_StreetClock',[prop(dst,'Clock',(700,700,1900),(-350,0,-7))])
    rails=[b for b in colliders[:starts] if b['name']=='Security rail' and b['at'][0]>0]
    assert len(rails)==3
    (dst/'street.json').write_text(json.dumps(dict(placements=places,solids=rails+colliders[starts:]),indent=2),'utf8')
    print('STREET_EXPORT',len(places),len(colliders)-starts)
