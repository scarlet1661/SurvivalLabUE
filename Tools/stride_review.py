"""Review post-animation UE socket samples. No game simulation or key injection here."""
import argparse
import csv
import math
from pathlib import Path
from statistics import mean

def read(file):
    with Path(file).open(encoding='utf-8-sig') as stream:
        samples = [{k: float(v) for k,v in r.items()} for r in csv.DictReader(stream)]
    assert len(samples) > 300 and all(math.isfinite(v) for r in samples for v in r.values())
    assert all(a['t'] < b['t'] for a,b in zip(samples, samples[1:]))
    return samples

def xyz(r, key):
    return tuple(r[key+'_'+axis] for axis in 'xyz')

def report(path):
    rows=read(path)
    print(Path(path).name, len(rows), 'samples. All distances are cm.')
    summary={}
    for stage,label in [(2,'run'),(3,'sprint'),(4,'brake'),(5,'turn'),(7,'reach'),(8,'shift'),(9,'recover')]:
        data=[r for r in rows if r['stage']==stage]
        assert data and data[-1]['t']-data[0]['t']>.49
        pairs=list(zip(data,data[1:]))
        def planted(r,k):
            return r[k+'_z']-r['z'] <= 7.3
        slides=[]
        contact=[]
        lifts=[]
        costs=[]
        spans=[]
        for side in 'LR':
            k='Foot_'+side
            drift=[math.dist(xyz(a,k)[:2],xyz(b,k)[:2]) for a,b in pairs if planted(a,k) and planted(b,k)]
            contact.append(len(drift))
            slides.append(sum(drift))
            costs.extend(drift)
            lifts.append(max(r[k+'_z']-r['z']-6.62 for r in data))
            spans.append(max(math.dist(xyz(r,'Thigh_'+side),xyz(r,'Shin_'+side))+math.dist(xyz(r,'Shin_'+side),xyz(r,k)) for r in data))
        limit=550 if stage==3 else 300
        fast=[r for r in data if r['speed']>=limit-4.]
        if stage in (2,3): assert fast and fast[-1]['t']-fast[0]['t']>.74
        cadence=(sum((b['phase']-a['phase'])%1 for a,b in zip(fast,fast[1:]))*2/(fast[-1]['t']-fast[0]['t'])) if fast else 0
        low=min(r['Foot_'+side+'_z']-r['z'] for r in data for side in 'LR')
        air=sum(all(not planted(r,'Foot_'+side) for side in 'LR') for r in fast)
        counter=0
        if fast:
            counter=mean((r['Hand_L_x']-r['Hand_R_x'])*(r['Foot_L_x']-r['Foot_R_x'])<0 for r in fast)
        pelvis=max(abs(b['Pelvis_z']-a['Pelvis_z']) for a,b in pairs)
        summary[label]=(sum(slides),min(contact)/len(data),min(lifts),cadence,max(costs,default=0),low,air,counter,pelvis)
        print(f'{label:>7} slide L/R {slides[0]:5.1f} {slides[1]:5.1f}  max {max(costs,default=0):4.1f}  contact {contact[0]:2}/{contact[1]:2} of {len(data):3}  lift {min(lifts):4.1f}  low {low:4.1f}  airborne {air:2}  steps/s {cadence:4.2f}  arm {counter:.0%}  hip dz {pelvis:4.1f}')
        assert max(spans)-min(spans)<.1 and 90<min(spans)<96
    return summary

def recovery(rows, verify):
    # Include the key-up frame. Splitting at the stage boundary would miss a
    # discontinuity if the last planted point was sampled in the prior stage.
    def check(name, stages):
        samples=[r for r in rows if r['stage'] in stages]
        assert all(any(r['stage']==i for r in samples) for i in stages)
        placed=[]
        velocity=[]
        for a,b in zip(samples,samples[1:]):
            for k in ('Foot_L','Foot_R'):
                delta=math.dist(xyz(a,k),xyz(b,k))
                velocity.append(delta/(b['t']-a['t']))
                if max(r[k+'_z']-r['z'] for r in (a,b))<=7.3:
                    placed.append(math.dist(xyz(a,k)[:2],xyz(b,k)[:2]))
        print(f'{name}  max contact shift {max(placed):.2f} cm  peak foot speed {max(velocity):.1f} cm/s')
        if verify:
            assert max(placed)<5.5, (name,'planted position discontinuity',max(placed))
            # A discontinuity in the first airborne frame is invisible to a
            # test that looks at ground contacts only. Measure in cm/second.
            assert max(velocity)<800., (name,'discontinuous lift',max(velocity))
            for k in ('Foot_L','Foot_R'):
                assert all(abs(r[k+'_z']-r['z']-6.62)<.9 for r in samples[-3:]),(name,k,'foot failed to settle')
    check('right step + crouch',(7,8,9))
    if any(r['stage']==14 for r in rows):
        check('interrupted left step',(14,15))
        check('step into motion',(16,17,18))

def stops(path,verify):
    rows=read(path)
    if not any(r['stage']==20 for r in rows):
        return
    tests=[]
    for n in range(10):
        data=[r for r in rows if r['stage']==22+3*n]
        assert data[-1]['t']-data[0]['t']>.8 and data[-1]['speed']<1
        assert data[0]['speed']>(525 if n<7 else 285)
        slides=[]
        for side in 'LR':
            key='Foot_'+side
            assert max(abs(r[key+'_z']-r['z']-6.62) for r in data[-4:])<.9
            for a,b in zip(data,data[1:]):
                if max(r[key+'_z']-r['z'] for r in (a,b))<=7.3:
                    slides.append(math.dist(xyz(a,key)[:2],xyz(b,key)[:2]))
        tests.append((max(slides),sum(slides)))
    print('10 stops  max single shift/total', ' '.join(f'{a:.1f}/{b:.1f}' for a,b in tests))
    if verify:
        assert max(t[0] for t in tests)<5.5 and max(t[1] for t in tests)<18.,tests

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument('sample')
    cli.add_argument('--baseline')
    cli.add_argument('--verify',action='store_true')
    args=cli.parse_args()
    prior=report(args.baseline) if args.baseline else None
    result=report(args.sample)
    recovery(read(args.sample),args.verify)
    stops(args.sample,args.verify)
    if args.verify:
        for name,(slip,planted,lift,cadence,worst,low,air,counter,pelvis) in result.items():
            assert low>=5.9 and planted>.12,(name,'contact')
            assert worst<5.5,(name,'foot discontinuity while planted')
            if name in ('run','sprint'):
                assert (2.9<cadence<3.95 if name=='run' else 3.7<cadence<4.7),(name,'cadence')
                assert lift>(19 if name=='run' else 34) and air>=4,(name,'swing')
                assert counter>=.72,(name,'arm')
            if prior and name in ('run','sprint','turn','brake'):
                assert slip<prior[name][0]*.65,(name,'insufficient reduction in slide')
        print('stride socket checks passed')

if __name__=='__main__':
    main()
