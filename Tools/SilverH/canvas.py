"""Cropped bolero, its high folded stand and a rib-knit underlayer."""
from tailor import *
from form import bodypoint
def jersey():
    levels=[1067,1086,1104,1114,1121,1130,1136,1141,1149,1155,1170,1192,1220,1250,1278,1302,1325,1345,1362,1376,1391,1408,1421,1430,1438,1446,1455,1465,1474]
    def at(y,a,plus=0):
        v=bodypoint(y,a,4)
        x,h,d=v
        crest=bell(y-1415+20*cos(a),8)
        diag=4.5*fold(y-1380+30*cos(a)+.5*x,14)*bell(x-11,52)*step(.41,.8,cos(a))
        drift=2.4*fold(y-1136+8*sin(a*2+.4),9)+1.4*fold(y-1116+6*sin(a-.6),7)
        p=drift+diag+3*crest+plus
        p-=6.2*step(1121,1095,y)
        p-=8.2*step(.4,.85,abs(sin(a)))*step(1150,1250,y)*step(1454,1426,y)
        return x+p*sin(a),h,d+p*cos(a)
    panel('Base · knit',[[at(y,a)for a in angles(48)]for y in levels],'shirt',KNIT,'coat',0,'base-knit',wrap=True,reduce=(2,2))
    def neck(a,y,w,d):
        fold=1.3*sin(3*a+.025*y)+.8*cos(5*a-.035*y)
        return ((w+fold)*sin(a),y+13*step(1442,1486,y)-4*cos(a)-1.5*sin(2*a+.56),-3+(d+fold)*cos(a))
    stack=[(1418,58,57),(1429,55,54),(1434,53,53),(1443,52,52),(1453,51,51),
           (1462,50,50),(1472,50,50),(1480,51,51),(1484,50,50),(1486,48,48),
           (1486,44,44),(1484,42,43),(1475,41,42),(1462,41,43)]
    panel('Roll neck',[[neck(a,*row)for a in angles(56)]for row in stack],'knit',KNIT,'coat',0,'stand-rib',wrap=True,reduce=(1,2))
    path('Wool · neck binding',[[neck(a,1432-j*2,55,55)for a in interval(0,tau,56)] for j in range(2)],1.31,'crease',KNIT,'coat',0,'neck-seam',n=4,reduce=(2,1))
    # Short ribs belong to the cloth. Higher frequencies are shaded in material space.
    ribs=[[neck(a,y,w+.19,d+.19)for y,w,d in stack[1:11]]for a in angles(81)]
    path('Wool · raised knits',ribs,.47,'thread',KNIT,'coat',0,'knit-row',n=4,detail=True)
    path('Wool · neck yoke',[at(1403-12*cos(a),a,1)for a in interval(-1.1,1.1,35)],1.1,'thread',KNIT,'coat',0,n=4,detail=True)
# y, half-breadth, front, back, opening x
section=[
 (1126,132,102,108,49),(1130,131,101,107,48),(1145,127,99,103,46),
 (1160,123,96,99,44),(1164,121,94,96,43),(1188,118,94,95,39),
 (1215,120,97,98,36),(1248,124,105,99,33),(1282,130,131,100,30),
 (1304,134,140,100,29),(1325,135,133,98,29),(1348,137,121,94,30),
 (1365,142,110,92,34),(1385,146,101,88,43),(1406,146,91,80,55),
 (1420,148,88,82,62),(1432,142,79,77,61),(1441,125,72,69,54),(1448,85,65,60,47)]
def opening(y):
    w,f,b,x=sample(section,y)
    return math.asin((x/w)**(1/.925))
