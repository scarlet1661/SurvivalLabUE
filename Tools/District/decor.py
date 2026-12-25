"""Fits the original municipal interior modules at player height."""
from field_mesh import *
from trim import enamel,fixture,wires,paper,bracket,letter,corner_fastener,arrow
from trim import lead,tide,rust,coal,bone,metal,cream,ochre

slate='45545c'
celadon='618b7d'
felt='37443e'

def art(p,n,cell,w=78,framed=True):
    paper(p,-Z.cross(n),n,w,cell,framed,.93,'CivicPrint')


def index_board(p,n,title,code,cells,accent=tide):
    """Notice window. Recess sits against the interior masonry at p."""
    r=-Z.cross(n)
    bracket(p+n*1.6,r,n,322,163,lead,5)
    b=p+n*4.6
    bracket(b,r,n,313,154,felt,2.4)
    b+=n*2
    bracket(b+Z*59,r,n,315,34,accent,2.7)
    letter(title,b+Z*59+n*2.2-r*73,21*len(title),21,cream,r)
    letter(code,b+Z*59+n*2.2+r*84,len(code)*8.2,13,bone,r)
    for side in (-1,1):
        bracket(b+r*side*160,r,n,4.5,162,metal,4.3)
        bracket(b+Z*side*79.5,r,n,320,4.5,metal,4.3)
        corner_fastener(b+r*side*143+n*1.65+Z*59,n)
    for slot,cell in enumerate(cells):
        a=b+r*(slot*73.5-110)-Z*16
        if cell>=0:art(a,n,cell,66,False)
        else:
            bracket(a,r,n,66,98,'95866a',1.4)
            for j in range(3 if cell==-1 else 4):
                q=a+r*(14 if j%2 else -14)+Z*(21 if j<2 else -20)+n*(1.1+j*.12)
                bracket(q,r,n,26,37,cream,.54)
                bracket(q+n*.48+Z*12,r,n,22,4.5,rust if j==1 else slate,.34)
                for k in range(4):
                    bracket(q+n*.45+Z*(5-k*4),r,n,20-(k*j+slot)%7,.82,metal,.28)
                pipe(q+Z*16+n*.2,q+Z*16+n*1.6,.97,ochre,n=6)
        for u in (-23,23):
            screw=a+r*u+Z*45
            pipe(screw+n*.82,screw+n*2.3,1.25,metal,n=6)


def duct(p,n,w=92,h=41):
    r=-Z.cross(n)
    bracket(p+n*1.7,r,n,w,h,metal,4.)
    bracket(p+n*4,r,n,w-6,h-6,coal,2.)
    for i in range(-int((h-7)/8),int((h-7)/8)+1):
        bracket(p+n*5.5+Z*i*4,r,n,w-8,1.86,'81877d',2.7)
    for k in (-1,1):bracket(p+n*7+r*k*(w*.21),r,n,2,h-6,lead,1.84)


def ceiling_race(a,b,y,z=343,width=42,signal=False):
    # The runners and folded lips are tied into the slab on paired rods.
    mid=(a+b)*.5
    for s in (-1,1):
        box((mid,y+s*width*.5,z),(b-a,3,11),metal)
        box((mid,y+s*(width*.5-3),z+5.4),(b-a,8,1.87),lead)
    for x in range(int(a)+14,int(b),51):
        box((x,y,z-4),(5,width,2.3),metal)
    for x in range(int(a)+41,int(b),408):
        box((x,y,z-8),(6,width+17,5),lead)
        for s in (-1,1):
            q=Vector((x,y+s*(width*.5+4),z))
            pipe(q-Z*12,q+Z*50,.93,lead,n=6)
            pipe(q-Z*14,q-Z*10,2.1,metal,n=6)
    for k,colour in enumerate((coal,rust if signal else metal,lead,'514e42')):
        base=Vector((a,y+(k-1.5)*width*.19,z+1))
        pipe(base,base+X*(b-a),width*.083,colour,n=7)
    for x in (a+31,b-31):
        box((x,y,z+19),(44,width-2,43),metal)


