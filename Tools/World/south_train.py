"""Service the original transfer.py three-car shuttle and reuse the gate checkpoint.
UE centimetres. X along the track, station side at -Y. Door parts travel with the car."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,box,beam,sign,slab,export,pipe

ink='292e2d'; tar='232828'; iron='5f6059'; navy='444f54'; ochre='874936'
teal='585f47'; grey='88897f'; amber='c18a45'; light='f5edd6'; rim='adb3a8'
green='234544'; step='666d6c'; gold='d9a753'

def text(t,p,w,h,c=light,m='Glow'):
    sign(t,p,w,h,c,-X,Z,m,'DispatchHeavy')

def middle_bay(city=False):
    # Original profile, but cut the saloon around the central double doors.
    for d in (-1,1):
        for z,w,b,h,c in ((157,1493,319,134,'d2d6ca'),(239,1497,310,80,tar),
                          (121,1491,322,48,teal),(150,1490,326,8,amber)):
            box(((w/2+142)*.5*d,0,z),(w/2-142,b,h),c)
        box((d*112,0,194),(60,318,209),'d2d6ca')
        box((d*85,-158,200),(9,15,205),ink)
        box((d*79,-11,202),(7,264,196),teal)
        box((d*54,84,144),(44,69,15),green)
        box((d*70,84,177),(8,68,63),teal)
        box((d*58,84,124),(15,44,39),iron)
        pipe((d*68,-75,106),(d*68,-75,290),2.5,gold,n=12)
        box((d*75,-153,199),(4,6,184),light,'Glow')
        box((d*128,-160,213),(35,4,71),tar,'Glass')
        # A raised grab rail and detachable seat cushions line the return bay.
        # Keep the entire central boarding lane and passenger eye path clear.
        for z,h,col in ((115,16,ink),(162,7,amber),(253,4,rim),(280,18,ink)):
            box((d*75,-10,z),(4,258,h),col)
        for y in (-133,-48,35,117):
            box((d*74,y,206),(2.5,2,88),ink)
        for y in (-91,-7,76):
            box((d*74,y,210),(3.4,78,85),'a5a795')
            box((d*72,y,175),(2,66,3),rim)
            for n in (-1,1):
                for z in (171,248):
                    pipe((d*71.5,y+n*35,z),(d*72.7,y+n*35,z),.82,iron,n=7)
        for z in (107,162,201,273):
            pipe((d*68,-75,z),(d*68,-75,z+5),3.12,rim,n=11)
        pipe((d*61,22,109),(d*61,22,281),1.65,gold,n=10)
        for h in (132,212,248):
            pipe((d*61,22,h),(d*76,22,h),1.56,iron,n=10)
            pipe((d*61,22,h-2),(d*61,22,h+2),2.4,rim,n=10)
        pipe((d*64,-134,270),(d*64,121,270),2.2,amber,n=10)
        box((d*71,-13,282),(8,228,3),light,'Glow')
        for y in (68,101):
            box((d*51,y,152),(38,31,5),'324645','Rubber')
            box((d*65,y,181),(5,31,52),green,'Rubber')
            box((d*32,y,146),(2,30,4),amber)
        box((d*61,122,188),(5,5,109),iron)
        for z in (108,286):
            box((d*64,3,z),(11,260,6),navy)
        for y in (-54,-17):
            for i in range(5):
                box((d*72,y,261+2*i),(3,29,1),ink)
    for side in (-1,1):
        for j in range(4):
            box((side*(50+5*j),-1,104.3),(2,281,.5),rim)
        box((0,side*71,104.4),(133,3,.7),iron)
    box((0,149,193),(280,22,215),'ced0bf')
    box((0,132,188),(144,14,116),green)
    text('B' if city else '04',(0,123,218),74,40)
    text('南线',(0,123,171),64,27)
    box((0,0,101),(294,327,6),step)
    box((0,-155,104),(147,15,3),gold)
    box((0,0,309),(1481,296,33),'d5dad2')
    box((0,-30,291),(113,209,5),iron)
    for x in (-36,36):
        box((x,-30,287),(18,192,5),light,'Glow')
        for y in (-113,54):
            box((x,y,284),(20,2,3),iron)
    box((0,-161,308),(226,9,22),teal)
    text('B   接驳' if city else '04   南线',(0,-167,308),119,16)

def shuttle(city=False):
    for i in ((0,) if city else range(-1,2)):
        cx=i*1560
        box((cx,0,71),(1484,280,55),ink)
        if i:
            box((cx,0,157),(1493,319,134),'d2d6ca')
            box((cx,0,239),(1497,310,80),tar)
            box((cx,0,300),(1481,296,51),'d5dad2')
        else:middle_bay(city)
        box((cx,0,332),(1278,244,24),grey)
        for j in [-1,1]:
            box((cx+j*680,0,343),(83,214,28),ink)
            if i:
                box((cx,158*j,121),(1491,6,48),teal)
                box((cx,161*j,150),(1490,4,8),amber)
            box((cx,150*j,294),(1492,3,9),iron)
            for k in range(-5,6):
                if not i and abs(k)<2:continue
                x=cx+k*126
                if abs(k)==3:
                    box((x,159*j,199),(136,7,208),ink)
                    for t in [-1,1]:
                        box((x+t*31,164*j,199),(59,3,197),ochre)
                        box((x+t*31,167*j,224),(48,3,71),tar,'Glass')
                else:
                    box((x,156*j,236),(107,6,63),'5d8288','Glass')
                    box((x,160*j,252),(105,2,9),'dbb789','Glow')
            for k in [-1,1]:
                for n in [-1,1]:
                    x=cx+454*k+n*74
                    # Split bogies, with a wheel at each end. Rail level is z=0.
                    pipe((x,112*j,45),(x,125*j,45),13,iron,n=12)
            if i:sign('NORTH  09',(cx,162*j,172),190,20,ink,X*j,Z)
        if not city and i!=1:box((cx+780,0,181),(75,280,255),iron,'Rubber')
        for end in ((-1,1) if city else ((i,) if i else ())):
            x=cx+746*end
            slab((x,147,316),(x,-147,316),(x+end*73,147,148),navy,'Glass',11)
            box((x+end*34,0,132),(89,276,62),teal)
            for j in (-1,1):box((x+end*78,101*j,144),(11,37,18),'fff1b7','Glow')
    export('SM_SouthSingle' if city else 'SM_NorthShuttle')

def portal():
    # From 04 to the board edge: the old concrete railway plinth is 94 cm high.
    for i in range(6):
        h=(i+1)*104/6
        box((0,151+i*26,h/2),(207,26,h),step,'Concrete')
        box((0,140+i*26,h),(207,4,2),gold)
    box((0,437,101),(208,286,6),iron)
    box((0,570,104),(205,16,2),gold)
    for i in range(12):box((0,303+i*21,104),(189,3,1),rim)
    for d in (-1,1):
        x=d*104
        box((x,222,66),(15,166,132),green)
        box((x,441,82),(12,278,59),ink)
        for y in (320,441,558):
            box((d*98,y,155),(8,7,110),rim)
            box((d*98,y,214),(10,10,10),gold)
        for z in (156,210):
            pipe((d*98,320,z),(d*98,558,z),3.4,iron,n=12)
            pipe((d*98,130,z-89),(d*98,320,z),3.4,gold,n=12)
        # Keep the validation line exactly at the player-facing ends of the steps.
        box((d*141,136,64),(69,36,128),ink)
        box((d*141,116,74),(65,5,79),green)
        box((d*141,114,107),(46,4,4),light,'Glow')
        box((d*141,119,139),(59,24,23),iron)
        box((d*141,106,139),(50,3,17),tar)
        text('04',(d*141,104,139),24,13)
        for h in range(4):box((d*141,111,44+h*6),(50,3,3),rim)
        box((d*87,138,48),(37,52,96),step)
        box((d*87,132,97),(38,43,6),ink)
        box((d*87,126,101),(27,24,3),gold)
        for z in (71,85):
            box((d*35,121,z),(70,4,4),amber)
        box((d*153,229,87),(12,159,176),iron)
        for z in (46,92,142):box((d*153,229,z),(15,159,4),rim)
    box((0,119,80),(68,6,26),tar)
    text('检票',(0,115,80),47,16)
    export('SM_SouthStop')

def leaf():
    box((0,0,200),(78,7,194),ochre)
    box((0,-4,232),(61,3,90),ink)
    box((0,-6,232),(51,2,79),navy,'Glass')
    box((0,-5,128),(74,4,8),gold)
    for d in (-1,1):box((d*37,-4,200),(3,4,195),tar)
    box((0,-5,290),(59,4,4),light,'Glow')
    export('SM_SouthLeaf')

if __name__=='__main__':
    shuttle()
    portal()
    leaf()
    print('STOP_DECK_OK')
