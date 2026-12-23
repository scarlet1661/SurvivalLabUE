"""Passenger-facing stencils and fabricated hardware on the existing platforms.
Directions refer to the real field and evacuation points. All sizes are cm.
"""
from field_mesh import *
from Finish.court import corner_fastener

def letter(label,at,w,h,col='e5ebdc',right=Y,up=Z,m='RouteInk'):
    sign(label,at,w,h,col,right,up,m,typeface='BarlowCondensed-Bold')

ink='1f292c'
cover='304242'
frost='f1e7cb'
patina='236261'
oxide='9e3923'
salt='777967'
steel='59645e'
ochre='cc8133'

# Id, number and wording follow FogRecord.cpp, not the art source's old
# English captions. These are hardware labels, never the gate's live state.
EXITS={40:'西门',41:'东门',42:'北线应急口',43:'南线列车',44:'空运坪'}
TERMS={35:'中继台',36:'南线货单',37:'编组回执',38:'回声舱'}


def bracket(at,r,n,w,h,c=ink,d=5):
    obox(at,n*d,r*w,Z*h,c)


def arrow(at,r,u,w,c=frost):
    # Solid-chevron physical stencil. The sign itself supplies the direction.
    for side in (-1,1):
        face([at+r*(x*w)+u*(side*y*w)
              for x,y in ((-.5,.49),(-.135,.49),(.34,0),(-.04,0))],c,'RouteInk')


def gate_header(i,at,r,n,w,h):
    col=patina if i<=41 else (oxide if i==44 else '895423')
    bracket(at-n*.62,r,n,w,h,cover,2.4)
    bracket(at+n*.54-r*w*.365,r,n,w*.27,h,col,1.27)
    letter('%02d'%(i-39),at+n*1.6-r*w*.365,w*.123,h*.77,frost,r,Z)
    label=EXITS[i]
    letter(label,at+n*1.6+r*w*.116,len(label)*h*.678,h*.674,frost,r,Z)
    for side in (-1,1):
        for dz in (-.37,.37):
            corner_fastener(at+n*1.49+r*w*.475*side+Z*h*dz,n)


def waiting_lane(p,f,s,i):
    t=patina if i==40 else '914d35'
    mid=p-f*254
    for j in (-1,1):
        outward=s*j
        n=-outward
        wall=mid+outward*230
        # Rail sits at an inset of 19. Keep the entire new layer close to the
        # original steel wall. The inner edge of each strap is behind the rail.
        for l in range(4):
            a=wall+f*(-204+l*136)+n*12
            bracket(a+Z*204,f,n,123,65,t,1.4)
            bracket(a+Z*167,f,n,123,4,frost,1.4)
            if l in (0,2):
                arrow(a+n*1.2+Z*204,f,Z,39)
                arrow(a+n*1.2+Z*204-f*34,f,Z,39)
            else:
                right=-f*j
                letter(EXITS[i],a+Z*203+n*1.2,71,34,frost,right,Z)
            for b in (-1,1):
                corner_fastener(a+Z*230+f*56*b+n*.9,n)
                corner_fastener(a+Z*178+f*56*b+n*.9,n)
            # Drain slots and a kick plate below the handrail.
            bracket(a+Z*32+n*4.6,f,n,119,38,'555953',2.)
            for m in range(-3,4):
                bracket(a+Z*25+f*m*14+n*5.9,f,n,9,6,ink,1.6)
        for k in range(5):
            x=wall+f*(k*136-272)
            for b in range(3):
                bracket(x+n*14+Z*(158+19*b),f,n,11,9,ochre,1.75)
        pipe(wall-f*268+n*13+Z*265,wall+f*268+n*13+Z*265,2.27,ink,n=7)
    # Recessed lamps throw attention onto the end stop, outside head space.
    for j in (-1,1):
        q=mid+f*j*136+Z*321
        for side in (-1,1):
            bracket(q+s*119*side,s,f,10,5,salt,23)
    # Door threshold stripes lie under the rail, never on top of the exit ring.
    for j in (-1,1):
        a=mid+s*175*j-f*86
        for k in range(4):
            q=a+f*(k*52-121)
            obox(q+Z*.77,f*38,s*6,Z*.3,'dfc489','RoadPaint')


