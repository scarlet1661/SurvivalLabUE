"""Training yard finishes. All dimensions are in centimetres, just like yard.py."""
from field_mesh import *

coal='242c2b'
paint='335953'
cream='e4ddc3'
amber='d38e39'
umber='93482b'
bolts='898779'


def corner_fastener(p,normal):
    # Offset the head and washer axially. Even at grazing angles neither floats.
    pipe(p-normal*.35,p+normal*.28,1.68,'42453f',n=8)
    pipe(p+normal*.26,p+normal*.84,1.08,bolts,n=6)


def lane_kit(x,y,h,depth,width,index):
    hi=h-4.8
    f=Vector((x-depth*.5,y,0))
    colour=(paint,'305058',umber,'736339')[index]
    # Colour the face seen on approach and give the reverse face a full-width
    # height stripe. A return pass reads from right to left in world Y.
    for s in (-1,1):
        p=Vector((x+depth*.5*s,y,0.))
        n=X*s
        if s==1:
            box(p+Z*(h*.61)+n*.02,(.46,width-11,h*.36),colour)
            sign(str(h)+' CM',p+n*.32+Z*(h*.61),width*.32,min(14,h*.21),cream,-Y,Z)
            for j in range(3):
                for side in (-1,1):
                    a=p+n*.37+Y*side*(width*.31+5*j)+Z*h*.61
                    face([a-Y*2-Z*5,a+Y*.47-Z*5,a+Y*2+Z*5,a-Y*.47+Z*5],cream)
        else:
            # The grommet strap surrounds the existing lane label.
            w=min(width*.39,h*.92)
            centre=p-Y*width*.20+Z*(h*.51)
            box(centre-X*.21-Z*h*.322,(.45,w+1,h*.043),colour)
            for t in (-1,1):
                box(centre-X*.23+Y*t*(w*.5+.41),(.49,.97,h*.595),colour)
                for k in (-1,1):
                    a=centre-X*.37+Y*t*(w*.5-3.12)+Z*k*(h*.29-2.82)
                    pipe(a,a-X*.32,.85,bolts,n=6)
            mark=p+Y*width*.234+Z*h*.662
            box(mark-X*.119,(.37,width*.347,min(17.,h*.355)),colour)
            if h<=70:sign(str(h)+' CM',mark-X*.427,width*.216,7.56,cream)
        # Corner bumpers are replaceable. The top 4.8 cm stays free for the
        # rubber pad and the player's grasp.
        for side in (-1,1):
            q=p+Y*side*(width*.5-4.8)
            box(q+n*.12+Z*(h*.5),(.81,7.27,h-10.7),'333933')
            box(q+n*.56+Z*(hi-6.55),(.27,6.4,9.43),amber)
            box(q+n*.56+Z*(hi-13.84),(.27,6.4,2.74),cream)
            for z in (10.,h-22.):corner_fastener(q+n*.5+Z*z,n)
            # Rubber plinth over a pinned steel foot.
            chamfer(q-n*2.64+Z*3.93,(7.5,10.2,7.66),'353d38','Rubber',1.12)
        # Reveal the width of the obstacle on approach from the other lanes.
        end=Vector((x,y+width*.5*s,0))
        box(end+Y*.12*s+Z*h*.5,(depth-9,.6,5.2),colour)
        for i in range(-1,2):
            box(end+X*(i*4.2)+Y*s*.62+Z*h*.5,(2.06,.51,3.5),cream)
        for qs in (-1,1):
            box(end+X*qs*(depth*.5-4.)+Y*s*.32+Z*h*.5,(4.83,.84,h-9.74),'333933')
    # Low shoe marks are paint. No new collision or secondary landing surface.
    for side in (-1,1):
        b=f-X*26+Y*(width*.5+9)*side+Z*.746
        for i in range(4):box(b+X*(12*i),(6.63,4.5,.24),amber,'RoadPaint')


