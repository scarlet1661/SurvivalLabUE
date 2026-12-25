"""O08. Dimensions in cm, Blender +Y is the left door seen from inside."""
import numpy as np

AXLE = (-309., 117.)
HINGES = (36., 130., 224.)


def square_up(name, xyz):
    p = xyz.copy()
    if name == 'Shell':
        # Bring both rails within the collision hull. Keep the ridges, sills
        # and depth of the plywood floor rather than crushing the end caps.
        p[:, 0] = (p[:, 0]+1.50)*(606./611.)
        y = p[:, 1]
        y *= 122./np.where(y>0, y.max(), -y.min())
        return p
    side = 1 if name == 'Left' else -1
    across = p[:, 1]*side
    # The raw mesh includes a strip of the jamb welded to each door. Re-seat
    # it behind the three bearing straps. The infill remains offset from the
    # axis, so neither hand crosses the jamb or its neighbour when closing.
    p[:, 1] = side*np.interp(across, [across.min(), 0, 8, 108, across.max()],
                             [2.08, 3.10, 8, 107, 116.52])
    x = p[:, 0]
    p[:, 0] = np.interp(x, [x.min(), -1, 1, x.max()], [-3.92, -1.14, 1.12, 3.83])
    # Keep the original skin behind the straight gasket, including on the
    # inside face when closed. Slanted scan triangles must not cut through it.
    edge = abs(p[:, 1])
    p[:, 0] *= np.interp(edge, [0, 16., 20., 111., 115., 117.], [.82, .82, 1., 1., .85, .85])
    z = p[:, 2]
    p[:, 2] = np.interp(z, [z.min(), 16., 236., z.max()], [7., 16., 236., 252.])
    return p


