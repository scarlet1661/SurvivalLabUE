"""After two clean UE 5.9 cooks, compare the same executable and offscreen frames."""
from pathlib import Path
import hashlib
import re
import sys
from PIL import Image, ImageChops, ImageStat

root = Path(__file__).resolve().parents[2]/'Saved'
work = root/'FabTrial'


def package(name):
    home = work/name/'Windows/SurvivalLab'
    exe = home/'Binaries/Win64/SurvivalLab.exe'
    with exe.open('rb') as stream:
        binary = hashlib.file_digest(stream,'sha256').hexdigest()
    packs = list((home/'Content/Paks').glob('*'))
    assert {'.pak','.ucas','.utoc'} <= {p.suffix for p in packs}
    size = sum(p.stat().st_size for p in packs if p.is_file())
    cooked = work/(name+'-Cooked')/'Windows/SurvivalLab/Content'
    assert (cooked/'Ridge/Maps/Fogline.umap').exists()
    sample = sorted(p.stem for p in (cooked/'FoglineLocalFab').rglob('*.uasset'))
    expected = ['SM_Relay_'+s for s in ('Floor','Wall','Cabinet','Door','Breaker')]
    for label in ('Cabinet','Floor','Wall'):
        expected.append('M_Relay_'+label)
        expected.extend('T_Relay_'+label+'_'+s for s in ('Normal','Base','ORM'))
    assert sample == (sorted(expected) if name=='Sample' else []),sample
    print(name, 'libraries',len(sample),'pak_bytes',size,'exe',binary[:16])
    return binary, size


def frames(label,tier,baseline=False):
    assert re.fullmatch('[a-zA-Z0-9]{1,20}',label)
    log = (root/'Logs'/('Fab'+label+'.log')).read_text('utf-8',errors='replace')
    assert re.search(r'RIDGE_END checks=\d+ failed=0 ',log)
    assert 'LogD3D11RHI:' in log and 'SM5 conventional geometry and lighting' in log
    assert not re.search(r'Failed to compile Material|Fatal error|LogStreaming: Error:|LogMaterial: Error:',log)
    if baseline:
        assert 'Relay_NO_SAMPLE base cook independent' in log and 'Relay_TEXTURE_BYTES' not in log
        assert 'ART_TIER 0 baseline ' in log
        return
    assert 'Relay_TEXTURE_BYTES' in log and 'Relay_NO_SAMPLE' not in log
    shots = []
    for state in ('closed','open','return'):
        assert f'ART_TIER {tier} cabinet-{state} ' in log
        line = next(row for row in log.splitlines() if 'RIDGE_FRAME ' in row and 'cabinet-'+state+'.png' in row)
        path = Path(line.split('RIDGE_FRAME ',1)[1].strip())
        assert path.parent.name=='Fab'+label and path.is_absolute()
        with Image.open(path) as source:
            assert source.size==(1280,720)
            image = source.convert('RGB')
        view = image.crop((300,60,980,674))
        magenta = sum(n for n,(r,g,b) in view.getcolors(view.width*view.height) if min(r,b)>170 and g<65)
        spread = ImageStat.Stat(view.convert('L')).stddev[0]
        print(label,state,'contrast',round(spread,1),'magenta',magenta)
        assert magenta<10 and spread>9
        shots.append(view)
    def change(a,b):
        return sum(ImageStat.Stat(ImageChops.difference(a,b)).mean)/3
    sweep, drift = change(*shots[:2]), change(shots[0],shots[2])
    print(label,'open delta',round(sweep,2),'closed drift',round(drift,2))
    assert sweep>2 and drift < .1*sweep


if __name__=='__main__':
    binary, clean = package('Base')
    sample, test = package('Sample')
    assert sample==binary and test>clean
    print('Relay_PAK_DELTA_BYTES',test-clean)
    assert len(sys.argv)==4,'Pass the baseline, low and high labels'
    frames(sys.argv[1],0,baseline=True)
    frames(sys.argv[2],0)
    frames(sys.argv[3],3)
