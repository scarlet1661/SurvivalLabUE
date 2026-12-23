"""Blender --background -P Tools/RepairRoom/lockers.py -- Saved/ArmsLockers
Export the actual cabin cabinet in its surveyed frame. The same reusable
lintel graphics mark the two entrances to the field store.
"""
import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Cabin'))
from kit import *
import fittings

def export_part(name):
    pts = [p for face_pts, *_ in planes for p in face_pts]
    bounds = [[fn(p[i] for p in pts) for i in range(3)] for fn in (min, max)]
    return dict(ship(name), bounds=bounds)

fittings.arms(field=True)
assert len(anchors) == 18 and len(lights) == 2
cabinet = export_part('SM_ArmsLockers06')
# Local +X is the face normal. Align to the tops of the corrugations
# just above the drip hood. One paint job for both portals.
case((0, 0, 0), (3.6, 202, 45), Paint('243536', .22, .15, .08),
     b=.55, cell=14, skip=('-x',))
box((1.89, -60, 0), (.14, 71, 35), 'c39a55')
stencil('06', (2.08, -60, 0), 44, 23, '233132', -Y)
han('武器库', (2.08, 35, 0), 91, 28, 'e7dfbc', -Y)
for y in (-97, 97):
    for z in (-18, 18):
        pipe((1.75, y, z), (2.46, y, z), 1.5, '6d7167', n=6)
marker = export_part('SM_ArmsSign06')
(dst / 'lockers.json').write_text(json.dumps([cabinet, marker], indent=2), encoding='utf8')
print('LOCKERS_OK', cabinet, marker)
