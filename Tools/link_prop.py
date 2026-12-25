"""Blender -b -P Tools/link_prop.py -- Import
Original nonfunctional game silhouettes and inventory items. No internal geometry.
"""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from field_mesh import *
from mathutils import Quaternion
bpy.context.preferences.filepaths.save_version=0
bpy.context.preferences.filepaths.file_preview_type='NONE'
charcoal='242827';black='161b1c';slate='373e3b';edge='585b54';palm='696755'
steel='7a7c74';brass='ab915d';olive='555444';tan='81735c';paper='cdc3a5'
from magazine_mesh import clipblock

def solid(points,w,c,mat='Enamel',y=0):
    rings=[]
    for t,k in ((-1,.95),(-.8,1),(.8,1),(1,.95)):
        ring=[]
        for j,(x,z) in enumerate(points):
            a,b=points[j-1];e,d=points[(j+1)%len(points)]
            ring.append(Vector((x*k+.5*(1-k)*(a+e),y+t*w*.5,z*k+.5*(1-k)*(b+d))))
        rings.append(ring)
    face(rings[0],c,mat);face(rings[-1][::-1],c,mat)
    for j,(lo,hi) in enumerate(zip(rings,rings[1:])):
        for i in range(len(points)):
            face([lo[i-1],hi[i-1],hi[i],lo[i]],dye(c,(1.09,.93,.75)[j]),mat)
# Fogline's courier props are sealed, decorative silhouettes. All four use the
# same animation root, grip space and endpoint. The moving foreground item is
# exported once, with the very same origin used by the on-screen inventory.
def stud(x,z,y,r=.26):
    t=math.copysign(1,y)
    pipe((x,y-.08*t,z),(x,y+.065*t,z),r,black,n=14)
    pipe((x,y+.06*t,z),(x,y+.093*t,z),.71*r,'6d7066',n=10)
    pipe((x,y+.092*t,z),(x,y+.102*t,z),.36*r,'272923',n=6)

