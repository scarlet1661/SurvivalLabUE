"""Rebuild the shared field recordings from the studio source, before web compression."""
from pathlib import Path
import sys,wave,importlib.util
import numpy as np
def main():
    site,clips,folder=map(Path,sys.argv[1:])
    recipe=site/'fogline/audio/bake.py'
    spec=importlib.util.spec_from_file_location('source_foley',recipe)
    f=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(f)
    f.stems=f.inputs(clips)
    folder.mkdir(parents=True,exist_ok=True)
    written=set()
    def pcm(name, signal, hz=24000, bed=False):
        if not (name.startswith(('sole','earth','fold','wren')) or name in {
                'zip','unzip','brush','grip','shift','bag','snap','tick','button',
                'links','seal','thud','box','clank','canopy','paper','air','drift','heart'}):
            return
        assert name not in written and np.isfinite(signal).all()
        x=signal if bed else f.fade(signal,.0006,.016)
        x=f.level(x-x.mean(),.91)
        if not bed: x[0]=x[-1]=0.
        with wave.open(str(folder/('S_'+name+'.wav')),'wb') as stream:
            stream.setparams((1,2,f.R,0,'NONE','not compressed'))
            stream.writeframes((np.clip(x,-1,1)*32767).round().astype('<i2').tobytes())
        written.add(name)
    f.store=pcm
    f.footsteps()
    f.effects()
    f.atmosphere()
    assert {'sole0','earth0','zip','unzip','canopy'}<=written
    print('PCM OK',f.R,len(written),sorted(written))
if __name__=='__main__':main()