def shell(y,a,delta=0):
    w,f,b,_=sample(section,y)
    az=cos(a);sx=sin(a);z=powz(az,.957);u=powz(sx,.925)
    x=w*u
    d=(f-b)*.5+z*(f+b)*.5
    high=step(1154,1182,y)
    under=step(1408,1428,y)
    # Shoulder slopes, contoured waist, two axillary folds and back pleats.
    t=abs(a)
    ga=abs(circle(a))
    s=1 if a>0 else -1
    oscillate=(2.5*sin(.018*y+5*a)+1.85*cos(11*a+.008*y)+1.8*sin(17*a-.015*y+s))*high
    ridge=5.5*fold(y-1224-123*(ga-1.59)-s*6,15)*bell(ga-1.53,.51)
    ridge+=3.6*fold(y-1258-89*(ga-1.62)+s*10,18)*bell(ga-1.52,.45)
    ridge+=3.3*fold(y-1280+54*(ga-1.82),21)*bell(ga-2.22,.75)
    ridge+=6.4*fold(y-1330+36*abs(ga-1.17)+s*5,19)*bell(ga-1.34,.47)
    ridge+=6*fold(y-1235+170*(ga-.72)-s*4,19)*bell(y-1226,73)*bell(ga-.79,.39)
    ridge+=3*fold(y-1190+220*(ga-2.67),28)*bell(y-1240,125)*bell(ga-2.52,.37)
    ridge+=3.8*fold(y-1168+15*cos(a*3.1+.3),14)*bell(y-1170,38)*bell(ga-1.94,.71)
    # Under the shoulder pads two strips compress instead of floating off the fabric.
    load=-4.9*bell(abs(x)-102,17)*step(1220,1340,y)*step(1455,1430,y)
    # Pull from the cross-body strap, meeting the zipper panel and hem.
    line=abs(y-(1313+.91*x))
    lane=step(.11,.68,az)*step(1167,1203,y)*step(1427,1396,y)
    pressure=-4.1*bell(line,22)*lane
    ridge+=3.3*fold(line-25,15)*lane*bell(x+18,104)
    ridge+=4.1*fold(y-1199-1.4*(abs(x)-80),18)*step(.36,.7,az)*bell(abs(x)-86,51)
    ridge+=3.7*fold(y-1174+26*sin(a*3+s*.23),12)*bell(y-1181,38)
    r=(1.28*ridge+.81*oscillate)*high*step(1444,1407,y)+load+pressure+delta
    d+=r*az
    x+=sx*r
    yy=y+3*bell(y-1430,32)*powz(abs(u),2)+1.8*sin(a*3+.4)*bell(y-1290,133)+3.7*cos(2*a-.2)*step(1200,1137,y)
    # Stop the sand panel below the inside face of the stand.
    t=step(1384,1449,y)*step(1.12,.58,ga)
    return x+25*t*s,yy-15*t,d-14*t
def front(y,s,t,n=0):
    return shell(y,s*mix(opening(y),pi,t),n)
def seam(n,ys,ang,dye,rad,ident='shell-seam',g=COAT,extra=False):
    pts=[shell(y,ang(y) if callable(ang) else ang,rad*.49)for y in ys]
    return path(n,pts,rad,dye,g,'coat',0,ident,n=5,detail=extra,reduce=(2,2))
def coat():
    ys=[1126,1128,1135,1148,1156,1159,1162,1166,1173,1182,1192,1201,1210,1219,1228,
        1238,1248,1258,1268,1277,1285,1293,1301,1309,1317,1325,1333,1341,1350,1359,1369,
        1379,1389,1399,1408,1416,1422,1428,1434,1440,1446,1448]
    for side in (1,-1):
        l=rot(side)
        def at(y,t,r=0):return front(y,side,t,r)
        def row(y,r=0):
            return [at(y,u,r) for u in interval(0,1,36)]
        inside=[row(1143,-5.8),row(1129,-5.3),row(1126,-4.5)]
        cover=panel(l+' · body',inside+[row(y)for y in ys],'jacket',COAT,'coat',0,'mantle-tuck',flip=side<0,reduce=(2,2))
        # Turned opening and fastening tape.
        points=[]
        for y in ys:
            x,h,d=at(y,0)
            points.append([(x+side*u,h,d+q)for u,q in [(5,2),(1,2),(-2,1.5),(-2,-1),(-1,-3),(1,-5),(11,-7)]])
        panel(l+' · facing',points,'zip',COAT,'coat',0,'front-return',flip=side>0,reduce=(3,2))
        path(l+' · zip-tape stitch',[[at(y,u,1.65)for y in ys[:29]]for u in [.006,.024]],.84,'seam',COAT,'coat',0,'mantle-seam',n=4,detail=True)
        seam(l+' · body stitch',ys,lambda y:side*(opening(y)+.041),'seam',.76,extra=True)
        seam(l+' · placket',ys,lambda y:side*(opening(y)+.056),'linen',.51,extra=True)
        ys2=interval(1132,1347,42)
        seam(l+' · teeth back',ys2,lambda y:side*opening(y),'gunmetal',1.27,'fastener')
        teeth=[]
        for y in ys2:
            x,h,d=at(y,0)
            teeth.append([(x+side*k,h+side,d+2.)for k in [-2,0,2]])
        path(l+' · teeth',teeth,.81,'alloy',COAT,'coat',0,n=5,detail=True)
        for j in [0,1]:
            levels=ys[:-7]if j==0 else ys[:26]
            def a(y):return side*((.565+bell(y-1162,99)*.05)if j==0 else 1.594+.09*sin(.016*y))
            seam(l+' · shaping dart '+str(j),levels,a,'seam',1.14 if j==0 else .84)
            seam(l+' · pressed edge '+str(j),levels,lambda y:a(y)+.02,'linen',.66,extra=True)
        for j,y in enumerate([1129,1158,1161]):
            path(l+' · hem '+str(j),row(y,.6),.9 if j==1 else .58,'seam' if j==1 else 'linen',COAT,'coat',0,'tailor-hem',n=5,detail=j!=1)
        for j in range(2):
            pts=[]
            for t in interval(0,1,46):
                y=1351+7*cos(pi*t)**2-6*t+3.1*j
                pts.append(at(y,t,1.))
            path(l+' · yoke '+str(j),pts,1.32 if not j else .71,'seam' if not j else 'linen',COAT,'coat',0,'tailor-yoke',n=5,detail=bool(j))
        # Zip end and narrow end tab at the bottom of the free edge.
        x,h,d=at(1146,0)
        stud(l+' · stop',(x+side*6,h,d+1.6),(1,0,-side*.3),(-side*.13,1,-.1),3.3,13,1.32,'zip',COAT,'coat',0,'zip-stop',.37)
        if side>0:
            stud('Slider',(x-1,h-8,d+2.6),(1,0,-.3),(0,1,0),4.2,6.5,2.2,'gunmetal',COAT,'coat',0,'zip-slider',.39)
            stitch_loop('Pull',lambda a,b:(x-2+a,h-18+b,d+5.3),[3.,8],1.14,'alloy',COAT,'coat',0,'zip-handle',1.4)

