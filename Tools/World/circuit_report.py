"""Turn logs of twelve complete, physical loops into a 6 x 5 first-arrival table."""
import argparse
import csv
import re
import sys
from pathlib import Path

NAMES = ('北岭', '沉泵湾', '虎口', '主楼', '实验室', '校区')
EDGES = {(0, 2): '东货运道', (2, 3): '码头折道', (3, 5): '校区连廊',
         (1, 5): '南货运线', (0, 1): '西检修堤', (3, 4): 'B1换气间'}
STOPS = (0, 2, 3, 5, 1)


def check(valid, message):
    if not valid:
        raise ValueError(message)


def logs(root, prefix, home):
    filename = root / f'{prefix}{home}.log'
    body = filename.read_text(encoding='utf-8-sig', errors='replace')
    check(f'RING_PORTS home={home} clear=12' in body and 'RIDGE_CHECK FAIL' not in body
          and re.search(r'RIDGE_END checks=[1-9]\d* failed=0 ', body), f'incomplete {filename}')
    return body


def loop(root, prefix, home, back):
    body = logs(root, prefix, home)
    key = f'home={home} back={back}'
    points = [(int(i), float(t), float(m)) for i, t, m in re.findall(
        rf'RING_VISIT {key} region=(\d) at=.*? time=([\d.]+) m=([\d.]+)', body)]
    end = re.findall(rf'RING_RETURN {key} frames=(\d+) mask=63 m=([\d.]+) gap=([\d.]+)', body)
    check(len(end) == 1, f'missing return {key}')
    frames, distance, gap = map(float, end[0])
    check(frames > 0 and distance > 1000 and 0 < gap <= 42, f'invalid movement {key}')
    check(points and points[0][0] == points[-1][0] == home and points[0][2] == 0
          and points[-1][2] == distance and {p[0] for p in points} == set(range(6)), key)
    path = [NAMES[home]]
    seen, pairs = {home}, []
    result = {}
    for (a, t, d), (b, u, e) in zip(points, points[1:]):
        edge = tuple(sorted((a, b)))
        check(u > t and e > d and edge in EDGES, f'bad step {key} {a} -> {b}')
        if 4 not in edge:
            check(STOPS[(STOPS.index(a) + (1 if not back else -1)) % 5] == b, key)
        pairs.append(edge)
        path.extend([EDGES[edge], NAMES[b]])
        if b not in seen:
            result[b] = [' → '.join(path), f'{e:.1f}']
            seen.add(b)
    check(sorted(pairs) == sorted([*EDGES, (3, 4)]), f'missing edge {key}')
    return result, int(frames), distance


def pads(root, prefix, home):
    body = logs(root, prefix, home)
    hits = re.findall(rf'RING_PAD home={home} gate=(\d+) held=1 ready=1 supported=1 far=0 high=0', body)
    check(f'RING_APPROACH home={home} ' in body and list(map(int, hits)) ==
          list(range(40, 45 if home < 2 else 42)), f'boarding {home}')
    return len(hits)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('logdir', type=Path)
    p.add_argument('forward')
    p.add_argument('reverse')
    p.add_argument('approach')
    args = p.parse_args()
    rows = [['出发', '到达', '顺向首次抵达', '米', '反向首次抵达', '米', '条件']]
    count = frames = 0
    distance = 0.
    for a in range(6):
        count += pads(args.logdir, args.approach, a)
        fwd, f, d = loop(args.logdir, args.forward, a, 0)
        rev, r, e = loop(args.logdir, args.reverse, a, 1)
        frames += f + r
        distance += d + e
        for b in sorted(fwd):
            note = '沿路步行，候乘另算'
            if any('B1' in x[0] for x in [fwd[b], rev[b]]):
                note += '。B1 通路免门禁，06 内门另需授权'
            rows.append([NAMES[a], NAMES[b], *fwd[b], *rev[b], note])
    check(len(rows) == 31 and count == 18, 'matrix incomplete')
    print(f'30 pairs / 18 pads / {frames} frames / {distance:.2f} m', file=sys.stderr)
    sys.stdout.reconfigure(encoding='utf-8', newline='')
    csv.writer(sys.stdout, lineterminator='\n').writerows(rows)


if __name__ == '__main__':
    main()
