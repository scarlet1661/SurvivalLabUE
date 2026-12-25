"""Nonfunctional game props for the two fictional Cape Wind pickups.
Blender background, -- <empty staging path> [--proof]. Shared character animation
frame. The four fitting slots attach in game. Keep the shell finish independent.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from link_prop import (sc,dst,planes,files,bpy,Vector,X,Y,Z,box,chamfer,beam,
    solid,pipe,stud,obox,styles,draw_fitted,finish,pi,cos,sin)
from magazine_mesh import liner,carried,long_profile
from field_craft import fitting
import json

proof='--proof' in sys.argv
black='191f21'
dark='262f31'
rail='353d3d'
rim='656962'
ice='c5c0a2'
ochre='c49249'
rub='Rubber'
skin='Enamel'

def pad(p,w,c,t=.14,m=skin):
    chamfer(p,w,c,m,t)

def hinge(x,z,y):
    for a,b,r,c,n in ((-.21,.04,.48,black,16),(.03,.12,.39,rim,16),(.11,.13,.23,dark,6)):
        s=1 if y>0 else -1
        pipe((x,y+s*a,z),(x,y+s*b,z),r,c,n=n)

def shoulder(h,paint):
    # The factory shoulder changes as a whole, independently of the carry pose.
    first=len(planes)
    pad((-29.65,0,4.43),(1.77,4.54,11.72),black,.48,rub)
    for i in range(11):
        pad((-30.51,0,-.35+i*.95),(.26,4.05,.43),'313331',.115,rub)
    solid([(-29.18,-.74),(-27.28,-.68),(-24.63,7.39),(-26.18,9.86),(-29.2,10.16)],4.22,rail,rub)
    pad((-19.16,0,8.34),(19.17,3.93,3.06),rail,.46,rub)
    if h:
        solid([(-28.16,.14),(-24.36,.28),(-10.33,4.97),(-8.65,7.94),
               (-11.37,9.13),(-25.34,9.68),(-27.93,7.84)],4.06,paint,rub)
        pad((-19.3,0,10.12),(14.4,4.79,1.97),'3c4342',.53,rub)
        for s in (-1,1):
            solid([(-26.36,1.65),(-22.63,2.46),(-12.92,5.89),(-13.52,7.28),(-24.53,7.17)],.27,rail,rub,s*2.04)
            for x in (-24,-16.5):
                stud(x,6.16,2.21*s,.32)
            pad((-19.86,2.24*s,5.72),(4.58,.17,.61),dark,.07)
            for j in range(3):
                box((-21.31+j*.53,2.35*s,5.81),(.29,.07,.28),rim)
    else:
        # Open truss and raised saddle read at inventory scale.
        solid([(-28.14,-.38),(-25.44,.04),(-10.14,5.35),(-10.28,7.09),
               (-14.18,6.94),(-26.21,1.99)],2.54,paint,rub)
        solid([(-27.14,7.39),(-21.66,6.44),(-15.82,7.11),(-12.52,8.82),
               (-13.32,10.51),(-24.91,10.49),(-27.03,9.36)],4.26,paint,rub)
        for s in (-1,1):
            pad((-19.35,2.18*s,8.21),(10.01,.24,1.27),dark,.10,rub)
            for j in range(7):
                pad((-22.3+j*.91,2.32*s,8.24),(.44,.09,.66),rim,.04)
    for s in (-1,1):
        # Sling eye and soft shoulder pad.
        pad((-27.8,2.17*s,7.52),(1.89,.19,3.28),dark,.08)
        pad((-27.8,2.27*s,7.47),(1.21,.14,2.39),rim,.06)
        pad((-27.8,2.34*s,7.47),(.71,.09,1.93),black,.04)
        for j in range(8):box((-30.16,2.26*s,1.24+j*.87),(.71,.081,.13),rail)
        if h:
            beam((-24.01,s*2.21,3.23),(-16.31,s*2.21,5.80),.09,.09,rim)
            for j in range(3):pad((-14.91+j*.91,s*2.06,8.09),(.33,.13,.91),rail,.046)
        else:
            beam((-24.43,s*1.31,1.42),(-11.82,s*1.31,5.93),.24,.11,rail)
        hinge(-27.17,4.85,2.19*s)
        hinge(-11.18,8.18,2.09*s)
    return range(first,len(planes))

def grip(paint):
    solid([(-5.34,4.63),(-4.36,.02),(-5.61,-6.77),(-4.63,-8.14),(-.68,-7.84),
           (.53,-2.4),(2.17,3.83)],3.74,dark,rub)
    pad((-2.82,0,-7.57),(5.57,4.04,1.15),black,.37,rub)
    for s in (-1,1):
        solid([(-3.73,1.11),(-4.86,-6.47),(-1.21,-6.47),(.03,-.53),(-.65,1.1)],.22,paint,rub,1.88*s)
        for i in range(9):
            a=-1.67-i*.167
            beam((a-1.11,2.03*s,-.29-i*.66),(a+.97,2.03*s,.03-i*.66),.109,.10,dark,rub)
        stud(-2.01,1.92,s*2.01,.22)
    solid([(2.01,2.91),(1.44,1.83),(1.21,.32),(1.74,-.52),(2.36,-.73),
           (2.34,-.43),(1.77,.31),(2.03,1.71),(2.73,2.94)],.57,rail)
    beam((.04,0,-1.72),(4.05,0,-1.72),.48,1.08,black)
    beam((3.98,0,-1.79),(5.06,0,.94),.46,1.09,black)

def badge(x,y,z,h):
    s=1 if y>0 else -1
    pad((x,y,z),(4.18,.18,1.43),'191f21',.08)
    # The crest has one sail for the light and two for the heavy.
    for j in range(1+int(h)):
        u=x-1.69+j*.77
        solid([(u,z-.41),(u+.37,z-.41),(u+.8,z+.4),(u+.43,z+.4)],.045,ochre,skin,y+.1*s)
    for j,length in enumerate((1.58,1.12,.67)):
        box((x+1.75-length*.5,y+.12*s,z+.32-j*.27),(length,.06,.12),ice)

def deck(h,paint):
    pad((-8.06,0,7.68),(4.89,4.21,5.44),dark,.49)
    pad((-8.66,0,7.79),(1.53,4.69,6.19),rail,.33)
    solid([(-7.97,9.91),(-7.45,4.42),(-3.71,2.44),(3.7,2.42),(4.61,.35),
           (12.33,.35),(15.43,5.67),(14.42,10.69),(-6.28,10.69)],4.59,dark)
    pad((3.15,0,8.33),(22.58,4.69,5.05),paint,.56)
    liner(3 if h else 2)
    for s in (-1,1):
        solid([(-7.18,9.66),(-6.36,5.07),(-4.67,3.51),(3.28,3.42),(5.12,5.08),
               (11.24,5.11),(13.91,7.37),(13.21,9.96)],.25,paint,skin,2.33*s)
        solid([(3.48,3.45),(5.31,1.02),(11.89,1.02),(13.4,5.35),(6.46,5.67)],.32,rail,skin,s*2.30)
        beam((-6.88,s*2.48,9.86),(12.41,s*2.48,9.94),.12,.086,rim)
        beam((-6.82,s*2.50,9.65),(-6.13,s*2.49,5.51),.12,.112,rail)
        pad((-.64,s*2.47,8.24),(.27,.12,2.81),rail,.048)
        for j in range(3):pad((13.09-j*.26,s*2.52,8.98),(.13,.18,.64),rail,.054)
        badge(-3.54,s*2.55,8.52,h)
        pad((5.71,2.55*s,8.29),(10.32,.31,2.04),rail,.14)
        pad((5.82,2.71*s,8.35),(8.91,.09,1.29),black,.04)
        pad((6.13,2.79*s,8.29),(6.89,.12,1.08),'424b49',.05)
        box((6.,2.85*s,8.66),(6.33,.04,.066),rim)
        for i in range(5):box((8.54-i*.25,2.87*s,8.21),(.13,.057,.54),dark)
        pad((8.14,s*2.47,3.14),(6.05,.17,1.29),dark,.07)
        for j in range(5 if h else 3):
            x=5.97+.81*j
            beam((x,2.593*s,2.79),(x+.34,2.593*s,3.48),.109,.144,rim)
        for x,z in [(-6.01,6.06),(-4.33,4.49),(-.78,5.27),(2.,6.46),(10.71,6.47),(12.61,8.79)]:
            stud(x,z,2.50*s,.273)
        hinge(-8.53,7.83,2.46*s)
        hinge(-1.84,3.71,2.32*s)
        beam((-1.93,2.53*s,3.67),(-4.28,2.52*s,3.06),.51,.39,dark)
        for i in range(4):
            x=-4.09+i*.19
            beam((x,s*2.75,3.03),(x-.08,s*2.75,3.44),.073,.05,rim)
        pad((11.92,s*2.69,4.48),(1.47,.45,1.24),black,.22)
        for j in range(4):
            box((11.92,s*2.933,4.18+j*.19),(1.07,.085,.07),rim)
        from field_mesh import sign
        sign('GALE H' if h else 'GALE L',(5.70,2.893*s,8.24),3.27,.53,ice,right=s*X,up=Z)
        for j in range(8):
            box((.49+.40*j,2.498*s,5.96),(.16,.064,.28 if j%2==0 else .4),dark)
        # Layered shield on H wraps over the side of the shorter field unit.
        if h:
            solid([(-7.29,6.73),(-5.14,4.55),(-.6,4.53),(.75,5.67),(.75,6.73)],.26,'434b48',skin,2.55*s)
            for j in range(2):box((-2.72+j*.64,s*2.71,5.69),(.35,.12,1.18),ochre)
        else:
            pad((-2.47,s*2.55,6.37),(2.09,.23,.85),black,.11)
            box((-2.76,s*2.69,6.35),(.92,.08,.29),ochre)

def prow(h,paint):
    end=38.81 if h else 30.16
    pad((14.16,0,7.55),(1.44,5.04,6.86),rail,.43)
    # Relief cut completely through each cheek, shadowed inner sleeve and rim.
    span=end-14.42
    mid=end-span/2
    pad((mid,0,7.82),(span,3.36,4.29),dark,.69)
    pad((mid,0,10.04),(span,4.39,1.45),paint,.32)
    pad((mid,0,5.32),(span,3.84,1.27),rail,.26,rub)
    for j in range(9):
        pad((15.91+1.24*j,0,4.81),(.76,3.97,.48),dark,.12,rub)
    n=6 if h else 4
    step=(span-2.23)/n
    for s in (-1,1):
        side=2.05*s
        pad((mid,side,7.24),(span,.5,.72),paint,.17)
        pad((mid,side,9.37),(span,.49,.53),paint,.16)
        pad((mid,side,5.48),(span,.55,1.03),paint,.12)
        for row in range(2):
            z=5.75+row*1.78
            for i in range(n+1):
                x=15.44+i*step
                u=.13 if h else .51
                solid([(x-.52,z),(x+.02,z),(x+.02+u,z+1.9),(x-.52+u,z+1.9)],.44,paint,skin,side)
                if i<n:
                    box((x+step*.5+u*.5-.21,2.21*s,z+1.5),(step-.79,.083,.073),rim)
            for x in (14.98,end-.66):
                pad((x,side,z+.64),(1.13,.62,2.05),paint,.16)
                if not row:stud(x,7.19,s*2.37,.25)
        if h:
            pad((mid-.43,side*1.08,5.69),(span-3.47,.51,1.31),dark,.2)
            for j in range(13):
                pad((16.47+j*1.48,2.51*s,5.67),(.82,.24,1.18),rail,.09)
        else:
            for j in range(4):pad((17.62+j*3.1,s*2.37,5.39),(1.61,.09,.32),dark,.04)
    pad((end-.21,0,7.63),(.98,4.64,6.03),dark,.34)
    pad(((end-7.44)/2,0,10.85),(end+7.44,2.59,.47),dark,.11)
    for j in range(int((end+7.21)/1.285)):
        pad((-6.68+1.285*j,0,11.13),(.86,2.95,.42),'393e3c',.08)
    if not h:
        # Lower shell continues to the front marker.
        pad((31.02,0,9.59),(1.56,1.65,2.79),rail,.32)
    for a,b,r,c in ((end-.31,end+.62,1.59,rail),(end+.57,41.72,1.13,dark),
                    (40.73,41.68,1.36,rim),(41.59,45.86,1.54 if h else 1.36,black),
                    (45.79,46.,1.38 if h else 1.21,rail)):
        pipe((a,0,8),(b,0,8),r,c,n=28)
    for j in range(5):
        x=41.91-j*.29
        pipe((x-.11,0,8),(x+.045,0,8),1.44 if h else 1.39,rail if j%2 else dark,n=28)
    if not h:
        for x in (32.03,33.66,35.29):
            pipe((x,0,8),(x+.31,0,8),1.23,rail,n=24)
    for j in range(12):
        u=Y*cos(j*pi/6)+Z*sin(j*pi/6)
        v=Z*cos(j*pi/6)-Y*sin(j*pi/6)
        obox(43.76*X+8*Z+u*(1.54 if h else 1.36),2.87*X,.086*u,.245*v,rail)
    pipe((46.,0,8),(46.018,0,8),.92,'0d1112',n=28)

def heavy_case():
    # Same animation socket, shorter and nearly straight below the well.
    pad((0,0,4.93),(6.48,2.69,.91),rail,.20)
    pad((0,0,2.06),(6.31,2.58,5.36),dark,.23)
    pad((0,0,-5.38),(6.72,2.87,11.88),'3e4645',.31)
    pad((0,0,-10.86),(7.48,3.46,1.18),black,.22,rub)
    pad((0,0,-11.48),(7.14,3.23,.31),rail,.11,rub)
    for s in (-1,1):
        pad((0,.985*s,5.41),(6.01,.63,.66),'5f635e',.14)
        pad((-.76,.87*s,5.71),(3.99,.45,.22),rail,.08)
        for i in range(3):
            x=-2.12+2.12*i
            pad((x,1.445*s,-5.86),(1.09,.16,7.78),'282e2c',.07)
            pad((x,1.56*s,-5.87),(.68,.17,7.41),'444a48',.07)
            box((x-.27,1.66*s,-5.67),(.079,.026,6.68),'7a776c')
        pad((0,1.51*s,-1.02),(5.82,.15,.52),black,.07)
        for x in (-2.63,2.63):
            box((x,1.63*s,-8.65),(.33,.14,1.74),dark)
        for j in range(2):box((1.49+j*.57,1.73*s,-10.81),(.31,.08,.67),ochre)
        for j in range(6):box((3.34*s,0,-3.-1.13*j),(.17,2.05,.37),rail)
    fitting('SM_GaleCase')

def make():
    heavy_case()
    for h,name in enumerate(('GaleL','GaleH')):
        paint='454f50' if h else '887b5d'
        for suffix,optic in (styles[:1] if proof else styles):
            stock=shoulder(h,paint)
            grip(paint)
            deck(h,paint)
            prow(h,paint)
            draw_fitted(optic)
            key='SM_'+name+suffix
            finish(key,3 if h else 2,stock)
    assert len(files)==(3 if proof else 7)
    (dst/'cape.json').write_text(json.dumps({'meshes':files},indent=2)+'\n')
    print('GALE_MASTER_OK',len(files),flush=True)

def sheets():
    carried('747f7d')
    fitting('LightProof')
    a,b=sc.objects['SM_GaleL'],sc.objects['SM_GaleH']
    c,d=sc.objects['LightProof'],sc.objects['SM_GaleCase']
    sc.render.engine='CYCLES'
    sc.cycles.samples=5
    sc.cycles.use_denoising=True
    sc.cycles.max_bounces=2
    sc.render.resolution_percentage=100
    sc.render.resolution_x=1410
    sc.render.resolution_y=942
    sc.view_settings.view_transform='AgX'
    sc.world=bpy.data.worlds.new('Soft studio')
    sc.world.color=(.08,.096,.095)
    prepared=set()
    for obj in (a,b,c,d):
        for m in obj.data.materials:
            if m.name in prepared:continue
            prepared.add(m.name)
            if not m.node_tree:m.use_nodes=True
            p=m.node_tree.nodes.get('Principled BSDF')
            p.inputs['Metallic'].default_value=.46 if m.name=='Enamel' else .04
            p.inputs['Roughness'].default_value=.43 if m.name=='Enamel' else .65
            vc=m.node_tree.nodes.new('ShaderNodeVertexColor')
            vc.layer_name='Albedo'
            m.node_tree.links.new(vc.outputs['Color'],p.inputs['Base Color'])
    def aim(o,at):
        o.rotation_euler=(Vector(at)-o.location).to_track_quat('-Z','Y').to_euler()
    for xyz,width,power in [((-29,-45,64),60,85000),((54,-23,16),55,24000),((-19,39,43),60,103000),((2,-42,-24),42,27000)]:
        bpy.ops.object.light_add(type='AREA',location=xyz)
        lamp=bpy.context.object
        lamp.data.energy=power
        lamp.data.shape='DISK'
        lamp.data.size=width
        aim(lamp,(5,0,0))
    bpy.ops.object.camera_add(location=(0,-190,6))
    cam=bpy.context.object
    cam.data.type='ORTHO'
    cam.data.clip_end=600
    sc.camera=cam
    def photo(tag,where,at,w):
        cam.location=where
        aim(cam,at)
        cam.data.ortho_scale=w
        sc.render.filepath=str(dst/(tag+'.png'))
        bpy.ops.render.render(write_still=True)
    for obj,z in ((a,15.5),(b,-15.5)):
        obj.location=(0,0,z)
    for obj,z in ((c,15.5),(d,-15.5)):
        obj.location=(8.23,0,z-1.75)
    photo('side',(7,-190,9),(7,0,.16),99)
    photo('reverse',(85,170,38),(7,0,.16),94)
    c.hide_render=d.hide_render=True
    photo('lip',(36,-104,-74),(7.6,0,1),83)
    b.hide_render=True
    d.hide_render=False
    d.location=(16,0,8)
    photo('detail',(-25,95,63),(6,0,14),50)

make()
if proof:sheets()
