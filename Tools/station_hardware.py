"""Shared hardware at the five exit lanes and four data stations. The layout owns the IDs."""
from field_mesh import *
from Finish.signals import console,gate_header,waiting_lane
ink='292e2d'; tar='232828'; iron='5f6059'; white='dcd3b6'
grey='88897f'; pale='bcbbac'; dark='141918'
def vestibule(p,f,s,code,yaw,accent,i):
    """Covered through-lane between yard and perimeter. A 4.18 m opening at
    the portal stays clear across the full 3.36 m exit circle and both starts."""
    state=rng.getstate()
    mid=p-f*254
    for t in (-1,1):
        side=s*t
        wall=mid+side*230
        collision(list(wall+Z*164),(548,30,328),code+' waiting wall',-1,yaw)
        # Cast plinth, recessed metal infill and high wired glazing. No
        # invisible barrier in a doorway or gap below the canopy.
        obox(wall+Z*38,f*548,s*30,Z*76,'777c72','Concrete')
        obox(wall+Z*179,f*545,s*12,Z*206,'506467')
        obox(wall+Z*302,f*546,s*11,Z*51,'405358','Glass')
        for j in range(5):
            q=wall+f*(j*136-272)
            obox(q+Z*201,f*10,s*27,Z*254,ink)
            obox(q+Z*86,f*14,s*29,Z*29,iron)
            if j==4:continue
            for k in (-1,1):
                panel=q+f*68+side*k*7
                obox(panel+Z*167,f*124,s*3.4,Z*168,'6d7974' if j%2 else '717a74')
                for stripe in range(-4,5):
                    obox(panel+f*(stripe*13)+side*k*2+Z*162,f*4,s*2.8,Z*146,'606d6b')
                obox(panel+Z*261,f*125,s*5,Z*17,tar)
                obox(panel+Z*274,f*126,s*7,Z*7,iron)
            obox(q+f*68+Z*301,f*5,s*15,Z*47,iron)
            # A continuous rail, with the mounts fixed to the uprights.
            beam(q-side*12+Z*112,q-side*21+Z*112,4,4,iron)
        pipe(wall-f*269-side*19+Z*112,wall+f*269-side*19+Z*112,2.5,'a19c87')
        obox(wall+Z*78,f*548,s*30,Z*5,ink)
        for end in (-1,1):
            post=wall+end*f*268
            obox(post+Z*165,f*16,s*30,Z*330,iron)
            obox(post+Z*144,f*17,s*31,Z*14,accent)
        # Slotted drain along the pavement leaves the painted waiting ring visible.
        obox(wall-side*36+Z*.72,f*541,s*17,Z*.96,tar,'Rubber')
        for j in range(34):
            obox(wall+f*(16*j-264)-side*36+Z*1.26,f*8,s*16,Z*.56,iron)
    # Shallow steel roof over the two windscreens. The cross members and
    # lights sit well above a jumping avatar and the normal follow camera.
    roof=mid+Z*338
    collision(list(roof),(565,505,27),code+' canopy',-1,yaw)
    obox(roof+Z*6,f*563,s*503,Z*14,iron)
    for j in range(-2,3):
        girder=roof+f*(j*136)
        obox(girder-Z*6,f*13,s*486,Z*15,ink)
        if j%2:
            obox(girder-Z*14,f*20,s*244,Z*8,tar)
            obox(girder-Z*18.6,f*14,s*222,Z*2,white,'Glow')
    for t in (-1,1):
        obox(roof+s*t*247,f*572,s*10,Z*30,tar)
    lintel=roof-f*284
    obox(lintel-Z*5,f*12,s*504,Z*60,ink)
    obox(lintel+Z*24,f*14,s*504,Z*4,iron)
    waiting_lane(p,f,s,i)
    gate_header(i,lintel-f*7-Z*3,s,-f,355,46)
    for t in (-1,1):
        obox(lintel-f*6.8+s*t*194-Z*2,f*1.6,s*49,Z*6,accent,'Glow')
    rng.setstate(state)

def gate(mark,i,x,y,code,yaw,accent):
    mark(i,(x,y,0),'exit',code,yaw)
    a=math.radians(yaw); f=X*cos(a)+Y*sin(a);s=Y*cos(a)-X*sin(a)
    p=Vector((x,y,0))
    if i in (40,41):vestibule(p,f,s,code,yaw,accent,i)
    for t in (-1,1):
        q=p+s*t*230+f*44
        collision(list(q+Z*216),(47,42,432),code+' support',-1,yaw)
        obox(q+Z*216,f*47,s*42,Z*432,ink)
        obox(q+Z*98,f*52,s*48,Z*196,iron)
        obox(q+Z*193,f*53,s*49,Z*16,accent)
        obox(q-f*24+Z*284,f*5,s*15,Z*99,accent,'Glow')
        beam(q+Z*319,q-s*t*93+Z*396,16,19,iron)
        for j in range(5):
            obox(p+f*(100-50*j)+s*189*t+Z*.99,f*25,s*19,Z*.43,accent)
    obox(p+f*44+Z*420,f*75,s*548,Z*98,ink)
    obox(p+f*44+Z*471,f*81,s*558,Z*10,accent)
    for t in (-1,1):
        gate_header(i,p+f*(44+t*38.7)+Z*426,-s*t,f*t,498,73)
        obox(p+f*(44+t*38.5)+Z*383,f*3,s*470,Z*6,accent,'Glow')
    for j in range(32):
        theta=j*2*pi/32
        box(p+Vector((cos(theta)*168,sin(theta)*168,.94)),(11,31,.45),accent,'RoadPaint',math.degrees(theta))
    for j in [-1,1]:
        beam(p+f*45+Z*1.15,p-f*17+s*j*59+Z*1.15,1.2,17,white)
def terminal(mark,i,x,y,code,yaw,co):
    mark(i,(x,y,0),'console',code,yaw)
    a=math.radians(yaw); f=X*cos(a)+Y*sin(a);s=Y*cos(a)-X*sin(a)
    p=Vector((x,y,0))
    collision((x,y,99),(61,125,198),'Panel '+code,-1,yaw)
    obox(p+Z*10,f*79,s*142,Z*20,tar)
    obox(p+Z*86,f*55,s*113,Z*162,iron)
    obox(p+Z*167,f*67,s*130,Z*115,ink)
    obox(p+Z*227,f*71,s*134,Z*6,co)
    for j in [-1,1]:
        obox(p+f*j*35+Z*162,f*4,s*113,Z*81,dark,'Panel')
        for k in (-1,1):obox(p+f*j*38+s*k*23+Z*129,f*3,s*34,Z*3,co,'Glow')
        obox(p+f*j*36+Z*106,f*32,s*102,Z*9,tar)
        obox(p+f*j*38+Z*112,f*22,s*61,Z*3,grey)
        obox(p+f*j*38+Z*54,f*3,s*72,Z*33,ink)
    console(i,p,f,s,co)
    if i in (35,38):
        pipe(p+Z*227,p+Z*454,5,iron,n=9,r2=2)
        for k in range(3):beam(p+Z*(347+37*k)-s*51,p+Z*(347+37*k)+s*51,3,5,pale)
        pipe(p+Z*454,p+Z*474,6,co,'Glow')
