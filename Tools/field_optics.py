"""Original stylised Bay sight silhouettes for the Fogline game meshes.
The empty openings and the marks are geometry. No view-space decal is used.
"""
from field_mesh import box, chamfer, pipe, face, beam, obox, Vector, X, Y, Z, dye
from math import pi, sin, cos

axis=18.5
dark='161b1b'
metal='353c3e'
rubber='212729'
rim='565f60'
steel='818583'
amber='c99051'
light='dbcda1'

def xcylinder(x,y,z,r,d,c,m='Enamel',n=12):
    pipe((x,y,z),(x+d,y,z),r,c,m,n)

def aperture(profile,shape=1,slices=48):
    # A continuous hollow frame. Cross-section, highlights and inner bevel
    # remain visible when the player turns the model in the inspection view.
    def path(x,r,i):
        a=2*pi*i/slices
        def phi(t):return (1 if t>=0 else -1)*abs(t)**shape
        return (x,r*phi(cos(a)),axis+r*phi(sin(a))*(.885 if shape<1 else 1.))
    for j,(x,r,color) in enumerate(profile):
        u,v,_=profile[(j+1)%len(profile)]
        for i in range(slices):
            face([path(x,r,i),path(x,r,i+1),path(u,v,i+1),path(u,v,i)],
                 dye(color,.95+.05*sin(2*pi*(i+.5)/slices)),'Enamel')

def shoe(x,w,h=2.43):
    chamfer((x,0,12.4),(w,4.94,1.61),rubber,'Rubber',.31)
    chamfer((x,0,13.03),(w+.18,5.24,.64),metal,cut=.23)
    chamfer((x,0,13.+h*.5),(w-.61,4.18,h),dark,cut=.38)
    for s in (-1,1):
        chamfer((x,2.39*s,12.81),(w-.68,.86,1.22),rim,cut=.2)
        for j in (-1,1):
            pipe((x+j*w*.235,2.69*s,12.87),(x+j*w*.235,2.97*s,12.87),.36,dark,n=8)

def open_view():
    # A broken arch and two pale enamel insets form an open central gap.
    x=-5.8
    shoe(x,3.8,3.2)
    chamfer((x,0,16.2),(2.32,5.87,1.82),rubber,cut=.33)
    chamfer((x-.35,0,17.16),(1.5,4.8,.56),metal,cut=.15)
    for side in (-1,1):
        y=side*1.52
        chamfer((x,y,17.62),(2.19,2.05,1.84),metal,cut=.26)
        box((x-.6,side*.68,18.04),(.97,.34,.94),rubber)
        box((x-1.11,y,18.32),(.065,1.52,.053),steel)
        xcylinder(x-1.18,side*.981,18.14,.158,.12,dark)
        xcylinder(x-1.21,side*.981,18.14,.089,.064,'b9c8ae','Glow')
        xcylinder(x-1.29,side*2.26,16.57,.372,.32,dark)
        xcylinder(x-1.32,side*2.26,16.57,.233,.12,rim,'Enamel',8)
        for i in range(4):
            box((x-1.181,side*.98,15.88+.16*i),(.07,1.18,.068),dark)
    x=23.4
    chamfer((x,0,13.25),(2.5,3.51,5.46),metal,cut=.47)
    chamfer((x,0,15.74),(2.04,4.26,1.57),dark,cut=.3)
    for s in (-1,1):
        beam((x,s*1.62,16.23),(x,s*2.05,18.94),.43,1.08,rubber)
        beam((x,s*2.05,18.94),(x,s*1.81,19.54),.4,1.03,metal)
    chamfer((x,0,16.74),(1.58,1.46,1.25),rubber,cut=.2)
    box((x,0,17.832),(.88,.454,1.336),dark)
    box((x-.461,0,18.22),(.062,.26,.551),light,'Glow')