def diffuser(x,y,z,w):
    # The existing steel body and glass are retained. Two separate lamps
    # sit either side of the ballast. The spring clips wrap the edge.
    for s in (-1,1):
        box((x,y+s*14,z-5),(w+4,2,8),lead)
        box((x,y+s*11,z-8),(w,2.1,3),metal)
    box((x,y,z-8),(w,4,3),metal)
    for i in (-1,1):box((x+i*(w*.5-4),y,z-9),(3.3,29,3.6),metal)


def rack(x,y,angle):
    # Verified from RepairRoom/fixtures.py. Use only the 146–184 cm
    # shelf and the 14–46 cm clear area. Preserve the front hand paths.
    theta=math.radians(angle)
    n=X*cos(theta)+Y*sin(theta)
    r=-Z.cross(n)
    base=Vector((x,y,0))
    ix=abs(int(x*7+y*9+angle))%13
    for t in range(2):
        if (ix+t*4)%6==0:continue
        p=base+Z*(146 if t==0 else 14)
        for k in range(3):
            if (ix+3*k+2*t)%7==0:continue
            point=p+r*(k-1)*35.7
            if (t==0 and ix%3==1 and k!=1):
                for j in range(4):
                    if j==3 and k==0:break
                    ink=('765439','2c4847','55554c','444044')[(ix+k+j)%4]
                    h=30+(.9*j%3)
                    q=point+r*(j*7.56-11.41)+Z*h*.5
                    bracket(q,r,n,7.21,h,ink,26)
                    bracket(q+n*13.48+Z*4,r,n,5.5,15,cream,.92)
                    bracket(q+n*14.08+Z*9,r,n,5,2,rust,.43)
                    pipe(q+n*13-Z*8,q+n*13.8-Z*8,1.64,coal,n=6)
                continue
            h=19+(ix+k)%7
            d=31+(ix+t+k)%6
            ink=('987f5b','7e7457','6f6355','52645e','80634c')[(ix+k*3+t)%5]
            q=point+Z*h*.5
            bracket(q,r,n,31,h,ink,d)
            bracket(q+Z*(h*.5-1.4),r,n,32,4,dye(ink,1.21),d+2)
            label=q+n*(d*.5+.48)-Z*1
            bracket(label,r,n,19,9,cream,.92)
            bracket(label+n*.64+Z*2.31,r,n,17,2.1,tide if ix%2 else rust,.51)
            bracket(label+n*.74-Z*1,r,n,9,1,lead,.47)
    if ix%2:
        tag=base+Z*142.4+n*24
        bracket(tag,r,n,34,7.35,tide,1.1)
        letter('R  %02d'%(ix+1),tag+n*.79,21,5,bone,r)


def worktop(x,y,angle):
    # 76x180 cm tabletop at 90 cm, outside of the built-in vice and hooks.
    theta=math.radians(angle)
    n=X*cos(theta)+Y*sin(theta)
    r=-Z.cross(n)
    p=Vector((x,y,90))
    key=abs(int(x*.051+y*.091))%11
    for i in range(2):
        if (key+i)%5==0:continue
        q=p+r*(i*64-34)+n*(5-6*i)
        for j in range(1+(key*i)%3):
            c=q+Z*(j*2.23)
            f=math.radians((key*3+j*7)%19-9)
            u=n*cos(f)+r*sin(f);v=r*cos(f)-n*sin(f)
            obox(c+Z*.36,u*35,v*26,Z*.74,lead)
            obox(c+Z*1.3,u*33,v*24,Z*1.4,cream)
            obox(c+Z*2.11,u*35,v*26,Z*.31,'936d42' if j%2==0 else tide)
            obox(c+Z*2.37-u*7,u*8,v*17,Z*.21,cream)
            obox(c+Z*2.54-u*7,u*4,v*11,Z*.13,rust)
        a=q+Z*1.14+r*19
        pipe(a+n*7,a-n*9,1.03,coal,n=8)
        pipe(a+n*7,a+n*10,.98,bone,n=8,r2=.18)
    for k in range(key%4):
        foot=p-r*64-Z*70.6+r*k*39
        obox(foot+Z*14,n*43,r*34,Z*28,metal)
        obox(foot+Z*27,n*46,r*36,Z*4,lead)
        bracket(foot+n*22+Z*14,r,n,19,10,bone,1.5)


