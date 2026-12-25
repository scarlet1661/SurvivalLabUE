"""Build streets with the existing station and O03 pieces. Positions in UE cm."""
import sys,re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import *
from industrial import measured,track,residue,drain,wicket,service
from EastStreet.street import road,instance,places,frontage,counter,lintel
from quay_kit import lamp,solid,stripes,freight,guard

canvas='dfd6b3'; tide='2b6258'; oxide='ac502f'; slate='414e55'; chalk='ede4c9'; ochre='e3b552'
vaults=0
def chest(x,y,w=175,d=107,h=113,col=slate):
    global vaults
    vaults+=1
    collision((x,y,h*.5),(w,d,h),'Measured crate',4+vaults)
    measured(x,y,w,d,h,col,0,4+vaults)

def shed(x,y):
    instance('RepairRoom/SM_RepairShed',x,y,0)
    src=Path(__file__).resolve().parents[2]/'Source/SurvivalLab/FogRoomLayout.inl'
    rows=src.read_text('utf8').split('const FRoomBox Solids[]={')[1].split('};')[0]
    walls=re.findall(r'FVector\(([^)]+)\), FVector\(([^)]+)\), 0}',rows)
    assert len(walls)>=30
    for p,h in walls:
        a,b,z=map(float,p.split(','))
        collision((x+a,y+b,z),tuple(2*float(v) for v in h.split(',')),'Yard shed')

def screen(x,y,w,h=360,color='736f66',facing=0):
    size=(w,40,h) if not facing else (40,w,h)
    solid((x,y,h*.5),size,color,'Concrete','Yard screen')
    box((x,y,h),tuple(k+6 for k in size[:2])+(8,),'414949')
    for j in range(-int(w/234),int(w/234)+1):
        offset=j*113
        box((x+(0 if facing else offset),y+(offset if facing else 0),h*.5),
            (44,6,h) if facing else (6,44,h),'4b5050')