def window():
    shoe(-.3,9.,1.19)
    aperture([(-3.54,4.34,metal),(-3.54,4.84,rim),(-3.25,5.12,metal),
              (.42,5.12,rubber),(1.25,4.85,rim),(1.25,4.21,dark),
              (.6,3.99,rubber),(-3.16,4.05,dark),(-3.47,4.23,'43504c')],.595,40)
    for s in (-1,1):
        chamfer((-1.04,4.96*s,16.5),(4.72,1.74,3.21),metal,cut=.42)
        chamfer((-1.07,4.43*s,14.52),(4.68,1.51,1.61),dark,cut=.28)
        xcylinder(-3.56,5.18*s,16.42,.34,.43,dark)
        xcylinder(-3.61,5.18*s,16.42,.221,.2,steel,'Enamel',8)
        for i in range(5):
            box((-2.55+.77*i,s*5.87,16.43),(.36,.15,1.55),rubber)
        box((-3.58,s*3.65,axis-3.44),(.08,.56,.13),amber)
    box((-3.58,0,axis+4.04),(.09,1.47,.084),steel)
    chamfer((-3.66,0,14.08),(1.84,6.,.65),rubber,cut=.19)
    for j in range(3):box((-4.61,-1.86+j*.48,14.12),(.12,.25,.21),amber if j<2 else metal)
    # Free-standing luminous jewel, rendered by the same depth-tested material.
    xcylinder(-.21,0,axis,.191,.055,'3d1315','Enamel',20)
    xcylinder(-.254,0,axis,.122,.052,'fc1709','Glow',20)

def far_view():
    shoe(.3,11.4,1.04)
    aperture([(-6.51,4.64,dark),(-6.61,4.99,metal),(-6.27,5.31,rubber),
              (-3.12,5.31,metal),(-2.87,5.02,dark),(-2.68,4.74,metal),
              (.71,4.74,dark),(1.17,4.98,metal),(5.95,4.98,rim),
              (6.38,4.72,rubber),(6.38,4.55,'0a1113'),(5.,4.54,'101817'),
              (1.5,4.54,'141819'),(1.28,4.62,'0d1011'),(-2.69,4.62,'1b2221'),
              (-4.28,4.59,'272c2a'),(-6.28,4.58,'474641')],1,96)
    aperture([(-6.68,4.74,'797263'),(-6.68,4.85,metal),(-6.55,4.85,dark),(-6.55,4.74,metal)],1,96)
    # Restrained edge highlights and the broken registration band belong to
    # the game prop. No part of the foreground ring is attached to the HUD.
    for j in range(72):
        a=2*pi*j/72.
        radial=cos(a)*Y+sin(a)*Z
        tangent=-sin(a)*Y+cos(a)*Z
        if j%18 not in (0,1,17):
            obox(-6.65*X+4.93*radial+Z*axis,X*.055,radial*(.085 if j%6 else .14),
                 tangent*.104,'4d504b' if j%6 else '737067','Rubber')
    for i in range(44):
        a=i*pi/22
        u=cos(a)*Y+sin(a)*Z
        v=-sin(a)*Y+cos(a)*Z
        obox(-4.35*X+5.3*u+Z*axis,X*2.69,u*.34,v*.37,rubber if i%4 else metal,'Rubber')
        if i%11==0:
            obox(-6.70*X+4.78*u+Z*axis,X*.11,u*.36,v*.15,amber)
    for s in (-1,1):
        pipe((.9,4.49*s,axis),(.9,5.75*s,axis),1.71,metal,'Enamel',16)
        pipe((.9,5.73*s,axis),(.9,5.96*s,axis),1.42,rubber,'Enamel',16)
        beam((-2.91,0,axis),(-2.91,s*.254,axis-.248),.111,.062,'1e1010')
        beam((-3.,0,axis),(-3.,s*.235,axis-.23),.056,.056,'f7450b','Glow')
        box((-3.,s*2.65,axis),(.08,3.66,.051),dark)
        for j in range(3):box((-3.05,s*(.98+.8*j),axis),(.084,.07,.215),dark)
    box((-3.,0,axis-2.59),(.06,.051,3.63),dark)
    box((-3.,0,axis-1.28),(.06,.49,.06),metal)
    pipe((2.43,0,axis+4.57),(2.43,0,axis+5.49),1.73,rubber,'Enamel',16)
    pipe((2.43,0,axis+5.47),(2.43,0,axis+5.67),1.58,rim,'Enamel',16)

styles=(('',open_view),('Window',window),('Far',far_view))
