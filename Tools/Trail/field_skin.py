"""Sewn cylindrical atlas for the continuous face/neck mesh, shared by all distances."""
from trail_fit import *

def atlas(vertex,index,columns):
    return ((index % columns / columns+.5)%1.,.02+.96*(vertex.z-138.)/(171.44-138.))

def mount(parts,level):
    ob=parts[0]
    mesh=ob.data
    columns=(176,88,56)[level]
    assert not len(mesh.vertices)%columns and ob.name.startswith('Head and neck')
    coords=[atlas(v.co,i,columns) for i,v in enumerate(mesh.vertices)]
    per_loop=[]
    for p in mesh.polygons:
        ring=[coords[i] for i in p.vertices]
        if len(ring)>4:
            # The small crown and the hidden closure inside the collar.
            ring=[(.51+.002*sin(j*tau/columns),ring[0][1]-.001*cos(j*tau/columns)) for j in range(columns)]
        elif max(u for u,v in ring)-min(u for u,v in ring)>.5:
            ring=[(u+1. if u<.1 else u,v) for u,v in ring]
        assert max(u for u,v in ring)-min(u for u,v in ring)<.035
        per_loop.extend(c for uv in ring for c in uv)
    mesh.uv_layers['Cloth'].data.foreach_set('uv',per_loop)
    mat=bpy.data.materials.get('Skin06') or bpy.data.materials.new('Skin06')
    if not mat.use_nodes:
        mat.use_nodes=True
    nodes=mat.node_tree.nodes
    if not nodes.get('Skin atlas'):
        bsdf=nodes.get('Principled BSDF')
        tex=nodes.new('ShaderNodeTexImage')
        tex.name='Skin atlas'
        path=Path(__file__).resolve().parents[2]/'Saved'/'RidgeTests'/'SkinPlate'/'T_PatrolFace.png'
        if path.is_file():
            tex.image=bpy.data.images.load(str(path))
            tex.image.pack()
            mat.node_tree.links.new(tex.outputs[0],bsdf.inputs['Base Color'])
        bsdf.inputs['Roughness'].default_value=.59
    mesh.materials[0]=mat

    # Carry the same pigment onto the moving eyelids. Invert the authored
    # nonlinear ring spacing to sample the true neighbouring skin.
    import trail_head
    for part in parts[1:]:
        if not part.name.startswith(('Upper lid','Lower lid','Ear')):continue
        me=part.data
        ear=part.name.startswith('Ear')
        points=[]
        for vert in me.vertices:
            x,y,z=vert.co
            c,f,b,width,e=trail_head.skull(z)
            if ear:
                a=atan2(y/max(width,.1),(x-c)/b)
            else:
                a=math.asin(min(.99,max(-.99,y/width)))
            t=a
            for _ in range(5):
                t-=(t-.49*sin(t)-a)/(1.-.49*cos(t))
            points.append((.5+t/tau,.02+.96*(z-138.)/(171.44-138.)))
        me.uv_layers['Cloth'].data.foreach_set('uv',[v for loop in me.loops for v in points[loop.vertex_index]])
        me.materials[0]=mat
