"""Beacon-ship cabin 06. Blender 5.2.
blender --background --factory-startup --python Tools/Cabin/cabin.py -- Saved/Partner/Cabin01
Writes SM_Cabin06, SM_CabinDoor06, SM_CabinSea06 (FBX), Cabin06.blend and layout.json.
"""
import sys, json
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from kit import *
import shell, fittings

if '--sea-only' in sys.argv:
    shell.sea()
    ship('SM_CabinSea06',bake=False)
    (dst/'layout.json').write_text(json.dumps(dict(meshes=['SM_CabinSea06'])),encoding='utf-8')
    print('SEA_COMPLETE')
    sys.exit(0)

SPAWN = (-100, 0, 0); SLIDE = (0, 118, 0)
stats = []
shell.floor(); shell.walls(); shell.porthole(); shell.bulkhead(); shell.front_details()
shell.aft_wall(); shell.risers(); shell.services(); shell.passage()
fittings.bunk(); fittings.showcase(); fittings.bench()
fittings.arms(); fittings.wardrobe(); fittings.lockers()
stats.append(ship('SM_Cabin06'))
shell.door(); stats.append(ship('SM_CabinDoor06', reach=10, depth=.4))
shell.sea(); stats.append(ship('SM_CabinSea06', bake=False))
light('porthole_sky', 'rect', (240, -310, 180), [.74, .86, 1.], (0, .98, -.2), size=[120, 120], radius=560, lumens=600, note='舷窗天光，放在外板外 78 处，由窗筒自然切光。颜色强度随海况变化。')

(dst / 'layout.json').write_text(json.dumps(dict(
    ticket='SL-CAB-01', units='cm',
    convention='UE 坐标，X 向前、Y 向右、Z 向上。at 可直接用作 SetActorLocation，rotator 为 [Pitch,Yaw,Roll] 度，forward/up 为物件局部 +X/+Z 的世界方向。三件 FBX 共用舱原点，放在 (0,0,0) 即对齐。',
    meshes=[s['name'] for s in stats], stats=stats,
    room=dict(min=[-290, -200, 0], max=[290, 200, 255]),
    player=dict(spawn=list(SPAWN), yaw=0, radius=40, height=180),
    door=dict(mesh='SM_CabinDoor06', pivot=[0, 0, 0], closed=[0, 0, 0], open=list(SLIDE), seconds=1.6,
              opening=dict(min=[290, -56, 0], max=[318, 56, 206]),
              collider=dict(name='MainDoor', center=[304, 0, 108.5], half=[7, 62, 107.5]), note='相对位移，沿 +Y 滑进舱壁夹层。碰撞盒随门移动。'),
    colliders=solids, lights=lights, anchors=anchors), ensure_ascii=False, indent=1), encoding='utf8')
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(dst / 'Cabin06.blend'), compress=True, check_existing=False)
print('CABIN_OK', len(solids), 'solids', len(anchors), 'anchors', len(lights), 'lights', sum(s['triangles'] for s in stats), 'tris')
