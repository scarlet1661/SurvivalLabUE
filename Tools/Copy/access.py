"""Read the hand-reviewed entry ledger, cross-check runtime enums and export action leads."""
import csv
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'Source/SurvivalLab'


def check(root=ROOT):
    with (root / 'Docs/功能入口.csv').open(encoding='utf-8-sig', newline='') as f:
        fields, *rows = csv.reader(f)
    assert all(len(r) == len(fields) == 7 and all(s.strip() for s in r) for r in rows)
    keys = {r[0] for r in rows}
    assert len(keys) == len(rows), 'duplicate key'
    for pre, name in [('Fog', 'FogRecord'), ('Cabin', 'FogCabin'), ('Clinic', 'ClinicControl')]:
        text = (SRC / (name + '.h')).read_text(encoding='utf-8-sig')
        enum = re.search(r'enum class E' + pre + r'Page[^{;]*\{([^}]+)\}', text).group(1)
        want = {pre + '.' + s.strip() for s in enum.split(',') if s.strip()}
        got = {k for k in keys if k.startswith(pre + '.')}
        assert want == got, want ^ got
    known = {s.split('|')[0] for s in Path(__file__).with_name('screens.txt').read_text(
        encoding='utf-8-sig').splitlines() if s.strip()}
    assert not known - keys, known - keys
    for key, _, _, _, _, _, entry in rows:
        assert any((SRC / (entry + ext)).is_file() for ext in ('.cpp', '.h')), (key, entry)
    return rows


def collect():
    hints = []
    pat = re.compile(r'\b(?:ActionButton|Box|KeyTag|SetPage|ViewPage|Button|Buttons\.Add|'
                     r'Hotkey|OpenService|OpenOrder|Show)\s*\(|\b(?:EKeys|Act|EFogPage|ECabinPage|EClinicPage)::')
    for p in sorted(SRC.glob('*')):
        if p.suffix not in ('.h', '.cpp', '.inl') or re.search('Check|Bookmark|Survey|Audit', p.stem):
            continue
        for i, line in enumerate(p.read_text(encoding='utf-8-sig').splitlines(), 1):
            line = line.strip()
            if not line.startswith(('//', '/*', '*')) and pat.search(line):
                hints.append((p.name, i, '  '.join(re.findall(r'TEXT\("([^"]{1,96})"\)', line)),
                              ' '.join(dict.fromkeys(re.findall(r'EKeys::(\w+)', line))), line))
    return hints


if __name__ == '__main__':
    data = check()
    hints = collect()
    keys = re.findall(r'\{EKeys::(\w+),TEXT\("([^"]+)"\),(\d+)\}', (SRC / 'FogBindings.cpp').read_text(encoding='utf-8-sig'))
    assert keys and hints
    folder = ROOT / 'Saved/CopyAudit'
    folder.mkdir(parents=True, exist_ok=True)
    for name, head, rows in [('按钮追踪', ('文件', '行', '同行文案', '键位', '候选行'), hints),
                             ('默认按键', ('键位', '动作', '分组'), keys)]:
        with (folder / (name + '.csv')).open('w', newline='', encoding='utf-8-sig') as f:
            writer = csv.writer(f)
            writer.writerow(head)
            for row in rows:
                writer.writerow([("'" + s if s[:1] in ('=', '+', '-', '@') else s) for s in map(str, row)])
    print(f'{len(data)} surfaces, {len(keys)} defaults, {len(hints)} code leads (not unique controls)')