def console(i,p,f,s,co):
    title=TERMS[i]
    for j in (-1,1):
        # Shield over both controls. Old display is a screen, never a pane.
        n=f*j;r=-s*j
        q=p+n*38
        bracket(q+Z*211,r,n,119,19,cover,14)
        bracket(q+n*8+Z*206,r,n,96,2,'dccca4',4)
        letter(title,q+n*.4+Z*174,len(title)*17.6,16,frost,r,Z,'Glow')
        if i in (36,37):
            bracket(q+Z*147,r,n,25,21,patina if i==36 else oxide,2)
            letter('A' if i==36 else 'B',q+Z*147+n*1.36,10,14.2,frost,r,Z)
        else:
            for k in range(5):
                h=3+k*2.1
                bracket(q+Z*(144+h*.5)+r*(k-2)*6,r,n,4,h,co,2.1)
        for side in (-1,1):
            bracket(q+r*58*side+Z*161,r,n,6,81,steel,7)
            corner_fastener(q+r*58*side+n*3.5+Z*126,n)
            corner_fastener(q+r*58*side+n*3.5+Z*196,n)
        # Lower access door: two hinges and the stamped, rain-shedding vents.
        for k in range(4):
            bracket(q+n*3+Z*(45+k*6),r,n,47,2.7,steel,4.)
        for h in (45,64):
            bracket(q+n*1.5+r*33+Z*h,r,n,6,8,steel,4.)


def fork(x,y,t):
    r=-Y*t;n=X*t
    p=Vector((x,y,258))+n*16
    for side in (-1,1):
        north=side*t>0
        # Left when facing east is north. Rear text reverses independently.
        q=p+r*side*81
        bracket(q,r,n,160,66,patina if north else '86462f',3.)
        arrow(q+n*2.5+r*side*56,r*side,Z,29)
        letter('03' if north else '04',q+n*2.6-r*side*24,39,40,frost,r,Z)
        letter('北' if north else '南',q+n*2.6+r*side*15,27,28,frost,r,Z)


def ridge_badge(at,r,n,scale=1.):
    # The same crossed outline seen on the backpack and base screen.
    for a,b in (((-38,-26),(-15,23)),((-15,23),(1,-6)),
                ((-16,-26),(12,26)),((12,26),(37,-26)),((37,-26),(0,-26))):
        p,q=(at+(r*u+Z*v)*scale for u,v in (a,b))
        beam(p,q,7*scale,7*scale,frost)


