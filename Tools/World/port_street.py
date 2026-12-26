"""Harbour time signal, retractable shop shades and the freight gate.
Blender -b --factory-startup -P Tools/World/port_street.py -- Saved/Port71
Use the O03 fitted Clock, Row and the native TigerMouth survey. Metres in
the reference survey are exported here in UE centimetres, Z up, Y inland.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from field_mesh import (X, Y, Z, Vector, sin, cos, pi, rng, dye, box, obox,
                        pipe, beam, face, slab, cable, export, planes)

iron = '343b39'
verdigris = '43776f'
patina = '487169'
copper = 'a77346'
coal = '272f32'
rim = 'aaa48e'
gold = 'c49956'
steel = '677575'
cream = 'e4d4ab'
amber = 'd89744'
oxide = 'a64f2c'
teal = '245049'
signal = 'd6ac61'
rng.seed(710031)


def finish(part, floor, limit):
    bounds = [p for pts, *rest in planes for p in pts]
    low = min(p.z for p in bounds)
    cost = sum(len(ps)-2 for ps, *rest in planes)
    assert low >= floor and cost <= limit, (part, low, cost)
    print('PORT_COST', part, cost, 'clear', round(low,2))
    export('SM_Tiger' + part)


def clock():
    # Surveyed stock clock. Top cornice z=1700, curved copper roof narrows
    # to 256 cm at 1850 and peaks at 1893. The new cap is seated on the
    # cornice, with a clear opening above the four existing dials.
    for z, span, h, metal in ((1708,708,19,iron),(1720,716,6,verdigris),
                              (1728,698,11,copper),(1853,445,26,iron),
                              (1880,453,33,patina),(1900,468,9,coal),
                              (1908,462,7,gold),(1928,410,35,iron),
                              (1949,425,9,copper),(2196,417,23,iron),
                              (2215,462,16,patina),(2226,478,7,gold)):
        box((0,0,z),(span,span,h),metal)
    for n in (X, Y, -X, -Y):
        r = Z.cross(n)
        def bar(d, z, span, depth, h, tint, x=0., mat='Enamel'):
            obox(n*d+Z*z+r*x, n*depth, r*span, Z*h, tint, mat)
        # Shaded clock bracket and two downturned frame lights.
        bar(326,1254,662,40,28,iron)
        bar(346,1266,705,35,9,patina)
        bar(341,1242,696,14,6,copper)
        for x in (-275,275):
            bar(335,1214,41,49,58,steel,x)
            beam(n*319+Z*1172+r*x,n*393+Z*1257+r*x,11,15,iron)
            bar(368,1257,15,96,13,iron,x)
            bar(403,1269,38,36,17,coal,x)
            bar(396,1278,31,18,4,'d2be86',x,'Glow')
        # Standing seams continue past the hip, without a paper-thin edge.
        for z0,z1,a,b,count in ((1732,1848,349,210,10),(2229,2370,238,75,8)):
            for i in range(count):
                s = 2*i/count-1
                t = s+2/count
                lo,hi = Z*z0+n*a, Z*z1+n*b
                face([lo+r*(s*a), lo+r*(t*a), hi+r*(t*b), hi+r*(s*b)],
                     dye(patina, rng.uniform(.68,1.16)), 'Enamel')
                beam(lo+r*(s*a), hi+r*(s*b), 5 if i else 10, 6, verdigris if i else copper)
        # Lantern room with deeper reveal, grilles and alternating patina.
        bar(172,2067,352,28,236,coal)
        for i in range(5):
            x = (i-2)*72
            bar(189,2067,65,10,207,'8f6638',x)
            for j in range(3):
                bar(195,1999+j*69,57,3,60,'d6974d' if j==1 else 'af7138',x,'Glow')
            bar(199,2067,4,9,214,iron,x)
        for x in (-190,-108,-36,36,108,190):
            bar(193,2067,30 if abs(x)==190 else 10,29,240,verdigris,x)
        for z in (1964,2033,2102,2171):
            bar(199,z,372,10,7,iron)
        for x in (-210,210):
            bar(215,1975,11,11,136,iron,x)
            pipe(n*215+r*x+Z*2040,n*215+r*x+Z*2050,9,gold,n=8)
        for z in (1941,1979,2022):
            bar(215,z,430,6,6,copper if z==2022 else iron)
        for x in (-140,-70,0,70,140):
            bar(215,1967,4,4,115,iron,x)
    for a,b,r,t,c in ((2364,2383,113,113,iron),(2383,2389,116,116,copper),
                      (2389,2435,94,43,patina),(2435,2457,46,46,gold),
                      (2457,2501,19,19,coal),(2494,2515,26,22,copper),
                      (2515,2625,10,2,iron)):
        pipe(Z*a,Z*b,r,c,n=16,r2=t)
    # Cast directional pennant, fixed on the roof mast.
    slab(Z*2545-X*10, Z*2545+X*106, Z*2585-X*10, copper, w=6)
    finish('Lantern', 1160, 8200)


def trade_shade(key, tone, trim, reach, drop, style):
    # North row: local X follows the shops, +Y looks out onto the street.
    # The existing shutter frame covers x=-357..235. Retracted seam is
    # y=425,z=299, sign starts at 347. Finish only below its letter band.
    base = -X*61
    w = (590,576,584,588)[style]
    c = base+Y*372+Z*347
    roll = c+Y*reach-Z*drop
    for x in (-w/2+14,w/2-14):
        foot = c+X*x
        box(foot-Y*5-Z*7,(14,32,28),iron)
        pipe(foot,roll+X*x,4.1,steel,n=8)
        beam(foot-Z*58,foot+Y*(reach*.69)-Z*(drop*.69+4),5,7,steel)
        box(foot-Z*57-Y*8,(10,31,20),iron)
        pipe(roll+X*(x-6),roll+X*(x+6),7,iron,n=10)
    pipe(roll-X*(w/2+7),roll+X*(w/2+7),5.4,steel,n=10)
    count=(24,12,16,18)[style]
    for i in range(count):
        x=-w*.5+w*i/count
        a,b = c+X*x,roll+X*x
        v=X*(w/count)
        tone_i = trim if (i%2 and style==0) or (i in (1,count-2) and style==2) else tone
        tint=dye(tone_i,.94+rng.random()*.12)
        # Stitched cloth, a slight sag between the wall and the spindle.
        mid=(a+b)*.5-Z*(3.9 if style!=1 else 1.1)
        for l,h in ((a,mid),(mid,b)):
            face([l,l+v,h+v,h],tint,'Twill')
            face([h,h+v,l+v,l],dye(tint,.75),'Twill')
        if i%3==0:beam(a,mid,1.4,1.3,trim)
        edge=b+Y*4
        q=edge-Z*(19 if style==3 else 12)
        mid=q+v*.5-Z*(6 if style==0 else 0)
        for left,right,bot1,bot2 in ((edge,edge+v*.5,q,mid),(edge+v*.5,edge+v,mid,q+v)):
            face([right,left,bot1,bot2],tint,'Twill')
            face([bot1,left,right,bot2],tint,'Twill')
            beam(bot1,bot2,2,2,cream)
    # Single side-return bearing, with a wound pull-cord and two frame ties.
    gear=roll+X*(w*.5+3)
    pipe(gear,gear+X*5,10.3,iron,n=12)
    pipe(gear+X*5,gear+X*7,5.4,copper,n=10)
    for k in (-1,1):
        pipe(c+X*k*235-Z*15,c+X*k*235-Z*23,5,iron,n=8)
    if style in (0,3):
        box(c-Z*26+Y*46,(243,14,7),iron)
        box(c-Z*30+Y*46,(232,11,2),'c7b68a','Glow')
        for s in (-1,1):
            pipe(c-Z*25+Y*46+X*s*106,c+Y*46+X*s*106-Z*(drop*46/reach),2.6,steel,n=6)
    finish(key,254,2400)

def shop_services():
    # Service spine at the already solid party wall. Intake with a real
    # fan behind the grille, bent drain and isolation switch, not a second door.
    for side in (-1,1):
        foot=Vector((349+side*48,360,524))
        beam(foot-Z*19,foot+Z*48,6,7,steel)
        beam(foot,foot+Y*76,6,6,iron)
        beam(foot-Z*30,foot+Y*49,5,5,iron)
    p=Vector((349,399,569))
    box(p,(128,58,78),'b9b49f')
    faceplate=p+Y*30-X*19
    pipe(faceplate,faceplate+Y*2,34,coal,n=20)
    for i in range(6):
        v=X*cos(i*pi/3)+Z*sin(i*pi/3)
        beam(faceplate+Y*3,faceplate+Y*3+v*29,8,2,steel)
    for x in range(-30,31,6):
        d=(33**2-x*x)**.5
        pipe(faceplate+X*x-Z*d+Y*5,faceplate+X*x+Z*d+Y*5,.97,rim,n=5)
    for z in (-18,0,18):
        box(faceplate+Y*5+Z*z,(55,2,1.8),rim)
    for z in range(-24,20,5):
        box(p+Y*30+Z*z+X*39,(28,2.2,2.6),iron)
    box(p+Y*30+Z*26+X*39,(26,2,8),oxide)
    for i in (0,1):
        elbow=p+X*(72+8*i)-Y*5
        pipe(p+X*61+Z*(12*i),elbow+Z*(12*i),2.3,copper,n=6)
        pipe(elbow+Z*(12*i),elbow+Z*(160+11*i),2.4,rim,n=6)
        pipe(elbow+Z*(160+11*i),elbow+Z*(160+11*i)-Y*44,2.3,rim,n=6)
    finish('ShopAir',470,1400)


def customs():
    # On the masonry coping over the closed bonded yard, set back from the
    # four original numbered hatches. Drip pipes turn back into the yard.
    for k in range(4):
        x=1260+720*k
        for y,s in ((-740,1),(-1830,-1)):
            f=Vector((x,y,385))
            for j in (-1,1):
                q=f+X*(j*302)
                box(q,(52,45,12),iron)
                box(q+Z*46,(16,21,94),steel)
                box(q+Z*92,(42,29,9),iron)
                for z in (24,70):box(q+Z*z,(22,26,7),rim)
            for z,r in ((30,9),(67,14)):
                a=f+Z*z-Y*s*14
                pipe(a-X*360,a+X*360,r,teal if z==67 else steel,n=9)
                for j in (-309,-265,244,298):
                    u=a+X*j
                    pipe(u-X*4,u+X*4,r+4,iron,n=9)
            if k in (0,3):
                side=1 if k==3 else -1
                elbow=f+Y*(-s*14)+X*(337*side)
                pipe(elbow+Z*69,elbow-Z*90,14,teal,n=10)
                pipe(elbow-Z*90,elbow-Z*90-Y*s*95,13,teal,n=10)
                pipe(elbow-Z*82,elbow-Z*96,17,iron,n=10)
            if s<0:continue
            top=f+Z*102
            for j in (-1,1):
                p=top+X*(302*j)
                beam(p-Z*26,p+Y*84,6,9,iron)
                beam(p+Y*4-Z*62,p+Y*62-Z*6,5,7,steel)
                pit=p+Y*74
                box(pit,(67,39,23),iron)
                box(pit-Z*12,(57,31,4),'dac893','Glow')
                box(pit+Z*13,(70,41,4),patina)
                for dx in (-22,0,22):box(pit+X*dx-Z*15,(2,39,4),steel)
            if k in (0,3):
                p=f+Z*100+X*(-271 if k==0 else 271)
                pipe(p-Z*104,p+Z*142,5.2,steel,n=10)
                for rise,r,t in ((142,23,coal),(148,18,amber),(173,22,iron)):
                    pipe(p+Z*rise,p+Z*(rise+(25 if rise==148 else 6)),r,t,'Glow' if t==amber else 'Enamel',n=10)
    finish('CustomLines',280,12400)


def gate():
    # Freight reader and an access gantry carried by the two existing
    # 79 x 32 lintel piers. No extension below the beam or into the opening.
    for s in (-1,1):
        p=Y*(237*s)
        box(p+Z*359,(79,40,16),iron)
        for x in (-28,28):
            base=p+X*x
            box(base+Z*465,(19,19,204),oxide)
            for z in (378,464,553):box(base+Z*z,(24,25,14),iron)
            beam(base+Z*395,base+Z*473-X*(2*x),7,7,steel)
        for z in range(390,535,32):
            box(p+Z*z,(63,7,5),rim)
        box(p+Z*572,(93,45,12),gold)
        pipe(p+Z*578,p+Z*615,10,iron,n=9)
        pipe(p+Z*615,p+Z*634,10,'eb7d30','Glow',n=9)
        pipe(p+Z*634,p+Z*639,12,coal,n=9)
        box(p+Z*480-Y*s*21,(55,29,92),steel)
        box(p+Z*480-Y*s*36,(49,4,69),coal)
        for z in (458,483,507):box(p+Z*z-Y*s*39,(38,3,7),rim)
    for x in (-28,28):
        for z in (479,550):
            box((x,0,z),(15,502,18),oxide)
            box((x,0,z+9),(23,504,5),gold)
        for i in range(10):
            beam((x,-237+i*47.4,479+(i%2)*70),(x,-237+(i+1)*47.4,479+(1-i%2)*70),7,7,oxide)
        for i in range(-2,3):
            box((x,i*94.8,514),(11,9,76),steel)
    box((0,0,464),(76,494,13),iron)
    box((0,0,447),(36,429,21),coal)
    box((0,0,435),(21,414,5),'eacda1','Glow')
    for s in (-1,1):
        for side in (-1,1):
            pt=Vector((s*62,side*181,466))
            beam((s*31,side*181,496),pt,7,6,steel)
            box(pt,(33,26,23),rim)
            box(pt+X*s*18,(11,21,15),coal)
            pipe(pt+X*s*23,pt+X*s*26,6,patina,n=10)
            box(pt+Z*14+X*s*6,(54,31,5),iron)
        cable((29,237*s,545),(29,45*s,546),31,2.4,coal)
    finish('FreightArch',345,3500)


clock()
trade_shade('SailRed', '873b26','d5b983',188,62,0)
trade_shade('SailPine',teal,'c5ac73',148,49,1)
trade_shade('SailBlue','364e59','dfa661',213,56,2)
trade_shade('SailClay','785237','bd9454',126,53,3)
shop_services()
customs()
gate()