PLACARDS={
    'LAB': '实验室',
    'LABORATORY':'实验室入口',
    'EXIT':'值班厅',
    'ARCHIVE':'档案走廊',
    'RETURN':'返回通道',
    'CORE':'核心区',
    'FREIGHT':'货运井',
    'ACCESS':'门禁台',
    'FUEL':'燃料站'
}


def panel(x,y,z,label,colour,view,span):
    parts=label.replace('/',' ').split()
    box((x,y,z),(9,span,64),colour)
    if len(parts)==2 and parts[1] in PLACARDS:
        code,place=parts
        n=-X*view
        enamel(Vector((x,y,z))+n*4.52,n,PLACARDS[place],'MAIN HALL' if place=='EXIT' else place,span,64,colour,code,False)
    else:sign(label,(x-view*5,y,z),span*.9,31,cream,Y*view,Z)
    box((x-view*5,y,z+31),(8,span,4),lead)

def pier(base,n,h=353):
    r=-Z.cross(n)
    p=base+Z*(h*.5)
    bracket(p,r,n,17,h,slate,17)
    bracket(p+n*9,r,n,8,h,metal,3)
    for z in (9,116,h-12):
        bracket(base+n*2+Z*z,r,n,22,17,lead,22)
        for k in (-1,1):corner_fastener(base+Z*z+r*k*6+n*13,n)
    for z in (74,93):bracket(base+Z*z+n*1,r,n,18,10,ochre,18)


def floorsign(p,n,upper):
    r=-Z.cross(n)
    bracket(p+n*1.55,r,n,98,97,lead,5)
    bracket(p+n*4.87,r,n,92,91,slate if upper else tide,2.1)
    letter('1F' if upper else 'B1',p+n*6.4+Z*10,61,46,cream,r)
    letter('值班厅' if upper else '实验室',p+n*6.41-Z*26,47,14,cream,r)
    for k in (-1,1):
        corner_fastener(p+n*5.99+r*k*40+Z*39,n)


