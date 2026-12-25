"""Existing surveyed facades, folding shade cloth and enamel route markers.
All offsets are cm relative to one Row origin. Keep the existing shop/awning
collision and do not consume the RNG used to distribute the surrounding city.
"""
from field_mesh import *
from Finish.signals import bracket,letter,corner_fastener,arrow

rubber='252a29'
steel='697370'
lock='38413e'
oxide='943b20'
bone='e9dfbd'
milk='e8ddbd'
pine='24514b'
lead='313731'
ash='888877'

NAMES={
  "MARKET": "东街集市",
  "DOCKS": "南货场",
  "EAST": "东门返程",
  "DOCK": "装卸站",
  "FREIGHT": "货运站",
  "QUAY": "西堤渡口",
  "PIER": "货站栈桥",
  "FERRY": "主楼渡口",
  "RAIL": "南线接驳",
  "DISPATCH": "值班厅",
  "EXIT": "主楼前街",
  "COURT": "后院车道",
  "CORE": "核心区",
  "ARCHIVE": "档案走廊",
  "RETURN": "返回通道",
  "RELIEF": "临时救济点",
  "CLAIMS": "遗失物招领处",
  "FIRST AID": "临时救济点",
  "GRAIN": "远岬站",
  "MAIZE": "玉米货柜",
  "SCHOOL": "校区西门"
}

# Illustration cells are (train, port, headland, arcade), read from top left.
# A match to the shutter below does not add a new interaction.
SHOPS=[
    ('北线客运','NORTH LINE','1f585b','d1c49f',0),
    ('钟表修理','TIMEPIECE','754032','ccb283',3),
    ('山海照相','PHOTO STUDIO','314040','bcb099',2),
    ('东街五金','HARDWARE','87371d','be8756',1),
    ('成衣布行','LINEN HOUSE','495965','96938a',3),
    ('水运邮电','MAIL DEPOT','31503f','a4b09b',2),
    ('联运票务','TICKETS','56362d','c6aa79',0),
    ('北岭粮站','GRAIN OFFICE','675032','bd9b60',3),
    ('海员用品','MARINE SUPPLY','2f4953','9caeaa',1),
    ('机电维修','REPAIRS','50503b','b69471',1),
]


