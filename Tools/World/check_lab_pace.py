"""Compare same-seed native -RidgeLabPace runs. A dead observer is a censored run."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
import re

def load(path):
    s=path.read_text('utf-8',errors='replace')
    assert re.search(r'RIDGE_END checks=[1-9][0-9]* failed=0 ',s),path.name
    seed,rank,play,guest=map(int,re.search('LAB_BEGIN ([0-9 -]+)',s)[1].split())
    frames=defaultdict(dict)
    for entry in re.findall('LAB_T ([0-9 -]+)',s):
        t,i,out,x,y,goal,n,hp,src,tags,gate,loot,flight,ammo=map(int,entry.split())
        frames[t][i]=dict(out=out,x=x,y=y,goal=goal,n=n,hp=hp,src=src,tags=tags,gate=gate,loot=loot,ammo=ammo)
        assert flight==0 and i<=4+2*rank,(path.name,t,i,flight)
    last=max(frames)
    ids=range(1,5+rank*2)
    assert list(frames)==list(range(last+1)) and all(len(v)==len(ids)+1 for v in frames.values())
    assert frames[0][0]['ammo']==30 and (last>=119 or frames[last][0]['out'])
    opening=[next((v[i]['goal'] for v in frames.values() if v[i]['goal']>=0),-1) for i in ids]
    assert min(opening)>=0,path.name
    assert all(len({(v[i]['x'],v[i]['y']) for v in frames.values()})>=3 for i in ids),path.name
    early=0
    for i in ids:
        before=frames[0][i]
        for t,frame in frames.items():
            who=frame[i]
            assert not before['out'] or who['out']==before['out'],(path.name,i,t)
            if who['out']==1 and not before['out']:
                assert before['gate']>=0 and before['loot']>0,(path.name,t,i)
            if who['out']==2 and not before['out'] and who['src']>0 and t<=20:early+=1
            before=who
    standing=sum(not frames[last][i]['out'] for i in ids)
    left=sum(frames[last][i]['out']==1 for i in ids)
    clash=next((t for t,frame in frames.items() if any(r['src']>=0 for r in frame.values())),None)
    return (play,rank,seed),dict(first=clash,early=early,overlap=len(ids)-len(set(opening)),standing=standing,
        ended=last,escapes=left,tags=frames[last][0]['tags'],entered=guest)

def group(prefix,folder):
    rows={}
    for path in sorted(folder.glob('Bank129'+prefix+'[0-3]L[012]S*.log')):
        k,v=load(path)
        assert k not in rows
        rows[k]=v
    assert {k[0:2] for k in rows}=={(p,d) for p in range(4) for d in range(3)}
    seeds={k[-1] for k in rows}
    assert len(seeds)>=2 and len(rows)==12*len(seeds)
    return rows

if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('before')
    parser.add_argument('after')
    parser.add_argument('--logs',type=Path,default=Path('Saved/Logs'))
    args=parser.parse_args()
    a,b=[group(p,args.logs) for p in (args.before,args.after)]
    assert set(a)==set(b)
    for k in sorted(a):
        old,new=a[k],b[k]
        print(k, 'first damage / early mutual losses / end / active opponents / evacuated',
            *[(v['first'],v['early'],v['ended'],v['standing'],v['escapes']) for v in (old,new)])
    for name in ('early','overlap','escapes','tags'):
        print(name,sum(v[name] for v in a.values()),sum(v[name] for v in b.values()))
    assert all(not v['overlap'] for v in b.values())
    assert sum(v['early'] for v in b.values())<sum(v['early'] for v in a.values())
    waiting=[v for k,v in b.items() if k[0] in (0,3) and v['ended']>=119]
    assert {k[1] for k,v in b.items() if k[0]==3 and v['ended']>=119}=={0,1,2}
    assert waiting and all(v['standing'] for v in waiting)
    assert any(v['early'] for v in b.values()) or any(v['first'] is not None for v in waiting)
    assert any(v['escapes'] for v in b.values()) and any(v['tags'] for k,v in b.items() if k[0]==2)
    print('LAB_PACE_OK',len(b),'paired trials,',len(waiting),'full waiting windows')
