"""Adapt the existing city lintel, numbered lab doors and utility corridor fittings.
Out is +X from each exit. Inset landing panels use independent floor-centred origins."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from field_mesh import X,Y,Z,box,beam,pipe,sign,export

rail='6e8584'; iron='273334'; old='667373'; smoke='152022'; amber='deb356'
paper='e8e7d6'; green='29504e'; rust='773624'; pale='cddedb'; led='e8efd9'

def stencil(s,p,w,h,face=Y,c=led):
    sign(s,p,w,h,c,face,Z,'Glow','DispatchHeavy')

def lintel(lift):
    tint=rust if lift else green
    mark='B' if lift else 'A'
    for d in (-1,1):
        box((d*30,0,320),(4,448,71),iron)
        box((d*33,-155*d,320),(3,82,58),tint)
        stencil(mark,(d*35,-155*d,320),34,40,-Y*d)
        stencil('货运井' if lift else '后勤出口',(d*33,46*d,320),184,39,-Y*d)
        # On a diagonal arrival this is the most visible face.
        box((0,d*216,190),(79,10,162),smoke)
        stencil(mark,(0,d*210,238),29,36,-X*d)
        box((0,d*210,206),(58,3,3),amber,'Glow')
        stencil('上行' if lift else '地面',(0,d*210,179),59,24,-X*d)
        stencil('4 s' if lift else '7 s',(0,d*210,137),49,24,-X*d)
        for u in (-138,-61,16):
            box((u,d*134,1.26),(52,5,.36),paper,'RoadPaint')
        for u in (-201,-310,-419):
            beam((u,0,1.3),(u-39,d*47,1.3),1,12,amber if lift else paper,'RoadPaint')
        for z in (36,255):
            box((65,195*d,z),(18,8,29),rail)
            box((56,195*d,z),(3,7,23),pale,'Glow')

def passage():
    lintel(False)
    # The hall connector is separate from the return stair. The transfer
    # stair continues behind a keyed exit door above the floor.
    for side in (-1,1):
        box((226,side*153,187),(351,13,374),green)
        for j in range(4):
            box((100+j*79,side*145,215),(73,4,157),old)
            box((100+j*79,side*142,270),(60,4,6),paper,'Glow')
        for z in (98,135):
            pipe((78,side*118,z),(366,side*118,z+119),4,amber)
        for x in (78,224,366):
            h=(x-78)*.416
            pipe((x,side*118,h),(x,side*118,h+135),4,rail)
        box((390,side*57,231),(12,110,203),iron)
        box((383,side*57,260),(4,81,92),smoke)
        box((380,side*57,260),(2,71,79),'819997','Glow')
        box((378,side*57,260),(3,69,5),old)
        box((378,side*57,260),(3,4,78),old)
        box((377,side*57,206),(9,77,8),rail)
        box((59,side*144,163),(23,25,326),iron)
        box((46,side*144,150),(4,10,244),led,'Glow')
    for i in range(8):
        h=(i+1)*16
        box((98+37*i,0,h*.5),(37,283,h),old,'Concrete')
        box((84+37*i,0,h+1),(8,283,2),amber)
        for d in (-1,1):box((79+37*i,85*d,h-3),(2,34,3),'bb9953','Glow')
    box((399,0,241),(6,295,248),green)
    box((161,0,266),(22,276,48),smoke)
    stencil('地面接引',(149,0,266),116,23)
    for d in (-1,1):
        beam((147,95*d,260),(147,113*d,276),4,6,led,'Glow')
        beam((147,113*d,276),(147,131*d,260),4,6,led,'Glow')
    export('SM_LabCorridor')

def lift():
    lintel(True)
    # Floor and four tied guide rails give the freight car a real depth.
    box((369,0,9),(452,358,18),iron)
    box((369,0,20),(450,353,4),old)
    box((370,0,288),(459,357,25),iron)
    box((591,0,150),(13,352,266),rail)
    box((581,0,158),(9,220,107),smoke)
    stencil('B1',(575,0,174),85,49)
    stencil('货运上行',(575,0,126),130,22)
    for i in range(11):box((78+6*i,0,1+i*.82),(6,319,2+i*1.64),rail if i%2 else iron)
    for d in (-1,1):
        for x in (148,552):
            box((x,d*177,179),(22,35,357),iron)
            pipe((x,d*171,8),(x,d*171,362),8,rail)
            for z in (26,92,214,301):box((x,d*171,z),(34,29,15),amber)
        box((372,d*183,158),(453,12,289),old)
        for x in (202,310,418,526):
            box((x,d*169,152),(15,15,259),iron)
            box((x,d*160,115),(23,5,48),amber)
        for z in (65,115):pipe((175,d*144,z),(573,d*144,z),4,amber)
        for x in (224,488):
            box((x,d*74,271),(96,22,9),paper,'Glow')
        box((105,d*171,174),(67,36,346),iron)
        box((69,d*171,150),(5,14,216),rail)
        for j in range(5):
            beam((66,d*161,65+j*28),(66,d*181,77+j*28),4,10,amber)
        # Reader shares the control face with the live signal panels.
        box((58,d*133,147),(15,33,70),smoke)
        box((49,d*133,160),(5,22,25),old)
        box((45,d*133,151),(4,18,4),pale,'Glow')
        for j in range(3):box((49,d*133,128+j*5),(4,22,2),rail)
    box((113,0,308),(76,349,114),iron)
    box((104,0,241),(21,314,42),smoke)
    box((152,0,25),(19,316,8),amber)
    export('SM_LabCage')
    for i,name in enumerate(('CageLower','CageUpper')):
        z=66+i*103
        box((123,0,z),(11,302,103),iron)
        for y in (-111,-37,37,111):
            box((116,y,z),(6,69,82),rail)
            for offset in (-31,31):
                box((112,y+offset,z),(4,3,78),old)
            for h in (-33,33):pipe((109,y,z+h),(115,y,z+h),2,smoke,n=8)
        edge=z+(43 if i==0 else -43)
        box((111,0,edge),(8,302,13),amber)
        for j in range(-128,137,24):
            beam((106,j-6,edge-6),(106,j+4,edge+6),5,8,smoke)
        if i:
            box((109,0,z),(6,108,43),iron)
            stencil('B1',(105,0,z),48,25)
        export('SM_'+name)

    for j,(name,caption) in enumerate((('Lock','先核验 06'),('Bag','黑匣放入背包'),('Ready','上行就绪'),('Last','停止接应'))):
        c=('ffd588','ffbb6e','b9ffe2','fc9263')[j]
        stencil(caption,(92,0,240),135,21,Y,c)
        for d in (-1,1):
            y=d*98
            if j==2:
                for s in (-1,1):beam((91,y+12*s,235),(91,y,246),4,6,c,'Glow')
            else:box((91,y,240),(5,22,6),c,'Glow')
            box((64,d*171,214),(5,21,26),c,'Glow')
        export('SM_Cage'+name)

passage()
lift()
print('LAB_STOPS_OK')
