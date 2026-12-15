"""Rest-pose compression and wear. Keep painted crests on the sewn panels."""
from tailor import *

def sew_tones():
    # Find crests along the warp at both crease and drape scales. Using edge
    # lengths avoids painting panel spacing changes as false compression.
    cloth={}
    for ob in list(bpy.context.scene.objects):
        tag=ob.get('label')
        if tag not in ('field-trousers','sleeve-mantle','mantle-tuck','base-knit'):continue
        mat=ob.active_material
        if mat.name not in cloth:
            grad=mat.copy()
            grad.name=mat.name+' · folded'
            cloth[mat.name]=grad
        ob.active_material=cloth[mat.name]
        points=np.array([tuple(world(mm(v.co))) for v in ob.data.vertices])
        work=np.zeros(len(points));seen=np.zeros(len(points))
        def dot3(a,b):return np.sum(a*b,axis=-1)
        def norm(a):return a/np.maximum(1.e-7,np.linalg.norm(a,axis=-1,keepdims=True))
        for sheet in json.loads(ob['regions']) if 'regions' in ob else [ob]:
            idx=np.array(sheet.get('ids',np.arange(len(points)))).reshape(-1,sheet['width'])
            grid=points[idx]
            # Measure variation radially from the limb, perpendicular to the
            # local warp. This is invariant to world-space shoulder slope.
            center=np.mean(grid,axis=1,keepdims=True)
            if tag=='mantle-tuck':center[:,:,0]=0.
            along=norm(np.gradient(center,axis=0))
            radial=grid-center
            radial=norm(radial-dot3(radial,along)[:,:,None]*along)
            def crease(k):
                prev=grid[:-2*k]-grid[k:-k]
                nxt=grid[2*k:]-grid[k:-k]
                d=dot3(norm(prev)+norm(nxt),radial[k:-k])
                q=np.zeros(grid.shape[:2]);q[k:-k]=-d
                return q
            pressure=crease(1)*.32+crease(2)*.42+crease(3)*.26
            if tag=='field-trousers':
                y=grid[:,:,1]
                envelope=np.interp(y,[0,188,236,480,549,660,787,908,1000,1040],[0,0,.99,.92,.57,.82,.64,1,.91,0])
                # The long inner leg joins the curved saddle across four rings.
                # Guard against marking the junction as an extra fold.
                if sheet['label']=='hose-thigh':
                    envelope[:4,24:]*=.24
                pressure*=envelope*1.65
            elif tag=='sleeve-mantle':
                pressure*=np.interp(np.arange(len(idx)),[0,8,14,26,30,37],[0,0,.48,1.13,.77,0])[:,None]
            else:
                pressure*=np.interp(grid[:,:,1],[1110,1155,1227,1332,1410,1428],[0,.31,.69,.72,.19,0])
            np.add.at(work,idx,pressure)
            np.add.at(seen,idx,1)
        # The valley is narrow, the illuminated return broader. Values are
        # in linear colour, retained as Pigment in both web and glTF exports.
        curve=np.tanh(1.65*work/np.maximum(1,seen))
        tone=1+np.maximum(curve,0)*.53+np.minimum(curve,0)*.71
        # Contact colour is carried by the cloth, so it moves with the garment.
        x,y,d=points.T
        def soft(q,r):return np.exp(-(q/r)**2)
        if tag in ('mantle-tuck','base-knit'):
            panel=np.clip((d-12)/63,0,1)
            load=soft(y-1313-.91*x,34)*panel
            if tag=='mantle-tuck':
                load+=soft(abs(x)-101,21)*np.clip((y-1184)/81,0,1)*panel
                load+=soft(y-1260,64)*soft(x-81,38)*panel*.67
                load+=soft(d+102,48)*soft(x,108)*np.clip((1332-y)/14,0,1)
            else:
                load+=.89*soft(y-1412,24)+.58*soft(abs(x)-45,18)
            tone*=1-.31*np.minimum(load,1.24)
        elif tag=='sleeve-mantle':
            tone*=1-.24*soft(y-1157,27)-.14*soft(y-1263,54)*np.clip((abs(x)-176)/32,0,1)
        elif tag=='field-trousers':
            tone*=1-.22*soft(y-1015,45)-.29*soft(y-192,26)
        hue=np.array(mat.diffuse_color[:3])
        dye_mesh(ob,tone[:,None]*hue[None,:])
