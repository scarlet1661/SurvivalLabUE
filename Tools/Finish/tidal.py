"""Retrofit of the existing Tidal Basin plant. Centimetres in field axes.
The tank collars, power raceways and glazed boards share the plant's footprint.
"""
from field_mesh import *
from Finish.signals import bracket,letter,arrow,corner_fastener

teal='17625e'
deep='263833'
brick='a14936'
coal='232d30'
coral='b94c28'
cream='e6dab8'
amber='de943b'
grey='657372'
verdigris='489389'
graphite='454f4b'


def station(who,tag,at,n,w,h,col):
    r=-Z.cross(n)
    bracket(at,r,n,w,h,coal,6)
    bracket(at+n*3,r,n,w-8,h-8,col,3)
    tide=w*.146
    bracket(at+n*4.8-r*(w*.5-tide-4),r,n,tide*2,h-8,'e1dbbf',1.7)
    letter(str(tag),at+n*6.25-r*(w*.5-tide-4),h*(.74 if len(str(tag))>1 else .43),h*.63,coal,r,Z)
    letter(who,at+n*5.4+r*tide,min(w*.596,len(who)*h*.659),h*.60,cream,r,Z)
    for b in (-1,1):
        bracket(at+Z*b*(h*.5-2)+n*4,r,n,w,4,graphite,5)
        for j in (-1,1):corner_fastener(at+r*j*(w*.5-7)+Z*b*(h*.5-5)+n*5,n)


def dial(p,n,r,c):
    """Sealed pressure face, recessed beneath its painted rim."""
    side=-Z.cross(n)
    pipe(p-n*5,p+n*3,r,c,n=22)
    pipe(p+n*2.9,p+n*3.7,r*.87,coal,n=22)
    q=p+n*4.1
    pipe(p+n*3.55,q,r*.795,cream,n=22)
    for j in range(13):
        a=math.radians(-126+j*21)
        radial=Z*cos(a)+side*sin(a)
        obox(q+n*.18+radial*r*.632,radial*r*(.194 if j%3==0 else .105),
             radial.cross(n)*r*.07,n*.33,brick if j>9 else graphite)
    arm=Z*.52+side*.28
    obox(q+n*.47+arm*r*.38,arm*.88*r,arm.cross(n)*r*.14,n*.49,brick)
    pipe(q+n*.37,q+n*1.3,r*.128,coal,n=8)


