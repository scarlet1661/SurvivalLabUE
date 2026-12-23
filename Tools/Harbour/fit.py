"""Static housings only. FBX export keeps the original pivots in cm."""
from pathlib import Path
import numpy as np

from WatchCraft.assembly import piece


def fitting(dst, key):
    size, floor, yaw = {
        'Silica': ((22.3, 7.85, 4.94), 0., -90),
        'Tug': ((324., 123., 111.), -42., -90),
    }[key]
    path = Path(dst)/(key+'.npz')
    if not path.exists():
        path = Path(__file__).resolve().parents[2]/'Saved/Harbour'/path.name
    with np.load(path) as src:
        p, uv, n, f = (src[k] for k in ('p', 'uv', 'n', 'f'))
        assert src['relative_error'] < .0022 and src['source'] > len(f)
    angle = np.deg2rad(yaw)
    turn = np.array([[np.cos(angle), np.sin(angle), 0], [-np.sin(angle), np.cos(angle), 0], [0, 0, 1.]])
    p = p @ turn
    scale = np.array(size)/np.ptp(p, axis=0)
    q = (p-p.min(0))*scale+[-size[0]*.5, -size[1]*.5, floor]
    assert np.isfinite(q).all()
    # A normal is transformed by the inverse transpose under unequal axis scales.
    from Finish.support import polish
    q,normal,f=polish(key,q,n @ turn / scale,f)
    # Drop vertices of the just removed sliver before exporting.
    use,inv=np.unique(f,return_inverse=True)
    return piece(key, 'Harbour'+key, q[use], normal[use], uv[use], inv.reshape(-1,3), .01)
