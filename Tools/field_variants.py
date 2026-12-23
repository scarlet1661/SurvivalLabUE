"""Shared surface pieces for Fogline's fictional props.

All variants are sealed sculptures. The preview camera centres by local bounds,
so the inventory piece and the attached piece can share one mesh and pivot.
"""
from math import sin, cos, pi
from field_mesh import (X,Y,Z,Vector,chamfer,beam,obox,box,pipe,planes,files,linear,dye)
from field_craft import stamped,badge,fitting as export

ink='191f20'
coal='2c3434'
flint='48514d'
shore='807762'
bronze='b49b6c'
chalk='c9bca1'

def stock_character(style,solid):
    # Edge rolls, recessed contact inserts and wear patches are part
    # of the replaceable shell, never left behind when the player swaps it.
    inked=('504c40','4e5953','635b49','3b4445')[style]
    for s in (-1,1):
        chamfer((-29.15,s*2.17,4.14),(1.11,.31,10.84),'292c29','Rubber',.13)
        for j in range(8):
            z=.82+j*.94
            beam((-29.53,s*2.33,z+.15),(-28.86,s*2.33,z-.21),.22,.055,'464841','Rubber')
        for z in (-.52,8.77):stamped(-29.13,z,2.32*s,.226)
        solid([(-25.59,9.42),(-25.56,6.26),(-23.9,5.56),(-14.37,6.45),
               (-12.41,7.06),(-11.93,9.49),(-14.21,9.92),(-23.53,9.92)],.34,inked,'Rubber',s*2.19)
        beam((-25.14,s*2.36,6.21),(-13.04,s*2.36,7.23),.19,.091,'303531','Rubber')
        chamfer((-19.41,s*2.37,8.38),(11.19,.21,2.15),'292f2d','Rubber',.10)
        for x in (-24.12,-14.66):stamped(x,8.38,2.47*s,.302)
        stamped(-26.56,4.61,s*2.38,.58)
        for i in range(4):
            z=5.86+.73*i
            beam((-27.45,2.26*s,z),(-26.34,2.26*s,z+.1),.116,.078,'393d34','Rubber')
    if style==1:
        # A light open rear profile and two separated fabric bands.
        for side in (-1,1):
            for j in (0,1):
                chamfer((-24.4+j*3.1,side*2.25,7.4-j*.26),(1.35,.36,5.66-j*.61),'4b564b','Rubber',.16)
    if style==2:
        # Warm marine enamel, high saddle and an asymmetrical inventory plate.
        solid([(-26.3,3.8),(-25.5,.15),(-20.7,1.6),(-14.6,4.1),(-9.1,6.8),(-10.9,8.8),(-21.3,7.76)],3.92,'624f39','Rubber')
        for side in (-1,1):
            solid([(-25.71,4.79),(-25.27,1.1),(-22.34,1.26),(-15.35,4.57),
                   (-15.46,5.89),(-22.14,5.33)],.41,'4c493e','Rubber',side*1.96)
            for j in range(4):
                x=-24.33+1.44*j
                beam((x,2.166*side,1.97+j*.52),(x+.81,2.166*side,4.49+j*.19),.48,.125,'30352e','Rubber')
            chamfer((-19.46,side*2.48,8.36),(7.46,.25,1.41),'595342','Rubber',.12)
            for j in (0,1,2):
                box((-22.03+j*.53,side*2.603,8.34),(.28,.072,.81),'ac976a','Rubber')
            badge(-17.91,2.61*side,8.34,2.48,.41)
            stamped(-24.99,1.98,2.17*side,.276)
    if style==3:
        # Deep enclosed silhouette, recessed dark side inlays and cloth wraps.
        solid([(-29,1.5),(-29,-2.3),(-22.6,-2.53),(-20.3,.92),(-10.35,4.45),(-8.2,8.46),(-27.,10.1)],4.04,'293233','Rubber')
        for side in (-1,1):
            solid([(-23.74,5.36),(-23.94,2.87),(-21.35,2.55),(-12.27,5.41),
                   (-12.84,6.18),(-20.63,5.55)],.36,'393f3e','Rubber',side*2.009)
            for j in range(5):
                beam((-22.07+j*1.37,2.21*side,3.11+j*.42),(-21.38+j*1.37,2.21*side,5.15+j*.145),
                     .42,.086,ink,'Rubber')
            chamfer((-25.4,side*2.18,.46),(6.65,.36,3.15),'424e4f','Rubber',.15)
            chamfer((-25.4,side*2.4,.46),(4.97,.13,1.84),ink,'Rubber',.06)
            for j in range(4):
                beam((-27.97+1.4*j,2.5*side,-.31),(-27.23+1.4*j,2.5*side,1.28),.31,.23,flint,'Rubber')

