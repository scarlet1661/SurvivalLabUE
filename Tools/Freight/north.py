"""Northern platforms. Local spaces use centimetres, with f pointing along the spread
of the forks and s into the pallet. Geometry shares the real mantle and booth extents.
Run with Blender --python .../Freight/north.py -- <output folder> to rebuild only this bank.
"""
from pathlib import Path
import math
import random
import numpy as np
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from field_mesh import (X, Y, Z, Vector, dst, planes, box, obox, pipe, chamfer,
                        face, beam, collision, colliders, dye, export)
from Finish.signals import letter
from quay_kit import freight, solid

BEARER = '8c6b49'
TIMBER = 'b7956a'
PAPER = 'f5e4bf'
TRACK = '261f1a'
SLATE = '393e39'
TIN = '999b8b'
OIL = '263331'
PRINT = '243432'
GOLD = 'df9b38'
BLUE = '587e88'
BAND = '253536'
PRESS = 14.4


def pallet(o, f, s, w, d, rng, edge):
    # The two tunnels run from the near deck edge all the way to the far one.
    # Rounded plank ends cast a real shadow, including when seen prone.
    rail = min(13., w * .116)
    span = w / 2 - rail / 2
    assert span - rail > 25 and d >= 74, (w, d)
    for a in [-span, 0., span]:
        v = o + f * a
        obox(v + Z * 1.05, f * rail, s * d, Z * 2.1, dye(BEARER, rng.uniform(.75, 1.)), 'Wood')
        for b in (-.5*d+7, 0, .5*d-7):
            q = v + s*b
            obox(q + Z*6.05, f*(rail-.5), s*14, Z*7.9, dye(BEARER, rng.uniform(.76, 1.14)), 'Wood')
        for i in (-1,1):
            # Painted end grain and the two nail heads on the entry faces.
            q=v+s*i*(d*.5)+Z*6
            obox(q+s*i*.04, f*(rail-.8), s*.08, Z*7.1, edge, 'Wood')
            for k in (-1,1):
                v0=q+f*k*rail*.24
                pipe(v0+s*i*.08, v0+s*i*.25, .46, SLATE, n=5)
    for b in (-.5*d+7, 0, .5*d-7):
        obox(o + s*b + Z*11.1, f*w, s*14, Z*2.2, TIMBER, 'Wood')
    count=max(5,round(w/16))
    gap=2.4
    board=(w-gap*(count-1))/count
    for j in range(count):
        x=(board+gap)*(j-(count-1)*.5)
        obox(o+f*x+Z*13.3, f*board, s*d, Z*2.2, dye(TIMBER,rng.uniform(.73,1.12)), 'Wood')


def mark(q, f, s, code, edge):
    # Paper waybill facing the pick aisle. No pull, lid or interaction badge.
    obox(q, f*24, s*.28, Z*16, PAPER, 'Wood')
    obox(q-s*.17+Z*5.7, f*23.8, s*.06, Z*4.3, edge)
    letter(code, q-s*.24+Z*.5, 17,4.4, PRINT, -f,Z)
    for j in range(13):
        width = .39 if j%5 in (0,3) else .93
        obox(q + f*(j-6)*1.38 - s*.18 - Z*4.6, f*width, s*.08, Z*3.7, TRACK)


def arrows(q, f, s):
    obox(q-Z*6.3, f*13, s*.11, Z*.96, PRINT)
    for i in (-3.45,3.45):
        v=q+f*i
        obox(v-Z, f*1.75, s*.12, Z*8.2, PRINT)
        face([v-f*3.1+Z*3, v+f*3.1+Z*3, v+Z*7.2], PRINT,'Enamel')


