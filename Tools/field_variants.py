"""Shared surface pieces for Fogline's fictional props.

All variants are sealed sculptures. The preview camera centres by local bounds,
so the inventory piece and the attached piece can share one mesh and pivot.
"""
from math import sin, cos, pi
from field_mesh import (X,Y,Z,Vector,chamfer,beam,obox,box,pipe,planes,export,files,linear,dye)

ink='191f20'
coal='2c3434'
flint='48514d'
shore='807762'
bronze='b49b6c'
chalk='c9bca1'

def stock_character(style,solid):
    if style==1:
        # A light open rear profile and two separated fabric bands.
        for side in (-1,1):
            for j in (0,1):
                chamfer((-24.4+j*3.1,side*2.25,7.4-j*.26),(1.35,.36,5.66-j*.61),'4b564b','Rubber',.16)
    if style==2:
        # Warm marine enamel, high saddle and an asymmetrical inventory plate.
        solid([(-26.3,3.8),(-25.5,.15),(-20.7,1.6),(-14.6,4.1),(-9.1,6.8),(-10.9,8.8),(-21.3,7.76)],3.92,'624f39','Rubber')
        for side in (-1,1):
            chamfer((-18.4,side*2.53,8.3),(9.1,.42,2.17),'786143','Rubber',.19)
            for j in (0,1,2):
                box((-21.26+j*.8,side*2.8,8.26),(.37,.17,1.25),bronze)
    if style==3:
        # Deep enclosed silhouette, recessed dark side inlays and cloth wraps.
        solid([(-29,1.5),(-29,-2.3),(-22.6,-2.53),(-20.3,.92),(-10.35,4.45),(-8.2,8.46),(-27.,10.1)],4.04,'293233','Rubber')
        for side in (-1,1):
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
    from magazine_mesh import long_profile
    first=len(files)
    for alt in (0,1):
        # Shared socket stays attached to the body when the factory shell is hidden.
        chamfer((-11.18,0,7.54),(3.34,4.71,3.97),ink,'Rubber',.35)
        for s in (-1,1):
            pipe((-11.69,2.24*s,7.58),(-11.69,2.55*s,7.58),.69,flint,n=12)
        if alt==0:
            chamfer((-29.48,0,4.32),(1.86,4.44,12.01),ink,'Rubber',.62)
            for s in (-1,1):
                beam((-29.28,1.85*s,-.65),(-11,1.85*s,6.16),1.23,.82,'717664','Rubber')
                beam((-29.28,1.85*s,8.24),(-11,1.85*s,8.1),1.85,.86,'646e5d','Rubber')
                chamfer((-28.94,s*2.06,4.3),(2.62,.5,10.68),flint,'Rubber',.23)
                for j in range(7):
                    box((-28.83,2.34*s,1.06+j*.96),(1.55,.19,.41),ink,'Rubber')
                chamfer((-12.18,2.21*s,7.14),(2.49,.46,3.76),coal,'Rubber',.17)
            export('SM_SailTail')
        else:
            solid([(-29,9.7),(-29.3,-1.26),(-25.62,-1.18),(-21.9,1.1),(-13.16,4.36),(-11.31,7.25),(-13.6,10.33),(-25.24,10.55)],4.29,'645947','Rubber')
            chamfer((-29.4,0,4.3),(2.05,4.45,12.1),ink,'Rubber',.62)
            chamfer((-20.14,0,9.95),(15.49,4.56,1.96),'87765c','Rubber',.56)
            for s in (-1,1):
                chamfer((-21.31,2.17*s,7.13),(12.69,.43,2.92),coal,'Rubber',.19)
                for j in range(5):
                    chamfer((-24.7+1.84*j,2.4*s,7.1),(1.05,.21,1.52),ink,'Rubber',.1)
                chamfer((-27.7,s*2.16,3.76),(1.84,.45,7.44),bronze,cut=.19)
            export('SM_BayTail')
    for alt in (0,1):
        tone=['69715c','7a6551'][alt]
        for s in (-1,1):
            solid([(-4,2.64),(-4.46,-7.63),(-.87,-7.61),(.95,-.87),(.71,2.2)],.52,tone,'Rubber',2.12*s)
            for j in range(7):
                z=-6.13+j*1.09
                beam((-4.03,2.43*s,z),(-1.18+j*.18,2.43*s,z+.64-1.35*alt),.24,.19,coal,'Rubber')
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
                    chamfer((x,2.92*s,7.55),(2.37,.59,4.88),'76614b','Rubber',.28)
                    chamfer((x,3.25*s,8.34),(1.74,.16,1.27),coal,cut=.075)
                beam((16.36,3.15*s,5.89),(31.65,3.15*s,5.89),.28,.31,bronze,'Rubber')
            else:
                chamfer((23.6,2.98*s,7.68),(16.33,.43,4.49),flint,cut=.19)
                for j in range(8):
                    beam((16.12+1.91*j,3.23*s,6.3),(17.58+1.91*j,3.23*s,9.15),.26,.86,ink,'Rubber')
                chamfer((27.05,3.23*s,5.83),(6.53,.34,.68),'959579',cut=.14)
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
        pipe((39,0,8),(45.97,0,8),2 if not alt else 2.46,finish,n=16 if alt else 12)
        for i in range(2+alt):
            x=39.25+i*(4.96 if not alt else 2.73)
            pipe((x,0,8),(x+.67,0,8),2.23+.44*alt,coal if i==0 else shore,n=24)
        for i in range(8):
            a=i*pi/4
            u=Y*cos(a)+Z*sin(a)
            v=-Y*sin(a)+Z*cos(a)
            obox(42.68*X+(1.94+.5*alt)*u+8*Z,3.94*X,.26*u,.73*v,ink)
        export('SM_'+('MistTrim','EchoTrim')[alt])
    for name,tint in [('LongCase','4e574d'),('LongCaseBlue','4c6773'),('LongCaseRed','855040')]:
        clipblock()
        long_profile()
        for s in (-1,1):
            chamfer((2.5,1.61*s,-13.06),(6.43,.48,2.75),tint,'Rubber',.21)
            for j in range(2):
                chamfer((.91+1.33*j,1.82*s,-13.03),(.68,.18,1.42),chalk,'Rubber',.081)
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