def hardware(part):
    # Samples from the original 4K painted plate, rubbed edges, oxidised
    # fasteners and dark contact strip. Separate corner UVs retain hard edges.
    steel, rim, bolt, dark = (45,38), (47,41), (2,25), (39,1)
    points, triangles, texels, normals = [], [], [], []

    def surface(q, patch):
        q = np.array(q, float)
        n = np.cross(q[1]-q[0], q[-1]-q[0])
        n /= np.linalg.norm(n)
        row,col = patch[:2]
        uv = np.array([(0.,0.),(1.,0.),(1.,1.),(0.,1.)][:len(q)])
        if len(q) == 3:
            uv[-1] = (.5, 1.)
        offset = len(points)
        if len(patch)==4:
            # A continuous 4K atlas strip, with four pixels of border at both ends.
            w,h=patch[2:]
            if np.linalg.norm(q[1]-q[0])<np.linalg.norm(q[2]-q[1]):
                uv=np.roll(uv,1,axis=0)
            texels.extend((uv*[w-8,h-8]+[col+4,4096.-row-h+4])/4096.)
        else:
            texels.extend((uv*.76+[col+.12, 63.-row+.12])/64.)
        points.extend(q)
        normals.extend([n]*len(q))
        for i in range(1, len(q)-1):
            triangles.append((offset, offset+i, offset+i+1))

    def plate(center, size, finish):
        x,y,z = np.asarray(size)/2
        corners = np.array([[-x,-y,-z],[x,-y,-z],[x,y,-z],[-x,y,-z],
                            [-x,-y,z],[x,-y,z],[x,y,z],[-x,y,z]]) + center
        for order in [[0,3,2,1],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]]:
            surface(corners[order], finish)

    def turned(center, radius, length, finish, bore=0., axis=2, count=18):
        half=length/2
        b=min(.09, half/4, radius/6)
        cross=[(radius-b,-half),(radius,-half+b),(radius,half-b),(radius-b,half)]
        if bore:
            cross.extend([(bore,half),(bore,-half),cross[0]])
        def at(i,r,t):
            a=2.*np.pi*i/count
            return center+np.roll([r*np.cos(a),r*np.sin(a),t],axis-2)
        for i in range(count):
            for j,(a,c) in enumerate(zip(cross,cross[1:])):
                surface([at(i,*a),at(i+1,*a),at(i+1,*c),at(i,*c)],rim if j==0 or j==2 else finish)
            if not bore:
                surface([at(i+1,*cross[0]),at(i,*cross[0]),at(0,0,-half)],finish)
                surface([at(i,*cross[-1]),at(i+1,*cross[-1]),at(0,0,half)],finish)

    def result():
        return np.array(points),np.array(normals),np.array(texels),np.array(triangles)

    # A rod has its own local Z axis. The brackets are attached to the door,
    # never to the rotating shaft. Each is instanced twice per door.
    if part == 'Rod':
        turned((0,0,129.5),1.5,237.,steel)
        for z in (12.,247.):
            turned((0,0,z),1.94,3.6,bolt,count=12)
            plate((0,1.94,z),(2.1,2.48,2.56),rim)
        turned((0,0,119.),2.04,4.5,rim)
        plate((1.54,4.6,119.),(1.83,10.1,2.94),steel)
        turned((2.23,2.46,119.),.88,1.32,bolt,axis=0,count=8)
        turned((1.6,14.3,119.),1.18,13.,dark,axis=1,count=12)
        turned((1.6,20.8,119.),1.3,.87,rim,axis=1,count=12)
        return result()
    if part == 'Guide':
        for z in (23.,93.,166.,236.):
            plate((-4.61,0,z),(3.48,11.,6.),steel)
            plate((-2.68,0,z),(1.83,5.8,4.58),rim)
            turned((0,0,z),2.21,5.4,steel,1.68)
            for end in (-4.,4.):
                turned((-2.56,end,z),.68,.9,bolt,axis=0,count=6)
        return result()

    for side in ([1,-1] if part=='Shell' else [1 if part=='Left' else -1]):
        if part == 'Shell':
            # The original scan runs the texture of the knuckle onto the
            # edge of the jamb. Back the cut with a continuous gasket and stop.
            x,y=AXLE[0],AXLE[1]*side
            plate((x+6.12,side*114.18,130.),(1.82,14.38,236.2),dark)
            plate((x+5.12,side*108.12,130.),(.27,1.72,236.8),steel)
            plate((x+5.14,side*120.13,130.),(.34,1.86,236.8),steel)
        else:
            # Close the cut edge with a U-channel over the remaining UV seam.
            plate((0,side*3.13,129.65),(7.28,2.06,235.1),dark)
            for face in (-1,1):
                plate((face*3.66,side*4.14,129.65),(.40,3.88,235.1),steel)
            # A folded return closes the ragged rear seam of the original door
            # which is visible when shut. The bolt strip on the other side bears
            # on a continuous backing too, rather than hovering over the infill.
            plate((2.93,side*8.53,129.63),(1.38,9.6,239.5),rim)
            plate((3.35,side*13.09,129.63),(.86,1.20,239.5),steel)
            plate((-2.90,side*8.63,129.63),(1.19,9.62,239.5),steel)
            plate((0,side*116.12,129.65),(7.6,.80,236.6),dark)
        for z in HINGES:
            if part == 'Shell':
                x,y=AXLE[0],AXLE[1]*side
                # Back plate and two fixed knuckles. The central sleeve
                # belongs to the moving leaf and runs on the captive pin.
                plate((x+7.46,y,z),(4.77,8.1,15.1),steel)
                turned((x,y,z),.73,14.,bolt)
                for end in [-1,1]:
                    at=z+end*5.16
                    plate((x+3.50,y,at),(4.85,3.22,2.85),steel)
                    turned((x,y,at),2.,3.25,steel,.78)
                    turned((x,y,z+end*7.09),1.16,.52,bolt,count=8)
            else:
                turned((0,0,z),1.98,6.74,steel,.83)
                plate((0,side*3.6,z),(2.7,4.55,5.24),steel)
                plate((-3.71,side*9.25,z),(.96,12.,5.74),rim)
                plate((-1.99,side*4.08,z),(3.70,1.22,5.55),steel)
                for r in (6.35,12.7):
                    turned((-4.46,side*r,z),.92,.74,bolt,axis=0,count=6)
    if part == "Shell":
        assert max(p[0] for p in points) < -290.
        # Structural channels run uninterrupted between the end frames. The
        # corrugations remain behind them and the sill stays flush at z=15.
        for side in (-1,1):
            for z in (6.,253.):
                plate((0,side*119.,z),(606.,6.,12.),(3056,1480,720,32))
                plate((0,side*120.8,z+(-1 if z>129 else 1)*6.4),(603.,2.,1.15),(3248,1520,504,32))
            for x in (-298.,298.):
                plate((x,side*119.1,129.5),(9.9,5.8,235.2),(752,2520,312,32))
    return result()