def cartons(p, f, s, w, d, h, angle, edge, rng):
    # Alternate bundle sizes with full bearing on each course and corner tape.
    layers = max(1, round(h / 36.))
    row = h / layers
    size = w / (2 if w < 105 else 3)
    deep = d / (3 if d > 118 else 2)
    for j in range(layers):
        for i in range(round(w/size)):
            for k in range(round(d/deep)):
                q=p+f*((i+.5)*size-w/2)+s*((k+.5)*deep-d/2)+Z*((j+.5)*row)
                c=dye(rng.choice(['916438','ac7f4f','946941','846243','9e7140']),rng.uniform(.85,1.08))
                chamfer(q, (size-.86,deep-.87,row), c, 'Twill', 1.12, angle)
                if k==0 or k==round(d/deep)-1:
                    n=s*(-1 if k==0 else 1)
                    v=q+n*(deep/2-.42)
                    obox(v+Z*(row/2-5), f*4.6,s*.21,Z*9, dye(c,.57), 'Twill')
                    obox(v-Z*(row/2-1.45),f*(size-2.),s*.13,Z*1.13,dye(c,.60),'Twill')
                    if (i+j)%3==1:
                        obox(v-f*size*.232+Z*row*.25,f*(size*.32),s*.17,Z*3.3,edge,'Twill')
                    if i==0 and j==0:
                        arrows(v+n*.17-Z*2, f if k==0 else -f, -n)
                if j==layers-1:
                    obox(q+Z*(row*.5+.045),f*4.6,s*(deep-1.),Z*.09,dye(c,.58),'Twill')


def crate(p, f, s, w, d, h, edge, rng):
    # Slatted transit crate around fixed, sealed goods. Diagonal braces on ends.
    obox(p+Z*(h*.5), f*(w-8.4),s*(d-8.4),Z*h,TRACK,'Wood')
    for u,v,a,b in ((f,s,w,d),(s,-f,d,w)):
        for i in (-1,1):
            q=p+v*i*(b/2-3.3)
            strips=max(2,round(h/14))
            for j in range(strips):
                obox(q+Z*(j+.5)*h/strips, u*(a-7),v*2,Z*(h/strips-.65),
                     dye(TIMBER,rng.uniform(.64,1.02)), 'Wood')
            q+=v*i*2.15
            for t in (-1,1):
                obox(q+u*t*(a*.5-5.2)+Z*h*.5,u*5.8,v*2.26,Z*h,BEARER,'Wood')
            for z in (3.3,h-3.3):
                obox(q+Z*z,u*(a-16.2),v*2.26,Z*6.58,BEARER,'Wood')
            if h>31:
                e=u*(a-22)+Z*(h-18)
                obox(q+Z*h*.5,e,v*2.15,e.cross(v).normalized()*5.6, dye(TIMBER,.78),'Wood')
            if u==f:
                for t in (-1,1):
                    obox(q+u*t*(a/2-5.2)+Z*(h-7.8)+v*i*1.17,u*5.75,v*.08,Z*15.6,edge,'Wood')
    for j in range(6):
        obox(p+f*w*(j-2.5)/6+Z*(h-.81),f*(w/6-.32),s*(d-5),Z*1.62,BEARER,'Wood')



