"""Cycles study. Source / copies tracked and reversible on the saved scene."""
from pathlib import Path
import sys,os
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from studio import *
import ink
LIGHT=Vector((-.71,-.64,.47)).normalized()
def domain(name,mt):
    if name.startswith('Petal'):return 'face'
    if name.startswith('Ivory'):return 'iris'
    if name.startswith(('Haze','Moonsilk','Lilac','Indigo')):return 'hair'
    if name.startswith(('Wrist','Helix','Fold · warm','Nail')):return 'skin'
    if name.startswith(('Lid','Lash','Eye','Stroke','Ala','Brow','Coffee','Mouth','Arc')):return 'liner'
    if mt.metallic>.35:return 'metal'
    if mt.get('finish') in (9,10,11,12):return 'cloth'
    return 'hard'
def style(mt,key,cosmetic,woven):
    graph=mt.node_tree
    nodes=graph.nodes
    kind=domain(key,mt)
    mt['family']=kind
    p=nodes.get('Principled BSDF')
    outs=[o for o in nodes if o.type=='OUTPUT_MATERIAL' and o.is_active_output]
    assert len(outs)==1 and p and outs[0].inputs['Surface'].links[0].from_node==p
    for n in nodes:
        if n not in (p,outs[0]):n.location.x-=1320
    p.location=(830,170);outs[0].location=(1220,170)
    def new(kind,label,x,y):
        o=nodes.new(kind);o.location=(x,y);o.label=label;o.name=label
        return o
    def put(x,port):
        if isinstance(x,bpy.types.NodeSocket):graph.links.new(x,port)
        else:port.default_value=x
    def mathnode(op,a,b,x,y,name):
        n=new('ShaderNodeMath',name,x,y);n.operation=op
        put(a,n.inputs[0]);put(b,n.inputs[1])
        return n.outputs[0]
    def mv(op,a,b,x,y,name):
        n=new('ShaderNodeVectorMath',name,x,y)
        n.operation=op;put(a,n.inputs[0])
        if op=='SCALE':put(b,n.inputs['Scale'])
        elif b is not None:put(b,n.inputs[1])
        return n.outputs['Value' if op=='DOT_PRODUCT' else 'Vector']
    def tone(a,stops,x,y,name):
        n=new('ShaderNodeValToRGB',name,x,y)
        ramp=n.color_ramp;ramp.interpolation='EASE'
        while len(ramp.elements)>1:ramp.elements.remove(ramp.elements[-1])
        for j,(t,c) in enumerate(stops):
            e=ramp.elements.new(t)if j else ramp.elements[0]
            e.position=t;e.color=(*c,1.)
        put(a,n.inputs[0])
        return n.outputs[0]
    def mixcol(a,b,fac,x,y,method='MIX',name='Colour'):
        n=new('ShaderNodeMixRGB',name,x,y)
        n.blend_type=method
        for k,t in enumerate([fac,a,b]):put(t,n.inputs[k])
        return n.outputs[0]
    base=p.inputs['Base Color']
    colour=base.links[0].from_socket if base.is_linked else tuple(base.default_value)
    geo=new('ShaderNodeNewGeometry','Surface record',-2480,-420)
    normal=geo.outputs['Normal'];inc=geo.outputs['Incoming']
    weight={'face':.328,'hair':.095 if key.startswith('Moonsilk') else .039,'skin':.045}.get(kind,0)
    if weight:
        s=mv('SCALE',normal,1-weight,-2230,-416,'Volume')
        t=mv('SCALE',inc,weight,-2230,-640,'Softening')
        v=mv('ADD',s,t,-2000,-424,'Balance')
        normal=mv('NORMALIZE',v,None,-1810,-421,'Shading direction')
        put(normal,p.inputs['Normal'])
    if kind in ('face','skin','hair','cloth'):
        axis=mv('DOT_PRODUCT',normal,LIGHT,-1580,-445,'Key direction')
        value=mathnode('MULTIPLY',axis,.5,-1380,-436,'Remap · half')
        value=mathnode('ADD',value,.5,-1200,-433,'Remap · zero')
        if kind=='face':
            tints=[(.05,(.69,.53,.673)),(.38,(.806,.612,.683)),(.456,(.862,.718,.789)),(.536,(.939,.876,.932)),(.63,(.998,.959,.984)),(.92,(1.,1.,1.))]
            tex=new('ShaderNodeTexImage','Lid and lip pigment',-1250,660)
            tex.image=cosmetic;tex.extension='EXTEND'
            flux=new('ShaderNodeAttribute','Front of mask',-1300,388)
            flux.attribute_name='SurfaceFacing'
            a=mathnode('MULTIPLY',tex.outputs['Alpha'],flux.outputs['Fac'],-926,442,'Soft brush')
            colour=mixcol(colour,tex.outputs['Color'],a,-698,375,name='Petal paint')
            p.inputs['Roughness'].default_value=.54
            p.inputs['Specular IOR Level'].default_value=.142
        elif kind=='skin':
            tints=[(.13,(.71,.495,.51)),(.51,(.92,.79,.79)),(.62,(1,.97,.96)),(1,(1,1,1))]
        elif kind=='hair':
            tints=[(.0,(.412,.34,.524)),(.33,(.531,.49,.688)),(.48,(.652,.625,.826)),(.534,(.917,.91,1)),(.91,(1,1,1))]
            if 'Flow' in nodes:
                p.inputs['Roughness'].default_value=.397 if key.startswith('Moonsilk')else .42
                p.inputs['Anisotropic'].default_value=.624
                p.inputs['Specular IOR Level'].default_value=.28
        else:
            tints=[(.09,(.49,.454,.568)),(.42,(.63,.608,.728)),(.495,(.715,.68,.775)),(.579,(.952,.919,.945)),(.87,(1,1,1))]
        ink_tone=tone(value,tints,-942,-390,'Group local values')
        colour=mixcol(colour,ink_tone,.91 if kind!='cloth' else .74,-370,126,'MULTIPLY','Diffuse grouping')
    if kind=='hair' and 'Flow' in nodes:
        half=mv('ADD',inc,LIGHT,-1377,-877,'Halfway key')
        half=mv('NORMALIZE',half,None,-1141,-877,'Highlight direction')
        gloss=mv('DOT_PRODUCT',half,normal,-926,-855,'Ridge')
        # The real UV tangent remains connected to the anisotropic Principled.
        band=tone(gloss,[(.735,(0,0,0)),(.859,(.008,.006,.012)),(.925,(.061,.059,.095)),(.963,(.092,.088,.129)),(1,(.16,.152,.225))],-629,-726,'Small luminous locks')
        colour=mixcol(colour,band,.73,-82,154,'ADD','Silk lobe')
    if kind=='cloth' and key.startswith(('Canvas','Web ·','Twill','Knit','Duck')):
        finish=mt['finish']
        mapping=new('ShaderNodeTexCoord','Panel rest',-1794,750)
        u=mapping.outputs['Object']
        # Rest vectors in metres, triplanar sampling avoids UV seams at the joints.
        coords=mv('MULTIPLY',u,(8.8,9.,8.) if finish==10 else (11.9,11.9,12.9),-1500,845,'Millimetre scale')
        tex=new('ShaderNodeTexImage','Woven microstructure',-1255,830)
        tex.image=woven
        tex.projection='BOX';tex.projection_blend=.31
        put(coords,tex.inputs['Vector'])
        row=new('ShaderNodeSeparateColor','Fabric weight',-832,818)
        put(tex.outputs['Color'],row.inputs['Color'])
        swatch=row.outputs[{9:0,10:2,11:1,12:0}[finish]]
        colour=mixcol(colour,swatch,.29 if finish==9 else .24,48,630,'MULTIPLY','Cloth grain')
        relief=new('ShaderNodeBump','Stitch relief',373,-272)
        relief.inputs['Distance'].default_value=.00044
        relief.inputs['Strength'].default_value=.31
        put(swatch,relief.inputs['Height']);put(relief.outputs['Normal'],p.inputs['Normal'])
        p.inputs['Sheen Weight'].default_value=.155 if finish==10 else .069
    if kind in ('metal','hard'):
        p.inputs['Specular IOR Level'].default_value=.45 if kind=='metal'else .23
    if kind=='iris':
        p.inputs['Roughness'].default_value=.33
    strength={'iris':.586,'face':.412,'skin':.326,'hair':.263,'liner':.375,'metal':.098,'hard':.135,'cloth':.143}[kind]
    p.inputs['Emission Strength'].default_value=strength
    if kind in ('face','hair','skin'):
        facing=mv('DOT_PRODUCT',geo.outputs['Normal'],inc,-1114,-1402,'Camera incidence')
        rim=tone(facing,[(.001,(.29,.19,.35)),(.098,(.53,.38,.54)),(.208,(.97,.94,.97)),(.35,(1,1,1))],-784,-1402,'Contour soft falloff')
        colour=mixcol(colour,rim,.84 if kind=='hair' else .66,269,-308,'MULTIPLY','Edge colour')
    if kind in ('face','iris','liner'):
        # Keep the facial drawing legible when a large area light grazes the brow.
        p.inputs['Specular IOR Level'].default_value=.051 if kind=='face' else .014
        p.inputs['Emission Strength'].default_value={'face':.57,'iris':.745,'liner':.54}[kind]
        diffuse=mv('SCALE',colour[:3] if isinstance(colour,tuple) else colour,{'face':.697,'iris':.48,'liner':.54}[kind],517,298,'Diffuse share')
        put(diffuse,p.inputs['Base Color'])
        put(colour,p.inputs['Emission Color'])
    else:
        for channel in ('Base Color','Emission Color'):put(colour,p.inputs[channel])
    if not geo.outputs['Normal'].is_linked and not inc.is_linked:nodes.remove(geo)
    return mt

