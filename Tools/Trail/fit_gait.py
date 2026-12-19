"""Calibrate the 06 locomotion curves from three CMU lab recordings.

The data used in this project was obtained from mocap.cs.cmu.edu.
The database was created with funding from NSF EIA-0196217.
https://mocap.cs.cmu.edu/search.php?subjectnumber=35
Only fitted, symmetric, contact-relative movement descriptors ship with the
game. No raw ASF/AMC, human meshes, wrist or artificial finger channels.
"""
from pathlib import Path
import argparse
import numpy as np


def rotation(deg):
    x, y, z = np.radians(deg).T
    cx, cy, cz = np.cos(x), np.cos(y), np.cos(z)
    sx, sy, sz = np.sin(x), np.sin(y), np.sin(z)
    return np.array(((cy*cz, sx*sy*cz-cx*sz, sx*sz+cx*sy*cz),
                     (cy*sz, cx*cz+sx*sy*sz, cx*sy*sz-sx*cz),
                     (-sy, cy*sx, cx*cy))).transpose(2, 0, 1)


def skeleton(path):
    text = path.read_text(encoding='ascii')
    description, tree = text.split(':hierarchy')
    definitions = {}
    for group in description.split(':bonedata')[1].split('begin')[1:]:
        fields = [row.split() for row in group.split('end', 1)[0].splitlines()]
        fields = {row[0]: row[1:] for row in fields if row}
        assert fields['axis'][3] == 'XYZ'
        name = fields['name'][0]
        axes = rotation(np.array([fields['axis'][:3]], dtype=float))[0]
        length = float(fields['length'][0]) * 2.54 / .45
        direction = np.array(fields['direction'], dtype=float)
        definitions[name] = (axes, length*direction, ['rx ry rz'.split().index(d) for d in fields.get('dof', [])])
    links = []
    for line in tree.split('begin')[1].split('end')[0].splitlines():
        if line.strip():
            parent, *children = line.split()
            links.extend((parent, key, *definitions[key]) for key in children)
    return links


def motion(links, path):
    frames = {}
    count = 0
    for line in path.read_text(encoding='ascii').splitlines():
        if not line or line[0] in '#:':
            continue
        if line.strip().isdigit():
            count += 1
            assert int(line) == count
        else:
            key, *values = line.split()
            frames.setdefault(key, []).append([float(x) for x in values])
    root = np.array(frames['root'])
    pos = {'root': root[:, :3]*2.54/.45}
    world = {'root': rotation(root[:, 3:])}
    for a, b, axes, direction, channels in links:
        local = np.zeros((count, 3))
        if channels:
            local[:, channels] = frames[b]
        world[b] = world[a] @ axes @ rotation(local) @ axes.T
        pos[b] = pos[a] + (world[b] @ direction)
    # +X travel, +Y right, +Z up. Remove diagonal travel through the lab.
    travel = pos['root'][-1]-pos['root'][0]
    travel[1] = 0.
    fwd = travel / np.linalg.norm(travel)
    right = np.cross(fwd, [0., 1., 0.])
    basis = np.array([fwd, right, [0., 1., 0.]]).T
    return {k: v@basis for k, v in pos.items()}


# Heel-strike intervals, zero based, at the lab's 120 Hz. Right and
# reflected left steps contribute equally. Use complete cycles only.
CYCLES = {
    '03': [('r', 126, 262), ('r', 262, 398), ('l', 60, 196), ('l', 196, 331)],
    '18': [('r', 73, 166), ('l', 27, 120)],
    '25': [('r', 58, 146), ('l', 15, 102)],
}
FIELDS = ['Sway', 'Height', 'PelvisYaw', 'HipBank', 'ShoulderYaw', 'ChestPitch',
          'Arm', 'Forearm', 'ElbowWide', 'WristWide', 'Bend', 'Recovery', 'Swing']
N = 24