def wrapped(p, f, s, w, d, h, rng):
    # One sewn cover. The hem hangs loose, broad folds tighten around
    # transverse ratchets, corner darts taper to an almost flat walkable crown.
    tint = rng.choice(['566f65','657362','415961','47666d','575d45','606347'])
    obox(p+Z*(h*.22),f*(w-8.2),s*(d-8.2),Z*(h*.44),BEARER,'Wood')
    edges=[]
    for u,v,a,b,steps in ((f,s,w,d,13),(s,-f,d,w,11),(-f,-s,w,d,13),(-s,f,d,w,11)):
        for j in range(steps):
            t=j/steps
            v0=u*a*(t-.5)-v*b*.5
            gather=abs(abs(v0.dot(f))/w-.298)
            flat=min(1.,gather*9.) if abs(u.dot(f))>.5 else 1.
            fold=flat*(.37+.63*(.5+.5*math.cos(39*t)))*rng.uniform(.45,1.33)
            edges.append((v0, -v if j else (-u-v).normalized(), fold, rng.uniform(.78,1.07)))
    # Sewn pleats radiate from tie-downs rather than repeating the same
    # vertical wave all the way from the deck to the top.
    old=None
    for k,(t,shade) in enumerate(((.0,.49),(.019,.71),(.046,.57),(.105,.83),(.21,.90),
                                   (.39,.95),(.59,.94),(.77,.99),(.90,1.),(.967,1.),(1.,1.06))):
        ring=[]
        for i,(a,b,fold,light) in enumerate(edges):
            cross=a.dot(f)/w
            run=a.dot(s)/d
            near=abs(abs(cross)-.298)
            tension=max(0.,1.-near*11.) if abs(run)>.47 else 0.
            phase=math.sin(cross*17.)+math.sin(run*35.+.45)
            sag=6.8+5.4*phase*.51+max(0.,abs(cross)-.24)*9.-tension*4.2
            z=sag+(h-sag)*t
            pleat=math.cos(44*cross+28*run+phase+2.*t+.6*math.sin(t*7.))
            crease=math.sin(30.*(abs(cross-.01)-.35)*(t+.25)-22.*t-18.*run)
            pull=math.sin(37.*(t-.28)+i*.74+phase)*math.exp(-6.*t)
            delta=(.97+pleat*.56+crease*.32+pull*.42)*(1.-t*.77)
            tuck=max(.32,min(4.5, 3.-delta*(.47+fold)+tension*.58))
            if k==1:tuck=max(.16,tuck-.47)
            if k==9:tuck=2.+tension*.61
            if k==10:tuck=4.85
            age=.83+.18*light+.09*math.sin(i*.64+2.7*t)+.085*crease+.086*pleat
            # Fixed weave scale across adjacent triangles. Continuous UVs avoid
            # bright seams at folded corners under a low sun.
            ring.append((p+a-b*tuck+Z*z, dye(tint,shade*age), (i*.24,z/41.)))
        if old:
            for j in range(len(ring)):
                pts,cols,uv=zip(old[j-1],old[j],ring[j],ring[j-1])
                if j==0:uv=[(x%(.24*len(ring)) if x>0 else .24*len(ring),y) for x,y in uv]
                face(pts,list(cols),'Twill',uv)
        else:
            for j in range(len(ring)):
                # Turn the hem underneath the skirt.
                a,b=ring[j-1][0],ring[j][0]
                va=p+(a-p)*.92-Z*2.
                vb=p+(b-p)*.92-Z*2.
                face([b,a,va,vb],dye(tint,.48),'Twill')
        old=ring
    v=p+Z*h
    for i in range(len(ring)):
        face([v,ring[i-1][0],ring[i][0]], [dye(tint,1.04),ring[i-1][1],ring[i][1]],'Twill')
    for i in (-1,1):
        obox(v+s*i*(d/2-6.2)+Z*.063, f*(w-13),s*1.45,Z*.126,dye(tint,.56),'Twill')
        # Pressed eyelet on the doubled seam, backed by the actual wood.
        for j in (-1,1):
            q=p+f*(w*.405)*j+s*i*(d/2-.42)+Z*20
            obox(q-s*1.6*i, f*7,s*3.4,Z*8.5,dye(tint,.56),'Twill')
            pipe(q+s*i*.1,q+s*i*.46,1.53,TIN,n=10)
            pipe(q+s*i*.46,q+s*i*.63,.96,OIL,n=9)
    for i in (-1,1):
        # Bevel guard on the two narrow ends, under the tarp's folded seam.
        q=p+f*i*(w*.5-1.65)
        for j in (-1,1):
            pipe(q+s*j*d*.32+Z*16,q+s*j*d*.32+Z*(h-4.),.9,dye(tint,.59),'Twill',n=6)