def stair(x,y,h,index):
    # Longest side faces the running lanes. Uprights brace the carcass under
    # one continuous pad. Mark both take-off and descent edges.
    colour=('486c63','3d605b','335159','8c5933','98432d')[index]
    for s in (-1,1):
        p=Vector((x,y+s*117,0))
        n=Y*s
        box(p+Z*(h-11.5)+n*.32,(179.6,1.14,14.87),colour)
        if h>60:
            box(p+Z*h*.57+n*.08,(78,.23,40),colour)
            for k in (-1,1):box(p+Z*h*.57+X*36*k+n*.24,(1.75,.43,34.),cream)
        for k in (-1,1):
            support=p+X*k*85.
            box(support+n*.68+Z*(h*.5-1.7),(8.56,1.9,h-6),'303733')
            for z in (9.,h-11.):corner_fastener(support+n*1.58+Z*z,n)
            box(support+Z*5.+n*1.14,(11,2.1,9.),'444740','Rubber')
        for j in range(3):
            m=p+Z*(h-11.)+X*(52+7.4*j)+n*1.
            face([m-X*1.9-Z*4.96,m+X*1.9-Z*4.96,m+X*5.43+Z*4.96,m+X*1.63+Z*4.96],cream)
        end=Vector((x+90.5*s,y,h-8.8))
        box(end+X*.57*s,(1.1,222,6.67),amber)
        for j in (-1,1):box(end+Y*87*j+X*1.19*s,(.29,28,6.05),cream)
        for j in range(0,int(h-23),64):
            box((x+90.91*s,y,j+13),(1.6,225,4.45),'454940')

def pallet(origin,index,tier):
    # A 105 cm shipping unit contains the bearers, deck and reinforced lid.
    # Place each upper unit directly on the lower lid, not on a decorative strap.
    p=Vector(origin)
    start=len(planes)
    wood=('8e734d','967d52','7e704d','89714f','92764f')[index]
    rail=('385352','334b48','694a2d','364e48','52523a')[index]
    r=random.Random(138+index*5+tier)
    for side in (-1,0,1):
        box(p+Y*(side*47)+Z*5.9,(99.4,13.45,11.8),'896e4e','Wood')
    for k in range(7):
        box(p+X*(k-3)*14.31+Z*13.7,(13.68,120.,3.8),dye('b59567',r.uniform(.88,1.03)),'Wood')
    box(p+Z*57.6,(91,110.,84.),'4f4231','Wood')
    for side in (-1,1):
        for i in range(7):
            a=p+Y*(i-3)*15.14+X*(side*46.1)
            box(a+Z*57.5,(1.8,14.77,82.55),dye(wood,r.uniform(.865,1.13)),'Wood')
        for i in range(6):
            a=p+X*(i-2.5)*15.02+Y*(side*55.7)
            box(a+Z*57.47,(14.76,2,82.71),dye(wood,r.uniform(.865,1.13)),'Wood')
        for jj in (-1,1):
            corner=p+Y*(jj*53.36)+X*(side*43.81)
            box(corner+X*side*3.9+Z*58.,(2.,9.,79.),rail)
            box(corner+Y*jj*3.9+Z*58.,(10.,2.,79.),rail)
            for z in (25.,88.):
                pipe(corner+X*side*4.79+Z*z,corner+X*side*5.55+Z*z,1.09,'8c866d',n=6)
        for xx in (-26.,26.):
            box(p+Y*side*57.19+X*xx+Z*59.,(4.34,.96,83.5),'313630','Rubber')
            box(p+Y*side*57.97+X*xx+Z*77.,(5.12,1.26,6.2),'7c7a66')
        for a in (-34.,34.):
            box(p+X*side*47.72+Y*a+Z*59.,(1.46,4.2,83.5),'36342c','Rubber')
            box(p+X*side*48.8+Y*a+Z*54.,(.88,5.36,5.2),'858672')
        ticket=p+X*side*47.22+Y*12.*side+Z*71.
        box(ticket,(.55,28.3,18.6),'d6c9a4','Rubber')
        box(ticket+X*.36*side+Z*6.37,(.3,27.6,4.96),rail)
        for j in range(6):
            box(ticket+X*.34*side+Y*(j*1.16-10)-Z*3,(.24,.42+.16*(j%2),6.7),'3a3932')
        sign('0'+str(index+1),ticket+X*.55*side+Y*(6*side)-Z*2.2,11.2,8.14,'3c3c31',-Y*side,Z)
        # Paired black handling arrows and a floor bar.
        for j in (-1,1):
            q=p+X*side*47.19+Y*(21.14*(-side)+j*3.12)+Z*70.
            box(q,(.44,1.6,10.12),'3f392c')
            face([q+X*.28*side+Y*2.68+Z*4,q+X*.28*side-Y*2.68+Z*4,q+X*.28*side+Z*9],'3f392c')
        box(p+X*side*47.19-Y*side*21.14+Z*62.8,(.43,13.,1.6),'3f392c')
    chamfer(p+Z*18.6,(98.,117.,6.),'9c8258','Wood',1.12)
    chamfer(p+Z*96.8,(98.,117.,5.4),'a18c65','Wood',1.12)
    box(p+Z*100.23,(98.47,117.53,1.46),'4a4537','Rubber')
    for j in range(-3,4):
        box(p+X*j*14.12+Z*102.98,(13.78,117.12,4.04),dye('aa9066',r.uniform(.91,1.033)),'Wood')
    xyz=np.array([v for pts,_,_,_ in planes[start:] for v in pts])-np.array(p)
    assert np.allclose([xyz[:,2].min(),xyz[:,2].max()],[0.,105.],atol=.001)
    assert np.all(np.max(np.abs(xyz[:,:2]),axis=0)<=[50.21,60.1])