def body_style(index):
    # These are only surface and silhouette variations of the fictional
    # on-screen device. Narrow highlights come directly from edge faces.
    dark=('262e29','282f30','3b3c33','202729')[index]
    body=('484639','404a47','514b40','333d3f')[index]
    coat=('5e5548','525951','776851','434d4c')[index]
    glint=('95835e','a2a286','c39c66','899b96')[index]
    tip=46.
    # Keep one shoulder contact across the four bodies. The whole authored
    # rear (including the overlapping ends of the webs) swaps as one part.
    rear=len(planes)
    e=-29.2
    chamfer((e,0,4.3),(2.14,4.41,12.06),'1c2120','Rubber',.61)
    chamfer((e+.92,0,4.41),(1.61,4.32,11.59),dark,'Rubber',.4)
    chamfer((e-.97,0,4.21),(.53,4.29,10.99),'171b19','Rubber',.23)
    for i in range(13):
        chamfer((e-1.19,0,-.57+i*.79),(.36,4.24,.27),'282d29','Rubber',.09)
    solid([(e+.63,8.43),(e+1.15,2.98),(e+4.31,4.44),(-10.2,6.22),(-6.67,6.26),
           (-6.56,9.92),(-13.8,10.36),(e+5.74,10.96)],4.32,body,'Rubber')
    solid([(e+.84,-.59),(e+3.5,-.38),(-10.5,4.31),(-7.7,5.66),(-10.38,6.88),(e+8.31,3.33),(e+1.12,1.09)],3.41,dark,'Rubber')
    if index in (2,3):
        solid([(e+2.,.32),(e+6.85,1.32),(-10.1,4.53),(-11.1,6.96),(e+2,5.32)],3.32,coat,'Rubber')
    chamfer((e+9.7,0,10.35),(14.49,4.72,1.48),coat,'Rubber',.52)
    for s in (-1,1):
        solid([(e+1.12,8.94),(e+1.12,1.28),(e+3.86,2.12),(e+6.16,7.33),(e+5.39,9.46)],.33,coat,'Rubber',s*2.08)
        solid([(e+6.62,8.85),(e+5.84,5.74),(e+15.18,7.18),(e+16.56,8.71)],.14,dark,'Rubber',s*2.21)
        for i in range(3):
            chamfer((e+7.54+i*1.27,2.33*s,7.56),(.65,.17,1.32),body,'Rubber',.08)
        stud(e+2.73,4.61,2.27*s,.42)
        stud(e+3.89,8.42,2.27*s,.22)
    if index==0:
        for i in range(2):
            chamfer((e+6.3+3.7*i,0,7.41),(1.34,4.81,7.68),'66533f','Rubber',.4)
    if index==3:
        for s in (-1,1):
            chamfer((e+10.51,s*2.44,8.54),(7.49,.43,1.46),'353f40','Rubber',.16)
            for n in range(2):box((e+7.8+n*.54,s*2.67,8.57),(.27,.079,.78),glint)
    stock_character(index,solid)
    stock=range(rear,len(planes))
    chamfer((-7.7,0,7.99),(5.7,3.94,3.62),dark,cut=.43)
    for i in range(4):
        chamfer((-9.1+i*.84,0,7.99),(.41,4.11,3.98),slate,cut=.12)
    # Continuous lower contour around the gloved hand.
    solid([(-5.53,4.94),(-5.26,2.26),(-4.15,.34),(-4.58,-4.04),(-5.27,-6.62),(-4.23,-8.28),
           (-.26,-8.04),(.2,-6.61),(.79,-2.16),(2.61,2.52),(2.04,4.25)],3.79,dark,'Rubber')
    chamfer((-2.57,0,-7.79),(5.56,4.02,1.01),black,'Rubber',.33)
    for s in (-1,1):
        solid([(-3.61,1.33),(-4.54,-6.73),(-1.03,-6.79),(.56,-.71),(-.48,1.05)],.25,body,'Rubber',s*1.87)
        for j in range(9):
            x=-1.55-.179*j;z=-.92-j*.589
            beam((x-1.25,s*2.02,z),(x+1.08,s*2.02,z+.42),.155,.133,dark,'Rubber')
    beam((.43,0,-1.31),(4.04,0,-1.69),.31,1.01,black)
    beam((4.04,0,-1.69),(5.33,0,1.23),.36,1.07,black)
    # Panelwork, broken top line and recessed brass serial badge.
    solid([(-7.21,8.8),(-6.75,5.09),(-3.7,3.12),(3.25,2.73),(4.49,.82),(11.93,.46),
           (13.42,4.62),(15.05,6.14),(14.43,9.4),(10.3,10.81),(-4.08,10.8)],4.71,body)
    chamfer((2.94,0,9.56),(21.43,4.65,2.81),dark,cut=.58)
    chamfer((8.14,0,.86),(7.96,4.25,.93),dark,cut=.23)
    for s in (-1,1):
        solid([(-6.73,8.91),(-6.2,5.48),(-3.59,3.83),(4.01,3.81),(6.77,5.71),(12.9,6.03),
               (13.,9.22),(8.8,10.12),(-3.9,10.15)],.17,coat,'Enamel',s*2.355)
        if s>0:
            chamfer((4.81,s*2.48,8.26),(10.11,.32,1.95),dark,cut=.25)
            chamfer((5.28,s*2.64,8.34),(7.68,.11,1.33),black,cut=.15)
            box((5.28,s*2.711,8.86),(7.22,.06,.068),edge)
            box((7.47,s*2.73,8.32),(.69,.1,.96),slate)
        chamfer((-3.55,2.47*s,8.15),(4.,.14,1.5),dark,cut=.21)
        for i in range(7):
            box((-5.01+i*.38,s*2.56,8.48),(.18 if i%2 else .28,.05,.26),glint)
        for i,u in enumerate((2.22,1.77,1.39)):box((-3.72,2.56*s,8.13-.25*i),(u,.07,.096),edge)
        for x,z in ((-5.55,6.36),(-2.78,4.72),(.83,6.52),(4.63,5.98),(10.89,4.13),(12.56,7.64)):
            stud(x,z,s*2.45,.275)
    # Longer, narrower forward profile, with separate shade and edge surfaces.
    length=(14.8,18.81,19.24,22.48)[index]
    x0=13.16;x1=x0+length
    chamfer(((x1+x0)/2,0,7.64),(length+1,4.13,5.8),dark,cut=.79)
    chamfer((13.46,0,7.71),(1.62,4.84,6.58),black,cut=.64)
    chamfer((x1-.87,0,7.81),(1.63,4.36,6.04),dark,cut=.53)
    for s in (-1,1):
        solid([(x0+.97,9.65),(x0+.94,6.45),(x0+2.81,4.71),(x1-3.31,4.71),(x1-.7,6.38),
               (x1-.8,9.65),(x1-2.28,10.47),(x0+2.02,10.47)],.65,coat,'Rubber' if index<2 else 'Enamel',s*2.05)
        count=(5,7,7,8)[index]
        for i in range(count):
            x=x0+2.54+i*(length-5.28)/(count-1)
            chamfer((x,s*2.347,8.88),(1.49,.28,.92),black,cut=.135)
            chamfer((x+.13,s*2.474,8.77),(.93,.08,.42),slate,cut=.05)
            if index==2:
                beam((x-.62,s*2.45,5.98),(x+.63,s*2.45,7.85),.33,.19,dark,'Rubber')
            else:
                chamfer((x,s*2.37,6.54),(1.03,.26,.54),dark,cut=.125)
            if index==3:
                chamfer((x,s*2.46,7.66),(1.63,.34,.47),edge,cut=.1)
        stud(x0+1.68,7.37,s*2.386)
        stud(x1-1.16,7.39,s*2.386)
        beam((x0+3.13,s*2.31,5.06),(x1-3.46,s*2.31,5.06),.24,.17,edge,'Rubber')
    chamfer(((x1+10.98)*.5,0,5.25),(length+1.77,3.51,1.22),dark,'Rubber',.31)
    for i in range(10):
        chamfer((14.+1.26*i,0,4.84),(.67,3.77,.52),slate,'Rubber',.14)
    # Upper spine. Avoid a bright rail running across the player's view.
    chamfer(((x1-7.26)*.5,0,10.83),(x1+7.28,2.86,.56),dark,cut=.16)
    for i in range(int((x1+7.21)/1.43)):
        if index==1 or i<14:chamfer((-6.46+1.43*i,0,11.16),(.93,2.94,.39),'333a38',cut=.12)
    # Forward of the receiver each top is its own: worn furniture, sprayed alloy cover, ported shell.
    # All stay under the ribs' 11.36 top, inside the open front post's footing and clear of the guards; the two
    # with paint variants stay under suit_mesh's 11.28 line, so their tops are repainted like the rest.
    mid=(x0+x1)*.5+.25
    if index==0:
        chamfer((mid,0,10.93),(length-1.1,2.62,.82),'6e5e46','Rubber',.3)
        for i in range(3):chamfer((x0+3.2+i*2.9,0,11.31),(1.7,.92,.08),'262721','Rubber',.035)
    if index==2:
        chamfer((mid,0,10.86),(length-.5,3.08,.78),coat,cut=.34)
        box((mid,0,11.25),(length-3.4,.42,.04),dark)
    if index==3:
        chamfer((mid,0,10.86),(length-.5,3.,.78),'2b3335','Rubber',.3)
        for s in (-1,1):chamfer((mid+.4,s*.74,11.235),(length-6.2,.38,.06),'111617','Rubber',.03)
    for a,b,r1,r2,c in [(x1-.44,x1+1.25,1.7,1.62,black),(x1+1.19,41.52,1.09,.85,dark),
                         (x1+2.84,x1+3.32,1.19,1.2,edge),(40.04,41.51,1.21,1.4,slate),
                         (41.45,45.61,1.44,1.39,black),(45.57,tip,1.38,1.24,dark)]:
        pipe((a,0,8),(b,0,8),r1,c,n=24,r2=r2)
    for i in range(3):
        pipe((41.67+i*.49,0,8),(41.91+i*.49,0,8),1.46,slate,n=24)
    for i in range(8):
        a=i*pi/4
        u=Y*cos(a)+Z*sin(a)
        v=-Y*sin(a)+Z*cos(a)
        obox(44.58*X+1.385*u+8*Z,1.46*X,.09*u,.284*v,'131716')
    if index==0:
        for i in range(2):
            chamfer((17.45+5.5*i,0,7.51),(1.42,5.19,6.61),'7c6a50','Rubber',.42)
        # A clamp and tower carry the open front post, which starts at 10.75, down to the barrel.
        pipe((30.3,0,8),(31.7,0,8),1.34,'2b2f2c',n=16)
        chamfer((31.,0,9.85),(1.46,1.7,2.3),'34372f',cut=.3)
    skin_panels(index,solid,x0,x1)
    assert abs(max(v.x for ps,*_ in planes for v in ps)-tip)<.001
    return stock

