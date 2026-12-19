"""Review post-animation joints exported by Tools/Check.ps1 -Case Stride -GaitView.
Only use flat-ground reference runs. This does not judge the artistic result."""
import argparse
import csv
import math
import statistics
from pathlib import Path


def excursion(values):
    return max(values)-min(values)


def review(path, cross=False):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        data = [{k:float(v) for k,v in r.items()} for r in csv.DictReader(stream)]
    if not data or not all(math.isfinite(v) for r in data for v in r.values()):
        raise ValueError(f'{path} has incomplete joint samples')
    dt = statistics.median(b['t']-a['t'] for a,b in zip(data,data[1:]))
    rate = round(1/dt)
    if rate not in (30,60,90,120):
        raise ValueError('use the fixed frame step of the review scene')
    span = rate//30
    errors = []

    def check(value, message):
        if not value: errors.append(message)

    def max_jump(key, rows):
        return max(abs(a[key]-b[key]) for a,b in zip(rows,rows[span:]))

    print(path, rate, 'Hz')
    check(all(0 < b['t']-a['t'] < 1.5/rate for a,b in zip(data,data[1:])), 'dropped or unordered sample')
    if cross:
        # The final save tick uses stage 50 after the nine input sections.
        if data[-1]['stage']!=50 or set(row['stage'] for row in data[:-1])!=set(range(1,10)):
            raise ValueError('missing sections of -CrossStride')
        lateral=[row for row in data if 2<=row['stage']<=4]
        spacing=[row['Foot_R_y']-row['Foot_L_y'] for row in lateral]
        check(min(spacing)>13 and max(spacing)<99, 'boots cross or split during sidestep')
        check(max_jump('Pelvis_z',lateral)<3.5, 'sidestep kicks up hips')
        backward=[r for r in data if r['stage']==4][round(rate*.35):]
        check(len(backward)>rate*.5 and all(0 < r['Head_x']-r['Pelvis_x'] < 10 for r in backward),
              'head behind hips during retreat')
        crawl=[r for r in data if r['stage']==7][round(rate*.31):]
        check(len(crawl)>rate*.8 and all(r['speed']>=50 for r in crawl),'no steady crawl')
        check(excursion([r['Hand_L_x']-r['Hand_R_x'] for r in crawl])>35, 'arms slide together')
        # A clearance check on the old centreline alone missed a 47 degree
        # boot/shin mismatch and the sole edge. Use UE's actual skinned LOD0.
        low=[r for r in data if r['stage']==5][round(rate*.4):]
        settled=[r for r in data if r['stage']==6][-round(rate*.18):]
        # Exercise the two transfers themselves, including the frame on
        # either side of each input. Steady walking and crawling alone
        # missed a 23 cm pop at the drop and a folded boot on the way up.
        for k,action in ((6,'drop'),(8,'rise')):
            window=[i for i,r in enumerate(data) if r['stage']==k]
            movement=data[window[0]-span:window[-1]+1]
            def step_distance(a,b,side):
                keys=[f'Foot_{side}_{axis}' for axis in 'xyz']
                return math.dist([a[key] for key in keys],[b[key] for key in keys])
            peak=max(step_distance(a,b,s) for a,b in zip(movement,movement[span:]) for s in 'LR')
            check(peak<13., f'{action} boot jumps {peak:.2f} cm/30 Hz')
            check(max(r['cuff'+s] for r in movement for s in 'LR')<45., f'{action} folds boot off shin')
            if 'kneeL' not in movement[0]:
                errors.append('record again with the knee pad probes enabled')
                continue
            clearance=[min(r['meshL'],r['meshR'],r['kneeL'],r['kneeR']) for r in movement]
            check(min(clearance)>-.1, f'{action} sole or pad intersects floor {min(clearance):.2f} cm')
            check(max(clearance)<1., f'{action} lacks support for both legs {max(clearance):.2f} cm')
            print(f'  {action} foot travel <= {peak:.2f} cm/30 Hz, support {min(clearance):.2f}..{max(clearance):.2f} cm')
        brace=[r for r in data if r['stage']==8][-round(rate*.15):]
        check(all(r['Foot_L_x']-r['Foot_R_x']>20. and max(r['heelL'],r['toeL'])<.4
                  and r['heelR']>5. and r['toeR']<.4 for r in brace),'crouch needs a flat leading foot and a braced rear toe')
        for side in 'LR':
            if 'cuff'+side not in crawl[0]:
                raise ValueError('record again with the sole and cuff probes enabled')
            check(max(r['cuff'+side] for r in crawl+settled)<16., f'{side} boot bends off shin during crawl')
            check(min(r['outer'+side] for r in crawl+settled)>.48, f'{side} toe folds underneath shin')
            check(max(r['cuff'+side] for r in low)<45., f'{side} excessive crouch dorsiflexion')
            check(min(r['mesh'+side] for r in data)>-.1, f'{side} sole edge below floor')
            check(max(r['mesh'+side] for r in settled)<.55, f'{side} boot floats at rest or no CPU skin samples')
            for point in ('heel','ball','toe'):
                check(min(r[point+side] for r in data)>=-.1, f'{point}{side} crosses floor')
            for joint in ('Shin','Forearm'):
                heights=[r[f'{joint}_{side}_z']-r['z'] for r in crawl]
                check(6.<min(heights)<9. and max(heights)<15., f'{side} {joint} misses floor support')
            def down(r):
                return r[f'Hand_{side}_z']-r['z']<6.
            holds=[abs(a[f'Hand_{side}_x']-b[f'Hand_{side}_x']) for a,b in zip(crawl,crawl[1:]) if down(a) and down(b)]
            check(len(holds)>.21*rate and statistics.median(holds)<.12,
                  f'{side} palm lacks stationary contact')
        print(f'  boot separation {min(spacing):.1f}..{max(spacing):.1f} cm, lateral hip change {max_jump("Pelvis_z",lateral):.2f} cm per 1/30 s')
        if errors:raise ValueError(str(path)+': '+', '.join(errors))
        return

    check(max_jump('Pelvis_z',data) < 4.5, 'sudden change of support height')
    check(max_jump('Head_z',data) < 5., 'head pop during change of pace')
    for side in ('L','R'):
        samples = [r for r in data if 1 <= r['stage'] <= 5]
        for point in ('heel','ball','toe'):
            key=point+side
            check(min(r[key] for r in samples) >= -.1, f'{key} through ground')
        if 'mesh'+side not in samples[0]:
            raise ValueError('record again with mesh edge probes')
        floor=min(r['mesh'+side] for r in samples)
        check(-.1<floor<.35, f'{side} tread misses floor or no CPU skin samples')
        check(max(r['bend'+side] for r in samples) > 22., f'{side} toe never bends')
        check(max(r['wrist'+side] for r in samples) > 5., f'{side} missing sleeve rotation')
        for k in ('pinky','index'):
            check(excursion([r[k+side] for r in samples]) > 2., f'{side} {k} does not articulate')

    for stage,speed,low,high in ((2,150,110,130),(3,300,140,175),(4,550,187,221)):
        rows=[r for r in data if r['stage']==stage]
        if len(rows) < rate:raise ValueError(f'incomplete pace {stage}')
        stable=rows[round(.45*rate):]
        cadence=120*sum((b['phase']-a['phase'])%1 for a,b in zip(stable,stable[1:]))/(stable[-1]['t']-stable[0]['t'])
        check(low<cadence<high and abs(statistics.mean(r['speed'] for r in stable)-speed)<3., f'cadence or travel speed {stage}')
        swing=[r['Hand_L_x']-r['Hand_R_x'] for r in stable]
        stride=[r['Foot_L_x']-r['Foot_R_x'] for r in stable]
        check(statistics.correlation(swing,stride)<-.75, f'hands and legs swing together {stage}')
        check(3. < statistics.mean(r['Head_x']-r['Pelvis_x'] for r in stable) < 19., f'body line {stage}')
        for side in ('L','R'):
            wrist=statistics.mean(r[f'Hand_{side}_z']-r[f'Arm_{side}_z'] for r in stable)
            if stage==2: check(-50.<wrist<-42., f'{side} arm held up during walk')
            else: check(-35.<wrist<-13., f'{side} arm is not bent while running')
            check(max(r['toe'+side] for r in stable)>3. and min(r['heel'+side] for r in stable)<.4,
                  f'no swing or contact on {side} {stage}')
            # When the sole is flat, root motion may continue but the boot stays in world space.
            def planted(r):
                return abs(r['roll'+side])<.35 and abs(r['toe'+side])<.4
            pairs=[(a,b) for a,b in zip(stable,stable[1:]) if planted(a) and planted(b)]
            if stage==2:
                check(len(pairs)>rate*.25, f'{side} walk lacks load bearing time')
                check(all(math.dist([a[f'Foot_{side}_{k}'] for k in 'xy'],[b[f'Foot_{side}_{k}'] for k in 'xy'])<.45 for a,b in pairs),
                      f'{side} planted foot slides')
        print(f'  {speed} cm/s, {cadence:.1f} steps/min, greatest hip shift over 1/30 s {max_jump("Pelvis_z",rows):.2f} cm')
    idle=data[-round(.25*rate):]
    check(all(r['speed']<1 and r['stage']>=5 for r in idle), 'did not come to rest')
    if errors:raise ValueError(str(path)+': '+', '.join(errors))


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('csv',type=Path,nargs='+')
    parser.add_argument('--cross',action='store_true',help='use recordings from -GaitView -CrossStride')
    args=parser.parse_args()
    for input_path in args.csv:
        review(input_path,args.cross)
    print('GAIT_CHECK_OK')
