"""Separate diagonal sling, shoulder runners and detachable utility rucksack."""
from tailor import *
from pockets import window
def fittings():
    graph=bpy.context.evaluated_depsgraph_get()
    bpy.context.view_layer.update()
    support=[BVHTree.FromObject(ob,graph)for ob in list(bpy.context.scene.objects) if
        ob.type=='MESH' and ob.get('mount')=='coat' and
        (ob.get('label') in ('mantle-tuck','base-knit','mantle-shell','mantle-stand','mantle-rim') or 'Left chest' in ob.name)]
    def forward(x,h,base):
        origin=Vector((x*.001,-.42,(h-EYE)*.001))
        depths=[t.ray_cast(origin,Vector((0,1,0)),.48)[3]for t in support]
        return max([base]+[420-1000*d for d in depths if d is not None])
    rear=[BVHTree.FromObject(ob,graph)for ob in bpy.context.scene.objects if
          ob.type=='MESH' and ob.get('label') in ('mantle-shell','base-knit','sleeve-mantle')]
    def rear_surface(x,h):
        origin=Vector((x*.001,.32,(h-EYE)*.001))
        hits=[t.ray_cast(origin,Vector((0,-1,0)),.315)[3] for t in rear]
        return min((1000*d-320 for d in hits if d is not None),default=None)
    def buckle(name,ctr,side,up,w,h,slot,s,tag,fill=True):
        u=Vector(side).normalized()
        normal=u.cross(Vector(up)).normalized()
        if normal.z<0:normal.negate()
        v=normal.cross(u).normalized()
        def pos(x,y):return tuple(Vector(ctr)+u*x+v*y+normal*2.4)
        stitch_loop(name+' · frame',pos,(w,h),2.66,'alloy',WEB,slot,s,tag,5.65)
        if fill:
            stud(name+' · slide',pos(0,0),u,v,w-2.7,h-2,2.25,'leather',WEB,slot,s,tag,.34,n=16)
        if fill and h>13:
            for offset in [-.66,.66]:
                path(name+' · gate',[pos(x,offset*h) for x in (-w,-.64*w,.64*w,w)],2.0,'gunmetal',WEB,slot,s,tag,n=6,reduce=(1,2))
            stud(name+' · fastener',pos(0,0),u,v,w-2.3,h*.391,3.14,'gunmetal',WEB,slot,s,tag,.34,n=18)
        path(name+' · hinge',[pos(x,0) for x in (-w,-.6*w,0,.6*w,w)],2.9,'gunmetal',WEB,slot,s,tag,n=8,reduce=(1,2))
    # Each lateral runner rolls over the shoulder into the upper pack seam.
    for s in (-1,1):
        controls=[(124*s,1156,21),(126*s,1201,54),(124*s,1255,77),(121*s,1308,89),
            (122*s,1351,89),(119*s,1392,88),(125*s,1426,76),(125*s,1443,43),
            (124*s,1451,1),(119*s,1439,-50),(108*s,1413,-83),(97*s,1369,-102),
            (77*s,1326,-119),(74*s,1305,-127)]
        guide=[]
        for j,(x,y,d) in enumerate(trail(controls,43)):
            if j<=20:
                clearance=max(forward(x+b,y,-100)-d for b in (-13,0,13))
                d+=max(0,clearance+5.2)
            guide.append((x,y,d,21+10.6*step(0,15,j)))
        def norm(t,p):return (.45*s*step(.54,.06,t),.10+step(1280,1454,p[1]),cos(t*pi))
        lbl=rot(s)
        strap(lbl+' · shoulder strap',guide,34,4.67,norm,'strap',WEB,'harness',s,'ruck-strap',edge='grey')
        inner=[(*p[:3],p[3]-5.7)for p in guide]
        strap(lbl+' · shoulder binding',inner,28,5.35,norm,'tape',WEB,'harness',s,'ruck-binding')
        # Shoulder pad under the webbing. The centre conforms to the seam
        # and the ends thin before they meet the sliding keeper and pack.
        pad=[]
        for j in range(18,36):
            t=(j-18)/17
            pt=guide[j]
            seat=Vector(pt[:3])-Vector(norm(j/43,pt)).normalized()*(6.6+2.1*sin(pi*t))
            pad.append((*seat,23+13*sin(pi*t)**.62))
        strap(lbl+' · harness pad',pad,35,4.65,lambda t,p:norm((18+17*t)/43,p),'leather',WEB,'harness',s,'ruck-pad',edge='welt')
        pt=Vector(guide[13][:3])
        v=Vector(guide[14][:3])-Vector(guide[12][:3])
        buckle(lbl+' · shoulder keeper',pt+Vector((3*s,0,6)),(1,0,-.44*s),v,18,9,'harness',s,'ruck-slide',False)
        base=[(125*s,1163,40),(130*s,1165,2),(134*s,1168,-36),(118*s,1174,-89),(102*s,1180,-130)]
        strap(lbl+' · hip strap',trail(base,16),22,3,(s,0,-.12),'strap',WEB,'pack',s,'ruck-hip')
    # Body x / height positions are controlled. Its depth follows the actual shell.
    controls=[(-140,1166,11),(-133,1185,58),(-108,1207,91),(-81,1234,102),(-55,1264,127),
        (-24,1295,147),(8,1325,147),(40,1352,139),(74,1378,124),(103,1405,118),
        (120,1427,103),(129,1442,74),(131,1456,44),(129,1460,3),(117,1448,-50),(94,1423,-97),
        (60,1377,-110),(25,1344,-109),(-11,1312,-109),(-51,1278,-106),(-86,1242,-91),
        (-109,1213,-75),(-131,1188,-48),(-137,1172,-20),(-140,1166,11)]
    track=trail(controls,72)
    def normal(t,p):
        return Vector((-.86*step(.143,0,t)-.88*step(.82,.97,t)+.24*bell(t-.33,.115),
              .16+step(1365,1460,p[1]),cos(pi*(t-.176)/.55))).normalized()
    for j,(x,y,d) in enumerate(track):
        if 4<=j<=30:
            lift=max(forward(x+dx,y-.87*dx,d-7)for dx in (-10,0,10))
            track[j]=(x,y,max(lift+6.8,d))
        if d<-26 and y>1326:
            # Match the back as the band passes the shoulder. Leave a little
            # space for the web thickness, its welt and game pose changes.
            depths=[rear_surface(x+q,y-.79*q) for q in (-11,0,11)]
            skin=min((z for z in depths if z is not None),default=d+7)
            gap=step(-26,-62,d)*step(1326,1396,y)
            track[j]=(x,y,d+gap*max(-4,min(17,skin-7.7-d)))
    smooth=[blend(track[j],blend(track[j-1],track[(j+1)%len(track)],.5),.36) if 1<j<33 else p for j,p in enumerate(track)]
    strap('Diagonal · web',smooth,32.5,4.16,normal,'strap',WEB,'sling',0,'mantle-radio',edge='grey',reduce=(2,2))
    guide=[]
    for j,pt in enumerate(smooth):
        guide.append(tuple(Vector(pt)+normal(j/72,pt)*2.8))
    strap('Diagonal · weave',guide,27.5,1.95,normal,'tape',WEB,'sling',0,'mantle-weave',reduce=(2,2))
    for i,(j,h) in enumerate([(8,12),(13,7.5),(19,19.5),(25,8)]):
        centre=Vector(smooth[j])
        v=(Vector(smooth[j+1])-Vector(smooth[j-1])).normalized()
        n=normal(j/72,centre)
        u=v.cross(n)
        buckle('Diagonal · adjuster '+str(i),centre+n*6.3,u,v,17.67,h,'sling',0,'mantle-slide',i in (0,2))
