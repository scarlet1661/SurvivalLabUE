"""Audit UE game logs for the East Street to Tiger Mouth developer pilot.

Reads stdout-equivalent logs only. Invoke with the log paths from one run.
Reject duplicate paths, duplicate results, shortcuts and partial coverage.
"""
import re
import sys
from pathlib import Path


def records(text, name):
    out = []
    for line in text.splitlines():
        if 'Display: '+name+' ' in line:
            out.append(dict(re.findall(r'([a-z_]+)=([\d.-]+)', line)))
    return out


def one(text, name):
    [r] = records(text, name)
    return r


def check(files):
    files = [f.resolve(strict=True) for f in files]
    assert len(set(files)) == len(files)
    sums = {'walk': 0, 'sprint': 0, 'back': 0}
    perf = []
    cases = set()
    # A renamed or duplicated log cannot supply the second set of traversals.
    slots = set()
    for file in files:
        raw = file.read_text(encoding='utf8', errors='replace')
        [cmd] = [line for line in raw.splitlines() if 'LogInit: Command Line:' in line]
        assert all(x in cmd for x in ['-RidgeFreightPilot', '-RidgeFreightProbe',
                   '-RenderOffscreen', '-UseFixedTimeStep', '-FPS=30 ', '-RidgeNoFrames', '-d3d11'])
        assert '-nullrhi' not in cmd.lower()
        key = re.search(r'-RidgeSlot=(Span[\w]+)', cmd).group(1)
        assert key not in slots
        slots.add(key)
        end = one(raw, 'RIDGE_END')
        assert int(end['checks']) > 0 and end['failed'] == '0'
        assert not any(x in raw for x in ['RIDGE_CHECK FAIL', 'FREIGHT_BREAK', 'FREIGHT_STUCK',
                                          'FREIGHT_CLOSED', 'Fatal error:', 'Ensure condition failed'])
        travel = one(raw, 'FREIGHT_TRAVEL')
        if '-FreightWhole' in cmd:
            assert travel['map'] == '2' and 'FREIGHT_PILOT' not in raw and 'FREIGHT_ROAD' not in raw
            print(key, 'whole map from depot (ms)', travel['elapsed_ms'], 'RSS delta MiB', travel['rss_delta_mb'])
            cases.add('Whole')
            continue
        assert travel['map'] == '0' and raw.count('FREIGHT_PILOT persistent') + raw.count('FREIGHT_ROAD persistent') == 1
        summary = one(raw, 'FREIGHT_END')
        legs = records(raw, 'FREIGHT_LEG')
        assert int(summary['legs']) == len(legs) and int(summary['frames']) > 300
        assert 0 < float(summary['max_step']) <= 36
        flags = [k for k in ('NoPackage', 'NoFloor', 'Turn','Slow') if '-Freight'+k in cmd]
        if flags:
            case = flags[0]
            cases.add(case)
            assert len(legs) == 2 and float(legs[-1]['x']) <= 11400
            if case == 'Turn':
                assert '-FreightSlow' in cmd and float(legs[0]['x']) < 13900 and float(legs[1]['x']) <= 7950
            else:
                assert summary['blocked'] == '1'
            if case != 'Slow':
                assert not records(raw, 'FREIGHT_READY') and float(legs[0]['x']) < 14900
            else:
                assert one(raw, 'FREIGHT_READY')['samples'] == '12' and float(legs[0]['x']) >= 15850
            print(key, case, 'turn at', legs[0]['x'], 'back', legs[1]['x'])
            continue
        assert len(legs) == 10
        mode = 'sprint' if '-FreightSprint' in cmd else 'walk'
        ready = one(raw, 'FREIGHT_READY')
        assert ready['samples'] == '12' and float(ready['x']) < 14750 and summary['blocked'] == '0'
        for n, leg in enumerate(legs):
            assert int(leg['n']) == n + 1 and int(leg['out']) == 1 - n%2
            speed = float(leg['speed'])
            assert speed > 410 if mode == 'sprint' else 200 < speed < 390
            if n%2:
                assert float(leg['x']) <= 11400
                sums['back'] += 1
            else:
                assert float(leg['x']) >= 15850
                sums[mode] += 1
        entry = {k: float((ready | summary)[k]) for k in ('load_ms','ready_ms','worst_ms','stream_frame_ms',
                                                           'peak_mb','delta_mb','max_step','frames')}
        perf.append(entry)
        print(key, ' '.join(f'{k}={v}' for k,v in entry.items()))
    assert all(value >= 10 for value in sums.values()), sums
    assert cases == {'Whole','Turn','Slow','NoPackage','NoFloor'}, cases
    print('SPAN_OK', sums, 'frames', int(sum(r['frames'] for r in perf)),
          'maxima', {k:max(r[k] for r in perf) for k in perf[0] if k!='frames'})


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('This check requires assertions')
    check(list(map(Path,sys.argv[1:])))
