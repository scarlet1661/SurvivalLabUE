"""Matched measured comparisons. Raw GLB uses one uniform scale and no mesh edits."""
from pathlib import Path
from mathutils import Matrix, Vector
import bpy, sys, math, json, hashlib
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from Finish.studio import reset, points, indices, plate, ART, OUT, PLATES

# Front-right view. Front is -Y; the yard's long axis is -X.
# Uniformly match the longest dimension of the game piece.
# Each value specifies yaw, length in metres, camera ray and image span.
VIEWS={
'Radio':(-90, .53, (.385,-1,.32),.72),
'Recorder':(-93.5,.53,(.4,-1,.24),.74),
'Pump':(-90,2.45, (.36,-1,.285),3.11),
'Board':(-92,.43,(-.36,-1,.20),.713),
'Flip':(-90,.52,(-.345,-1,.27),.89),
'Clip':(-90,.14,(.34,-1,.455),.181),
'Clock':(-90,19.,(-.65,-1,.23),32.8),
'Row':(-90,11.5,(-.68,-1,.23),21.4),
'Yard':(180,6.1683,(-.624,.718,.309),8.61),
'Tug':(-90,3.24,(.37,-1,.31),4.14),
'Silica':(-90,.223,(-.38,-1,.37),.29),
'Escort':(-90,96.,(.315,-1,.30),116.),
'Tank':(-90,11.2828,(-.4,-1,.31),16.7),
'Pack06':(-70,.495,(.385,-1.,.207),.79)
}
def digest(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def centre(obs):
    bpy.context.view_layer.update()
    pts=np.vstack([points(o) for o in obs])
    return .5*(pts.min(0)+pts.max(0)),np.ptp(pts,axis=0)

def render_pair(stem, key, obs, raw):
    yaw,actual,ray,span=VIEWS[key]
    center,dim=centre(obs)
    pos='source' if raw else 'fit'
    for o in obs:
        if not o.parent:
            o.location-=Vector(center)
    bpy.context.view_layer.update()
    middle,dim=centre(obs)
    assert abs(middle).max()<.0002, (key,middle)
    print('CROSSCHECK',key,pos,dim.round(5),flush=True)
    plate(stem+'-'+pos,obs,ray,(0,0,0),span,size=(1280,960),rig_extent=actual)
    details={'frame_width':span,'direction':ray,'size':dim.tolist(),'raw':raw,'name':key}
    (OUT/(stem+'-'+pos+'.json')).write_text(json.dumps(details,indent=2),'utf8')

def raw_plate(code):
    key='Pack06' if code=='Patrol-Pack-01' else code.split('-')[-1]
    path=ART/code/(code+'.glb')
    assert digest(path)==json.loads((OUT/'sources.json').read_text('utf8'))[code]['sha256']
    reset()
    bpy.ops.import_scene.gltf(filepath=str(path),import_pack_images=True)
    obs=[o for o in bpy.context.scene.objects if o.type=='MESH']
    assert len(obs)==1
    yaw,size,_,_=VIEWS[key]
    obj=obs[0]
    m=obj.matrix_world.copy()
    obj.parent=None
    obj.matrix_world=Matrix.Rotation(math.radians(yaw),4,'Z')@m
    _,dim=centre(obs)
    obj.matrix_world=Matrix.Scale(float(size/dim.max()),4)@obj.matrix_world
    render_pair(code,key,obs,True)

if __name__=='__main__':
    for code in sys.argv[sys.argv.index('--')+1:]:
        raw_plate(code)
