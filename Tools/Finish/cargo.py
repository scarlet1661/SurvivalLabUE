"""Fixed transshipment goods. Keep old footprints, crane straps and vault heights."""
from field_mesh import *

iron='38403e'
bolt='8b9085'
pitch='242827'
cream='e3d6b0'
amber='d38a36'
sea='2d635f'
orange='b75031'


def plate(q,n,r,w,h,c,t=1):
    obox(q,n*t,r*w,Z*h,c)


def short_code(text,p,r,w,h,c):
    sign(text,p,w,h,c,r,Z,typeface='BarlowCondensed-Bold')


def vent(q,r,n,w,h):
    plate(q,n,r,w,h,pitch,3.)
    for i in (-1,0,1):
        plate(q+n*2+Z*(h*.27*i),n,r,w+2,2,'6d7368',2)


def van(x,y,col,w,d,h,level):
    """Folded ribs replace rectangular slats. Lands for the original rust
    overlay are still 12cm wide at 26cm pitch, 2.5cm above the side sheet.
    The fittings sit on the centre of each boss; do not thicken the doors."""
    p=Vector((x,y,level*h))
    total=int((w-58)/26)
    lot=(abs(int(x*31+y*89))+(21 if y<0 else 47)+level*419)%10000
    paint=amber if (lot+level)%3 else 'be643f'
    for dz in (7,h-7):
        box(p+Z*dz,(w+3,d+4,14),dye(col,.66))
    for k in (-1,1):
        n=Y*k;r=X*k
        panel=p+n*d*.5
        for i in range(total):
            b=panel+X*((i-(total-1)/2)*26)
            c=dye(col,.75+.017*((lot+i*7)%10))
            # Rolled steel has a flat crown and four pressed, tapered edges.
            tu=[b+r*(s*10)+Z*(h*.5+z*(h*.5-15)) for s,z in ((-1,-1),(1,-1),(1,1),(-1,1))]
            tv=[b+r*(s*6)+n*2.5+Z*(h*.5+z*(h*.5-20.5)) for s,z in ((-1,-1),(1,-1),(1,1),(-1,1))]
            face(tv[::-1],c,'Enamel')
            for j in range(4):
                face([tu[j],tu[j-1],tv[j-1],tv[j]],dye(c,(.66,.76,1.08,.93)[j]),'Enamel')
        # Data plate lies between lashings, not on a floating text plane.
        a=panel+Z*(h-63)
        plate(a+n*2.67,n,r,89,36,dye(col,.46),.79)
        short_code('NR  %04d'%lot,a+n*3.66+Z*5,r,76,15,cream)
        for u in (-30,-20,-8,7,27):plate(a+n*3.39+r*u-Z*10,n,r,6 if u<0 else 13,2,cream,.42)
        for a in (-1,1):
            c=panel+r*a*(w*.5-11.5)
            for t in (-1,1):
                z=(h-7) if t>0 else 7
                q=c+Z*z
                plate(q,n,r,25,14,iron,10)
                plate(q+n*5.1,n,r,12,6,pitch,.7)
                plate(q-r*a*27+n*2.65,n,r,21,9,paint,.9)
            vent(c-r*a*41+n*2.6+Z*(h-42),r,n,27,12)
        if lot%4!=0:
            # Stencilled pair of bars stays on the rib crowns.
            for u in (-.5,.5):
                for t in (-1,1):
                    q=panel+r*(t*(4 if total%2 else 3.5)*26+u*5)+n*2.83+Z*(47+u*5)
                    plate(q,n,r,3.6,33,paint,.42)
        # Flush corner castings, two ribbed doors, lock rods and hinge straps.
        n=X*k;r=-Y*k
        end=p+n*(w*.5)
        for j in (-1,1):
            q=end+r*(d*.5-6)*j
            plate(q-n*8+Z*h*.5,n,r,19,h,dye(col,.55),20)
            plate(q+n*2.6+Z*(h-45),n,r,15,39,paint,1.5)
            leaf=end+r*d*j*.22
            plate(leaf+Z*h*.5,n,r,d*.427,h-41,dye(col,.76),5)
            for dz in (.18,.32,.55,.71,.86):
                plate(leaf+n*2.83+Z*dz*h,n,r,d*.40,6.5,dye(col,.52),.72)
            for dz in (.18,.53,.84):
                b=end+n*3+r*j*(d*.5-17)+Z*dz*h
                plate(b-r*j*6,n,r,28,7.5,iron,3.)
                pipe(b+n*1.3-Z*7.5,b+n*1.3+Z*7.5,2.8,bolt,n=7)
            for delta in (-1,1):
                ctr=leaf+r*delta*d*.11+n*4.55
                pipe(ctr+Z*20,ctr+Z*(h-20),2.34,bolt,n=7)
                for dz in (25,h*.48,h-25):
                    plate(ctr+Z*dz,n,r,9,7.5,iron,5.6)
                grip=ctr+Z*h*.405
                plate(grip+n*1.5,n,r,11,12,bolt,4)
                beam(grip+n*3,grip+n*3-r*delta*20,3.3,3.8,pitch)
            # Weight class and shipping stripes. No luminous/usable-item colours.
            at=leaf+Z*h*.638+n*3.
            plate(at,n,r,34,25,cream if j>0 else paint,1.)
            if j>0:short_code('2'+str(1+(lot%8))+'T',at+n*.93,r,26,12,iron)
            else:
                for m in (-1,0,1):
                    plate(at+n*.76+r*(8*m),n,r,3,17 if m else 11,iron,.5)


def spare(p,f,s,w,d,h,index):
    """Bearing edges and the unloaded top still align with measured()."""
    for i in (-1,1):
        n=f*i;r=-s*i
        x=p+n*(w*.5)
        for j in (-1,1):
            a=x+s*j*d*.28
            q=a+Z*h*.36
            plate(q,n,r,7.3,12,iron,1.4)
            plate(q+n*.88,n,r,5.4,8.5,bolt,.94)
            plate(q+n*1.45,n,r,2.4,6,pitch,.58)
            for dz in (9,h-9):
                plate(a+Z*dz+n*.31,n,r,6.8,6,bolt,1.45)
        # The other two sides can be the long ones. Draw joints and a pair
        # of carry sockets on them without raising the top at the vault point.
        n=s*i;r=f*i
        face_c=p+n*d*.5
        m=max(1,int((w-22)/33))
        for j in range(1,m):
            b=face_c+r*(w-22)*(j/m-.5)
            plate(b+Z*h*.50,n,r,1.35,h-24,iron,.75)
        for j in (-1,1):
            b=face_c+r*j*(w*.30)+Z*h*.56
            l=min(35,w*.232)
            plate(b+n*.27,n,r,l+3,14,bolt,1.1)
            plate(b+n*.96,n,r,l,12,pitch,.65)
            plate(b+n*1.27,n,r,l*.88,3,'686d5d',.85)
        q=face_c+n*.4+Z*(h-16)
        plate(q,n,r,min(w*.25,35),9,amber if index%3 else sea,1.2)
        for j in (-1,1):
            plate(q+r*j*4+n*.79,n,r,3,6,cream,.68)