def work(action):
    sc=bpy.context.scene
    selected=[ob for ob in sc.objects if ob.type=='MESH' and ob.get('class')!=41]
    allmat={m.name:m for ob in selected for m in ob.data.materials}
    if action=='AUDIT':
        print('Source materials',len(allmat),'active',sc.get('LookDev','Base'))
        for k,m in allmat.items():
            assert m.use_nodes and m.node_tree.nodes.get('Principled BSDF'),k
        return
    if action=='RESTORE':
        relation=json.loads(sc['LookDev'])
        old={v:bpy.data.materials[k]for k,v in relation.items()}
        for o in selected:
            if o.active_material.name in old:o.active_material=old[o.active_material.name]
        del sc['LookDev']
        return
    assert action=='APPLY' and 'LookDev'not in sc
    copy={};source=[(o,o.active_material)for o in selected]
    face=bpy.data.objects['Face']
    if not face.data.attributes.get('SurfaceFacing'):
        field(face,'SurfaceFacing',[step(35,64,mm(v.co).z)for v in face.data.vertices])
    stamp=ink.petal()
    weave=ink.weave()
    try:
        for k,mt in allmat.items():
            cp=mt.copy()
            cp.name='Field · '+k
            cp['base']=k
            copy[k]=cp
            style(cp,k,stamp,weave)
        relation={k:mt.name for k,mt in copy.items()}
        for o,mt in source:
            mt.use_fake_user=True
            o.active_material=copy[mt.name]
        sc['LookDev']=json.dumps(relation,ensure_ascii=False)
        print('Styled',len(copy),'materials')
    except BaseException:
        for o,mt in source:o.active_material=mt
        for cp in copy.values():bpy.data.materials.remove(cp)
        raise
if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:]
    work(args[0])
    if len(args)>1:
        bpy.context.preferences.filepaths.save_version=0
        bpy.context.preferences.filepaths.file_preview_type='NONE'
        save(args[1])
