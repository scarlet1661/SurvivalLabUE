"""Review recorded UE post-skin samples, not a reimplementation of the motion."""
import argparse
import csv
import itertools
import math
from pathlib import Path


def longest_contact(rows, hand):
    longest = 0
    start = None
    for r in rows:
        x, z = (r['Hand_' + hand + '_' + axis] for axis in 'xz')
        if abs(x) < 4 and 1.0 <= z < 8.5:
            if start is None:
                start = r['t']
            longest = max(longest, r['t'] - start)
        else:
            start = None
    return longest


def review(path, geometry, terrain=False, basin=False):
    with Path(path).open(encoding='utf-8-sig', newline='') as f:
        data = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(f)]
    assert data and all(math.isfinite(q) for r in data for q in r.values())
    groups = {int(n): list(rows) for n, rows in itertools.groupby(data, lambda r: r['trial'])}
    assert set(range(24 if basin else 16 if terrain else 20)) == groups.keys(), 'missing or extra routes'
    vaults = (1, 10) if basin else (4, 12) if terrain else (2, 8, 13, 14)
    failures = []
    for n, rows in groups.items():
        assert all(a['t'] < b['t'] for a, b in zip(rows, rows[1:]))
        assert rows[0]['alpha'] < .15 and rows[-1]['alpha'] > .98
        floor = min(r['ground'] for r in rows)
        deep = max(r['deep'] for r in rows)
        contact = [longest_contact(rows, hand) for hand in 'LR']
        print(f'{n:2}   wrists {contact[0]:.3f} {contact[1]:.3f} s   wall {deep:.2f} cm   lowest {floor:.2f} cm')
        if geometry and not (deep < 1 and -1.5 < floor < 85):
            failures.append((n, 'skinned positions'))
        if n in vaults:
            if max(contact) < .032:
                failures.append((n, 'vault support'))
        elif min(contact) < .083:
            failures.append((n, 'grip duration'))
    if failures:
        raise AssertionError(failures)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('file', type=Path)
    p.add_argument('--geometry', action='store_true', help='requires Check.ps1 -Case Climb -Geometry')
    level = p.add_mutually_exclusive_group()
    level.add_argument('--basin', action='store_true', help='live Tidal Basin pump and quay course')
    level.add_argument('--terrain', action='store_true', help='field course on the live extraction map')
    args = p.parse_args()
    review(args.file, args.geometry, args.terrain, args.basin)
