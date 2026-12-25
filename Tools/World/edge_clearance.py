"""Check the joint envelope against previously traversable doorway samples.

This is a geometric regression fixture, not a replacement for replaying a
door interaction after a layout change. Live coverage is in FogEdgeSurvey.
"""
from pathlib import Path
from itertools import pairwise
import json

base=Path(__file__).resolve().parents[2]/'Saved/WorldSurvey'
def intersects(a,b,p,h):
    low,high=0.,1.
    for x,y,c,r in zip(a,b,p,h):
        if abs(y-x)<.00001:
            if abs(x-c)>r:return False
            continue
        l,u=sorted(((c-r-x)/(y-x),(c+r-x)/(y-x)))
        low=max(low,l)
        high=min(high,u)
        if low>high:return False
    return True

def check(name,expected):
    data=json.loads((base/(name+'.trace.json')).read_text('utf8'))
    rows=json.loads((base/(name+'.json')).read_text('utf-8-sig'))
    bodies=[r['at'] for r in rows if r.get('half')==[396,440.5,560] and abs(r['yaw'])==90]
    seals=[((x+xx)/2,y,z) for x,y,z in bodies for xx,yy,zz in bodies
           if (xx-x) in (910,918) and y==yy and z==zz]
    assert len(seals)==expected,(name,len(seals))
    trials=[]
    for k,(kind,spans) in data['routes'].items():
        for span,result in zip(spans,data['trace'][k][-1],strict=True):
            if result==[False,False]:
                trials.append((k,*span))
    for k,points in data['walks'].items():
        assert points,(name,k)
        trials.extend((k,a,b) for a,b in pairwise(points))
    # Conservative cover including sill and coping, expanded by the standing capsule.
    for k,start,end in trials:
        for p in seals:
            assert not intersects(start,end,p,(29+34,409+34,570+90)),(name,k,p,start,end)
    print(name,len(seals),'seals',len(data['routes']),'door fixtures',len(data['walks']),'walks',len(trials),'clear segments')
    return len(trials)

if __name__=='__main__':
    names='NorthRidge TidalBasin TigerMouth MainHall CoreLab Campus'.split()
    print('JOINT_CLEARANCE',sum(check(n,k) for n,k in zip(names,(2,0,13,8,0,18),strict=True)))
