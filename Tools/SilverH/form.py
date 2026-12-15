"""Fitted athletic under-form. Shared armholes and saddle before layered tailoring."""
from tailor import *
torso=[
 (944,155,94,103),(965,155,99,108),(1000,149,101,103),(1030,142,99,99),
 (1084,117,84,85),(1100,109,81,81),(1130,99,77,76),(1160,96,74,75),
 (1195,101,78,76),(1225,105,83,80),(1250,112,92,82),(1276,117,114,85),
 (1304,121,126,86),(1328,125,119,85),(1348,128,107,83),(1370,133,90,79),
 (1397,134,79,76),(1414,130,69,69),(1429,112,62,61),
 (1440,78,53,59),(1452,51,44,51),(1460,40,38,46),(1485,36,37,42),(1512,36,39,43)]
def bodypoint(y,a,shell=0):
    w,f,b=sample(torso,y)
    x=sin(a);z=cos(a)
    x*=w+shell
    out=z*((f+b)/2+shell)+(f-b)/2
    out-=bell(x,22)*8*bell(y-1302,49)*step(.2,.66,z)
    out+=3*bell(abs(x)-52,34)*bell(y-1304,47)*step(.5,.98,z)
    out+=bell(x,15)*4.5*step(-.55,-.95,z)*bell(y-1190,260)
    fore=step(.45,.99,z)
    h=y+bell(y-1420,64)*(4-7*fore*bell(x,30))
    return (x,h,out)
def foundation():
    pts=[];faces=[]
    def point(p):
        pts.append(loc(p))
        return len(pts)-1
    def row(positions):return [point(p)for p in positions]
    def join(a,b):
        assert len(a)==len(b)
        for i in range(len(a)):
            j=(i+1)%len(a)
            faces.append((a[i],a[j],b[j],b[i]))
    trunk=[]
    n=48
    for j,(y,*_) in enumerate(torso):
        trunk.append(row([bodypoint(y,a) for a in angles(n)]))
        if j:
            for i in range(n):
                if 12<=j-1<18 and (9<=i<15 or 33<=i<39):continue
                k=(i+1)%n
                faces.append((trunk[j-1][i],trunk[j-1][k],trunk[j][k],trunk[j][i]))
    # Joining outside and inside chains along a common bridge.
    seam=row([(0,938-45*sin(i*pi/8)**.65,-6+102*cos(i*pi/8)) for i in range(1,8)])
    for s in [1,-1]:
        def t(j,i):return trunk[j][(s*i)%n]
        boundary=[t(j,9) for j in range(15,18)]+[t(18,i) for i in range(9,15)]
        boundary+=[t(j,15) for j in range(18,12,-1)]+[t(12,i) for i in range(15,9,-1)]+[t(j,9)for j in range(12,15)]
        to=arm(s)
        for y,w,d in [(23,43,51),(50,42,49),(82,41,47),(105,42,45),(142,40,41),(174,38,38),(221,32,34),
                      (241,30,31),(255,30,30),(265,30,30),(276,30,31),(290,31,32),(324,34,34),(360,31,33),
                      (388,27,30),(427,22,28),(463,18,25),(493,17,24),(522,16,32),(561,14,34),(580,9,30)]:
            nxt=row([to(w*sin(a),y-41*max(0,sin(a))*step(76,16,y)+76*max(0,-sin(a))*step(157,15,y),
                        d*cos(a)-5*max(0,-cos(a))*bell(y-260,18))for a in angles(24)])
            join(boundary,nxt);boundary=nxt
        boundary=[t(0,i)for i in range(25)]+seam[::-1]
        to=leg(s)
        for y,w,d in [(112,75,89),(134,74,85),(158,71,81),(191,68,76),(242,63,70),(314,54,65),(368,48,59),
                (414,44,52),(443,42,48),(465,43,47),(478,42,46),(495,40,46),(510,40,46),(534,40,45),
                (572,43,48),(625,47,53),(676,46,52),(716,41,46),(755,36,40),(809,29,36),(886,25,30),(940,26,31)]:
            nxt=row([to(w*sin(a-pi/4),y+14*bell(circle(a+pi/4),.8)*step(145,91,y),d*cos(a-pi/4)-9*bell(y-650,114))for a in angles(32)])
            join(boundary,nxt);boundary=nxt
    used=sorted({i for q in faces for i in q})
    ids={j:i for i,j in enumerate(used)}
    o=mesh('Fit · continuous jersey', [pts[i] for i in used], [tuple(ids[i] for i in q)for q in faces],fabric('form'),FORM,41,1)
    bm=bmesh.new();bm.from_mesh(o.data)
    for i in range(6):
        blendset=[v for v in bm.verts if .078<abs(v.co.x)<.185 and 1.241<v.co.z+1.609<1.445]
        bmesh.ops.smooth_vert(bm,verts=blendset,factor=.57,use_axis_x=True,use_axis_y=True,use_axis_z=True)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(o.data);bm.free()
    o['role']='Tailoring and load tests only. Head, hand ends and feet are separate.'
    return o
