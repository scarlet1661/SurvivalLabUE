"""Measure actual grounded gait on the two -RidgeStepGrid recordings, in centimetres."""
import argparse
from pathlib import Path

import numpy as np


def load(directory):
    path = directory / "stride.csv"
    data = np.genfromtxt(path, names=True, delimiter=",").view(np.recarray)
    if len(data) < 300 or not all(np.isfinite(data[key]).all() for key in data.dtype.names):
        raise ValueError(f"{path}: incomplete samples")
    return data


def check(d, loaded):
    def expect(ok, message):
        if not ok:
            raise AssertionError(message)

    fps = 1 / np.median(np.diff(d.t))
    expect(np.all(np.diff(d.t) > 0), "pose clock went backwards")
    steady = d[(d.stage >= 3) & (d.stage <= 17)]
    expect(np.all(steady.kg > 14) if loaded else np.all(steady.kg < 3), "pack weight")
    expect(np.all(steady.load > 0.34) if loaded else np.all(steady.load < .01), "pose mass")
    for i in range(8):
        s = d[d.stage == i+3]
        theta = i*np.pi/4
        dist = np.array([s.x[-1]-s.x[0], s.y[-1]-s.y[0]])
        ahead = dist @ [np.cos(theta), np.sin(theta)]
        side = dist @ [-np.sin(theta), np.cos(theta)]
        expect(ahead > 80 and abs(side) < ahead*.1 and s.speed[-1] < 1, f"walk direction {i}")
    for j in (13, 14):
        s = d[d.stage == j]
        yaw = np.unwrap(np.deg2rad(s.yaw))
        expect(abs(np.rad2deg(yaw[-1]-yaw[0])) > 176, f"180 turn {j}")
        expect((max(s.speed) > 90) == (j == 14), f"stationary/moving {j}")
    s = d[(d.stage == 16) | (d.stage == 17)]
    expect(np.max(abs(s.slope + np.sin(np.deg2rad(11)))) < .005, "slope not measured")
    expect(np.ptp(s.z) > 22 and abs(s.z[-1]-s.z[0]) < 20, "slope return")
    flat = d[(d.stage >= 3) & (d.stage <= 14)]
    walking = d[(d.stage >= 3) & (d.stage <= 10)]
    reverse = d[d.stage == 12]
    expect(reverse.forward.min() < -.95 and reverse.forward.max() > .95, "reversal was missed")
    rate = abs(np.diff(reverse.forward)) / np.diff(reverse.t)
    expect(max(rate) < 39., "chest and arms snapped through the reversal")
    expect(np.all((walking.plantL + walking.plantR) > 0), "no support foot while walking")
    slip, yaw, air = [], [], []
    for side in "LR":
        # Use the centre of the real tread transformed by the evaluated
        # foot bone. A rocking heel or toe is not mid-stance.
        fixed = (flat["plant"+side] == 1) & (abs(flat["roll"+side]) < 3)
        pair = fixed[1:] & fixed[:-1]
        expect(pair.sum() > 2*fps, f"insufficient mid-stance samples {side}")
        dist = np.hypot(np.diff(flat["sole"+side+"x"]), np.diff(flat["sole"+side+"y"]))
        slip.extend(dist[pair])
        yaw.extend(abs((np.diff(flat["yaw"+side])+180) % 360-180)[pair])
        air.extend(flat["mesh"+side][fixed])
        expect(min(flat["mesh"+side]) >= -.25, f"foot through ground {side}")
        expect(max(walking["mesh"+side]) >= 4, f"no recovery height {side}")
        expect(min(s["mesh"+side]) > -.3, f"foot through ramp {side}")
    expect(np.max(np.minimum(walking.meshL, walking.meshR)) < .65, "both soles above floor")
    for side in "LR":
        hand = np.stack([steady["Hand_"+side+"_"+k] - steady[k] for k in "xyz"], axis=1)
        same = (np.diff(steady.stage) == 0) & (steady.stage[:-1] != 15)
        velocity = np.linalg.norm(np.diff(hand, axis=0), axis=1) / np.diff(steady.t)
        expect(max(velocity[same]) < 550, f"abrupt wrist movement {side}")
    vertical = abs(np.diff(s.Pelvis_z - s.z)) / np.diff(s.t)
    expect(max(vertical) < 165., "hip height jumped on ascent or descent")
    expect(max(slip) < .25, "mid-stance tread drift")
    expect(max(air) < .65, "hovering on a planted foot")
    expect(max(yaw) < 2.5, "supporting foot twisted under weight")
    print(f"{fps:.0f} Hz {max(d.kg):.0f} kg, {len(slip)} stance pairs, "
          f"drift {max(slip):.3f} cm, turn {max(yaw):.2f} deg, "
          f"slope vertical rate {max(vertical):.1f} cm/s, reversal {max(rate):.1f}/s")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("empty", type=Path)
    parser.add_argument("ballast", type=Path)
    args = parser.parse_args()
    check(load(args.empty), False)
    check(load(args.ballast), True)