def stack(tank,rad,level,corners):
    # Raised black seam and riveted bed at the cone transition. The six old
    # leg tops stopped short of the tank, so tie them into a closed girder.
    for i,q in enumerate(corners):
        n=(q-tank).normalized()
        a=corners[i-1]
        r=-Z.cross(n)
        beam(q+Z*(level-114),a+Z*(level-114),33,41,graphite)
        beam(q+Z*(level-111),tank+n*(rad+57)+Z*(level-9),22,16,graphite)
        beam(q+Z*(level-109),q+Z*(level-28),53,51,graphite)
        # Retain the pre-existing foundation; strap flanges stay on it.
        for h in (120,205,221,420,836,level-115):
            pipe(q+Z*(h-6),q+Z*(h+6),43,coral if h in (205,221) else graphite,n=16)
        for j in (-1,1):
            for k in (-1,1):
                b=q+X*j*42+Y*k*42+Z*118
                pipe(b,b+Z*8,5,coal,n=6)
        # Paired relief outlets on the old tank's cantilevered brackets.
        p=tank+n*(rad+63)+Z*(level+270)
        pipe(p-Z*7,p+Z*29,10,amber,n=10)
        pipe(p+Z*28,p+Z*36,15,graphite,n=12)
        if i in (0,1,5):
            # A frame just above the tank's bottom walkway.
            b=tank+n*(rad+6)+Z*(level+207)
            for k in (-1,1):
                bracket(b+r*k*105-n*5,r,n,20,151,deep,38)
            station('北水塔','17',b+n*15,n,259,97,teal)
    # A hull stripe with a heavy top flashing. Slim tide gauge stripes on
    # the east riser are in metres, from the level of the service floor.
    for k in range(36):
        a=k*math.tau/36
        n=X*cos(a)+Y*sin(a);r=Z.cross(n)
        q=tank+n*(rad+9)
        slab(q-r*40+Z*(level+316),q+r*40+Z*(level+316),q-r*40+Z*(level+346),
             coral if k%12<9 else cream,w=4)
        if k%3==0:
            q=tank+n*(rad+49)+Z*(level-5)
            beam(q,q-n*54-Z*91,14,12,graphite)
    # Paired supports tie each façade of the catwalk into the lower frame.
    for dx in (-48,48):
        q=tank+X*dx
        for h in (38,138,426,733):
            pipe(q+Z*h,q+Z*(h+19),39,teal if dx==48 else coral,n=18)
        n=Y
        b=q+n*33+Z*170
        pipe(b-n*15,b+n*3,9,grey,n=12)
        dial(b+n*6,n,17,teal)
    # Back of the existing short ladder joins the landing, without sticking
    # out at player/head height. Fasteners run into the supporting leg.
    q=tank-X*(rad*.72+37)
    for side in (-1,1):
        a=q+Y*23*side
        pipe(a+Z*503,a+Z*838,2.6,amber,n=7)
        for z in (165,465,724):
            pipe(a+Z*z,a+Z*z+X*22,2.9,graphite,n=7)
    for z in range(510,815,30):
        pipe(q-Y*22+Z*z,q+Y*22+Z*z,2.2,grey,n=6)
    # Guarded collar aligned with the last cross-tie, 8m over the apron.
    p=q+Z*820
    box(p-X*37,(86,133,13),graphite)
    for side in (-1,1):
        a=p-X*76+Y*58*side
        pipe(a,a+Z*93,3.8,amber,n=6)
        pipe(a+Z*92,a+Z*92+X*79,3.8,amber,n=7)
        beam(a,p+X*14-Z*94,10,10,graphite)
    for z in (48,92):pipe(p-X*76+Y*58+Z*z,p-X*76-Y*58+Z*z,3.6,amber,n=7)


def pier(p,i):
    # Crane cab front. Reach and counterweight sit behind the seawall.
    p=p+Z*645
    for j in (-1,1):
        n=X*j;r=-Y*j
        front=p+n*325
        bracket(front,r,n,343,203,coal,9)
        for k in range(4):
            b=front+r*((k-1.5)*81)+n*5
            obox(b,r*76,Z*188,n*8,'547a73','Glass')
            bracket(b+Z*45+n*5,r,n,83,8,graphite,4)
        bracket(front+n*21+Z*123,r,n,372,16,graphite,61)
        station('装卸',str(i+1),front+n*7-Z*134,n,158,50,brick)
        for k in range(5):
            box(p+n*110+Y*191*j+Z*(k*12-152),(225,7,6),coal)
        q=p+Y*j*233-Z*166
        box(q,(704,108,17),graphite)
        for x in range(-320,321,128):
            b=q+X*x+Y*j*48
            pipe(b,b+Z*102,4,graphite,n=7)
            beam(b,b-Y*j*122-Z*41,13,12,grey)
        for z in (52,102):box(q+Y*j*48+Z*z,(688,8,8),amber)
    box(p+Z*181,(693,392,27),deep)
    box(p-X*410-Z*235,(302,511,138),graphite)
    for j in (-1,1):beam(p-X*500+Y*149*j-Z*184,p-X*231+Y*139*j-Z*71,56,49,coal)


