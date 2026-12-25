"""Check the offscreen wet/dry pair at the default 1600 x 900 resolution."""
from pathlib import Path
import sys

import numpy as np
from PIL import Image


def tiles(folder, light):
    with Image.open(folder / (light + '.png')) as frame:
        rgb = np.asarray(frame.convert('RGB'), dtype=np.float32)
    if rgb.shape != (900, 1600, 3):
        raise ValueError('Expected a 1600 x 900 capture')
    return np.array([rgb[y-136:y+136, x-139:x+139]
                     for y in (265, 636) for x in (250, 617, 983, 1350)])


def compare(wet, dry):
    for light in ('day', 'shade', 'cabin', 'torch'):
        a, b = tiles(wet, light), tiles(dry, light)
        # Mean absolute RGB difference above temporal dithering. Only the waterline
        # should move. The last pair and the three dry materials are controls.
        delta = np.abs(a - b).mean(axis=3)
        ratio = (delta > 3).mean(axis=(1, 2))
        print(light, 'deck/cement/road', np.round(ratio[3:6], 3))
        if ratio[[0, 1, 2, 6, 7]].max() >= .001:
            raise ValueError('Control moved in ' + light)
        if not ((ratio[3:6] > .01) & (ratio[3:6] < .95)).all():
            raise ValueError('No distinct dry/wet areas in ' + light)
        for sample in (a, b):
            if (sample[:6] > 250).all(axis=3).mean(axis=(1, 2)).max() >= .01:
                raise ValueError('Clipped highlights in ' + light)


if __name__ == '__main__':
    compare(Path(sys.argv[1]), Path(sys.argv[2]))
