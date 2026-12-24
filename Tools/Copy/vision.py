"""Measure the station sign on 1440x810 RidgeVisionAudit frames.

Usage: python Tools/Copy/vision.py Saved/RidgeProof/Copy138IronE
Requires Pillow and NumPy. The values describe these frames, not visual acuity.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def edge(root, name):
    with Image.open(root / (name + ".png")) as shot:
        if shot.size != (1440, 810):
            raise ValueError(f"{root}/{name}: expected the 1440x810 test view")
        data = np.array(shot.crop((259, 200, 670, 441)).convert("L"), dtype=np.float32)
    center = data[1:-1, 1:-1]
    lap = (4 * center - data[:-2, 1:-1] - data[2:, 1:-1]
           - data[1:-1, :-2] - data[1:-1, 2:])
    return float(np.sqrt(np.mean(lap * lap)) / max(np.std(center), 1.0))


def measure(root):
    print(root.name)
    for names in (("healthy", "unzoom", "back", "knife", "rifle", "torso", "healed",
                   "drink", "sober", "flash", "clear", "run", "return2", "return3", "fresh"),
                  ("sight", "head", "partial", "restored", "zoom2", "zoom3")):
        base = edge(root, names[0])
        if base < 0.01:
            raise ValueError(f"{root}/{names[0]}: blank reference")
        for name in names:
            value = edge(root, name)
            print(f"{name:10} {value:.4f} {value/base:6.1%}")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("Specify at least one RidgeVisionAudit proof folder")
    for arg in sys.argv[1:]:
        measure(Path(arg))