def public_hall():
    # Entrance: deep steel fascia, rainwater gutter and end returns.
    for s in (-1,1):
        p=Vector((-767,505*s,0))
        for z,h,c in ((47,90,lead),(121,22,tide),(369,26,metal)):
            box(p+Z*z,(47,47,h),c)
        for j in range(4):
            box(p+Z*(63+j*32)-X*24.2,(1.9,40,7),ochre if j%2 else lead)
        for z in (351,374):
            box((-615,529*s,z),(487,12,12),lead)
        beam(p+Z*306,p+Z*379+Y*(-s*86),11,9,metal)
        # Rain chain fixed to the roof bracket and pier.
        pipe(p-X*29+Y*s*14+Z*12,p-X*29+Y*s*14+Z*393,6,metal,n=10)
        pipe(p-X*29+Y*s*14+Z*393,Vector((-858,519*s,406)),6,metal,n=10)
        for z in (42,228,348):
            box(p+Z*z-X*26+Y*s*14,(24,18,5),lead)
    for i in range(11):
        box((-611,-490+i*98,381),(487,8,11),metal)
    box((-860,0,386),(23,1101,66),lead)
    enamel(Vector((-872,0,387)),-X,'主楼值班厅','MAIN HALL',672,98,tide,'01')
    for s in (-1,1):
        for z in (367,407):box((-875,439*s,z),(6,158,4),metal)
        for k in range(4):box((-876,(386+k*34)*s,387),(4,12,27),ochre)
    # Clipped paper, mail cubbies and directory. Keep the sides of the
    # service bell and the two wide passages accessible at floor level.
    for s in (-1,1):
        n=-Y*s
        front=tide if s<0 else slate
        decor='值班室' if s<0 else '档案室'
        num='01' if s<0 else '02'
        word='DUTY' if s<0 else 'ARCHIVE'
        for x in (475,1970):
            enamel(Vector((x,547*s,327)),n,decor,word,411,86,front,num,False)
            enamel(Vector((x,581*s,327)),-n,'值班厅','MAIN HALL',348,74,slate,'1F',False)
            for i in (-1,1):
                pier(Vector((x+246*i,548*s,0)),n,388)
        index_board(Vector((1240,548*s,209)),n,'值班公告' if s<0 else '资料登记',
                    '17:40' if s<0 else 'RECORDS',(-1,0,1,-2) if s<0 else (1,-1,-2,0),front)
        for x in (-25,1530,2890,4060):
            banner=Vector((x,1784*s,199))
            cells=(1,2,-1,0) if x<0 else (-2,0,-1,1)
            if x in (-25,2890):index_board(banner,n,decor,word,cells,front)
            else:enamel(banner,n,decor,word,313,87,front,num)
        for x in (420,895,2100,3370,3690,4830):
            duct(Vector((x,1785*s,324)),n,157,34)
        for x in (385,650,903,1210):
            at=Vector((x,1784*s,185))
            art(at+n*3,n,1 if x==385 else 0 if x==650 else 2 if x==903 else 1,97)
        ceiling_race(-338,5220,s*460)
        # Soil marks under the corridor dado and tread edge material.
        for x in (-354,725,2174):
            w=574 if x<0 else 1040 if x<1900 else 297
            box((x+w*.5,526*s,.769),(w,29,.24),front,'RoadPaint')
            box((x+w*.5,506*s,.786),(w,4,.22),ochre,'RoadPaint')
        for x in (85,330,1180,2040):
            box((x,s*378,.795),(2,225,.22),lead,'RoadPaint')
        for x in (133,1693,2275):
            duct(Vector((x,548*s,309)),n,156 if x==133 else 104,36)
        # Gallery and stair cheeks. The handrail is already modelled;
        # wall brackets and enamel position plates follow its actual slope.
        edge=Vector((2500,233*s,0))
        floorsign(edge+X*105+Z*188,n,True)
        floorsign(edge+X*1082-Z*156,n,False)
        for i in range(1,7):
            t=i/7.
            q=Vector((2465+805*t,220*s,97-320*t))
            pipe(q+Y*9*s,q+Y*14*s,6.2,metal,n=10)
            beam(q+Y*12*s-Z*15,q-Z*1,3,4,metal)
        for k in (0,1):
            a=Vector((2500,233*s,55+12*k))
            b=Vector((3260,233*s,-265+12*k))
            beam(a,b,5,1.55,ochre if k==0 else lead)
            box((4200,233*s,-265+12*k),(1880,2,5),ochre if k==0 else lead)
        for x in (3545,3885,4210,4750):
            a=Vector((x,224*s,-77))
            pipe(a+Y*10*s,a,5,lead,n=9)
        for z in (-76,-58):
            p=Vector((3405,224*s,z))
            pipe(p,p+X*1741,5,metal if z==-58 else rust,n=10)
            for x in range(3440,5150,235):
                bracket(Vector((x,227*s,z)),X,n,5,17,lead,23)
        for x in (3750,4250,4840):
            box((x,s*211,-319.1),(493,15,.34),tide,'RoadPaint')
        enamel(Vector((4055,s*233,-162)),n,'地下连廊','B1   LAB',285,68,tide,'B1',False)
        duct(Vector((4710,s*234,-160)),n,126,49)
        for h in (244,347):
            p=Vector((2240,535*s,h))
            pipe(p,p+X*215,3.4,metal,n=7)
            box(p-X*2,(16,27,21),lead)
            box(p+X*215,(16,27,21),lead)
    for x in (830,1526,2284):box((x,0,.82),(8,942,.19),slate,'RoadPaint')
    for x in (-4070,-2190,-891,6190,8650):
        for s in (-1,1):fixture((x,630*s,0),-s)

# Match the storage cases and room names used by FogDistrict and FogLab.
ARCHIVE_SIGNS={
    'ACCESS':'门禁台', 'RECORDS':'档案机房','LOG':'读取器','ARCHIVE':'档案登记','RECORDER':'核心档案',
    'INTAKE':'登记处','LOST':'失物招领','RELIEF':'临时救济点','CLAIMS':'遗失物招领处',
    'TRANSIT':'通行登记','DOCUMENTS':'资料室','LIMIT':'限制通行','FREIGHT':'货运井','PAPER':'文书档案',
    'COATS':'更衣室','SCHOOL':'校区西门','WASH':'清洁区','AID':'领药台','WARDS':'留观区',
    'CAMPUS':'校区','MAIZE':'玉米货柜','GRAIN':'远岬站','DISPATCH':'货运调度'
}