from field_optics import styles, draw_fitted
from field_variants import model_character,stock_character

# ---- Close finish of the four primaries. M_Enamel and M_Rubber multiply the vertex colour by the Coat and Seal
# masks laid out for buildings: enamel at 158 cm a tile, and every face that is not wall-like starts its UV at the
# texture's corner, so all parts sample one patch and near the eye each read as one flat colour. Here: UVs
# projected along the rifle at a scale of its own (stipple and brushing stay at about a pixel), crevice shade,
# worn narrow edges and area-weighted corner normals. Vertices, faces, material slots, the Albedo and Surface
# layers, units and FBX flags are those of field_mesh.export.
from mathutils.bvhtree import BVHTree
from mathutils import noise
FINISH=(dict(tile=(46.,90.),wear=.62,bare='8b897e',shade=.36,mottle=.07),   # FieldLoan: old enamel on steel
        dict(tile=(34.,55.),wear=.28,bare='7b857d',shade=.3,mottle=.05),     # LineLink: moulded matte polymer
        dict(tile=(30.,70.),wear=.45,bare='8b8a82',shade=.32,mottle=.04),  # HillShade: sprayed coat on alloy
        dict(tile=(38.,80.),wear=.36,bare='6d7879',shade=.34,mottle=.03))  # TideStone: hard dark shell
