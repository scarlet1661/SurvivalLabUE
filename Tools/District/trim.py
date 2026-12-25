"""Hardware on existing structures, in the same frame as the district layouts.
No layout RNG or new block volumes. Dimensions and attachment offsets are cm.
"""
from field_mesh import *
from Finish.market import clock_annex,placard as paper
from Finish.signals import bracket,letter,arrow,corner_fastener

tide='235554'
lead='30393a'
rust='a54624'
ochre='d89d4a'
cream='e8dfc3'
metal='677270'
coal='282c29'
bone='c6bd99'


def enamel(p,n,main,sub,w=312,h=76,tone=tide,code='',strip=True):
    """Recessed reversible building sign. Anchor is centre on the wall."""
    r=-Z.cross(n)
    bracket(p+n*2.05,r,n,w,h,lead,5)
    faceplate=p+n*4.65
    bracket(faceplate,r,n,w-4,h-4,tone,1.5)
    for s in (-1,1):
        bracket(p+n*5+Z*(h*.5-1.4)*s,r,n,w-.6,2.4,metal,3.9)
        bracket(p+n*5+r*(w*.5-1.25)*s,r,n,2.2,h-4,metal,4)
        for j in (-1,1):
            corner_fastener(faceplate+n*.81+r*(w*.5-6)*s+Z*(h*.5-6)*j,n)
    gutter=h*1.03 if code else 0.
    if code:
        mark=faceplate+n*1.3-r*(w-gutter)*.5
        bracket(mark,r,n,gutter-6,h-8,coal,1.22)
        letter(code,mark+n*.82,min(len(code)*h*.36,h*.83),h*.57,cream,r)
        bracket(mark+r*(gutter*.5)+n*.16,r,n,h*.08,h-8,ochre,1.4)
    pt=faceplate+n*1.18+r*(gutter*.5)
    length=min(w-gutter-21,len(main)*h*.554)
    size=min(length/len(main)*.98,h*(.51 if sub else .71))
    if sub:
        letter(main,pt+Z*(h*.115),length,size,cream,r)
        letter(sub,pt-Z*(h*.275),min(.78*(w-gutter),len(sub)*h*.115),h*.149,bone,r)
    else:letter(main,pt,length,size,cream,r)
    if strip:
        # The return of the steel hood and the diffusing strip.
        obox(p+n*10+Z*(h*.5+1),n*23,r*(w+5),Z*3,lead)
        obox(p+n*18+Z*(h*.5-1),n*5,r*(w*.79),Z*1.3,'cfbd89','Glow')


def fixture(p,s):
    """Fit existing quayside pole, from anchor bolts to the porcelain isolators."""
    p=Vector(p)
    pipe(p+Z*.7,p+Z*4,21,lead,n=10)
    for i in range(4):
        a=p+(X*cos(i*pi*.5)+Y*sin(i*pi*.5))*16.5
        pipe(a+Z*4,a+Z*7,1.78,bone,n=6)
    for z in (40,49,71,133,341,452,483):
        radius=12 if z<75 else (7.8 if z<400 else 6.8)
        pipe(p+Z*z,p+Z*(z+5),radius,ochre if z<50 else metal,n=9)
    box(p+Z*114-X*6,(10,19,37),metal)
    box(p+Z*114-X*12,(3,15,31),lead)
    box(p+Z*121-X*14,(1.2,11,7),ochre)
    arm=p+Y*(s*108)+Z*549
    beam(p+Z*459,arm-Y*(s*11),4.1,5.4,metal)
    box(arm,(27,74,4),lead)
    for a in (-1,1):box(arm+Y*(a*48)-Z*9,(37,4,12),lead)
    for a in (-1,0,1):box(arm+Y*(a*20)-Z*11.3,(34,1.6,3),metal)
    anchor=p+Z*468
    box(anchor,(9,92,7),metal)
    for k in (-1,1):
        centre=anchor+Y*(k*39)
        pipe(centre+Z*1,centre+Z*23,1.83,coal,n=7)
        for h in (9,14,19):
            pipe(centre+Z*h,centre+Z*(h+2),4.15,cream,n=9,r2=3.64)
    return anchor+Z*22


def wires(beams,span=68):
    for a,b in zip(beams,beams[1:]):
        for k in (-1,1):
            cable(a+Y*39*k,b+Y*39*k,span+8*k,1.37 if k<0 else 1.1,coal)