def collar():
    # A low neck seam climbs into the flared corners. The lining is a real
    # inner surface, with a rolled orange lip and a pair of press studs.
    stations=[
        [(29,1351,116),(39,1379,111),(54,1400,101),(79,1428,87),(119,1458,67)],
        [(42,1388,97),(48,1403,90),(63,1425,75),(86,1445,60),(117,1473,46)],
        [(58,1416,67),(65,1430,58),(76,1445,44),(92,1461,33),(111,1487,14)],
        [(74,1432,22),(75,1445,16),(81,1453,9),(90,1470,1),(95,1496,-19)],
        [(72,1433,-28),(78,1444,-32),(82,1458,-36),(78,1472,-44),(68,1500,-64)],
        [(60,1429,-59),(53,1440,-63),(49,1455,-67),(47,1479,-74),(38,1504,-86)],
        [(0,1428,-76),(0,1438,-79),(0,1450,-82),(0,1479,-84),(0,1506,-94)]
    ]
    for s in (-1,1):
        label=rot(s)
        def point(t,u,b=0):
            x,y,d=spline([spline(q,u)for q in stations],t)
            a=1.1+2.04*t
            ripple=bell(t-.68,.23)*6.2*fold(y-1454+56*(t-.62)-s*1.2,9)
            ripple+=3.8*bell(t-.55,.41)*fold(y-1477-39*(t-.45),18)
            tilt=clamp(1.17-t*2.08)
            return (s*(x+sin(a)*(b+ripple)),y-b*.6*tilt,d+cos(a)*(b+ripple)+tilt*b*.36)
        def edge(t,u,b=0):
            x,y,d=point(t,u,b)
            return x,y,d+step(.34,0,t)*(4.1*(1-u)+2.)
        T=interval(0,1,24);U=interval(0,1,16)
        panel(label+' · collar',[[edge(t,u,2.4)for t in T]for u in U],'buff',COLLAR,'coat',0,'mantle-shell',flip=s<0,reduce=(2,2))
        panel(label+' · body lining',[[edge(t,u,-2.4)for t in T]for u in U],'lining',COLLAR,'coat',0,'mantle-stand',flip=s>0,reduce=(2,2))
        def lip(t,b):
            if t<=1:return edge(0,t,b)
            return edge(t-1,1,b)
        above=interval(0,1,19)+interval(1.026,2,24)
        panel(label+' · folded edge',[[lip(t,k) for k in [-2.47,-1.5,0,1.75,2.5]]for t in above],'rust',COLLAR,'coat',0,'mantle-binding',flip=s<0,reduce=(2,2))
        path(label+' · tangerine edge',[lip(t,0)for t in above],3.52,'orange',COLLAR,'coat',0,'mantle-rim',n=9,reduce=(2,2))
        path(label+' · soft trim',[lip(t,-1.68)for t in above],1.68,'orange2',COLLAR,'coat',0,'mantle-rim-line',n=5,detail=True)
        for offset,col,k in [(.04,'seam',2.75),(.062,'linen',2.87),(.032,'black',-2.61)]:
            path(label+' · lining stitch',[edge(offset,u,k) for u in interval(.1,.97,20)]+[edge(t,.97,k) for t in interval(offset+.03,1,24)],.71,col,COLLAR,'coat',0,n=5,detail=True)
        x,h,d=edge(.041,.864,-2.55)
        # A press stud on the inner face of each flare.
        u=Vector((.68*s,.52,-.4));v=Vector((-.34*s,.4,-.8));norm=u.cross(v).normalized()*s
        for j,(r,z,dy)in enumerate([(4.1,.0,'nickel'),(2.9,.76,'gunmetal'),(1.7,1.03,'black')]):
            stud(label+' · snap '+str(j),Vector((x,h,d))+norm*z,u,v,r,r,.91 if not j else .65,dy,COLLAR,'coat',0,'mantle-pin',.99,n=14,detail=j>1)