def model_character(style,solid):
    if style==1:
        for side in (-1,1):
            chamfer((11.7,side*2.41,8.62),(1.17,.29,2.48),'818274','Rubber',.11)
    if style==2:
        for side in (-1,1):
            chamfer((15.16,side*2.4,6.98),(1.07,.41,3.12),'a58a5f',cut=.12)
    if style==3:
        for side in (-1,1):
            chamfer((26.5,side*2.4,5.71),(14.3,.57,1.99),'343e3d','Rubber',.24)
            for j in range(7):
                box((21.+j*1.8,side*2.74,5.75),(.86,.14,.77),'1d2325','Rubber')
        chamfer((29,0,4.16),(11,3.91,1.36),coal,'Rubber',.55)

def made(solid,clipblock):
    from magazine_mesh import long_profile,case_wrap
    first=len(files)
    for alt in (0,1):
        # Shared socket stays attached to the body when the factory shell is hidden.
        chamfer((-11.18,0,7.54),(3.34,4.71,3.97),ink,'Rubber',.35)
        for s in (-1,1):
            pipe((-11.69,2.24*s,7.58),(-11.69,2.55*s,7.58),.69,flint,n=12)
        # Both soles share the same backstop and shoulder patch. The cheek and
        # spine are continuous through the centre instead of hollow from above.
        chamfer((-29.25,0,4.32),(1.84,4.38,11.95),coal,'Rubber',.56)
        chamfer((-30.04,0,4.32),(.71,4.28,11.67),'222625','Rubber',.24)
        for j in range(13):
            z=-.79+j*.84
            chamfer((-30.37,0,z),(.14,3.86,.41),'303532','Rubber',.06)
        for s in (-1,1):
            chamfer((-29.39,s*2.09,4.31),(1.26,.35,10.62),'343834','Rubber',.15)
            for j in range(9):
                z=.86+j*.86
                beam((-29.93,s*2.27,z-.2),(-28.9,s*2.27,z+.18),.23,.08,'171d1d','Rubber')
            for z in (.13,8.68):stamped(-29.36,z,s*2.27,.25)
            stamped(-11.69,7.58,s*2.55,.48)
        if not alt:
            # A low continuous saddle, folded lip, inset web and a tapered
            # toe with hollow centre. A hint of polished trim at handling edges.
            solid([(-28.97,9.53),(-28.82,6.48),(-25.58,6.62),(-16.03,7.12),
                   (-11.82,7.04),(-12.11,8.91),(-20.24,9.33)],3.98,'353e39','Rubber')
            chamfer((-22.43,0,9.43),(12.84,4.36,1.52),'52594a','Rubber',.56)
            solid([(-29.12,1.12),(-29.17,-1.07),(-26.73,-.89),(-13.19,4.38),
                   (-11.87,6.16),(-14.21,5.61),(-22.31,2.56)],3.12,'3b423b','Rubber')
            for s in (-1,1):
                solid([(-29.07,9.27),(-28.91,2.47),(-26.39,3.71),(-25.23,6.38),
                       (-22.88,7.08),(-14.72,7.31),(-14.61,8.91)],.61,'555d4f','Rubber',1.96*s)
                beam((-27.89,1.85*s,-.14),(-13.33,1.85*s,5.04),1.09,.64,'636954','Rubber')
                beam((-27.32,2.18*s,.05),(-15.48,2.18*s,4.21),.19,.05,'303831','Rubber')
                beam((-24.72,2.29*s,7.68),(-16.58,2.29*s,7.98),.32,.065,'2f3532','Rubber')
                solid([(-16.44,8.97),(-16.67,6.21),(-15.45,4.16),(-13.47,4.42),
                       (-12.08,6.05),(-12.24,8.76)],.69,'363d39','Rubber',1.98*s)
                chamfer((-14.01,s*2.29,6.88),(3.05,.21,1.41),'23292a','Rubber',.10)
                for x,z,r in ((-27.49,5.79,.62),(-26.63,1.01,.29),(-26.86,8.51,.24),(-14.9,6.88,.32),(-13.13,6.88,.24)):
                    stamped(x,z,s*(2.4 if x>-16 else 2.17 if z<2 else 2.27),r)
                for j in range(4):
                    beam((-16.41+j*.65,s*2.33,4.91+j*.13),(-16.69+j*.65,s*2.33,5.82+j*.13),.27,.09,'6f745c','Rubber')
                badge(-23.43,s*2.27,8.53,2.24,.37)
            export('SM_SailTail')
        else:
            solid([(-29,9.7),(-29.3,-1.26),(-25.62,-1.18),(-21.9,1.1),
                   (-13.16,4.36),(-11.31,7.25),(-13.6,9.43),(-25.24,9.55)],4.24,'574d40','Rubber')
            chamfer((-20.41,0,9.69),(15.66,4.61,2.09),'75634c','Rubber',.77)
            for s in (-1,1):
                solid([(-28.66,9.28),(-28.4,-.92),(-25.99,-.73),(-23.29,1.23),(-17.12,3.55),
                       (-13.99,5.27),(-13.32,8.64)],.55,'7a684f','Rubber',1.98*s)
                chamfer((-21.51,s*2.24,7.13),(11.43,.37,2.28),coal,'Rubber',.17)
                chamfer((-21.66,s*2.41,7.15),(10.45,.11,1.56),ink,'Rubber',.05)
                for j in range(5):
                    x=-25.24+j*1.79
                    beam((x,2.47*s,6.5),(x+.68,2.47*s,7.84),.57,.09,'4b4940','Rubber')
                for j in range(3):
                    beam((-26.95-j*.05,2.27*s,.66+j*1.25),(-18.1-j*2.25,2.27*s,4.23+j*.40),.33,.1,'5a5243','Rubber')
                for x,z,r in ((-27.37,4.17,.62),(-26.76,.26,.27),(-14.86,6.79,.36),(-24.02,4.67,.26)):
                    stamped(x,z,s*2.25,r,'92816b')
                badge(-25.4,2.31*s,9.29,3.59,.52)
            export('SM_BayTail')
    for alt in (0,1):
        tone=['69715c','7a6551'][alt]
        for s in (-1,1):
            solid([(-4,2.64),(-4.46,-7.63),(-.87,-7.61),(.95,-.87),(.71,2.2)],.52,tone,'Rubber',2.12*s)
            solid([(-3.67,1.88),(-4.19,-6.84),(-1.27,-6.79),(.4,-.66),(.3,1.57)],
                  .21,'353936','Rubber',2.35*s)
            for j in range(7):
                z=-6.13+j*1.09
                beam((-3.93+.041*j,2.46*s,z),(-1.28+j*.18,2.46*s,z+.55-.96*alt),.37,.13,coal,'Rubber')
            for x,z in ((-2.84,1.1),(-2.61,-6.41)):stamped(x,z,s*2.48,.23)
            for j in range(6):
                box((-4.19+j*.76,2.30*s,-8.15),(.39,.15,.42),'4d5044','Rubber')
        chamfer((-2.55,0,-7.91),(5.77+1.42*alt,4.59,1.83),coal,'Rubber',.45)
        chamfer((-2.55,0,-8.84),(5.34+1.61*alt,4.14,.46),tone,'Rubber',.2)
        export('SM_'+('RopePalm','DeckPalm')[alt])
    for alt in (0,1):
        for s in (-1,1):
            y=2.73*s
            chamfer((23.6,y,7.6),(16.78,.47,4.96),ink,'Rubber',.22)
            if alt:
                for i in range(6):
                    x=16.69+i*2.76
                    # Rolled grip pads with a return to the dark inner sleeve.
                    solid([(x-1.22,9.23),(x-1.22,6.57),(x-.84,5.27),(x+.65,5.27),
                           (x+1.18,5.98),(x+1.18,9.38),(x+.81,9.96),(x-.83,9.96)],
                          .58,'6d5c48','Rubber',2.98*s)
                    chamfer((x,3.27*s,8.59),(1.86,.16,1.08),'352f27','Rubber',.078)
                    chamfer((x,3.35*s,8.61),(1.43,.07,.64),'191e1d',cut=.03)
                    beam((x-.88,s*3.28,6.19),(x+.96,s*3.28,7.33),.26,.17,'907656','Rubber')
                    if i in (0,5):stamped(x,7.46,s*3.26,.215)
                beam((16.36,3.15*s,5.69),(31.65,3.15*s,5.69),.19,.31,'564939','Rubber')
            else:
                solid([(15.36,9.05),(15.36,6.44),(16.33,5.42),(30.45,5.42),(31.65,6.22),
                       (31.65,9.21),(30.65,9.82),(16.05,9.82)],.63,'4d564c','Rubber',2.88*s)
                beam((16.33,s*3.195,9.61),(30.83,s*3.195,9.61),.09,.06,'7b7e6c')
                for j in range(6):
                    x=17.29+j*1.97
                    solid([(x-.21,9.19),(x-1.42,6.77),(x-1.32,6.54),(x-.54,6.51),
                           (x+.72,8.99),(x+.57,9.19)],.16,'232923','Rubber',3.18*s)
                    beam((x-.81,s*3.265,6.88),(x+.21,s*3.265,8.83),.37,.05,ink)
                    beam((x-.46,s*3.27,6.81),(x+.48,s*3.27,8.73),.087,.055,'797b69')
                for x,z,r in ((16.31,8.76,.265),(29.72,8.51,.34),(30.59,6.71,.22),(16.51,5.97,.23)):
                    stamped(x,z,3.21*s,r)
                chamfer((26.85,3.19*s,5.89),(5.78,.19,.63),'222a27',cut=.08)
                badge(27.82,3.29*s,5.89,2.74,.31)
        chamfer((23.65,0,5.24),(16.24,5.65,1.02),ink,'Rubber',.46)
        if alt:
            # A short, raked support belongs to the Wheel sleeve. Its palm
            # centre is local X 21, so it stays clear of the magazine sweep.
            chamfer((21.4,0,4.49),(7.84,4.86,1.41),coal,cut=.49)
            solid([(17.64,4.24),(18.62,2.57),(18.25,-4.8),(18.73,-5.46),
                   (22.26,-5.46),(23.1,2.29),(25.17,4.24)],3.61,ink,'Rubber')
            for side in (-1,1):
                solid([(18.97,2.21),(18.74,-4.48),(21.97,-4.48),(22.63,2.21)],
                      .29,'4b4b3f','Rubber',side*1.76)
                for index in range(6):
                    z=1.6-index*1.02
                    beam((19.17-.028*index,side*1.93,z),(22.24-.10*index,side*1.93,z-.54),
                         .28,.19,coal,'Rubber')
                for x in (18.85,23.95):
                    pipe((x,side*2.38,4.49),(x,side*2.55,4.49),.34,flint,n=10)
            chamfer((20.3,0,-5.09),(5.26,4.01,1.04),coal,'Rubber',.38)
        export('SM_'+('GullGuard','WheelGuard')[alt])
    for alt in (0,1):
        # Solid decorative cap. Radial painted facets are part of the mesh.
        finish=flint if not alt else '624f3f'
        pipe((39,0,8),(45.82,0,8),2 if not alt else 2.46,finish,n=36)
        for x,width,r,c in [(39.18,.22,2.22,coal),(40.02,.12,2.10,'796d58'),(44.94,.14,2.12,'373631'),(45.53,.28,2.18,ink),(45.80,.15,2.13,flint)]:
            R=r+.46*alt
            pipe((x,0,8),(x+width,0,8),R,c,n=36,r2=R-.08)
        for x,r,c in [(45.945,1.93,ink),(45.952,1.71,'4c4c44'),(45.958,1.35,'181b1d'),(45.964,.64,'0f1212')]:
            pipe((x,0,8),(x+.006,0,8),r+.35*alt,c,n=36)
        for i in range(2+alt):
            x=39.25+i*(4.96 if not alt else 2.73)
            pipe((x,0,8),(x+.67,0,8),2.23+.44*alt,coal if i==0 else shore,n=24)
        for i in range(8):
            a=i*pi/4
            u=Y*cos(a)+Z*sin(a)
            v=-Y*sin(a)+Z*cos(a)
            obox(42.68*X+(1.94+.5*alt)*u+8*Z,3.94*X,.26*u,.73*v,ink)
            obox(42.68*X+(2.07+.5*alt)*u+8*Z,3.26*X,.057*u,.39*v,'333834')
            for j in range(3):
                a1=(i*3+j)*pi/12
                b=Y*cos(a1)+Z*sin(a1)
                d=-Y*sin(a1)+Z*cos(a1)
                obox(39.61*X+(2.23+.44*alt)*b+8*Z,.45*X,.105*b,.17*d,'474842')
        export('SM_'+('MistTrim','EchoTrim')[alt])
    for name,tint in [('LongCase','4e574d'),('LongCaseBlue','4c6773'),('LongCaseRed','855040')]:
        clipblock()
        case_wrap(tint)
        long_profile()
        export('SM_'+name)
    for alt in (0,1):
        tone='72614d' if alt else '434e4f'
        chamfer((0,0,4.87),(17.96+alt*2.22,3.47,3.76),tone,cut=.53)
        chamfer((-1,0,2.19),(15.22,3.33,2.14),coal,'Rubber',.39)
        solid([(-7.81,3.6),(-7.39,-1.34),(-9.51,-6.84),(-4.16,-6.3),(-1.61,.76),(-.17,2.33)],3.43,'323937','Rubber')
        for s in (-1,1):
            solid([(-6.93,1.32),(-8.43,-5.64),(-4.65,-5.16),(-2.83,.43)],.26,tone,'Rubber',1.76*s)
            for j in range(6):
                beam((-7.45+.61*j,s*1.8,3.89),(-6.61+.61*j,s*1.8,5.96),.28,.28,ink,'Rubber')
            for j in range(6):
                beam((-7.71+.24*j,s*1.97,-4.93+j*.88),(-4.89+.16*j,s*1.97,-4.59+j*.88),.14,.18,ink,'Rubber')
            chamfer((3.54,s*1.71,4.92),(5.4,.19,.57),shore,cut=.07)
        chamfer((-6.8,0,-6.62),(6.29,3.91,1.1),ink,'Rubber',.4)
        export('SM_'+('BellShort','PierShort')[alt])
    assert len(files)-first==13
    return files[first:]
