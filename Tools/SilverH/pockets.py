"""Individually cut bellows and flaps. Map (across, up, lift) to cloth."""
from tailor import *
from canvas import shell
from sleeves import puff
def window(name,map_,w,h,depth,dye,g,slot,s,tag,*,soft=.17,shift=0,framed=True,reverse=False,slant=0):
    def place(x,y,z):
        return map_(x,y+slant*x,z+shift)
    # Folded perimeter, slightly crowned face. Depth measured from the supporting cloth.
    ribs=[-1.,-.94,-.76,-.4,0,.4,.76,.94,1.]
    def pt(i,j):
        x=w/2*i;y=h/2*j
        k=step(.72,1,abs(j))*step(.72,1,abs(i))
        z=depth*(1-.06*i*i-.04*j*j)+min(1.4,.16*depth)*sin(i*3.4+.7*j)*cos(j*1.21)
        return (x*(1-k*min(.084,soft*.47)),y*(1-k*min(.078,soft*.37)),z)
    rows=[]
    for j in ribs:
        row=[pt(i,j)for i in ribs]
        rows.append([place(*p)for p in row])
    frame=[pt(i,-1)for i in ribs[:-1]]+[pt(1,j)for j in ribs[:-1]]+[pt(i,1)for i in ribs[::-1][:-1]]+[pt(-1,j)for j in ribs[::-1][:-1]]
    sidewall=[]
    for amount,scale in [(0.,.958),(.16,.99),(.52,.97),(.84,1.02),(.969,1.014),(1,1)]:
        sidewall.append([place(x*scale,y*scale,z*amount)for x,y,z in frame])
    panel(name+' · gusset',sidewall,dye,g,slot,s,tag,wrap=True,flip=reverse,reduce=(1,2))
    panel(name+' · face',rows,dye,g,slot,s,tag,flip=reverse,reduce=(2,2))
    if framed:
        for j,(r,col)in enumerate([(.77,'seam' if dye in ('jacket','light','buff') else 'black'),(.54,'linen' if dye in ('jacket','light','buff')else 'grey')]):
            inset=2.5+2*j
            thread=[place(x*(1-inset/w),y*(1-inset/h),z+.23)for x,y,z in frame+[frame[0]]]
            path(name+' · topstitch '+str(j),thread,r,col,g,slot,s,tag+'-border',n=5,detail=bool(j))
    return place
def bellow(title,mapper,width,height,depth,s,slot='coat',g=POCKET,tag='mantle-pocket',reverse=False,tab=True):
    window(title,mapper,width,height,depth,'buff',g,slot,s,tag,reverse=reverse)
    drop=height*.294
    def cover(x,y,z):
        return mapper(x,y+height/2-drop*.45,z+depth*step(drop*.69,drop*.28,y)+.8)
    window(title+' · flap',cover,width+7,drop,5.7,'jacket',g,slot,s,tag+'-flap',soft=.22,reverse=reverse,slant=.07)
    if tab:
        def strap_pt(k,y,z):
            return mapper(k+1,y,depth+z)
        ys=interval(.22*height,-.269*height,9)
        # The pull leaves its keeper and hangs clear of the crowned pocket,
        # including the bottom fold after export resamples the rounded front.
        points=[strap_pt(0,y,3.95+3.4*step(.07*height,-.265*height,y)+.8*cos(y*.1))for y in ys]
        strap(title+' · pull',points,16,1.65,(.53,0,1),'orange',g,slot,s,'mantle-tie',edge='orange2',reduce=(2,1))
        stitch_loop(title+' · return',lambda a,b:strap_pt(a,height*.198+b,6.),[9,3.5],1.15,'alloy',g,slot,s,tag+'-bar',1.5)
        org=Vector(cover(4,-drop*.282,6.72))
        u=Vector(cover(6,-drop*.282,6.72))-org
        v=Vector(cover(4,-drop*.282+2,6.72))-org
        stud(title+' · button',org,u,v,5.45,4.81,1.47,'alloy',g,slot,s,tag+'-stud',.99,n=16)
    else:
        def tiny(x,y,z):
            # Follow the outward billow of the supporting panel. A flat label
            # vanishes under the high spot when the sleeve is resampled.
            u,v=x+16,y-height*.246
            i,j=2*u/width,2*v/height
            skin=depth*(1-.06*i*i-.04*j*j)+1.4*sin(i*3.4+.7*j)*cos(j*1.21)
            return mapper(u,v,z+skin+1.95)
        window(title+' · ID',tiny,11,27,1.6,'strap',g,slot,s,tag+'-id',framed=False,reverse=reverse)
def pockets():
    def front(x,y,z):
        a=.645+x/128+.00025*y
        q=Vector(shell(1269+y,a,.8))
        # Keep the mouth against the fabric, allow a little slack down the center.
        return tuple(q+Vector((sin(a),0,cos(a)))*(z+2.8*bell(y,31)*bell(x,47)))
    bellow('Left chest',front,67,111,14,0)
    for s in [1,-1]:
        to=arm(s)
        def field(x,y,z):
            a=1.19+x/57
            t=127-y
            r,d,_=puff(s,t,a)
            return to((r+z+2.5)*sin(a)+1.6,t-.06*x,(d+z+2.5)*cos(a)+1.1)
        bellow(rot(s)+' · sleeve pocket',field,61,91,9.6,s,'upper',POCKET,'field-pocket',s<0,False)
