"""Ray audit on evaluated skin and each eye, including intermediate blink keys."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from studio import *
def cast(tree,x,h):
    loc=tree.ray_cast(Vector((.001*x,-.32,.001*h)),Vector((0,1,0)),.65)[0]
    return -loc.y*1000 if loc is not None else -999
outcomes=[]
for amount in [0,.25,.5,.56,.75,.9,.96,1.]:
    for b in bpy.data.shape_keys:
        if 'Blink' in b.key_blocks:b.key_blocks['Blink'].value=amount
    skin=surface(bpy.data.objects['Face'])
    info={'value':amount}
    for side,s in [('L',1),('R',-1)]:
        orb=surface(bpy.data.objects['Sclera.'+side])
        lash=surface(bpy.data.objects['Upper.'+side])
        lower=surface(bpy.data.objects['Lower.'+side])
        total=0;cols=[]
        for k in range(13,56):
            x=s*k
            count=0;part=False
            for j in range(-68,61):
                h=j*.25
                eye=cast(orb,x,h)
                vis=eye>max(cast(skin,x,h),cast(lash,x,h),cast(lower,x,h))
                if vis:
                    if amount==1 and k>0:print("leak",side,k,h)
                    total+=1
                    if not part:count+=1
                part=vis
            if count>1:cols.append(k)
        info[side]=dict(area=total*.25,separation=cols)
    outcomes.append(info)
print('Eye line coverage mm2',outcomes)
target=Path.cwd()/(Path(bpy.data.filepath).stem+'-blink.json')
target.write_text(json.dumps(outcomes,indent=2))
assert all(row['L']['area']==row['R']['area'] for row in outcomes)
assert all(a['L']['area']>b['L']['area'] for a,b in zip(outcomes,outcomes[1:]) if a['L']['area']>0)
assert outcomes[-1]['L']['area']==0
assert all(not row['L']['separation'] for row in outcomes)