def bundle(o, f, s, w, d, height, kind, code, rng, edge):
    angle=round(math.degrees(math.atan2(f.y,f.x)))
    assert f.cross(s).z>.999 and height>=43 and w>=77 and d>=74
    pallet(o,f,s,w,d,rng,edge)
    p=o+Z*PRESS
    h=height-PRESS-.68
    a=w-5.8
    b=d-5.8
    if kind=='dry':
        cartons(p,f,s,a,b,h,angle,edge,rng)
    elif kind=='box':
        crate(p,f,s,a,b,h,edge,rng)
    else:
        assert kind=='rain'
        wrapped(p,f,s,a,b,h,rng)
    # A pair of continuous web bands run under the top planks. Not through
    # the fork openings. Separate stamped buckles only on the pick side.
    tone=SLATE if kind!='rain' else 'ad6829'
    for i in (-1,1):
        q=p+f*i*(a*.298)
        obox(q+Z*(h+.34), f*3.8,s*(b+1.),Z*.68,tone,'Rubber')
        obox(q-Z*2.43, f*3.8,s*(b+1.),Z*.46,tone,'Rubber')
        for j in (-1,1):
            obox(q+s*j*(b*.5+.26)+Z*(h*.5-1.08), f*3.8,s*.52,Z*(h+2.16),tone,'Rubber')
            obox(q+s*j*(b*.5+.56)+Z*(h*.5-1.08)+f*.98,f*.72,s*.08,Z*(h+2.15),dye(tone,1.45),'Twill')
        v=q-s*(b*.5+1.)+Z*max(9.,h*.32)
        obox(v,f*5.2,s*.96,Z*8.2,TIN)
        obox(v-s*.49,f*3.3,s*.19,Z*5.85,BAND,'Rubber')
        for z in (-2.,2.):
            obox(v+Z*z-s*.68,f*4.4,s*.52,Z*.8,SLATE)
    if kind=='rain':
        center=p+Z*h*.56
        for i in (-1,1):
            # A sewn document pocket and a plain reverse route tab.
            q=center-s*i*(b*.5-1.88)
            obox(q,f*27,s*4.28,Z*19,'343e38','Twill')
            if i==1:
                mark(q-s*2.29,f,s,code,edge)
            else:
                obox(q+s*2.24,f*23,s*.24,Z*13,GOLD,'Twill')
                arrows(q+s*2.43,-f,-s)
    else:
        mark(p-s*(b*.5+.075)+Z*(h*.56),f,s,code,edge)


def bay_lines(p,f,s,w,d,edge):
    # Only the four worn corners mark the occupied footprint. Never stencil
    # a walking arrow underneath a searchable case or across an actual door.
    for i in (-1,1):
        for j in (-1,1):
            q=p+f*i*(w*.5+4.4)+s*j*(d*.5+4.4)+Z*.77
            obox(q-f*i*14,f*32,s*4,Z*.12,edge,'RoadPaint')
            obox(q-s*j*16,f*4,s*28,Z*.12,edge,'RoadPaint')


def grouped(x,y,w,d,h,index):
    # Always preserve the measured top, orientation and the central walk lane.
    collision((x,y,h*.5),(w,d,h),'Measured crate',index)
    o=Vector((x,y,0))
    u,v,a,b = (Y,-X,d,w) if d>w else (X,Y,w,d)
    # Facing inward toward handling access, away from walls.
    if (o.dot(v)<0):u,v=-u,-v
    style = {2440:('rain','U',GOLD,3),3180:('dry','S',BLUE,2),
             3890:('rain','U',GOLD,3),361:('box','R',BEARER,3),
             852:('box','R',BEARER,2),1510:('dry','S',BLUE,2),
             137:('box','R',BLUE,2),1916:('dry','S',BLUE,3)}
    kind,lettering,edge,total=style[abs(x)]
    rows=2 if b>154 else 1
    rng=random.Random(index*1327)
    if abs(x) in (2440,3890,1916,3180):
        bay_lines(o,u,v,a,b,edge)
    start=len(planes)
    for j in range(total):
        for k in range(rows):
            p=o+u*(a/total)*(j-(total-1)*.5)+v*(b/rows)*(k-(rows-1)*.5)
            bundle(p,u,v,a/total-1.2,b/rows-.7,h,kind,lettering+str(index).zfill(2)+chr(65+k*total+j),rng,edge)
    verts=np.array([tuple(v) for pts,*_ in planes[start:] for v in pts])
    low=np.array((x-w*.5,y-d*.5,0))
    high=low+(w,d,h)
    assert np.all(verts.min(axis=0)>=low-.02) and np.all(verts.max(axis=0)<=high+.02),index
    assert np.max(abs(verts.max(axis=0)-high))<1. and abs(float(verts[:,2].max())-h)<.01