def header(ya,t):
    n=Y*t;r=X*t
    q=Vector((0,ya*517+t*139,539))
    station('沉泵湾','17',q,n,528,88,teal)
    for j in (-1,1):
        b=q+r*j*292
        for i in range(3):
            # Original racing stripe doubles as the site's wave symbol.
            a=b+n*6+Z*(i-1)*13
            for k in (-1,1):
                beam(a+r*k*19-Z*6,a+Z*6,5,5,cream)
    for j in (-1,1):
        # Dry pressure-line identification where they cross the entry.
        for x in (475,1030):
            c=Vector((x*j,ya*517+t*62,605))
            pipe(c-X*13,c+X*13,52,amber,n=18)
            pipe(c+X*17,c+X*24,52,cream,n=18)
        c=Vector((j*1294,ya*517+t*49,298))
        bracket(c,r,n,72,134,deep,5)
        letter('E' if j>0 else 'W',c+n*3.4+Z*31,32,47,cream,r,Z)
        # Pump side versus dock side, readable even in peripheral vision.
        for i in range(3):
            arrow(c+n*3.51+Z*(i*17-39),X*j,Z,20,amber)
        beam(c-Z*68,c-X*j*2-Z*96,9,9,graphite)


def intake(x,y,ya):
    n=-Y*ya;r=-X*ya
    station('进水口','W' if x<0 else 'E',Vector((x,y,684))+n*59,n,321,68,deep)
    for s in (-1,1):
        a=Vector((x+327*s,y,264))+n*91
        bracket(a,r,n,67,275,graphite,6)
        # Gauges graduate to the 1m division at the bottom of the upper face.
        bracket(a+r*5+n*3.2,r,n,51,240,cream,1.2)
        for i in range(16):
            b=a+r*5+n*4.1+Z*(i*15-113)
            c=brick if i>=12 else deep
            bracket(b-r*(0 if i%5==0 else 13),r,n,49 if i%5==0 else 23,5,c,.9)
            if i%5==0:letter(str(1+i//5),b+r*12+Z*12+n*.5,10,14,c,r,Z)
        b=Vector((x+s*173,y,874))
        for j in (-1,1):
            beam(b+Z*30+n*46+X*j*10,b+Z*85+n*34+X*j*10,5,6,graphite)
        box(b+Z*72,(68,84,7),brick)
    # A marked pneumatic line and a coarse debris screen. The lowest member
    # remains above the old head opening of the dry underpass.
    for j in (-1,1):
        q=Vector((x+j*255,y,254))+n*18
        beam(q,q+Z*390,9,9,deep)
        beam(q+Z*9,q+Z*380-X*j*177,8,7,graphite)
        for k in range(5):
            c=q+Z*(81*k+27)
            bracket(c+n*4.8,r,n,10,16,amber,2.2)


def office(x,y):
    # The clerestory cap is below the old roof, above the boarded fanlight.
    for j in (-1,1):
        n=X*j;r=-Y*j
        at=Vector((x,y,405))+n*62
        bracket(at,r,n,466,52,deep,24)
        station('防汛值班室','17',at+n*14,n,221,48,teal)
        for s in (-1,1):
            q=at+r*s*181
            for t in (-1,1):bracket(q+r*t*12+n*13,r,n,15,28,coral,3)
        for s in (-1,1):
            a=Vector((x,y,0))+n*68+r*s*209
            # Support the canopy with two triangulated knees. No brace below
            # 3.34m, well above the standing head.
            beam(a+Z*340,a+Z*427+n*106,13,13,graphite)
            beam(a+Z*423,a+Z*426+n*127,9,10,graphite)
    for s in (-1,1):
        r=X*s;n=Y*s
        face_p=Vector((x,y,177))+n*243
        bracket(face_p,r,n,74,123,teal,5)
        letter('17',face_p+Z*14+n*4,47,43,cream,r,Z)
        for i in range(4):
            bracket(face_p+n*3+Z*(-16-i*8),r,n,51,3,coal,1.7)


def motor(x,y,cy):
    # Both service faces remain legible without hiding the scanned casing.
    base=Vector((x-95,cy,343))
    n=Y*(1 if y>cy else -1)
    for h in (299,418):
        c=Vector((x-95,cy,h))
        pipe(c-Z*6,c+Z*6,41,teal,n=22)
        for i in range(10):
            a=i*math.tau/10
            b=c+Vector((cos(a),sin(a),0))*38.2
            pipe(b-Z*7,b+Z*7,2.25,grey,n=6)
    # A service dial on the riser, not mounted in the moving shaft.
    b=base-Z*32
    pipe(b+n*26,b+n*38,7,grey,n=10)
    dial(b+n*39,n,15,brick)
    # Bracket for the meter and a small instrument lead in the conduit shadow.
    pipe(b-Z*23+n*37,b-Z*6+n*37,2.2,grey,n=8)
    beam(b-Z*22+n*38,b-Z*24+n*20,7,8,graphite)


def dock(x,y,t,site):
    n=Y*t;r=X*t
    at=Vector((x,y,535))+n*610
    for side in (-1,1):
        bracket(at+r*side*465-n*5,r,n,352,22,teal,12)
        bracket(at+r*side*465+n*3,r,n,343,12,cream,3)
    # Hanger bars attached to the existing apron roof edge.
    bracket(at,r,n,542,116,graphite,11)
    station('西船坞','A' if site<0 else 'B',at+n*6,n,510,98,brick)
    for side in (-1,1):
        q=at+r*side*251
        beam(q+Z*7,q-n*55+Z*81,12,12,teal)
        bracket(q+n*6-Z*44,r,n,14,7,cream,8)
        b=at+r*side*808-n*7-Z*138
        bracket(b,r,n,78,155,deep,10)
        for k in range(5):
            bracket(b+n*7+Z*(k*28-57),r,n,59,15,amber if k%2==0 else brick,7)


def power(p,r,n,i):
    # Circuit colour only; no static "active" lights on dead switches.
    b=p+n*7.38+Z*16
    bracket(b,r,n,66,61,'243b3a',2)
    bracket(b+Z*20+n*1.1,r,n,55,9,amber if i==1 else coral,1.6)
    for j in (-1,1):
        q=b+r*j*12+n*3-Z*4
        if j>0:dial(q,n,10,grey)
        else:
            bracket(q,r,n,18,19,coal,3)
            lever=(Z+n*.56).normalized()
            pipe(q,q+lever*10,2.7,brick,n=7)
    letter('P-0'+str(i+1),b+n*1.44-Z*21,27,7,cream,r,Z)
    for side in (-1,1):
        corner_fastener(b+r*side*29+Z*25+n*.86,n)


def raceway(eye,side):
    y=eye*538
    z=605 if side>0 else 629
    for k in (-1,1):
        for xx in (1670,2732,3852,4390):
            c=Vector((xx*side,y+k*60,z))
            pipe(c-X*14,c+X*14,43,amber if k>0 else verdigris,n=18)
            pipe(c+X*18,c+X*27,43,cream,n=18)
            b=c-Z*(z-528)
            box(b,(12,117,17),graphite)
            for post in (-1,1):
                pipe(b+Y*post*48,b+Y*post*48+Z*(z-528),3.4,graphite,n=6)
            # Lower loop holding the line between the existing paired trusses.
            for j in range(8):
                m=j*math.pi/8
                a=c+Y*(48*cos(m))-Z*(48*sin(m));m+=math.pi/8
                beam(a,c+Y*(48*cos(m))-Z*(48*sin(m)),7,5,graphite)
    for xx in (1380,4650):
        a=Vector((xx*side,y+185,535))
        beam(a,a+Z*239,9,12,grey)
        beam(a+Z*25,a+Z*35-Y*83,14,14,grey)
        beam(a+Z*139,a+Z*29-Y*84,9,11,grey)
        for h in (562,764):
            b=Vector((xx*side,y+185,h))
            pipe(b-X*12,b+X*12,8,coal,n=10)