def placard(p,r,n,w,cell,frame=True,age=1.,stock='PassagePaper'):
    # Folded metal lip, backing and a slightly lifted worn corner. Bend
    # the paper without disturbing the neighbouring cell at lower mips.
    h=w*1.5
    if frame:
        bracket(p-n*1.8,r,n,w+5,h+5,lock,3.4)
        for side in [-1,1]:
            bracket(p+r*side*(w*.5+1.41),r,n,2,h+5,ash,1.67)
            bracket(p+Z*side*(h*.5+1.41),r,n,w+.9,2,ash,1.67)
    u0=.5*(cell%2)+.009
    v0=.5*(1-cell//2)+.006
    def make(u,v):
        lift=.38*math.sin(math.pi*v)*math.sin(math.pi*(u*.95+.1))
        lift+=max(0,(u-v)*4-2.96)*(.68 if frame else 1.77)
        return (p+r*w*(u-.5)+Z*h*(v-.5)+n*(lift+.37),
                (u0+.482*u,v0+.487*v),
                dye('fbeed4',age*(.75+.24*v-.034*math.cos(3*pi*u))))
    for i in range(4):
        for j in range(4):
            pts,uv,col=zip(*(make((x+i)*.25,(z+j)*.25) for x,z in ((0,0),(0,1),(1,1),(1,0))))
            face(pts,list(col),stock,list(uv))


def heading(p,r,n,key,tone):
    num,name=map(str.strip,key.split('/'))
    label=NAMES[name]
    if num=='B' and name=='FREIGHT':label='货运井'
    if num=='03' and name=='QUAY':label='钟楼街'
    # 462 x 74 cm header. Keep numeral, route colour and English legend.
    bracket(p+n*.27-r*165,r,n,98,65,'252d2c',1.45)
    letter(num,p+n*1.35-r*165,41 if len(num)==2 else 26,46,milk,r)
    bracket(p+n*.41-r*105,r,n,3,58,bone,1.)
    letter(label,p+n*.93+r*48+Z*8,len(label)*44.8,41,milk,r)
    legend='SOUTH SHUTTLE' if num=='B' and name=='RAIL' else name
    letter(legend,p+n*1.03+r*48-Z*21.6,len(legend)*6.25,10,'e7d6a9',r)
    for side in (-1,1):
        for dz in (-26,26):
            corner_fastener(p+r*side*219+Z*dz+n*1.75,n)
        base=p+r*196*side+n*11+Z*38
        bracket(base,r,n,5,4,lead,32)
        obox(base+n*16-Z*4,n*7,r*30,Z*7,lock)
        obox(base+n*16-Z*8,n*6,r*27,Z*1.5,'dfd7ad','Glow')


def shade(base,r,n,tone,accent,seed):
    # Surveyed shutter occupies [-350,226]. Back edge just above the old
    # canopy, narrow valance seated against its rolled outer seam.
    a=base-r*61+n*373+Z*348
    length=592
    rail=a+n*52-Z*49
    count=26
    step=length/count
    for i in range(count):
        idx=i-count//2
        x=idx*step
        p=rail+r*x
        q=a+r*x
        val=2.1*(.5+.5*sin(i*11.4+seed*.7))
        c=dye(accent if seed%3==1 and idx%2 or i in (1,24) else tone,
              1.22+math.sin(i*4.7)*.046)
        face([q,p,p+r*step,q+r*step],c,'Enamel')
        run=r*(step*.5)
        base_drop=21.4+val
        for k in (0,1):
            low=p+run*k-Z*(base_drop+(k==1)*3)
            end=p+run*(k+1)-Z*(base_drop+(k==0)*3)
            face([p+run*k,p+run*(k+1),end,low],dye(c,.95),'Enamel')
            face([low,end,end+Z*3.,low+Z*3.],dye(accent,.93),'Enamel')
        if idx%4==0:
            pipe(q,p,.91,ash,n=6)
    for s in (-1,1):
        x=r*length*.5*s
        face([a+x,rail+x,rail+x-n*48],tone,'Enamel')
        pipe(a+x,rail+x,2.8,lock,n=7)
        pipe(rail+x,rail+x-n*54,2.6,steel,n=7)
    pipe(rail-r*298,rail+r*298,2.44,ash,n=7)


def finish_front(x,y,axis):
    p=Vector((x,y,0))
    n=-axis
    r=Z.cross(axis)
    # Ensure the reader travelling east sees distinct stores. Other streets
    # keep their own numbers and don't acquire a second 'East Street'.
    choices={(6680,-105):0,(8520,-2600):3,(9430,-2600):1,
             (10340,-2600):2,(11810,-2250):5,(11810,2180):8}
    seed=choices.get((x,y),(round(x/916)*3+round(y/910)*2+7)%len(SHOPS))
    if abs(y)>3000 and seed==3:seed=7
    title,word,tone,accent,cell=SHOPS[seed]
    b=p+n*391+Z*386
    for side in (-1,1):bracket(b+r*282*side-n*16,r,n,18,71,lead,33)
    bracket(b,r,n,804,78,lead,15)
    bracket(b+n*8.1,r,n,801,72,tone,2.4)
    mid=b+n*9.3
    # Rolled sheet frame, two recessed fixing channels and mounting dogs.
    for s in (-1,1):
        bracket(mid+Z*36*s,r,n,802,3.5,steel,6)
        bracket(mid+r*392*s,r,n,7,70,ash,5)
        for dx in (-360,-163,163,360):
            corner_fastener(mid+Z*s*28+r*dx+n*1.45,n)
    offset=0 if seed%2==0 else -115
    letter(title,mid+r*offset+n*1.5,247,53,bone,r)
    bracket(mid+r*(offset+153)+n*.81,r,n,2.85,47,accent,1.1)
    letter(word,mid+r*(offset+259)+n*1.54,len(word)*12,21,milk,r)
    if offset==0:
        for i in (0,1):
            bracket(mid-r*262+Z*(i*12-5)+n*.82,r,n,134,4,accent,1.3)
    shade(p,r,n,tone,accent,seed)
    # Water downpipe follows the mortar joint (clear of the door recess).
    foot=p-r*413+n*377
    pipe(foot+Z*10,foot+Z*1096,4.9,steel,n=10)
    pipe(foot+Z*1096,foot+Z*1112-n*26,5.2,steel,n=9)
    pipe(foot+Z*10,foot+Z*6+n*14,5.4,steel,n=9)
    for z in (30,169,258,456,712,983,1092):
        pipe(foot+Z*z,foot+Z*(z+5),6.3,lock,n=9)
        bracket(foot+Z*z-n*6,r,n,17,4,ash,9)
    # Door number, fuse box, folded guard, service cable and framed print.
    post=p+r*406+n*373
    bracket(post+Z*221,r,n,41,32,tone,4)
    letter('%02d'%(3+abs(int(x//100))%83),post+Z*221+n*2.8,24,22,milk,r)
    placard(post+Z*141+n*4,r,n,49,cell)
    meter=post+Z*71+n*3
    bracket(meter,r,n,32,34,steel,9)
    bracket(meter+Z*4+n*5,r,n,21,13,lead,2.1)
    for k in (-1,0,1):
        bracket(meter+n*5-Z*10+r*8*k,r,n,4,3,bone if k!=0 else oxide,1.9)
    for side in (-1,1):
        v=post+r*22*side+n*4
        pipe(v+Z*2,v+Z*93,1.44,lock,n=7)
        pipe(v+Z*65,meter+r*12*side-Z*6,1.6,lock,n=6)
    # Cable brackets on piers, running parallel to the fascia, with spare
    # loop at the street drop. Cable profile changes even between equal bays.
    for sign in (-1,1):
        bracket(p+r*405*sign+n*388+Z*447,r,n,13,23,steel,44)
    for i in (0,1):
        cable(p-r*405+n*(407-i*8)+Z*(451+i*11),
              p+r*405+n*(407-i*8)+Z*(451+i*11),12+seed+.9*i,1.61-i*.46,lead)
    for z in (717,1019):
        # Small linen guard rails on selected upstairs rooms.
        if (z+seed)%3:continue
        left=p+n*389+r*((seed%3-1)*274)+Z*(z-215)
        for i in range(-2,3):
            q=left+r*i*41
            pipe(q-n*39,q,1.82,lead,n=6)
            pipe(q,q+Z*68,1.74,lead,n=6)
        for h in (12,67):
            pipe(left-r*84+Z*h,left+r*84+Z*h,2.28,steel,n=8)
    # The interior is behind an opaque shutter; no duplicate dark window
    # surface on the existing upper-floor survey.
    lockbar=p+n*363-r*61+Z*31
    bracket(lockbar,r,n,499,7,lock,4)
    for k in (-1,1):
        a=lockbar+r*201*k
        bracket(a+n*3,r,n,26,19,steel,3)
        bracket(a+n*5,r,n,16,7,lead,3)
        pipe(a-r*9+n*7,a+r*9+n*7,1.4,bone,n=6)

def viaduct_trim(y,z):
    # The bridge has 270 cm of vertical clearance at the narrowest brace.
    # No diagonal is carried down into the underpass or across the sight bays.
    for x in range(8930,10310,165):
        box((x,y,z-29),(9,222,9),steel)
        box((x,y,z-33),(13,211,3),lock)
    for s in (-1,1):
        n=Y*s
        r=X*s
        origin=Vector((9600,y,z))+n*120
        bracket(origin-Z*29,r,n,1419,13,lock,13)
        bracket(origin-Z*36,r,n,1419,3,ash,18)
        for dx in range(-683,700,108):
            tab=origin+r*dx-Z*21+n*7
            bracket(tab,r,n,16,24,steel,3.7)
            for dz in (-6,6):corner_fastener(tab+n*2+Z*dz,n)
        for i,(x,w) in enumerate([(9100,360),(9600,280),(10100,360)]):
            q=origin+X*(x-9600)+n*3
            for k in (-1,1):
                bracket(q+Z*56+r*(w/2-4)*k,r,n,7,109,'394944',7)
                bracket(q+Z*(55+51*k),r,n,w,5,ash,6)
            for k in (-1,1):
                for h in (17,95):corner_fastener(q+Z*h+r*(w/2-11)*k+n*2,n)
            low=q+Z*24+n*1.8
            if i==0:
                letter('东街集市' if s<0 else '南货场',low,92,19,milk,r)
                for k in (-1,1):bracket(low+r*k*102,r,n,75,2,ash,1.8)
            elif i==1:letter('北岭东街',low,96,19,milk,r)
            else:
                for k in (-1,1):bracket(q+Z*64+r*k*110,r,n,56,9,bone,2.3)
        pipe(origin-r*699-Z*24-n*22,origin+r*699-Z*24-n*22,5.6,'4b514f',n=9)
        for x in (8928,10272):
            foot=Vector((x,y+s*95,0))
            box(foot+Z*12,(51,47,17),ash)
            for k in (-1,1):
                corner_fastener(foot+r*17*k+n*24+Z*11,n)
            box(foot+Z*272,(57,46,17),steel)
            bracket(foot+Z*238+n*22,r,n,31,42,oxide,2)
            letter('09',foot+Z*238+n*24,19,23,bone,r)


def clock_annex(x,y):
    centre=Vector((x,y,0))
    for n in (-X,Y,-Y,X):
        r=-Z.cross(n)
        for a in (-1,1):
            f=centre+n*335+r*205*a
            bracket(f+Z*178-n*12,r,n,119,191,lock,31)
            bracket(f+Z*178+n*4,r,n,116,188,'a69978',2)
            placard(f+Z*178+n*8,r,n,110,(1 if a<0 else 3) if abs(n.x)>.5 else (2 if a<0 else 0))
            bracket(f+Z*276+n*3,r,n,126,6,steel,23)
            bracket(f+Z*79+n*3,r,n,124,7,steel,20)
        pole=centre+n*333+r*294
        pipe(pole+Z*116,pole+Z*1248,5.8,ash,n=9)
        for z in (118,232,448,659,838,1099,1245):
            pipe(pole+Z*z,pole+Z*(z+6),7.2,lock,n=10)
            bracket(pole+Z*(z+3)-n*14,r,n,12,5,steel,32)
        dome=centre+n*321+Z*1186
        bracket(dome,r,n,309,56,lock,20)
        bracket(dome+n*11,r,n,302,51,oxide,3)
        letter('钟楼',dome+n*14,89,39,bone,r)
        for side in (-1,1):
            bracket(dome+n*12+r*95*side,r,n,64,5,ash,3.3)