# Keep the existing ridge line. A sleeve on its eastern corner shows the same
# onshore breeze as the trees. U is the distance from the sewn-in wire hoop.
def weather_vane(x,y,z):
    foot=Vector((x,y,z))
    boom=foot+Z*172
    pipe(foot-Z*9,boom+Z*8,4.7,'5a605a',n=9,r2=3.6)
    box(foot,(37,42,15),coal)
    for j in (-1,1):
        pipe(foot+Y*52*j-Z*(13*j+2),foot+Z*68,2.4,bolts,n=7)
    for h in (-8,7):pipe(boom+Z*h,boom+Z*(h+4),6.8,coal,n=9)
    flow=Vector((.60,.80,0.))
    across=Vector((.80,-.60,0.))
    ring=boom+flow*49
    n=20; steps=25; radius=28.
    circle=[across*cos(2*pi*i/n)+Z*sin(2*pi*i/n) for i in range(n)]
    prev=[ring+v*radius for v in circle]
    for i,p in enumerate(prev):
        pipe(p,prev[(i+1)%n],1.26,bolts,n=6,caps=False)
        if i%5==0:pipe(boom,p,.92,bolts,n=5)
    for j in range(1,steps+1):
        t=j/steps
        c=ring+flow*(209*t)+across*(6*t*t)-Z*(40*t*t+9*t)
        row=[c+v*((28-17*t)+1.63*t*sin(2*pi*i/5-11*t)) for i,v in enumerate(circle)]
        tint='e9561f' if ((j-1)//5)%2==0 else 'eee3cf'
        for i in range(n):
            k=(i+1)%n
            col=dye(tint,.96-.07*(i%2)-(.08 if j%5==0 else 0))
            face([prev[i],row[i],row[k],prev[k]],col,'Windsock',
                 [((j-1)/steps,i/n),(t,i/n),(t,(i+1)/n),((j-1)/steps,(i+1)/n)])
        prev=row


def yard_fascia(x,y,w,h,d,number):
    # Gutters, lapped metal trim, ridge flashing and a divided ventilation plate.
    ident=paint if number=='06' else '85432d'
    for s in (-1,1):
        a=Vector((x-51,y+s*(w*.5+32),h+13))
        beam(a,(x-51,y,h+190),25,24,bolts)
        pipe(a+Z*2,a+Z*2+X*(d+114),10.8,'49514d',n=8)
        for j in range(5):
            p=a+X*(37+j*d*.24)
            box(p-Z*8,(19,34,13),coal)
        # Return the open ends to the old rain leaders.
        p=Vector((x-76,y+s*556,623.))
        q=a-X*25+Z*2
        pipe(a+Z*2,q,11,'514c43',n=9)
        pipe(q,p,11,'514c43',n=9)
    box((x+d/2,y,h+193),(d+97,38,15),'444f50')
    box((x-91,y,h+77),(13,301,92),coal)
    for j in range(7):
        box((x-101,y,h+44+11*j),(12,284,4),'7f8b83')
    # The large two-line stencil fits above the heating main from the start.
    box((x-54,y+410,292),(22,156,211),ident)
    sign(number,(x-67,y+410,302),102,111,cream,typeface='BarlowCondensed-Bold')
    box((x-69,y+410,213),(4,155,18),amber)
    box((x-202,y,441),(13,662,86),'313d3b')
    box((x-211,y,442),(6,645,78),ident)
    for s in (-1,1):
        box((x-216,y+s*294,441),(5,15,82),cream)
        for r in (-1,1):box((x-211,y+246*s,441+35*r),(10,124,3),bolts)
        beam((x-81,y+s*250,362),(x-191,y+s*250,437),7,7,coal)
    title='装备库' if number=='06' else '检修库'
    sign(title,(x-216,y,442),204,56,cream,typeface='DispatchHeavy')
    for s in (-1,1):
        for k in range(3):
            box((x-93,y+s*176,296+30*k),(6,74,16),'434943')
            box((x-98,y+s*176,296+30*k),(6,69,12),'5a6f71','Glass')
    if number=='06':weather_vane(x+132,y+w*.395,h+53)


def watch_house(cx,cy):
    # Each insulated pane has an outer frame, lower kick-panel and drip cap.
    p=Vector((cx-207,cy,824))
    for i in range(-3,4):
        col=('384749','35494c','465a5c','4a615f')[i%4]
        if i in (-3,3):col='536358'
        box(p+Y*i*60,(6,54,136),col,'Glass')
        box(p+Y*(i*60-28),(9,5,146),'2b393a')
        box(p+Y*i*60+Z*50-X*5,(6,57,6),'51564e')
    for h in (-71,74):box(p+Z*h-X*4,(16,435,9),'2c3533')
    box((cx-215,cy,716),(34,442,55),paint)
    for s in (-1,1):
        box((cx,cy+s*225,717),(404,24,54),paint)
        box((cx-210,cy+216*s,796),(22,19,222),'2e3e3b')
        for h in (705,734):
            box((cx-233,cy+s*178,h),(5,41,7),amber)
    # Bolt the number to the front of the X-brace. The original was behind it.
    plate=Vector((cx-200,cy,507))
    for dz in (-96,96):box(plate+Z*dz+X*15,(21,348,13),coal)
    box(plate,(14,299,243),coal)
    box(plate-X*7,(4,284,228),paint)
    box(plate-X*10-Z*83,(4,282,51),'bc4e2d')
    sign('R6',plate-X*12+Z*22,167,140,cream,typeface='BarlowCondensed-Bold')
    sign('观察塔',plate-X*14-Z*83,119,33,cream,typeface='DispatchHeavy')
    for s in (-1,1):
        for h in (-92,87):corner_fastener(plate-X*13+Y*(130*s)+Z*h,-X)
        # Sealed pair of work lamps, each aimed down at the course.
        a=Vector((cx-250,cy+s*171,887))
        beam(a+X*43+Z*19,a,8,6,coal)
        box(a,(27,80,15),coal)
        box(a-Z*7-X*4,(21,70,4),'d8d4ae','Glow')


def west_elevation():
    # Raised, supported fascia on the return side. Leave sightlines through the
    # finish gantry, and the ground-level strip clear for the way back.
    for y in (-444,-175,175,444):
        p=Vector((-1449,y,453))
        beam(p,p+Z*115,11,10,coal)
        beam(p-X*98,p+Z*83,9,8,coal)
    p=Vector((-1431,0,515))
    box(p,(26,1018,116),coal)
    box(p+X*12,(9,1002,98),'2c4b4c')
    box(p+X*16+Z*52,(21,1018,9),'859390')
    box(p+X*16-Z*50,(21,1018,9),'636957')
    for s in (-1,1):
        box(p+X*18+Y*398*s,(6,197,91),umber)
        sign('06',p+X*23+Y*398*s,80,68,cream,-Y,Z,typeface='BarlowCondensed-Bold')
    sign('北岭训练基地',p+X*20,463,68,cream,-Y,Z,typeface='DispatchHeavy')
    for j in (-1,1):
        p=Vector((-1430,529*j,213))
        box(p,(17,352,239),'464f4d')
        for i in range(-2,3):
            q=p+X*11+Y*i*66+Z*31
            box(q,(11,61,157),'354b4c','Glass')
            box(q+X*7+Z*30,(6,63,6),bolts)
            box(q+X*7-Y*31,(6,4,163),'686f63')
        box(p+X*18-Z*49,(24,351,11),coal)
        box(p-Z*93+X*7,(18,349,49),paint)
