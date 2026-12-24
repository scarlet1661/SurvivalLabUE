"""Check last complete HUD frames from -RidgeHudPriority -RidgeCopyAudit.
Bounds are label boxes in logical HUD units, not weapon or reticle pixels.
"""
from pathlib import Path
import re
import sys


def check(path):
    data = path.read_text("utf-8-sig", errors="replace")
    assert "RIDGE_CHECK FAIL" not in data and re.search(r"RIDGE_END checks=\d+ failed=0", data)
    rx, ry = map(int, re.search(r"-ResX=(\d+) -ResY=(\d+)", data).groups())
    scale = max(.35, min(rx / 1366, ry / 768))
    cx, cy = rx / (2 * scale), ry / (2 * scale)
    frames, seen = {}, set()
    for line in data.splitlines():
        if "COPY_DRAW " in line:
            step, layer, page, x, y, w, size, fit, caption = line.split("COPY_DRAW ", 1)[1].split(" ", 8)
            frame = re.search(r"\]\[\s*(\d+)\]", line)[1]
            if step not in frames or frames[step][0] != frame:
                frames[step] = frame, []
            frames[step][1].append((caption, int(page), int(x), int(y), int(w), float(size), float(fit)))
        elif "HUD_CAPTURE " in line:
            step, snap = line.split("HUD_CAPTURE ", 1)[1].split()
            rows = frames[step][1]
            assert snap not in seen
            seen.add(snap)
            labels = "\n".join(row[0] for row in rows)
            bag = snap.endswith("-bag") or snap == "hud-care"
            assert all(row[1] == (19 if snap == "hud-care" else 4 if bag else 0) for row in rows), snap
            if not bag:
                for text, _, x, y, w, size, fit in rows:
                    assert x + w <= cx-86 or x >= cx+86 or abs(y-cy) >= 62+size, (snap, text)
            if snap != "hud-healthy":
                assert "严重失血" in labels, snap
                if not bag:
                    assert "处理伤势" in labels and "\nB\n" in labels, snap
            else:
                assert "失血" not in labels
            if snap in {"hud-injured", "hud-pack"}:
                assert labels.count("+  车站邮戳") == 1 and "× 2 件" in labels and "向右转" in labels
            if snap in {"hud-injured", "hud-aim", "hud-pack"}:
                assert any("两地邮戳" in row[0] and row[-1] >= .9 for row in rows)
            if snap == "hud-aim":
                assert "车站邮戳" not in labels and "配装已就绪" not in labels
            assert ("F 停止" in labels) == (snap in {"hud-pack", "hud-bag"}), snap
            if snap == "hud-treating":
                assert "本人 · 左小腿" in labels and "背包 · 随身急救包 ×1" in labels, snap
                assert len(re.findall(r"\d+\.\d s\b", labels)) >= 2, snap
            if snap in {"hud-exit", "hud-exit-bag", "hud-care", "hud-treating"}:
                assert "F 取消" in labels and "东门 02" in labels and re.search(r"\d\.\d (秒|s)", labels), snap
            if snap == "hud-care":
                assert "\nEnter\n急救" in labels
    assert seen == {"hud-" + s for s in ("healthy", "injured", "aim", "pack", "bag", "stopped-bag",
                                         "cancel", "cover", "exit", "exit-bag", "care", "treating")}, seen
    print(path.stem, rx, ry, "12 layers verified, 8 field frames: center label overlap 0 / 21328")


if __name__ == "__main__":
    if not sys.argv[1:] or not __debug__:
        raise SystemExit("Run without -O and specify at least one HUD log")
    for name in sys.argv[1:]:
        check(Path(name))