def north():
    assert not planes
    navy='444f54'; ochre='874936'; teal='585f47'
    ink='292e2d'; iron='5f6059'; pale='bcbbac'
    count=4

    def high(x,y,w,d,h):
        nonlocal count
        count+=1
        grouped(x,y,w,d,h,count)

    # Freight lanes, visible alternate routes through the central shed and low parapets.
    for s in (-1,1):
        for t in (-1,1):
            freight(t*3680,s*1300,teal if s==1 else ochre,w=617)
            freight(t*3680,s*1300,navy,w=617,level=1)
            freight(t*1450,s*1397,iron,w=510)
            freight(t*4230,s*2730,navy if s*t==1 else ochre,w=580)
            freight(t*940,s*3210,teal if s*t==-1 else ochre,w=670)
            freight(t*940,s*3210,navy,w=670,level=1)
            high(t*2440,s*850,143,336,112)
            high(t*3180,s*540,93,244,79)
            high(t*3890,s*3380,368,104,129)
            high(t*361,s*1460,114,388,119)
            high(t*852,s*2270,89,276,58)
            high(t*1510,s*468,107,196,97)
        high(s*137,731*s,200,203,123)
        high(s*1916,0,168,380,94 if s==-1 else 117)
    # Walls, with a continuous slit of glazing at eye height, shape the east and west halls.
    for x in (-4560,4560):
        for s in (-1,1):
            y=1810*s
            solid((x,y,145),(51,875,290),'8d928a','Concrete','East shelter')
            for i in range(-3,4):
                for k in (-1,1):
                    box((x+26*k,y+i*118,183),(6,110,91),'384e54','Glass')
                    box((x+28*k,y+i*118,138),(15,118,9),pale)
            box((x,y,329),(596,1062,33),iron)
            for i in (-1,1):beam((x,y+i*383,215),(x+258*i,y+i*383,327),14,16,ink)
            for t in (-1,1):letter('货运',(x+33*t,y,81),128,57,ink,-Y*t,Z)
    export('SM_NorthFreight')
    assert count==32


def receiving():
    # The same dimensions build the visual pack and the collision for this
    # streamed shed, including visits from the opposite side of the world.
    src = (Path(__file__).resolve().parents[2]/'Source/SurvivalLab/FogRollStore.cpp').read_text('utf8')
    rows=src.split('constexpr FLot Loads[]={',1)[1].split('};',1)[0]
    blocks = re.findall(r'\{(\d+), (-?\d+), (\d+), (\d+), (\d+)\}',rows)
    assert len(blocks)==4
    bounds=[]
    rng=random.Random(679)
    for ix, dims in enumerate(blocks):
        x,y,w,d,h=map(int,dims)
        assert x-w/2>146 and x+w/2<572
        assert (abs(y)-d/2)>26 and y+d/2<161
        assert all(abs(x-i)>(a+w)*.5 or abs(y-j)>(b+d)*.5 for i,j,a,b in bounds)
        bounds.append((x,y,w,d))
        p=Vector((x,y,0))
        bay_lines(p,X,Y,w,d,BLUE if y>0 else GOLD)
        if ix==3:
            assert abs(PRESS*round(h/PRESS)-h)<.01
            for layer in range(round(h/PRESS)):
                pallet(p+Z*layer*PRESS,X,Y,w,d,rng,BLUE)
        elif y<0:
            bundle(p,X,Y,w,d,h,'rain' if ix==0 else 'box','U0'+str(ix+1),rng,GOLD)
        else:
            bundle(p,-X,-Y,w,d,h,'dry','S01',rng,BLUE)
    export('SM_ParcelLoads')


if __name__ == '__main__':
    import json
    north()
    receiving()
    (dst/'bank.json').write_text(json.dumps(colliders))
    print('BANK_LOADS_OK',len(colliders))