def service_box(p,n,c,number):
    r=-Z.cross(n)
    bracket(p+n*4.1,r,n,42,64,lead,10)
    q=p+n*10
    bracket(q,r,n,38,61,c,3)
    bracket(q+n*2+Z*14,r,n,26,18,coal,1.8)
    letter(number,q+n*3.3+Z*14,16,11,bone,r)
    for k in range(-2,3):
        bracket(q+n*2.8+r*k*4.75-Z*6,r,n,3,7,cream if k%2 else rust,2.3)
    for k in (-1,1):
        for j in (-1,1):corner_fastener(q+n*1.8+r*15*k+Z*26*j,n)
        a=p+r*(k*11)+n*6
        pipe(a+Z*32,a+Z*(365-p.z),2.1,metal,n=6)
        for dz in (52,99):pipe(a+Z*dz,a+Z*(dz+5),3.1,lead,n=7)
    for i in range(3):bracket(q-Z*(14+i*3)+n*2.1,r,n,23,1.34,lead,1.43)


def lab_interior():
    # Keep the door travel (Y +/- 218) and glazed line of sight clear.
    # Header text and lamps are on the fixed jamb, never on a moving leaf.
    for s in (-1,1):
        n=-Y*s
        for a,b in ((-4983,275),(370,5512),(5630,9535)):
            ceiling_race(a,b,s*380,340,49,True)
            for i in range(2):
                start=Vector((a,s*(315-i*34),343+14*i))
                pipe(start,start+X*(b-a),10-i*4,metal if i==0 else '77523e',n=9)
                for q in range(a+32,b-17,302):
                    u=start+X*(q-a)
                    pipe(u,u+X*6,12-i*4,lead,n=10)
                    box(u+Z*21,(4,3,41),metal)
        for x,tag,header,cell in ((-4490,'COATS','A',0),(-2920,'WASH','B',1),(-860,'TRANSIT','06',2),
                                  (2720,'PAPER','10',0),(4830,'DOCUMENTS','12',1),(5900,'LIMIT','18',-2),
                                  (7420,'FREIGHT','B',-1),(8960,'FREIGHT','B',0)):
            # The labels above the terminals at 2040 and 7330 have priority.
            if s<0 and x==7420:continue
            center=Vector((x,554*s,210))
            code=ARCHIVE_SIGNS[tag]
            color=slate if x<0 else tide if x<5580 else rust
            if x in (-4490,2720,4830,8960):
                index_board(center,n,code,tag,(-1,cell,-2,1),color)
            else:
                enamel(center,n,code,tag,263,63,color,header)
            duct(center+Z*118,n,174,43)
            # Service boxes on full stretches of wall only.
            if x in (-4490,-2920,2720,4830,8960):
                service_box(center-X*201-Z*45,n,metal,header)
        for q in (-3609,-3176,-1870,-1341,1100,1660,3890,4420,5560,6490,7010,7850,8290):
            tint=slate if q<0 else tide if q<5580 else rust
            a=Vector((q,555*s,0))
            bracket(a+Z*176,n.cross(Z),n,16,344,lead,5)
            for b in (82,107,129,290,311,332):
                bracket(a+n*3+Z*b,X,n,17,10,tint if b<127 else ochre,2)
        plane=Vector((291,s*395,0))
        duct(plane+Z*92,-X,125,63)
        if s<0:service_box(plane+Z*173,-X,metal,'06')
        else:
            enamel(plane+Z*196,-X,ARCHIVE_SIGNS['LIMIT'],'06  ACCESS',184,69,rust,'06',False)
        for y in (270,522):
            a=Vector((282,s*y,0))
            pipe(a+Z*5,a+Z*369,4.75,metal,n=8)
            for z in (52,145,218,288,337):
                pipe(a+Z*z,a+Z*(z+5),6.9,lead,n=9)
                box(a+Z*(z+2.5)+X*7,(14,16,5),lead)
        for q in (-4560,-3660,-2090,-1450,-380,780,1420,1890,2890,3630,4440,5110,5950,7380,8310):
            line=Vector((q,s*495,1.18))
            box(line,(207,6,.28),tide if q<5580 else rust,'RoadPaint')
            box(line-X*102-Y*s*15,(6,33,.28),ochre,'RoadPaint')
        for x in (-4400,-2800,-720,1130,3080,6180,9070):
            index_board(Vector((x,s*2684,211)),n,ARCHIVE_SIGNS['PAPER'],'B1   FILES',(-1,1,0,-2),slate)
        # Tall painted service bands give the clean corridor a horizontal datum.
        for lo,hi in ((-5000,-3650),(-3140,-1900),(-1300,267),(401,1078),(1680,3860),
                      (4450,5540),(5620,6450),(7030,7810),(8320,9530)):
            b=Vector(((lo+hi)*.5,s*554,0))
            for height,w,c in ((119,6,metal),(130,5,ochre if lo>5500 else celadon)):
                bracket(b+Z*height,X,n,hi-lo,w,c,2)
    # Hooded light above the shut door, on the same side as FogNightWatch.
    for x,depth in ((261,-1),(378,1)):
        a=Vector((x,0,344))
        box(a,(38,360,11),metal)
        box(a-Z*7,(21,281,4),'e2f4f0','Glow')
        for s in (-1,1):
            box(a+Y*s*154-X*depth*8,(48,15,28),lead)
            for i in range(5):box(a+Y*s*(28*i+14)-Z*8,(26,3,6),lead)
    for x,y in [(-310,570),(2040,-570),(7330,-570)]:
        side=1 if y>0 else -1
        sign='ACCESS' if x<0 else 'RECORDS' if x<3000 else 'LOG'
        enamel(Vector((x,y-26*side,205)),-Y*side,ARCHIVE_SIGNS[sign],sign,339,59,
               rust if x>3000 else tide,'06' if x<0 else '10' if x<3000 else '18',False)
    for x,y,num,code,tint in ((1990,-1140,10,'ARCHIVE',tide),(6770,-1180,18,'RECORDER',rust)):
        enamel(Vector((x,y-140,238)),Y,ARCHIVE_SIGNS[code],code,339,73,tint,str(num),False)
        for side in (-1,1):
            offset=137 if num==10 else 183
            q=Vector((x+side*offset,y-137,123))
            bracket(q,X,Y,46,35,lead,9)
            bracket(q+Y*5,X,Y,41,31,metal,1.4)
            bracket(q+Y*6,X,Y,37,23,cream,1.1)
            letter('B1  %02d'%num,q+Y*6.9,31,11,lead,X)
            for i in range(4):bracket(q+Y*7+Z*(i*3-38),X,Y,37,1.8,metal,2)