def backpack():
    # Storm-blue duck, rounded vertical edges and protruding external bellows.
    def at(a,h,w,d,offset):
        x=powz(sin(a),.425);z=powz(cos(a),.44)
        r=1.43*sin(a*5+h*.014)+1.17*cos(a*7-h*.038)
        zc=offset+z*(d+r)-.009*(h-1188)
        return (x*(w+r),h,zc+3.6*bell(x,.58))
    frames=[(1095,78,40,-158),(1096,91,48,-158),(1098,98,55,-158),(1107,102,58,-158),
            (1118,104,58,-158),(1140,104,58,-158),(1173,105,58,-158),(1218,105,58,-159),
            (1260,104,56,-158),(1281,104,55,-158),(1303,102,55,-157),(1320,100,52,-157),
            (1331,94,47,-157),(1337,83,40,-157),(1338,70,29,-157)]
    loops=[[at(a,*r)for a in angles(40)]for r in frames]
    loops.insert(0,[(x*.05,1095,-158+(z+158)*.05)for x,h,z in loops[0]])
    loops.append([(x*.05,1339,-157+(z+157)*.05)for x,h,z in loops[-1]])
    panel('Rucksack · body',loops,'pack',PACK,'pack',0,'ruck-body',wrap=True,reduce=(1,2))
    def pocket(x,h,z):
        return (x,1170+h,-215.3-z+12.2*step(16,0,z)+3.8*(x/91)**4-.91*cos(x*.064))
    window('Rucksack · cargo',pocket,179,117,27,'pack',PACK,'pack',0,'ruck-cargo',soft=.27,reverse=True)
    def flap(x,h,z):
        return (x,1295+h+6*abs(x/103)**4,-212.6-z+11.42*step(8.5,0,z)+1.52*sin(.036*x+h*.062)+5*abs(x/105)**3+26*step(21,50,h))
    window('Rucksack · lid',flap,202,87,11.5,'storm',PACK,'pack',0,'ruck-lid',soft=.47,reverse=True)
    path('Rucksack · pocket welt',trail([(-89,1124,-238),(-89,1173,-238),(-87,1206,-239),(-74,1221,-240),(-48,1226,-240),(0,1226,-240),(48,1226,-240),(74,1221,-240),(87,1206,-239),(89,1173,-238),(89,1124,-238)],42),2.6,'packseam',PACK,'pack',0,'ruck-zip',n=6)
    for s in [1,-1]:
        label=rot(s)
        def side(x,h,z):
            return (s*(103+z-6*step(12,0,z)-2*(x/30)**2),1174+h,-158+x)
        window(label+' · side',side,71,120,17,'packseam',PACK,'pack',s,'ruck-side',soft=.31,reverse=s>0)
        strap(label+' · compression',[(s*x,1180,d)for x,d in [(95,-99),(115,-114),(126,-128),(126,-160),(126,-190),(116,-206),(99,-224),(69,-245)]],21,3,
              (s,0,-.36),'tape',PACK,'pack',s,'ruck-cinch',edge='grey')
    fix=[(0,1115,-244),(0,1154,-247),(0,1202,-247),(0,1222,-248),(0,1250,-237),(0,1269,-231),(0,1297,-228)]
    strap('Rucksack · main buckle strap',trail(fix,23),26,3,(0,0,-1),'tape',PACK,'pack',0,'ruck-braid',edge='grey')
    for h,d in [(1259,-239),(1224,-251)]:
        stitch_loop('Rucksack · anchor',lambda x,y:(x,y+h,d),[15.5,10],2.52,'alloy',PACK,'pack',0,'ruck-buckle',5.)
    stud('Rucksack · lock',(0,1242,-246),(1,0,0),(0,1,.3),15,21,6.25,'gunmetal',PACK,'pack',0,'ruck-lock',.44)
    stud('Rucksack · slider',(0,1240,-252),(1,0,0),(0,1,.3),12,9,2.7,'black',PACK,'pack',0,'ruck-lock',.33)
    strap('Rucksack · carry handle',trail([(-38,1328,-134),(-32,1350,-143),(0,1351,-157),(30,1350,-143),(38,1328,-134)],22),21,3.3,
          (0,.7,-.71),'packseam',PACK,'pack',0,'ruck-lift',edge='grey')
    stitch_loop('Rucksack · zip slider',lambda x,y:(-84+x,1209+y,-243),[4.2,9.1],1.4,'alloy',PACK,'pack',0,'ruck-runner',2.6)
    strap('Rucksack · zip pull',[(-83,1206,-243),(-81,1190,-249),(-85,1167,-247)],6.8,1.9,(0,0,-1),'orange',PACK,'pack',0,'ruck-grip',reduce=(1,2))
    # The flap sheds water past the weld. Side compression straps thread back
    # through paired webbing keepers sewn to the front bellows.
    for s in (-1,1):
        side_name=rot(s)
        edge=[flap(s*u,-36.5+4*(u/88)**2,13.0) for u in interval(9,88,22)]
        path(side_name+' · lid piping',edge,1.6,'packseam',PACK,'pack',s,'ruck-welt',n=6)
        for edge_y in (1146,1180):
            loops=[(s*u,edge_y+1.32*sin(.078*u),-245.4+4.1*step(66,85,u)-1.2*sin(.21*u)) for u in interval(21,82,16)]
            strap(side_name+' · webbing loop',loops,15.5,1.45,(0,0,-1),'strap',PACK,'pack',s,'ruck-compression',edge='grey')
            for a in (25,53,77):
                z=-247.1+4.1*step(66,85,a)-1.2*sin(.21*a)
                path(side_name+' · bar tack',[(s*(a+t*.36),edge_y+t*3.41+1.32*sin(.078*a),z)for t in [-2,-1,0,1,2]],.69,'packseam',PACK,'pack',s,'ruck-binding',n=4)
        # The base reinforcement returns onto the side at the rounded corner.
        path(side_name+' · floor welt',[(s*x,1110,d) for x,d in [(32,-218),(63,-215),(83,-215),(95,-209),(102,-193),(103,-169),(103,-147)]],1.65,'packseam',PACK,'pack',s,'ruck-welt')
    for ob in list(bpy.context.scene.objects):
        if ob.type!='MESH' or ob.get('mount')!='pack':continue
        for v in ob.data.vertices:
            v.co.y+=(.011+.003*step(-.39,-.47,v.co.z))*step(.06,.12,v.co.y)
        ob.data.update()
