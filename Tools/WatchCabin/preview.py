"""Offline look at SM_LivedIn06 laid over the live cabin, not an Unreal capture.
blender -b --factory-startup --python-exit-code 3 -P Tools/WatchCabin/preview.py -- OVERLAY OUT [view[-bare] | x,y,z:x,y,z:fov ...] [--draft]
Scene set-up, lights, textures and shelf contents come from Tools/Cabin/preview.py (read only) on the base export.
"""
import sys,json,math
from pathlib import Path
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2];args=sys.argv[sys.argv.index('--')+1:];draft='--draft' in args;args=[a for a in args if a!='--draft']
over,out=Path(args[0]).resolve(),Path(args[1]).resolve();jobs=args[2:]
sys.argv=['x','--',str(over.parent),str(out),'none']+(['--draft'] if draft else [])
G={'__file__':str(root/'Tools/Cabin/preview.py'),'__name__':'stage'};exec(compile((root/'Tools/Cabin/preview.py').read_text('utf-8'),'stage','exec'),G)
import bpy
conv,sc,cam=G['conv'],G['sc'],G['cam'];extra=G['load'](over/'SM_LivedIn06.fbx');views=json.loads((over/'layout.json').read_text('utf-8'))['views']
for i,job in enumerate(jobs or [k+s for k in ('door','berth','stow') for s in ('-bare','')]):
    bare=job.endswith('-bare');key=job[:-5] if bare else job
    if ':' in key:
        a,b,fov=key.split(':');v=dict(eye=[float(q) for q in a.split(',')],target=[float(q) for q in b.split(',')],fov=float(fov));name='free%d'%i
    else:v=views[key];name='cabin_'+key
    for o in extra:o.hide_render=bare
    sc.camera.location=conv(v['eye']);sc.camera.rotation_euler=(conv(v['target'])-conv(v['eye'])).to_track_quat('-Z','Y').to_euler();cam.angle=math.radians(v['fov'])
    sc.render.filepath=str(out/(name+('_bare' if bare else '')+'.png'));bpy.ops.render.render(write_still=True);print('VIEW',name,'bare' if bare else 'new',v['eye'],v['target'],v['fov'],flush=True)
