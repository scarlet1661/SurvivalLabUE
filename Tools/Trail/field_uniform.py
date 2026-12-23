"""06, rail side. Camouflage cut panels, bound chest zips and woven identity tabs."""
from trail_fit import *

def tag(binding,flap,side):
    # Keep every stitch on its own patch as the upper arm rotates.
    def at(u,v,lift):
        return flap(u,v)+Vector((0,side*lift,0))
    def stitch(path,c='c1b183',height=.065,r=.074):
        line=[]
        for i,(p,q) in enumerate(zip(path,path[1:])):
            seg=seq(0,1,max(1,round(hypot((p[0]-q[0])*7,(p[1]-q[1])*5)/.58)))
            for t in seg[:-1]:
                line.append(at(mix(p[0],q[0],t),mix(p[1],q[1],t),height))
        line.append(at(*path[-1],height))
        cord('Woven identification',binding,line,r,c,cloth,5)
    # A sewn dark edge picks out the two peaks on the left sleeve. The other
    # arm carries the role numeral, readable at the equipment display distance.
    stitch([(.075,.115),(.925,.115),(.925,.885),(.075,.885),(.075,.115)],'262925',.035,.047)
    if side>0:
        stitch([(.85,.24),(.64,.75),(.46,.4)],r=.117)
        stitch([(.66,.24),(.4,.77),(.15,.24),(.51,.24)],r=.117)
    else:
        stitch([(.36,.245),(.235,.247),(.19,.33),(.19,.69),(.24,.763),(.36,.763),(.408,.68),(.408,.331),(.36,.245)],r=.091)
        stitch([(.77,.75),(.626,.75),(.555,.607),(.555,.3),(.6,.239),(.737,.239),(.787,.32),(.787,.456),(.73,.52),(.57,.52)],r=.091)

def pockets(coat):
    # Inset welt openings follow each fold of the shirt. No separately
    # simulated flap to cross through the armour, the sling or the elbow.
    for s in (-1,1):
        def welt_line(u,v):
            z=mix(119.,134.,v)-.39*(2*u-1)
            t=s*(.25+.11*v+.108*(u-.5))
            return coat(z,t,.16+.10*sin(pi*u))
        patch('Angled chest welt',trunk,welt_line,5,23,'444339',reverse=s<0)
        welt('Chest topstitch',trunk,welt_line,'756d55',.064,18,(1,3))
        zipper=[welt_line(.53,t)+Vector((.05,0,0)) for t in seq(.04,.96,28)]
        cord('Protected opening',trunk,zipper,.126,'302d26',cloth,5)
        tab=zipper[-2]
        cord('Zipper pull',trunk,[tab+Vector((x,s*y,z)) for x,y,z in
             [(0,0,0),(.12,.24,-.35),(.23,.82,-2.24),(.25,.52,-2.53),(.12,.02,-.56),(0,0,0)]],
             .106,'3b362b',cloth,5)
        def loop(u,v):
            a=.444+.005*v+(.47-.02*v)*u
            return coat(130.1+2.4*v-.84*u,s*a,.235+.058*sin(pi*v))
        patch('Chest loop panel',trunk,loop,14,6,'454536',reverse=s<0)
        welt('Merrowed edge',trunk,loop,'655f49',.072,11)
        if s>0:
            for i in range(3):
                cord('Low visibility stripe',trunk,[loop(.14+i*.118+.088*v,v)+Vector((.047,0,0)) for v in seq(.2,.8,3)],.123,'a59872',cloth,5)

def panels(items):
    names={'Bloused jacket','Sleeve','Articulated field trousers','Sleeve organiser','Cargo lid','Slant pocket',
           'Inverted pleat','Stand collar','Bellows gusset'}
    dye=bpy.data.materials.get('PatrolDye') or bpy.data.materials.new('PatrolDye')
    dye.use_nodes=True
    shader=dye.node_tree.nodes.get('Principled BSDF')
    path=Path(__file__).resolve().parents[3]/'FoglineArt'/'T0008-06'/'ash.png'
    if path.is_file():
        tex=dye.node_tree.nodes.new('ShaderNodeTexImage')
        tex.image=bpy.data.images.load(str(path))
        tex.image.pack()
        tex.extension='MIRROR'
        dye.node_tree.links.new(tex.outputs[0],shader.inputs['Base Color'])
    shader.inputs['Roughness'].default_value=.8
    counts={k:0 for k in names}
    for o in items:
        label=o.name.split('.')[0]
        if label not in names:continue
        assert o.data.materials[0].name==cloth,label
        counts[label]+=1
        o.data.materials[0]=dye
        # Compress the old UV scale to 55 cm for the shell, 48 for the legs.
        for l in o.data.uv_layers['Cloth'].data:
            l.uv*=40./(48. if label=='Articulated field trousers' else 55.)
    assert all(counts.values()),counts
    print('DYE_PANELS',counts,flush=True)
