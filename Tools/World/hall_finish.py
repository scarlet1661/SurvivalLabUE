"""Main hall 1F/B1/2F trims. Keep the original masonry, doors and floor collision.
Blender -b --factory-startup -P Tools/World/hall_finish.py -- Saved/Hall72
All coordinates in cm, relative to the dispatch origin.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,Vector as V,rng,dye,face,box,pipe,beam,planes,export,pi,sin,cos

rng.seed(720051)
oak, dark, brass, ash = '985f3d','443d34','d7ac63','c89d66'
tide, green, putty = '257274','244f4d','ded1ad'
steel,iron,black,light = '677573','384642','202d2b','bfd1cb'
amber,oxide = 'e4a74b','9c4c27'

def finish(name):
    count=sum(len(f[0])-2 for f in planes)
    names={f[2] for f in planes}
    print('HALL_BUILD',name,count,names)
    assert count and count<32000 and len(names)<=6
    export('SM_Hall'+name)

def tracks(points,base,half=27,col='686453'):
    # Parallel broken tyre lines. Edges taper rather than turning into navigation paint.
    for offset in (-half,half):
        for a,b in zip(points,points[1:]):
            p=V((*a,base));q=V((*b,base));f=(q-p).normalized()
            r=Z.cross(f); p+=offset*r
            length=(V(b)-V(a)).length
            t=rng.uniform(0,6)
            while t<length-7:
                width=rng.uniform(.9,2.9)
                ds=min(length-t,rng.uniform(13,53))
                hue=dye(col,rng.uniform(.87,1.22))
                u=p+f*t;v=u+f*ds
                face([u-r*width,v-r*width*.55,v+r*width,u+r*.7],hue,'RoadPaint')
                t+=ds+rng.uniform(.2,8)

def mat(x,y,w,d,z):
    box((x,y,z+.17),(w,d,.32),black,'Rubber')
    for i in range(-int(d/18)+1,int(d/18)):
        box((x,y+9*i,z+.46),(w-11,5,.34),dye(iron,rng.uniform(.72,1.11)),'Rubber')
    for s in (-1,1):box((x+s*(w/2-3),y,z+.4),(4,d-4,.28),steel)

def jamb(x,side,radius):
    # Dressed faces stop short of the opening (existing pile caps at 268).
    wood=side==1
    mat='Wood' if wood else 'Enamel'
    tint=oak if wood else tide
    for d in (-1,1):
        xc=x+d*radius
        box((xc,side*542,133),(18,11,266),tint,mat)
        box((xc+d*5,side*535,133),(3,5,265),ash if wood else light)
        box((xc,side*541,31),(20,15,61),dark if wood else steel)
        for z in (58,104,248):box((xc,side*539,z),(19,13,4),brass)
    box((x,side*542,270),(radius*2+18,11,8),tint,mat)
    box((x,side*536,266),(radius*2+9,6,3),brass)
    box((x,side*560,1.01),(radius*2-16,14,.62),steel)
    box((x,side*557,1.39),(radius*2-17,2,.2),brass)

def office():
    mat(-205,0,257,433,.71)
    for s in (-1,1):
        jamb(475,s,225)
        jamb(1970,s,190)
        for a,b in [(-344,207),(741,1738),(2200,2473)]:
            # 1F dado is already clad out to Y=549. Preserve existing directory.
            n=round((b-a)/60)
            width=(b-a)/n
            for i in range(n):
                x=a+(i+.5)*width
                box((x,546*s,58),(width-1.3,5,89),dye(oak if s>0 else tide,rng.uniform(.84,1.08)),'Wood' if s>0 else 'Enamel')
                box((x,542*s,57),(width-9,4,75),dye(oak if s>0 else tide,.82),'Wood' if s>0 else 'Enamel')
                box((x,539*s,36),(width-3,3,12),dark if s>0 else steel)
            box(((a+b)*.5,s*542,106),(b-a,12,10),ash if s>0 else light)
            box(((a+b)*.5,s*544,11),(b-a,11,18),dark)
            for i in range(int((b-a)/19)):
                box((rng.uniform(a+9,b-9),s*537.3,rng.uniform(32,40)),(rng.uniform(4,17),.8,rng.uniform(.3,1.7)),steel if s<0 else ash)
    # Bank of file-card drawers: outside the swing and out of the accessible aisle.
    for s in (-1,1):
        y=1440+s*222
        for side in (-1,1):
            box((2490+side*17,y,132),(10,24,264),oak,'Wood')
            for z in (24,96,233):
                box((2490+side*22,y,z),(4,24,7),brass)
    for k in range(3):
        x=3048+k*740
        box((x,1228,93),(105,9,186),dark,'Wood')
        for col in range(-1,2):
            for row in range(6):
                u=x+col*33; h=21+29*row
                box((u,1234,h),(31,5,27),dye(oak,rng.uniform(.83,1.17)),'Wood')
                box((u,1237,h+4),(20,3,8),brass)
                box((u,1239,h+4),(16,1,5),putty)
                box((u,1239,h-5),(14,5,3),dark)
    tracks([(1990,342),(1990,1208),(2034,1324),(2150,1426),(3550,1426),(3725,1450),(4660,1450)],1.082)
    tracks([(507,424),(504,790),(555,893),(741,936)],.987)
    for side in (-1,1):
        for x in range(84,2220,193):
            box((x,side*306,.82),(190,14,.19),green,'RoadPaint')
            box((x,side*291,.85),(190,3,.19),brass,'RoadPaint')
    finish('Register')

def damp(x,y,z,side):
    # Narrow mineral trails directly below branch joints. Height shrinks away
    # from the leak, finishing at the drain rather than across the whole wall.
    for i in range(-7,8):
        w=rng.uniform(.6,3.2)
        u=x+i*3.1
        h=rng.uniform(.46,1.)*(1-.052*abs(i))*(z+310)
        tone=rng.choice(('857057','5e5845','956847','6d7462'))
        p=[(u-w/2,y,z),(u+w/2,y,z),(u+w*.2,y,z-h),(u-w*.1,y,z-h)]
        face(p if side<0 else p[::-1],tone,'Concrete')

def service():
    # No changes to either access shutter, first-person travel or the floor stencil.
    for s in (-1,1):
        for i in range(20):
            x=2519+38*i
            z=-16*(i+1)
            box((x,s*231,z+15.5),(38,5,29),steel)
            box((x,s*230,z+30),(38,6,4),amber)
            box((x-2,s*175,z+.27),(8,85,.38),iron,'Rubber')
            if i in (0,1,18,19):box((x+9,s*146,z+.32),(3,136,.55),amber,'RoadPaint')
        a=V((2465,220*s,97));b=V((3270,220*s,-223))
        for t in (0,.2,.4,.6,.8):
            pipe(a.lerp(b,t+.019),a.lerp(b,t+.188),4.38,brass if t in (0,.8) else light,n=12)
        # Metal grates occupy the outer 30 cm below the overhead pipe.
        for j in range(12):
            x=3342+151*j
            box((x,s*193,-319.14),(149,29,.41),black,'Rubber')
            for dy in (-14,14):box((x,s*(193+dy),-318.98),(151,2,.8),steel)
            for k in range(-6,7):
                box((x+k*11.7,s*193,-318.99),(4,26,.56),dye(steel,rng.uniform(.74,1.1)))
        for x in [3720,4380,4940]:
            # Frosted strip behind the old bare emitters. Guards are supported
            # by the original column and terminate above the service skirting.
            box((x,s*217,-145),(26,2,86),'707d77','Glow')
            for dx in (-14,14):
                box((x+dx,s*220,-145),(3,10,94),iron)
            for z in range(-190,-98,15):
                box((x,s*215,z),(31,4,3),iron)
            box((x,s*222,-262),(54,11,112),amber)
            for z in (-303,-278,-253,-228):
                beam((x-25,s*215,z-8),(x+25,s*215,z+8),10,2,black)
            for u in (-1,1):
                box((x+u*30,s*227,-152),(5,8,292),iron)
        for a,b in [(3262,3676),(3764,4336),(4424,4895),(4980,5168)]:
            box(((a+b)/2,s*231,-285),(b-a,6,46),green)
            box(((a+b)/2,s*227,-263),(b-a,4,7),amber)
            box(((a+b)/2,s*230,-310),(b-a,9,18),iron)
            for x in range(a+19,b-12,96):
                box((x,s*227,-287),(4,4,36),steel)
        for x in (3458,4504,5040):
            # Branch flange and scale under the sleeve, no hanging cables.
            for dx in (-9,9):
                pipe((x+dx-2,224*s,-76),(x+dx+2,224*s,-76),8.8,oxide,n=8)
            pipe((x,224*s,-76),(x,234*s,-76),6,oxide,n=8)
            if (x==4504)==(s<0):damp(x,s*234.8,-84,s)
    # While retaining the existing 1F arrows, break up tread wear at both ends.
    for i in range(20):
        x=2519+38*i; z=-16*(i+1)
        for k in range(4):
            box((x+rng.uniform(-10,6),rng.uniform(-111,111),z+.28),(rng.uniform(3,8),rng.uniform(12,33),.2),dye('8b887c',rng.uniform(.82,1.15)),'Concrete')
    finish('Sump')

def upper():
    # Architraves bridge radial seams at the actual west stair and cross hall.
    for low,high,sill,head in [(-1662,-1415,352,501),(-1300,-883,627,787)]:
        y=(low+high)/2
        box((-820,y,sill-7),(35,high-low+36,13),dark)
        box((-823,y,head+4),(22,high-low+21,10),iron)
        for k in (low,high):box((-824,k,(sill+head)/2),(13,13,head-sill+7),green)
    for y in (-885,-575):
        box((-373,y,646),(27,12,284),tide)
        for h in (532,675,757):box((-373,y,h),(29,16,9),brass)
    box((-373,-730,790),(26,315,10),green)
    for x,d,z0 in ((-509,-1,0),(-725,1,252)):
        for i in range(14):
            y=(-874 if d==-1 else -1378)+d*(18+i*36)
            z=z0+18*(i+1)
            for s in (-1,1):
                box((x+s*96,y,z+8),(5,36,24),green)
                box((x+s*96,y,z+20),(6,36,3),brass)
            if i in (0,13):
                for side in (-1,1):box((x+side*78,y-d*8,z+.37),(13,5,.45),'85876e','Glow')
                box((x,y-d*9,z+.32),(186,4,.35),iron,'Rubber')
            else:
                box((x,y-d*5,z+.31),(86+rng.uniform(-21,18),4,.28),steel,'Concrete')
        for s in (-1,1):
            a=V((x+88*s,-874 if d==-1 else -1378,z0+99));b=a+V((0,d*504,252))
            for t in (0.,.28,.61,.83):
                pipe(a.lerp(b,t+.02),a.lerp(b,t+.148),3.78,ash,n=10)
    # Spandrel cap, radiator guards and sill drip return align to the original seven bays.
    for s in (-1,1):
        for i in range(7):
            x=59+790*i
            box((x,1772*s,586),(634,39,9),oak,'Wood')
            box((x,1753*s,584),(640,5,5),brass)
            box((x,1786*s,778),(629,16,6),green)
            for j in (-1,1):
                box((x+j*307,1783*s,686),(12,13,188),green)
                box((x+j*273,1780*s,544),(34,10,81),oak,'Wood')
        # Inlaid strips in the upper work aisles don't pass across stair markings.
        for y in (288,620,1612):
            box((2440,y*s,504.43),(5568,8,.46),dark,'RoadPaint')
            box((2440,(y+8)*s,504.42),(5568,2,.45),brass,'RoadPaint')
        for x in (-120,900,1920,2940,3960,4980):
            box((x,466*s,756),(53,53,25),green)
            box((x,466*s,771),(56,56,5),brass)
            box((x,466*s,535),(58,58,13),dark)
    mat(-115,-729,350,230,504.76)
    tracks([(193,-740),(317,-514),(331,-212),(569,-51),(1990,-49),(2590,45)],504.56)
    finish('Gallery')

office()
service()
upper()
