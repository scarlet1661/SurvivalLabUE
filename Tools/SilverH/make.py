from pathlib import Path
import sys,os
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from studio import *
import portrait
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['Study']
sc=init()
portrait.sculpt()
portrait.eyes()
import pigments
pigments.face_paint(bpy.data.objects['Face'])
pigments.paint_eyes()
pigments.lines(bpy.data.objects['Face'])
pigments.ear_pair()
if 'hair' in args:
    import locks
    locks.group_all()
    if 'gear' in args:
        import fittings
        fittings.comb()
        fittings.tie()
        fittings.headset()
if 'form' in args:
    import form
    form.foundation()
    if 'clothed' in args:
        collection(form.FORM).hide_render=True
        collection(form.FORM).hide_viewport=True
        import canvas
        canvas.jersey()
        canvas.coat()
        canvas.collar()
        import sleeves
        for s in [1,-1]:sleeves.sleeve(s)
        import pockets
        pockets.pockets()
        import slacks
        slacks.seatbelt()
        slacks.belt()
        for s in [1,-1]:slacks.trouser(s)
        slacks.sew()
        import boots
        for s in [1,-1]:boots.boot(s)
        import hand
        for s in [1,-1]:hand.glove(s)
        import fieldkit
        fieldkit.fittings()
        fieldkit.backpack()
        import pleats
        pleats.sew_tones()
save(args[0])