def yard(x0=-5100,x1=10100,y0=-3680,y1=3680,well=None):
    if well is None:
        road(x0-65,x1+65,y0-65,y1+65)
        if '--court' in sys.argv or '--wharf' in sys.argv or '--south' in sys.argv:
            box(((x0+x1)/2,0,-315),(x1-x0+130,y1-y0+130,590),'747365','Concrete')
        else:box((0,0,-51),(41000,35000,68),'747365','Concrete')
    else:
        # Neither a visible cap nor an invisible collision sheet crosses the stairwell.
        a,b,c,d=well
        assert x0<a<b<x1 and y0<c<d<y1
        for clip in [(x0-65,a,y0-65,y1+65),(a,b,y0-65,c),(a,b,d,y1+65),(b,x1+65,y0-65,y1+65)]:
            road(*clip)
        if '--court' in sys.argv or '--wharf' in sys.argv:box(((x0+x1)/2,0,-470),(x1-x0+130,y1-y0+130,68),'747365','Concrete')
        else:box((0,0,-470),(41000,35000,68),'747365','Concrete')
    for x in (x0,x1):
        if x==x0 and '--wharf' in sys.argv:
            quay=-2280 if well else -2360
            edges=[y0,quay-207,quay+207]+([] if well else [-320,320])+[y1]
            for lo,hi in zip(edges[::2],edges[1::2]):screen(x,(lo+hi)/2,hi-lo,369,facing=1)
        elif x==x0 and '--freight-pilot' in sys.argv:
            assert x0==-5100 and y1==-y0
            gap=300 if '--south' in sys.argv else 320
            for side in (-1,1):
                screen(x,side*(y1+gap)/2,y1-gap,369,facing=1)
        else:
            screen(x,(y1+y0)//2,y1-y0,369,facing=1)
    for y in (y0,y1):
        if '--court' in sys.argv and y==(y1 if well else y0):
            mid=6800 if well else 9400
            for lo,hi in ((x0,mid-260),(mid+260,x1)):screen((lo+hi)/2,y,hi-lo,366)
        elif '--wharf' in sys.argv and y==(y0 if well else y1):
            mid=-2240 if well else -4350
            for lo,hi in ((x0,mid-215),(mid+215,x1)):screen((lo+hi)/2,y,hi-lo,366)
        else:screen((x0+x1)//2,y,x1-x0,366)
    # Compact background blocks outside the player enclosure.
    for x in range(x0-260,x1+1400,1330):
        for s in (-1,1):
            if rng.random()<.34:continue
            instance('Field/SM_StreetRow',x,(y1 if s>0 else y0)+s*rng.randint(680,1890),s*90)
    for x in (x0-1130,x1+920):
        for y in range(y0,y1,1760):
            if '--freight-pilot' in sys.argv and x<x0 and abs(y)<900:continue
            instance('Field/SM_StreetRow',x,y,180 if x<0 else 0)

def lane(x0,x1,y,w,col):
    for s in (-1,1):
        box(((x0+x1)*.5,y+w*s,.21),(x1-x0,7,.2),col,'RoadPaint')
    for x in range(x0+135,x1-80,326):
        box((x,y,.22),(147,6,.24),canvas,'RoadPaint')
    for x in range(x0+270,x1-150,995):
        drain(x,y+w-54,8)
        residue(x+60,y+w-86,129)
        track((x-200,y-w/2,.17),(x+270,y-w/2+19,.17))

def ground_route(at,code,words,right,forward,tone,width,arrow=False):
    """Floor print read along the approach. Keep the arrow off the lettering."""
    p=Vector(at)
    assert forward.cross(right).dot(Z)>.999
    paint='RoadPaint'
    scale=width/200
    def ink(x,y,z,w,h,col):
        obox(p+scale*(right*x+forward*y)+Z*z,forward*(scale*h),right*(scale*w),Z*.14,col,paint)
    ink(0,0,0,200,103,'142324')
    ink(-69,0,.18,48,82,tone)
    ink(94,0,.18,3,82,tone)
    sign(code,p-right*(69*scale)+Z*.37,(37 if len(code)>1 else 24)*scale,56*scale,
         '122223',right,forward,paint,'BarlowCondensed-Bold')
    sign(words,p+right*(24*scale)+Z*.37,123*scale,61*scale,'fff2d6',right,forward,paint,'DispatchHeavy')
    if arrow:
        for s in (-1,1):
            beam(p+(right*(s*57)+forward*59)*scale,p+forward*(86*scale),.18,10*scale,'162726',paint)
            beam(p+(right*(s*56)+forward*59)*scale+Z*.22,p+forward*(86*scale)+Z*.22,.18,6*scale,tone,paint)

def exit_pad(x,y,k,caption,color):
    # The old layout keys survive in saved routes. Only the visible destination changes.
    display=caption.replace('QUAY','FERRY' if x==-4590 else 'PIER')
    lintel(y,display,color,x,display)
    for dx in (-201,211):
        box((x+dx,y,.6),(11,400,.2),color,'RoadPaint')
    return dict(id=k,p=[x,y,0],kind='exit',label=caption,yaw=0)

def pack(name,cache,gates,start):
    assert len(cache)==35 and len(gates)==2 and len(start)>=2
    nodes=[]
    for i,row in enumerate(cache):
        x,y,yaw,label=row[:4]
        floor=0 if len(row)==4 else row[4]
        for b in colliders:
            a,v,z=b['at']
            w,d,h=b['size']
            if abs(b['yaw'])==90:w,d=d,w
            if z+h/2>floor+1 and z-h/2<floor+96:
                assert abs(x-a)>w/2+51 or abs(y-v)>d/2+51,(i,b,row)
        assert all(math.dist((x,y),n['p'][:2])>152 for n in nodes)
        # The shared haul solver binds the wall by axis-aligned dimensions at load.
        yaw=0 if -90<=yaw<90 else 180
        collision((x,y,33+floor),(68,94,66),'Field case %02d'%i)
        nodes.append(dict(id=i,p=[x,y,floor],kind='cache',label=label,yaw=yaw))
        # Author the logical spawn and its blocker only. A permanent stencil
        # under a movable prop leaves a false search target after relocation.
    export('SM_'+name)
    data=dict(district=name,meshes=files,colliders=colliders,stations=[],nodes=nodes+gates,
        places=places,starts=[[x,y,96] for x,y in start])
    (dst/'layout.json').write_text(json.dumps(data,ensure_ascii=False),'utf8')
    print('STREET_OK',name,len(colliders),len(places))
