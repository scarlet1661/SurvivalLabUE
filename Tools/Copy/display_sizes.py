"""Inspect offscreen, normal-color -RidgeDisplay -RidgeReadCheck -RidgeCopyAudit runs."""
from pathlib import Path
import argparse
import re
import struct

ROOT = Path(__file__).resolve().parents[2] / "Saved"
SIZES = {1280: 720, 1920: 1080, 2560: 1440, 3440: 1440, 3840: 2160}
PAGES = ("read-depot", "read-magazine", "read-gunsmith", "ui-05-settings",
         "ui-07-dummy", "ui-10-chart", "ui-19-bag", "ui-19-health",
         "bindings-chart", "bindings-pack", "read-pause", "ui-23-report")


def inspect(group, w):
    h = SIZES[w]
    text = (ROOT / "Logs" / (group + ".log")).read_text(encoding="utf-8-sig", errors="replace")
    assert len(re.findall(r"RIDGE_END checks=[1-9]\d* failed=0 ", text)) == 1, group
    assert "Log file closed" in text
    for page in PAGES:
        with (ROOT / "RidgeProof" / group / (page + ".png")).open("rb") as src:
            header = src.read(24)
        assert header[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", header[16:]) == (w, h), (group, page)
    labels, sizes = set(), []
    scale = min(w / 1366, h / 768)
    for line in text.splitlines():
        if "COPY_DRAW " not in line:
            continue
        _, layer, _, x, y, width, size, fit, label = line.split("COPY_DRAW ", 1)[1].split(" ", 8)
        right = 1366 if layer == "Clinic" else w / scale
        assert -0.6 <= float(x) < right and float(x) + float(width) <= right + 1.1, line
        assert 0 <= float(y) <= h / scale + 0.6 and float(width) > 0, line
        pt = float(size) * float(fit)
        assert pt >= 13.5, line
        labels.add(label)
        sizes.append(pt)
    assert {"Num1", "Num2", "Num3", "Num6", "训练医疗", "船舱储物柜"} <= labels
    assert any("文字" in s and "加大" in s for s in labels)
    assert "弹匣 30/30 发" in labels and "30" in labels and "12" in labels
    # The number of second lines depends on each scale's actual glyph metrics.
    assert len(set(re.findall(r"INDEX_CARD (\d+)\|", text))) == 78
    checked = re.search(r"INDEX_WIDTH designs=78 fields=(\d+) tight=0 ", text)
    assert checked and int(checked[1]) >= 821 and "INDEX_TIGHT " not in text
    assert re.search(r"COPY_DRAW 4931 Fog 2 \d+ 104 234 21\.0 1\.000 弹匣 30/30 发", text)
    assert not any("\ufffd" in label for label in labels)
    print(group, "frames", len(PAGES), "draws", len(sizes), "min logical size", round(min(sizes), 2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runs", nargs="+", help="independent proof group names ending in W<width>")
    args = parser.parse_args()
    for name in args.runs:
        m = re.fullmatch(r"Copy\w+W(\d+)", name)
        assert m, name
        inspect(name, int(m.group(1)))