def hall_board(side):
    r=-Y*side;n=X*side
    # Keep the existing lamp stacks and the original 5.1 m head clearance.
    p=Vector((side*1230,0,619))
    bracket(p,r,n,692,147,ink,17)
    bracket(p+n*9,r,n,676,136,'205151',6)
    bracket(p+n*12-r*260,r,n,148,135,'a74327',4)
    letter('09',p+n*16-r*260,105,99,frost,r,Z)
    bracket(p+n*13-r*178,r,n,4,134,frost,2)
    letter('北岭转运站',p+n*15+r*64+Z*17,395,84,frost,r,Z)
    letter('N O R T H   R I D G E',p+n*16+r*63-Z*43,258,18,'c3d2bc',r,Z)
    ridge_badge(p+n*20+r*300+Z*17,r,n,.51)
    for dz in (-69,69):
        bracket(p+n*15+Z*dz,r,n,694,5,'718080',9)
        for u in (-328,-164,0,164,328):
            corner_fastener(p+r*u+n*20+Z*dz,n)
    for j in (-1,1):
        bracket(p+n*18+r*405*j+Z*45,r,n,68,9,ink,27)
        cable(p+r*j*270-n*25+Z*100,p+r*j*551-n*25+Z*90,28,2.07,ink)
    # Seal the bottom edges of the original glass; sub-divide the
    # cantilevered bands. Keep the locations of the broken upper panes.
    for j in (-1,1):
        for k in range(6):
            q=Vector((side*1181,j*(291+k*147),788+(5-k)*16))
            top=(137+(5-k)*31)*.5
            for dz in (-top,top):
                bracket(q+Z*dz,r,n,148,9,'4f5b57',17)
            bracket(q-Z*48,r,n,145,5,'3e4e4a',10)
            bracket(q+Y*j*72,r,n,9,2*top,ink,18)
        # Warm stripe picks up the corner where the roof and end girder meet.
        a=Vector((side*1326,j*213,1013))
        b=Vector((side*1326,j*1200,780))
        beam(a,b,28,36,cover)
        beam(a+n*21,b+n*21,12,9,'c46333')
        for k in range(7):
            q=a.lerp(b,k/6)
            beam(q-n*4,q-n*165,13,13,steel)
    # Main column isolation pads, amber impact strip and base collars.
    for j in (-1,1):
        a=Vector((side*1170,946*j,0.))
        for h in (57,204,278):
            box(a+Z*h,(87,81,9),ochre if h==204 else steel)
        for i in range(3):
            q=a+n*44+r*(-14+14*i)+Z*146
            face([q-r*7-Z*39,q-r*2-Z*39,q+r*15+Z*39,q+r*10+Z*39],'b58042','Enamel')
        for s in (-1,1):pipe(a+Y*s*32+X*33+Z*55,a+Y*s*32+X*33+Z*63,3.4,ink,n=6)


def platform_name(x,y,side,code):
    # A vs B is encoded by the original route at this location, leaving the
    # panel IDs untouched. Read the same destination from either platform.
    r=X*side;n=Y*side
    line='北站台' if 'NORTH' in code else '南站台'
    col=patina if 'NORTH' in code else oxide
    p=Vector((x,y+side*459,368))
    bracket(p,r,n,272,66,col,5)
    bracket(p+r*92+n*2,r,n,82,64,ink,4)
    letter(line,p-r*43+n*4,137,45,frost,r,Z)
    letter('0'+code[-1],p+r*92+n*6,50,44,frost,r,Z)
    for side in (-1,1):corner_fastener(p+r*127*side+n*5+Z*23,n)


def tower_caps(x,y,j,k):
    # An exterior maintenance balcony and corner lights share the existing slab.
    for s in (-1,1):
        for z in (1394,1603,1642):
            box((x,y+362*s,z),(780,14,12),cover)
            box((x+387*s,y,z),(16,735,12),cover)
        box((x,y+s*412,1360),(906,50,35),steel)
        box((x+s*431,y,1360),(52,864,35),steel)
        for du in range(-3,4):
            a=Vector((x+du*143,y+421*s,1373));b=Vector((x+445*s,y+du*136,1373))
            for v in (a,b):pipe(v,v+Z*99,4.1,cover,n=6)
            if du in (-3,0,3):
                beam(a,a-Y*173*s-Z*178,15,17,'687370')
                beam(b,b-X*177*s-Z*175,15,17,'687370')
        for h in (1424,1472):
            box((x,y+421*s,h),(897,8,8),'98512d')
            box((x+445*s,y,h),(8,842,8),'98512d')
    # The west and east towers can be recognised before their text resolves.
    col='2b625b' if j<0 else '98452a'
    for h in (904,1138):
        box((x,y,h),(617,603,48 if h==1138 else 21),col)
    roof=Vector((x,y,1736))
    box(roof,(922,966,21),steel)
    for i in (-1,1):
        q=roof+X*407*i+Y*432*k
        pipe(q,q+Z*43,12,ink,n=8)
        pipe(q+Z*42,q+Z*54,11,'d95f29','Glow',n=8)
