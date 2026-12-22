"""Compare alternating Win64 MeasureRoute samples. No video, screenshots or save editing."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import statistics as stats


def require(ok, why):
    if not ok:
        raise ValueError(why)


def match(pattern, text):
    found = re.search(pattern, text)
    require(found, 'missing ' + pattern)
    return found[1]


def percent(data, q=0.95):
    # Same order statistic as RidgeRouteCheck. Do not average FPS.
    ordered = sorted(data)
    return ordered[int(len(ordered) * q)]


def profile(folder, log):
    # UE boot capture has a dummy frame 0. Its CSV event N corresponds to log
    # [N - 1]. Unwrap the modulo-1000 log counter via the 60 Hz scenario clock.
    stages = re.findall(r'\[\s*(\d+)\]LogTemp: Display: FOG_WALK ok stage=(\d+) t=([\d.]+) xy=(-?\d+),(-?\d+)', log)
    require([int(x[1]) for x in stages] == list(range(13)), 'incomplete expedition')
    initial, _, start, *_ = stages[0]
    marks = []
    for frame, stage, t, x, y in stages:
        target = int(initial) + 60 * (float(t) - float(start))
        absolute = int(frame) + round((target - int(frame)) / 1000) * 1000
        require(abs(absolute - target) < 1.2, 'unexpected simulation step at stage ' + stage)
        marks.append(absolute + 1)
    files = list(folder.rglob('*.csv'))
    require(len(files) == 1, 'expected one CSV')
    csv.field_size_limit(1 << 23)
    columns = ['FrameTime', 'GameThreadTime', 'RenderThreadTime', 'GPUTime', 'RHI/DrawCalls']
    with files[0].open(encoding='utf-8-sig', newline='') as stream:
        reader = csv.reader(stream)
        header = next(reader)
        keys = [header.index(n) for n in columns]
        frames = []
        for row in reader:
            # UE appends newly discovered stats to its final header.
            if row and row[0] == 'EVENTS':
                require(row[:len(header)] == header, 'column order changed')
                break
            frames.append([float(row[i]) for i in keys])
    expected = int(match(r'csvCaptureFrames=(\d+)', log))
    require(len(frames) == expected and marks[-1] < len(frames), 'incomplete frame range')
    require('-csvNoProcessingThread' in log and '-FPS=60' in log and '-UseFixedTimeStep' in log, 'timing flags')
    require(all(a < b for a, b in zip(marks, marks[1:])), 'unordered route')
    require(all(row[0] > 0 and all(math.isfinite(x) and x >= 0 for x in row)
                for row in frames[marks[0]:marks[-1]]), 'invalid timing data')
    result = {}
    for name, a, b in [('full', 0, 12), ('cases', 0, 7), ('relay', 7, 10), ('gate', 10, 12),
                       ('case01', 2, 3), ('case02', 6, 7)]:
        frame, game, render, gpu, draws = zip(*frames[marks[a]:marks[b]])
        result[name] = dict(n=len(frame), mean=round(stats.mean(frame), 4), median=stats.median(frame),
                            p95=percent(frame), p99=percent(frame, .99), worst=max(frame),
                            over33=sum(v > 33 for v in frame), game95=percent(game),
                            render95=percent(render), gpu95=percent(gpu), draw95=percent(draws))
    result['stages'] = marks
    result['sha256'] = hashlib.sha256(files[0].read_bytes()).hexdigest()
    return result


def read(folder, mode):
    log = (folder / 'check.log').read_text(encoding='utf-8-sig', errors='replace')
    require('RIDGE_CHECK FAIL' not in log and 'RIDGE_FRAME ' not in log and 'Fatal error' not in log,
            f'failed or recording: {folder.name}')
    require('LogExit: Exiting.' in log and 'RequestExitWithStatus(0, 0,' in log, 'incomplete exit')
    require((folder / 'verified.txt').read_text().strip() == mode, 'sample did not exit cleanly')
    quality = dict(re.findall(r'Section \[(\w+Quality)@(\d+)\]', log))
    require(len(quality) >= 9, 'no scalability evidence')
    device = match(r'Chosen D3D11 Adapter:\s*\n[^\n]*Description\s*:\s*([^\n]+)', log).strip()
    size = [re.findall('systemresolution.res' + axis + '="([0-9]+)"', log)[-1] for axis in 'xy']
    require(size == ['1440', '810'] and '-NoVSync' in log and '-RenderOffscreen' in log, 'viewport')
    row = dict(checks=int(match(r'RIDGE_END checks=([1-9]\d*) failed=0', log)),
               setup=dict(adapter=device, size=size, quality=quality, engine=match(r'FOGLINE_ENGINE ([^\n]+)', log)))
    if mode == 'Relay':
        require('-NoSound' in log and '-UseFixedTimeStep' not in log, 'expected native clock')
        require(re.findall(r'RIDGE_ROUTE \d+ tour-(\d+)', log) == [f'{i:02}' for i in range(1, 11)], 'relay markers')
        native = match(r'RIDGE_PERF ([^\n]+)', log)
        row['full'] = {k: float(v) for k, v in re.findall(r'(\w+) ([\d.]+)', native)}
        require(row['full']['frames'] > 100 and row['full']['p95'] > 0, 'invalid relay timing')
    else:
        require(re.search(r'FOG_READY restored=0 actors=5 .*?seed=44131\b', log), 'expected fresh north run')
        route = re.findall(r'FOG_WALK ok stage=(\d+) [^\n]*? near=(-?\d+) target=(\d+) ', log)
        require([int(k) for k, *_ in route] == list(range(13)), 'incomplete route')
        for stage, station in [(2, '0'), (6, '1'), (9, '35'), (12, '42')]:
            require(route[stage][1:] == (station, station), f'wrong station at stage {stage}')
        require(re.search(r'FOG_WALK finish stage=12 [^\n]*?mail=0 areas=2\b', log), 'no extraction')
        if mode == 'Walk':
            require('-NoSound' in log and 'FOG_MIX ' not in log, 'no audio during timing')
            row.update(profile(folder, log))
        else:
            sounds = re.findall(r'FOG_MIX (\w+) channels=(\d+) hz=(\d+) samples=(\d+) rms=([\d.]+) peak=([\d.]+)', log)
            require([s[0] for s in sounds] == ['pickup', 'interception', 'extraction'], 'missing audio window')
            for name, ch, hz, samples, rms, peak in sounds:
                require(int(ch) == 2 and int(hz) == 48000 and int(samples) > 96000 and
                        .0001 < float(rms) < .3 and float(rms) <= float(peak) < .99, name)
                row[name] = dict(rms=float(rms), peak=float(peak), samples=int(samples))
    return row


def compare(root, mode, codes):
    require(codes and len(set(c.casefold() for c in codes)) == len(codes)
            and all(re.fullmatch(r'[A-Za-z0-9_-]+', s) for s in codes), 'unique sample suffixes required')
    if mode != 'Mix':
        require(len(codes) >= 5, 'use at least five pairs after warm-up')
    samples = {}
    for version in ['Old', 'New']:
        for code in codes:
            tag = version + mode + code
            samples[tag] = read(root / tag, mode)
    require(all(s['setup'] == next(iter(samples.values()))['setup'] for s in samples.values()),
            'different resolution, renderer, engine or quality settings')
    out = {'samples': samples}
    if mode != 'Mix':
        for section in (['full'] if mode == 'Relay' else ['full', 'cases', 'relay', 'gate', 'case01', 'case02']):
            old, new = [stats.median(samples[v + mode + c][section]['p95'] for c in codes) for v in ['Old', 'New']]
            out[section] = dict(old95=old, new95=new, deltaPct=round((new / old - 1) * 100, 2),
                                investigate=new > old * 1.1)
    return out


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('mode', choices=['Relay', 'Walk', 'Mix'])
    cli.add_argument('codes', nargs='+', help='suffixes shared by Old and New, excluding warm-ups')
    cli.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1] / 'Saved/RidgeTests/RouteFrames')
    args = cli.parse_args()
    print(json.dumps(compare(args.root, args.mode, args.codes), indent=2))
