"""Run against private local sources after rebuilding. No network or UE changes."""
from pathlib import Path
import json,math,sys
from PIL import Image
sys.path.insert(0,str(Path(__file__).resolve().parent))
from inventory import ART, OUT, BASES, digest

PLATES=ART/'Tripo-Review-f4e1011'/'Finish'


def read(relative):
    return json.loads((OUT/relative).read_text('utf8'))


def check(code,raw):
    assert digest(ART/code/(code+'.glb'))==raw['sha256'],code
    if raw['archive_only']:return
    assert raw['references'] and not raw['missing_refs']
    measured=read(code+'-check.json')
    a,b=[read(code+'-'+mode+'.json') for mode in ('source','fit')]
    assert a['raw'] and not b['raw']
    assert all(a[k]==b[k] for k in ('name','direction','frame_width')),code
    assert abs(max(a['size'])-max(b['size']))<.002,(code,a,b)
    for mode in ('source','fit'):
        with Image.open(PLATES/(code+'-'+mode+'.png')) as img:
            assert img.size==(1280,960)
            alpha=img.getchannel('A')
            x,y,r,t=alpha.getbbox()
            assert min(x,y,img.width-r,img.height-t)>1,(code,mode,(x,y,r,t))
    if code=='G02-LineLink':
        assert measured['objects']==51 and measured['parts']==12
        assert digest(ART/code/measured['file'])==measured['sha256']
        return
    assert raw['pbr'] and raw['uv'] and raw['normals'],code
    for p,part in measured['parts'].items():
        assert part['normal_min']>.98 and part['triangles']>0
        assert 0 <= part['bad_uv_fraction']<.0002
        assert all(math.isfinite(x) and x>0. for x in part['uv_density_m']+part['edge_m']),p
    pre=code.split('-')[0]
    if pre in BASES:
        for name,h in measured['files'].items():
            folder=OUT/'Craft' if name in ('WatchTurn','WatchIllum','WatchSlip') else OUT.parent/BASES[pre]
            assert digest(folder/f'SM_{name}.fbx')==h,(code,name)
    elif pre=='Patrol':
        for name,h in measured['files'].items():assert digest(OUT/'Pack06'/name)==h
    elif pre=='H17':
        assert digest(OUT.parent/'H17'/('SM_Round'+a['name']+'.fbx'))==measured['sha256']
    if pre=='O08':
        s=read('O08/sweep.json')
        assert s['frames']==97 and s['shafts']==6 and s['contacts']==0
        assert 7<s['min_seam_mm']<11
        assert sum(s['triangles'].values())==sum(p['triangles'] for p in measured['parts'].values())
    if pre in BASES or pre=='Patrol':
        assert (OUT/('O08/Freight.blend' if pre=='O08' else code+'.blend')).is_file()
    expected={'Tug':4,'Recorder':7,'Board':1,'Flip':1,'Radio':0,'Pack06':3,'Escort':0}
    if a['name'] in expected:
        art=measured['articulation']
        assert art['reset'] and art['frames']==49
        if pre=='Patrol':
            assert len(art['motion'])==3 and len(measured['parts'])==4
            for m in art['motion'].values():
                assert m['stroke_mm']>9 and m['fixed']>30 and not m['max_hits']
        else:
            hits=art['tri_pairs']
            assert len(hits)==expected[a['name']] and all(v==[0,0] for v in hits.values())


if __name__=='__main__':
    if not __debug__:raise SystemExit("Verification requires Python assertions")
    entries=read('sources.json')
    assert set(entries)=={p.parent.name for p in ART.glob('*/receipt.json')}
    for code,raw in entries.items():
        check(code,raw)
        print(code,'ARCHIVE ONLY' if raw['archive_only'] else 'PAIR OK')
    print('REVIEW',len(entries),'pairs',sum(not r['archive_only'] for r in entries.values()))