RAYS=[(cos(i*2.39996)*sqrt(1-z*z),sin(i*2.39996)*sqrt(1-z*z),z) for i,z in ((i,1-(i+.5)/9*.9) for i in range(9))]
def finish(name,index,stock):
    f=FINISH[index];vs=[];ps=[];seen={};bare=linear(f['bare']);done=[];before=after=0.
    for pts,*_ in planes:ps.append(tuple(range(len(vs),len(vs)+len(pts))));vs.extend(pts)
    tree=BVHTree.FromPolygons(vs,ps)
    def hidden(q,n):
        key=(round(q.x,2),round(q.y,2),round(q.z,2),round(n.x,1),round(n.y,1),round(n.z,1))
        if key not in seen:
            t=n.cross(X if abs(n.x)<.9 else Y).normalized();u=n.cross(t);o=q+n*.03;hit=0.
            for a,b,c in RAYS:
                r=tree.ray_cast(o,t*a+u*b+n*c,2.4)
                if r[3] is not None:hit+=1-r[3]/2.4
            seen[key]=min(1.,hit/len(RAYS)*1.15)
        return seen[key]
    for k,(pts,cols,mat,uv) in enumerate(planes):
        if mat not in ('Enamel','Rubber') or isinstance(uv,(list,tuple)):continue
        p=pts[0];ax=pts[1]-p;bx=pts[-1]-p
        if ax.cross(bx).length<.00001:continue
        ax.normalize();bx=(bx-ax*ax.dot(bx)).normalized()
        if mat=='Enamel' and (abs(ax.z)>.95 or abs(bx.z)>.95):
            # field_mesh.export shades wall-like enamel by height; explicit UVs skip that, so it is kept here.
            cols=[dye(c,.62+.38*min(1.,max(0.,q.z/39.))) for c,q in zip(cols,pts)]
        n=Vector()
        for i in range(len(pts)):n+=pts[i-1].cross(pts[i])
        area=n.length*.5;n.normalize()
        tile=f['tile'][mat=='Rubber'];du,dv=.29*index+.5*(mat=='Rubber'),.53*index
        axis=max(range(3),key=lambda i:abs(n[i]))
        uvs=[((q.z if axis==1 else q.y)/tile+du,(q.z if axis==0 else q.x)/tile+dv) for q in pts]
        width=area/max((pts[i-1]-pts[i]).length for i in range(len(pts)))
        narrow=max(0.,min(1.,(.75-width)/.55));big=min(1.,1.4/sqrt(max(area,1e-6)))
        occ=[hidden(q,n) for q in pts];mean=sum(occ)/len(occ);out=[]
        for c,q,o in zip(cols,pts,occ):
            o=o*big+mean*(1-big)
            w=f['wear']*narrow*(1-o)**2*max(0.,min(1.,.55+.9*noise.noise(q*1.1+Vector((index*7.,0,0)))))
            if mat=='Enamel':goal=bare
            else:
                l=.3*c[0]+.59*c[1]+.11*c[2];goal=tuple(.65*ch+.85*l for ch in c)
            m=(1+f['mottle']*noise.noise(q*.19+Vector((0,index*5.,0))))*(1-f['shade']*o)
            out.append(tuple(min(1.,max(.0004,(ch+(g-ch)*w)*m)) for ch,g in zip(c,goal)))
        planes[k]=(pts,out,mat,uvs);done.append((k,cols))
        before+=area*sum(.25*c[0]+.6*c[1]+.15*c[2] for c in cols)/len(cols)
        after+=area*sum(.25*c[0]+.6*c[1]+.15*c[2] for c in out)/len(out)
    # Crevices darken, so open faces are lifted back to the area-weighted mean they had.
    gain=min(1.2,max(1.,before/max(after,1e-9)))
    # suit_mesh repaints a corner only when its luminance is over .042; every corner keeps its side of that line,
    # with room for 8-bit vertex colour.
    lum=lambda c:.25*c[0]+.6*c[1]+.15*c[2]
    for k,base in done:
        pts,cols,mat,uvs=planes[k];out=[]
        for c,b in zip(cols,base):
            c=tuple(ch*gain for ch in c);l=lum(c);goal=min(l,.041) if lum(b)<=.042 else max(l,.043)
            out.append(tuple(min(1.,ch*goal/max(l,1e-9)) for ch in c))
        planes[k]=(pts,out,mat,uvs)
    # Preserve the finish above. The separate slot is only for mounting.
    for k in stock:
        pts,cols,_,uvs=planes[k]
        planes[k]=(pts,cols,'FactoryStock',uvs)
    assert all(min(v.x for v in pts)>=-10.56 for pts,_,mat,_ in planes if mat!='FactoryStock'),name
    export(name)
    me=sc.objects[name].data;count=len(me.polygons)
    me.polygons.foreach_set('use_smooth',np.ones(count,bool))
    pn=np.empty(count*3,'f4');me.polygons.foreach_get('normal',pn);pn=pn.reshape(-1,3)
    pa=np.empty(count,'f4');me.polygons.foreach_get('area',pa)
    total=np.empty(count,'i4');me.polygons.foreach_get('loop_total',total)
    owner=np.repeat(np.arange(count),total)
    vi=np.empty(len(me.loops),'i4');me.loops.foreach_get('vertex_index',vi)
    co=np.empty(len(me.vertices)*3,'f4');me.vertices.foreach_get('co',co)
    _,group=np.unique(np.round(co.reshape(-1,3)[vi],3),axis=0,return_inverse=True)
    soft=pn[owner].copy();members={}
    for loop,g in enumerate(group.ravel()):members.setdefault(g,[]).append(loop)
    # Each corner averages the faces it touches within 60 degrees, by area: wide faces stay flat, bevels round.
    for loops in members.values():
        if len(loops)<2:continue
        face=owner[loops];nn=pn[face];wa=pa[face][:,None]*nn
        for j,loop in enumerate(loops):
            keep=nn@nn[j]>.5
            s=wa[keep].sum(0);soft[loop]=s/max(np.linalg.norm(s),1e-9)
    me.normals_split_custom_set([tuple(v) for v in soft]);me.update()
    for o in sc.objects:o.select_set(False)
    sc.objects[name].select_set(True);bpy.context.view_layer.objects.active=sc.objects[name]
    assert 'FINISHED' in bpy.ops.export_scene.fbx(filepath=str(dst/(name+'.fbx')),check_existing=False,
        use_selection=True,object_types={'MESH'},use_mesh_modifiers=False,
        bake_anim=False,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE',use_tspace=False,colors_type='SRGB',axis_forward='-Y',axis_up='Z')
    print('FORM16 FINISH',name,len(me.vertices),count,[i.name for i in me.materials],'lift %.3f'%gain,flush=True)
from field_craft import fitting,skin_panels
if __name__ == "__main__":
    for suffix,draw in styles:
        draw_fitted(draw)
        if not suffix:
            # Loose iron pair on the work mat. Use the same parts and finish,
            # but set them side by side, bottoms level. The mounted versions
            # below and in the bridge source still use the rig's two sockets.
            front=[p for p,*_ in planes if p[0].x>12.]
            rear=[p for p,*_ in planes if p[0].x<=12.]
            for group,x,y in ((rear,-6.1,2.03),(front,31.,-2.03)):
                floor=min(v.z for tri in group for v in tri)
                for tri in group:
                    for v in tri:
                        v.x-=x+y*.16
                        v.y+=y
                        v.z-=floor
            assert min(p.y for tri in rear for p in tri) > max(p.y for tri in front for p in tri)
        fitting('SM_Visor'+(suffix or 'Open'))
    for index,label in enumerate(('FieldLoan','LineLink','HillShade','TideStone')):
        for suffix,draw in (styles if index else styles[:1]):
            stock=body_style(index)
            model_character(index,solid)
            draw_fitted(draw)
            finish('SM_'+label+suffix,index,stock)
    clipblock(1)
    fitting('SM_Magazine')
    chamfer((0,0,3.18),(8.91,13.5,6.36),palm,'Rubber',.36)
    chamfer((0,0,5.54),(9.24,13.81,1.98),tan,'Rubber',.32)
    box((0,-2.25,3.21),(9.36,3.98,6.55),paper,'Rubber')
    for i in (-1,1):
        box((0,-2.25+1.88*i,3.22),(9.49,.25,6.61),charcoal)
        box((0,1.62+1.39*i,6.55),(8.02,1.31,.08),black)
    for j in range(8):box((-4.73,-3.41+j*.3,3.48),(.1,.17,.7+.33*(j%2)),olive)
    export('SM_AmmoCarton')
    # Personal vaults share the wearable source.
    def filled(w,d,h,c):
        last=[]
        for z,r in ((0,.69),(.056,.91),(.22,1.),(.63,1.01),(.84,.97),(.94,.82),(1,.5)):
            def soft(t):return math.copysign(abs(t)**.59,t)
            row=[Vector((d*r*soft(cos(t))+.104*sin(6*t+z),w*r*soft(sin(t)),h*z+.073*cos(8*t))) for t in (j*pi/18 for j in range(36))]
            if not last:face(row[::-1],charcoal,'Rubber')
            else:
                for j in range(36):face([last[j-1],last[j],row[j],row[j-1]],dye(c,rng.uniform(.88,1.04)),'Rubber')
            last=row
        face(row,c,'Rubber')
    filled(6.6,3.84,16.51,'667166')
    for z,r,h,c in ((16.,2.88,1.91,charcoal),(17.7,3.04,2.71,slate),(20.36,2.51,.34,palm)):
        pipe((0,0,z),(0,0,z+h),r,c,'Rubber',24)
    for i in range(24):
        t=i*pi/12;box((3*cos(t),3*sin(t),19.07),(.34,.37,2.08),edge,'Rubber',math.degrees(t))
    for z in (3.7,12.06):chamfer((0,0,z),(7.94,13.58,1.57),olive,'Rubber',.68)
    export('SM_WaterBag')
    filled(7.67,3.46,11.44,'827e60')
    for y in (-5.41,5.41):
        chamfer((0,y,5.58),(7.41,2.48,11.69),olive,'Rubber',.89)
        chamfer((-3.74,y,6.39),(.76,2.84,2.91),charcoal,'Rubber',.36)
    chamfer((-3.46,0,5.92),(.61,7.41,7.26),'37473b','Rubber',.52)
    for w,h in ((5.66,1.91),(1.92,5.66)):box((-3.82,0,5.97),(.17,w,h),paper)
    export('SM_AidRoll')
    assert len(files)==17
    for j,name in enumerate(files):
        sc.objects[name].location=(0,(j-2)*-38,0)
    (dst/'patrol_items.json').write_text(json.dumps({'meshes':files},indent=2)+'\n',encoding='utf-8')
    bpy.ops.wm.save_as_mainfile(filepath=str(dst/'LineLink.blend'),compress=True)
    print('PATROL_ITEMS_OK',len(files))