def fit(p, cycles):
    """Periodic least squares. Discard drift, marker jitter and static biases."""
    fits = []
    for side, a, b in cycles:
        sign = 1. if side == 'r' else -1.
        def segment(key):
            return p[key][a:b]

        def angle(x, y):
            return np.degrees(np.arctan2(x, y))

        def unit(v):
            return v / np.linalg.norm(v, axis=1)[:, None]

        def centred(x):
            return x - x.mean()

        root = segment('root')
        direction = np.linspace(0, 1, b-a, endpoint=False)
        sway = centred(root[:, 1] - direction*(p['root'][b, 1]-p['root'][a, 1]))
        hips = segment('rhipjoint') - segment('lhipjoint')
        shoulders = segment('rclavicle') - segment('lclavicle')
        back = segment('thorax') - root
        upper = unit(segment(side+'humerus') - segment(side+'clavicle'))
        lower = unit(segment(side+'radius') - segment(side+'humerus'))
        ankle = segment(side+'tibia')
        sole = segment(side+'foot') - ankle
        pitch = angle(sole[:, 2], sole[:, 0])
        neutral = (direction >= .07) & (direction <= .18)
        length = p['root'][b, 0] - p['root'][a, 0]
        if not 100 < length < 310:
            raise ValueError('out of range cycle length')
        features = np.column_stack((
            sign*sway, centred(root[:, 2]),
            sign*centred(angle(-hips[:, 0], hips[:, 1])),
            sign*centred(angle(-hips[:, 2], hips[:, 1])),
            sign*centred(angle(-shoulders[:, 0], shoulders[:, 1])),
            centred(angle(back[:, 0], back[:, 2])),
            angle(upper[:, 0], -upper[:, 2]),
            angle(lower[:, 0], -lower[:, 2]),
            sign*upper[:, 1]*26.5, sign*lower[:, 1]*23.,
            pitch-np.median(pitch[neutral]), ankle[:, 2]-ankle[:, 2].min(),
            100.*(ankle[:, 0]-root[:, 0])/length))
        if not np.isfinite(features).all() or features.shape[1] != len(FIELDS):
            raise ValueError('incomplete trial')
        # Fewer harmonics on body and arms. A sharper toe-off needs more.
        def basis(phase, freq):
            q = phase[:, None] * (2*np.pi*np.arange(1, freq+1))
            return np.column_stack((np.ones(len(q)), np.sin(q), np.cos(q)))
        curve = np.empty((N, len(FIELDS)))
        for start, end, limit in [(0, 10, 3), (10, 13, 5)]:
            model = np.linalg.lstsq(basis(direction, limit), features[:, start:end], rcond=None)[0]
            curve[:, start:end] = basis(np.arange(N)/N, limit) @ model
        fits.append(curve)
    result = np.mean(fits, axis=0)
    # A single body with two legs. Vertical displacement repeats with
    # each step. Lateral displacement, roll and yaw change sign.
    for i, polarity in enumerate([-1, 1, -1, -1, -1, 1]):
        result[:, i] = .5*(result[:, i] + polarity*np.roll(result[:, i], N//2))
    return np.round(result, 2)


def build(path, output):
    links = skeleton(path/'35.asf')
    lines = ['// Generated by Tools/Trail/fit_gait.py. Derived from CMU subject 35.',
             '// Centimetres, degrees, then forward ankle offset as a percentage of stride.',
             '// ' + ' '.join(FIELDS)]
    for take, label in [('03', 'Walk'), ('18', 'Jog'), ('25', 'Dash')]:
        points = motion(links, path/('35_'+take+'.amc'))
        curves = fit(points, CYCLES[take])
        lines.extend((f'constexpr FMeasures {label}[Samples] =', '{'))
        lines.extend('    {'+', '.join(f'{x:.2f}f' for x in row)+'},' for row in curves)
        lines.append('};')
        print(label, 'samples', len(curves), 'range', np.round(np.ptp(curves, axis=0), 1))
    output.write_text('\n'.join(lines)+'\n', encoding='utf8', newline='\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.input, args.output)