def crossing(a,b,major,minor,number,tone,return_east=False):
    # Hangs off the two existing uprights. Stay below the hoods but
    # well above a loaded player, and keep the lamps pointed at the road.
    railA=a-Z*44
    railB=b-Z*44
    pipe(railA,railB,5.4,metal,n=10)
    pipe(a-Z*14,b-Z*14,2.9,lead,n=9)
    for j in range(13):
        beam(railA.lerp(railB,j/13)+Z*(30*(j%2)),railA.lerp(railB,(j+1)/13)+Z*(30*((j+1)%2)),2.7,4.5,metal)
    mid=railA.lerp(railB,.5)
    n=Z.cross(railB-railA).normalized()
    r=-Z.cross(n)
    for k in (-1,1):
        off=mid+r*k*171
        bracket(off-Z*49,r,n,13,126,metal,10)
        pipe(off+Z*9-r*11,off+Z*9+r*11,5.1,lead,n=7)
    enamel(mid-Z*69+n*6,n,major,minor,403,88,tone,number)
    if return_east:enamel(mid-Z*69-n*6,-n,'北岭东街','NORTH RIDGE',403,88,tide,'01')
    else:enamel(mid-Z*69-n*6,-n,'钟楼街','CLOCK STREET',403,88,tide,'03')


def scupper(start,end,y,side):
    # A shallow rolled drain along the existing road paint. Keep the grating
    # below the soles of the motion capsules even at a step transition.
    x=(start+end)*.5
    length=end-start
    box((x,y,.32),(length,27,.46),lead,'Rubber')
    for t in (-1,1):
        box((x,y+t*13,.48),(length,2,.41),metal)
    for i,x in enumerate(range(start+36,end-34,72)):
        box((x,y,.64),(69.3,21.9,.45),metal)
        for j in (-2,-1,0,1,2):
            box((x+12*j,y,.902),(5,17,.11),coal,'Rubber')
        if not i%5:
            for j in (-1,1):box((x+22*j,y+side*33,.48),(26,12,.34),ochre,'RoadPaint')


def customs():
    for index,x in enumerate((1260,1980,2700,3420)):
        p=Vector((x,-688,318))
        enamel(p,Y,'海关查验','CUSTOMS',267,59,rust if index==0 else tide,'%02d'%(index+1),False)
        for s in (-1,1):
            start=Vector((x+301*s,-701,371))
            beam(start,start+Y*108,5,7,metal)
            beam(start+Y*79,start-Z*55,3.5,4,lead)
        obox(p+Y*36+Z*67,X*716,Y*125,Z*8,metal)
        for offset in range(-348,349,24):
            a=p+X*offset+Y*95+Z*68
            pipe(a,a-Y*116,2.2,lead,n=5)
        obox(p+Y*99+Z*57,X*714,Y*6,Z*21,lead)
        letter('07  /  BONDED  WAREHOUSE',p+Y*102.6+Z*57,171,12,bone,X)
        # A single closed window and its numbered paper notice at each booth.
        a=p-Z*88+X*((-1)**index*209)
        bracket(a,Y.cross(Z),Y,78,68,lead,3)
        bracket(a+Y*2,X,Y,74,64,'a5a084',2)
        for dx in (-17,15):
            f=a+Y*3.72+X*dx
            bracket(f,X,Y,26,39,cream,.83)
            bracket(f+Y*.89+Z*12,X,Y,20,4,rust,.38)
            for j in range(5):bracket(f+Y*.67+Z*(5-4*j),X,Y,18-(j*3+index)%8,1.4,metal,.41)
    for i,x in enumerate((1380,2370,3320)):
        enamel(Vector((x,-1853,184)),-Y,'监管仓库','BONDED  /  07',270,68,lead,'07')
    enamel(Vector((-802,980,295)),-Y,'水运邮电','17:40   /   POST',250,54,tide,'17',False)


def harbour():
    clock_annex(-2720,-1180)
    customs()
    A=[fixture((x,-525,0),1) for x in (-4000,-1440,5100,7770)]
    B=[fixture((x+170,490,0),-1) for x in (-4000,-1440,5100,7770)]
    # No line through the closed customs yard: follow both road verges.
    wires(A,87)
    wires(B,71)
    if '--freight-pilot' in sys.argv:crossing(A[0],B[0],'货运栈台','FREIGHT YARD','03',rust,True)
    else:crossing(A[0],B[0],'虎口','TIGER MOUTH','03',rust)
    crossing(A[3],B[3],'南线接驳','SOUTH RAIL','B',rust)
    for s,y in ((1,-2770),(-1,2850)):
        for x in (-3370,192,4670,8450):fixture((x,y,0),s)
    for x,y,s in ((-4450,-2750,1),(-4450,-1960,-1)):
        p=Vector((x,y+23*s,151))
        n=Y*s
        if '--original-quay' in sys.argv:enamel(p,n,'西堤渡口','WEST QUAY',321,78,tide,'A')
        else:enamel(p,n,'货站栈桥','FREIGHT PIER',321,78,tide,'A')
        for k in (-1,1):paper(p+X*(k*246)+n*3-Z*30,X*s,n,74,1 if k<0 else 2)
    for a,b,y,s in ((-4780,-3650,465,1),(-3050,340,461,1),(-2840,510,-458,-1),
                   (1620,3970,-505,-1),(5190,6950,468,1),(7110,7960,-450,-1)):
        scupper(a,b,y,s)