def schoolyard():
    """School is still readable beneath the improvised aid and freight uses."""
    for y,centres in ((371,(-3240,-680,1710,4030,5870,8050,9390)),
                      (2360,(-4060,-1580,980,3260,5290,7320,9080)),
                      (-2420,(-4060,5290,7320,9080))):
        feeds=[fixture((x,y,0),1 if y<0 else -1) for x in centres]
        # No impossible ninety-metre wire across the roof.
        wires(feeds[1:] if y<0 else feeds,49)
    # The old painted sidelines lie above the asphalt court. Keep the
    # colour fields below the white inlay so distant edges do not shimmer.
    box((-330,1750,.121),(2922,1082,.206),'395650','Asphalt')
    for s in (-1,1):
        end=-330+1460*s
        box((end-249*s,1750,.272),(493,378,.083),'9b4e33','Asphalt')
        box((end-500*s,1750,.414),(7,390,.25),cream,'RoadPaint')
        for j in (-1,1):
            box((end-250*s,1750+190*j,.413),(495,6,.25),cream,'RoadPaint')
            for i in range(4):
                box((end-(125+103*i)*s,1750+206*j,.404),(5,27,.25),cream,'RoadPaint')
        for radius,shift in ((190,500),(543,117)):
            def arc(i):
                a=(i/36-.5)*pi
                return (end-(shift+radius*cos(a))*s,1750+radius*sin(a),.407)
            for i in range(36):beam(arc(i),arc(i+1),.29,6,cream,'RoadPaint')
    for i,x in enumerate((-1300,140,1530,3710)):
        steel=slate if i%2 else tide
        for u in (-1,1):
            for v in (-1,1):
                y=830+u*23
                q=Vector((x+v*206,y,81))
                enamel(q,Y*u,'校区' if i!=3 else '货运','COURT' if i!=3 else 'FREIGHT',
                       180,62,steel,str(i+1).zfill(2),False)
        # Timber end rails belong to the existing painted bench screens.
        for l in (-1,1):
            q=Vector((x+l*311,830,0))
            box(q+Z*74,(15,49,148),lead)
            box(q+Z*119,(17,51,26),ochre)
        for j in range(8):
            box((x-272+j*78,830,154),(77,46,8),'8d714e','Wood')

    # Covered entrances, queue notices and low splash plates at the counter.
    for x,n in ((-2273,-X),(1543,X)):
        for y in (-2250,-1568,-923,-576):
            pier(Vector((x,y,0)),n,392)
        for y in (-2050,-1730,-737):duct(Vector((x,y,306)),n,174,51)
        index_board(Vector((x,-1907,183)),n,'救济点' if x<0 else '失物招领',
                    '06' if x<0 else '08',(2,-1,0,2) if x<0 else (1,-2,1,0))
        art(Vector((x,-738,184))+n*3,n,2 if x<0 else 0,91)
        for s in (-1,1):
            q=Vector((x,-1245+237*s,0))
            for h in (84,339):
                bracket(q+n*27+Z*h,Y,n,32,12,ochre,2)
    for x in (-2224,-1658,-1052,229,798,1480):
        pier(Vector((x,-511,0)),Y,387)
    for x in (-1980,-504,1140):
        duct(Vector((x,-510,318)),Y,219,52)
    index_board(Vector((-513,-510,196)),Y,'救护公告','06',(-1,2,1,-2),tide)
    for x,c in ((-1992,2),(-883,1),(-132,0),(987,3),(1246,0)):
        art(Vector((x,-508,192)),Y,c,87)
    for x in (-1350,513):
        q=Vector((x,-470,386))
        box(q,(635,105,12),lead)
        for j in (-1,1):
            box(q+X*(j*290)-Z*4,(18,103,21),metal)
            a=q+X*(290*j)-Y*38-Z*98
            beam(a,a+Y*80+Z*93,6,6,slate)
        for k in range(-4,5):box(q+X*k*64+Z*7,(7,95,4),metal)
        box(q+Y*43-Z*9,(293,11,6),cream,'Glow')
        for j in (-1,1):
            box((x+185*j,-894,.768),(6,721,.187),celadon,'RoadPaint')
        for y in (-672,-1012,-1352):
            for j in (-1,1):box((x+111*j,y,.804),(102,7,.24),ochre,'RoadPaint')
    ceiling_race(-2210,1480,-687,352,32)
    ceiling_race(-2210,1480,-2068,329,44,True)
    for x in (-2033,-626,134,1310):
        art(Vector((x,-2274,203)),Y,2 if x<0 else 0,98)
    for x in (-1664,-969,511,152):
        duct(Vector((x,-2275,312)),Y,122,35)
    service_box(Vector((-2246,-2010,141)),X,celadon,'06')
    service_box(Vector((1516,-2030,141)),-X,slate,'08')
    index_board(Vector((-2246,-740,211)),X,'救济点','06',(2,-1,-2,2),tide)
    index_board(Vector((1516,-738,211)),-X,'失物招领','08',(-1,-2,0,-1),slate)

    # Grain check: the customs board sits on the barrier, clear of the
    # independently hinged Tripo freight box, not on a moving door.
    for side in (-1,1):
        for y in (-1430,1460):
            p=Vector((4230+22*side,y,196))
            enamel(p,X*side,'粮食转运' if side<0 else '校区西门',
                   'GRAIN TRANSFER' if side<0 else 'SCHOOL GATE',
                   392,102,rust if side<0 else tide,'18' if side<0 else 'A')
            for j in (-1,1):art(p+Y*284*j,X*side,3 if side<0 else 1,119)
        for y in (-651,651):
            p=Vector((4230+22*side,y,188))
            for j in (-1,1):
                art(p+Y*205*j,X*side,3 if side<0 else 2,117)
            duct(p+Z*118,X*side,239,32)
