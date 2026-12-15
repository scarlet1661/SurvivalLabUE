"""Shared hardware at the five exit lanes and four data stations. The layout owns the IDs."""
from field_mesh import *
ink='292e2d'; tar='232828'; iron='5f6059'; white='dcd3b6'
grey='88897f'; pale='bcbbac'; dark='141918'
def gate(mark,i,x,y,code,yaw,accent):
    mark(i,(x,y,0),'exit',code,yaw)
    a=math.radians(yaw); f=X*cos(a)+Y*sin(a);s=Y*cos(a)-X*sin(a)
    p=Vector((x,y,0))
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
        sign(code,p+f*(44+t*38.7)+Z*426,347,46,white,-s*t,Z)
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
        obox(p+f*j*35+Z*162,f*4,s*113,Z*81,dark,'Glass')
        sign(code,p+f*j*38+Z*176,87,16,co,-s*j,Z,'Glow')
        for k in (-1,1):obox(p+f*j*38+s*k*23+Z*129,f*3,s*34,Z*3,co,'Glow')
        obox(p+f*j*36+Z*106,f*32,s*102,Z*9,tar)
        obox(p+f*j*38+Z*112,f*22,s*61,Z*3,grey)
        obox(p+f*j*38+Z*54,f*3,s*72,Z*33,ink)
    if i in (35,38):
        pipe(p+Z*227,p+Z*454,5,iron,n=9,r2=2)
        for k in range(3):beam(p+Z*(347+37*k)-s*51,p+Z*(347+37*k)+s*51,3,5,pale)
        pipe(p+Z*454,p+Z*474,6,co,'Glow')
