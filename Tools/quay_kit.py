"""Existing station apron modules shared by the test yard and city streets."""
from field_mesh import *
ink='292e2d'; tar='232828'; iron='5f6059'; white='dcd3b6'; sun='b76d36'; mint='a6b89a'
navy='444f54'; ochre='874936'; teal='585f47'; grey='88897f'; pale='bcbbac'; amber='c18a45'
dark='141918'; stone='88877a'; rust='723824'
def solid(at,size,color,mat='Concrete',name='Transfer',lane=-1,yaw=0):
    box(at,size,color,mat,yaw)
    collision(at,size,name,lane,yaw)
def stripes(x,y,count,c=white):
    for i in range(count):box((x+i*53,y,.4),(25,150,.47),c,'RoadPaint',12)
def guard(a,b,h=112):
    a=Vector(a);b=Vector(b)
    n=max(1,round((b-a).length/158))
    for i in range(n+1):
        p=a.lerp(b,i/n);pipe(p,p+Z*h,3.3,iron,n=7);box(p+Z*5,(14,14,10),ink)
    for k in (.53,1.):pipe(a+Z*(k*h),b+Z*(k*h),4,amber if k==1 else iron,n=9)
def lamp(p,s=1):
    p=Vector(p);pipe(p,p+Z*490,7,ink,n=10,r2=4)
    pipe(p,p+Z*74,14,iron,n=10,r2=10)
    beam(p+Z*489,p+Z*545+Y*s*105,7,8,iron)
    box(p+Z*544+Y*s*108,(38,107,9),tar)
    box(p+Z*539+Y*s*108,(34,100,2),'ffd1a1','Glow')
    collision(list(p+Z*244),(19,19,489),'Apron light')
def freight(x,y,col,w=640,d=257,h=266,level=0):
    floor=level*h
    solid((x,y,floor+h*.5),(w,d,h),col,'Enamel','Cargo stack')
    from Finish.cargo import van
    van(x,y,col,w,d,h,level)
