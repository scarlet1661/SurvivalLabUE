"""Check post-animation contacts, not just the capsule path."""
import argparse
from pathlib import Path
import numpy as np


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def samples(path):
    d = np.genfromtxt(path, names=True, delimiter=",", dtype=float).view(np.recarray)
    require(len(d) > 200 and np.all(np.diff(d.t) > 0), f"{path}: missing samples")
    require(all(np.isfinite(d[k]).all() for k in d.dtype.names), f"{path}: non-finite sample")
    return d


def ramp(group):
    d = samples(group / 'stride.csv')
    for surface in (3, 16):
        for view in range(3):
            start = surface+view*4
            rows = d[(d.stage >= start) & (d.stage < start+4)]
            require(np.all(rows.kg >= 15.), "practice load absent")
            require(max(abs(rows.slope + (.19081 if surface == 16 else 0.))) < .002, "wrong ground")
            for j, posture in enumerate((0, 1, 2, 0)):
                s = rows[rows.stage == start+j]
                require(len(s) >= 24 and np.all(s.stance[-5:] == posture), f"stance {start+j}")
                for side in "LR":
                    t = s[-6:]
                    if posture == 2:
                        require(t["cuff"+side].max() < 16, f"{side} cuff misses shin")
                        require(t["outer"+side].min() > .48, f"{side} boot folded under leg")
                        require(t["mesh"+side].max() < .6, f"{side} hovering while prone")
                    for field in ("knee", "mesh"):
                        require(s[field+side].min() > -.25, f"{side} {field} below ground")
                gap = np.minimum.reduce([s.kneeL, s.kneeR, s.meshL, s.meshR])
                require(max(gap) < 1., f"unsupported transition {start+j}, {max(gap):.2f} cm")
                require(max(abs(t.eye - t.Head_z)) < 8., "eye and head height diverge")
            print(group, start, 'worst support gap',
                  round(max(np.minimum.reduce([rows.kneeL, rows.kneeR, rows.meshL, rows.meshR])), 3))


def stairs(group):
    d = samples(group / 'hall.csv')
    for leg in (501, 506, 508):
        w = d[d.stage == leg]
        require(len(w) > 50 and w.v.max() > 80 and not w.air.any(), "not a walking pass")
    require(d.x.min() < 2400 and d.x.max() > 3300 and d.z.min() < -315 and d.z[-1] > -1,
            "did not descend the flight and return")
    for leg in (502,503,504,505):
        s = d[d.stage == leg]
        require(len(s) >= 20 and s.stance[-1] == (0,1,2,0)[leg-502], "missing stair posture")
        t = s[-6:]
        for side in "LR":
            require(abs(t['mesh'+side]).max() < 1., f"settled shoe not on a tread {side} {leg}")
            if leg == 504:
                require(t['cuff'+side].max() < 16., "prone cuff angle")
                require(t['inner'+side].min() > .48, "toes twisted in")
        require(abs(t.eye - t.head).max() < 8., "view differs from the settled pose")

    shoes = np.minimum(d.meshL, d.meshR)
    knees = np.minimum(d.kneeL, d.kneeR)
    require(np.min(shoes) > -.4, "boot intersects the stair")
    require(np.min(knees) > -.4, "knee intersects the stair")
    walking = np.isin(d.stage, (501, 506, 508))
    require(np.max(shoes[walking]) < 1., "no planted foot during stair walk")
    rest = np.isin(d.stage, (502, 503, 504, 505))
    require(np.max(np.minimum(shoes[rest], knees[rest])) < 1.6, "unsupported posture change")
    for i in (501, 506, 508):
        a = d[d.stage == i]
        centre = (a.x >= 2500.) & (a.x <= 3260.)
        require(abs(a.eye[centre] - a.head[centre]).max() < 8., "view detached from body")
        require((abs(np.diff(a.eye)) / np.diff(a.t)).max() < 225., "step hits camera")
        for side in 'LR':
            planted = a["plant"+side] == 1
            require(planted.any() and a["mesh"+side][planted].max() < 1., "high planted boot")
    print(group, len(d), 'frames, minimum shoe and knee', shoes.min(), knees.min(),
          'largest walking gap', shoes[walking].max())
    return d


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('flat_ramp', type=Path, help='-RidgeStride -RidgeWalkView -RidgeStepGrid -RidgeBootTurns -RidgeBallast')
    p.add_argument('downhill', type=Path, help='HallB -RidgeHallSteps')
    p.add_argument('uphill', type=Path, help='HallB -RidgeHallSteps -RidgeBallast -RidgeUphillRest -RidgeSideLane')
    args = p.parse_args()
    ramp(args.flat_ramp)
    for case, up in ((args.downhill, False), (args.uphill, True)):
        data = stairs(case)
        prone = data[data.stage == 504]
        require(np.all(abs(prone.yaw[-5:]) > 160 if up else abs(prone.yaw[-5:]) < 20), "wrong direction")
        if up:
            require(prone.load.min() > .15, "pack not loaded")
            require(np.all((abs(prone.y) > 160.) & (abs(prone.y) < 201.)), "missed side wall")
