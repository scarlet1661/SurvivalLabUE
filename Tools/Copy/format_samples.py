"""Exercise dynamic HUD templates and inspect opt-in, isolated draw logs.

Use the service fixture as the source of the longest real inventory name.
UE's compile-time format validation checks call-site types. These samples
check rendered punctuation, signs and units independently of those calls.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
TOKEN = re.compile(r'%(?:[+ -]?\d*(?:\.\d+)?(?:ll|l|z)?[cdiuoxXfgs]|%)')
BROKEN = re.compile(r'%(?:[+-]?\d*(?:\.\d+)?(?:ll)?[dfsu])|(?:^|\s)/\s*(?:/|$)|(?:kg|CR)\s*(?:kg|CR)|([发匣件格秒米])\s*\1')


def templates():
    for p in sorted((ROOT / 'Source/SurvivalLab').iterdir()):
        if p.suffix not in ('.cpp', '.h', '.inl') or 'Check' in p.name or 'Audit' in p.name:
            continue
        src = p.read_text(encoding='utf-8-sig')
        for m in re.finditer(r'Printf\(\s*TEXT\("([^"\n]+)"\)', src):
            if '%' in m[1]:
                yield p.stem, src.count('\n', 0, m.start()) + 1, m[1]


def expand(fmt, amount, label):
    def argument(field):
        if field == '%s':
            return label.strip() or '物资'
        if field == '%c':
            return 65
        if field.endswith('f'):
            return amount
        return max(0, int(amount)) if field.endswith('u') else int(amount)

    if '%' in TOKEN.sub('', fmt):
        raise ValueError(f'Unsupported placeholder in {fmt!r}')
    args = tuple(argument(t) for t in TOKEN.findall(fmt) if t != '%%')
    return re.sub(r'll(?=[du])', '', fmt) % args


def run(figures, *draws):
    probe = Path(figures).read_text(encoding='utf-8', errors='replace')
    match = re.search(r'FIGURES count=(\d+) max=(\d+) label=(.+?) pair=', probe)
    if not match or len(match[3]) != int(match[2]) or 'RIDGE_END checks=0' in probe:
        raise ValueError('Run the isolated RidgeService RidgeFigures probe first')
    if not re.search(r'RIDGE_END checks=\d+ failed=0', probe):
        raise ValueError('Unverified test run')
    samples = [(0, ''), (1, '1'), (-1000, '物品'), (60, match[3]), (61, '物资'),
               (.001, '甲'), (.999, '乙'), (1.001, '丙')]
    errors = set()
    count = 0
    for file, line, fmt in templates():
        count += 1
        for amount, label in samples:
            text = expand(fmt, amount, label)
            if BROKEN.search(text):
                errors.add((file, line, text))
    unique = set()
    for path in draws:
        drawn = set()
        with Path(path).open(encoding='utf-8', errors='replace') as log:
            for line in log:
                if 'COPY_DRAW ' not in line:
                    continue
                row = line[line.index('COPY_DRAW '):].strip().split(maxsplit=9)
                if len(row) == 10:
                    drawn.add((row[2], row[3], row[9]))
        if not drawn:
            raise ValueError(f'Missing opt-in HUD samples in {path}')
        unique.update(drawn)
        for layer, page, text in drawn:
            if BROKEN.search(text):
                errors.add((layer, page, text))
    print(f'{count} templates x {len(samples)} cases, {match[1]} names, '
          f'{len(unique)} distinct drawn labels by page, {len(errors)} warnings')
    for issue in sorted(errors, key=str)[:25]:
        print(issue)
    if errors or not count:
        raise SystemExit(1)


if __name__ == '__main__':
    run(*sys.argv[1:])
