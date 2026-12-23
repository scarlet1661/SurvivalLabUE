"""Patrol 06 finishing passes. Centimetres in the fitted rest space.

The working side of every fingertip stays on the captured target. Relief on
the back and thread at the sleeve follow the existing skin. No extra bones,
materials, separate draw calls or reliance on a glove floating off the hand.
"""
from trail_fit import *


def thread(name, binding, path, pitch=.49, width=.075, color='cdb180', outward=(0, 0, 1)):
    """A short saddle stitch buries both ends. One disconnected mesh per row."""
    points = [Vector(p) for p in path]
    distances = [0.]
    for u, v in zip(points, points[1:]):
        distances.append(distances[-1]+(v-u).length)
    count = max(1, round(distances[-1]/pitch))
    step = distances[-1]/count
    def at(x):
        j = min(len(points)-1, bisect.bisect_right(distances, x))
        return points[j-1].lerp(points[j], (x-distances[j-1])/max(.00001,distances[j]-distances[j-1]))
    verts,faces,tones,uvs = [],[],[],[]
    for i in range(count):
        a,b = at((i+.115)*step),at((i+.885)*step)
        direction = (b-a).normalized()
        normal = Vector(outward((a+b)*.5) if callable(outward) else outward)
        side = direction.cross(normal).normalized()
        up = side.cross(direction).normalized()
        ix = len(verts)
        for t,k,spread in ((0.,-.035,.22),(.23,.025,.58),(.77,.025,.58),(1.,-.035,.22)):
            p = a.lerp(b,t)+up*k
            verts.extend([p+sign*side*width*spread for sign in (-1,1)])
            tones.extend([lum(color,.94 if k>0 else .45)]*2)
            uvs.extend([(r*width, (i+t)*step) for r in (0,1)])
        for j in range(ix,ix+6,2):
            faces.append((j,j+1,j+3,j+2))
    return part(name,binding,verts,faces,tones,shell,uvs)


def digit_grain(ob, path, s, thumb=False):
    """Short dark stretch panels only on the outside; pale rubbed fingertips."""
    data = ob.data.color_attributes['Pigment'].data
    n = 12 if thumb else 11
    assert len(data)==n*len(path)
    ground, stretch, palm = rgb('704e37'),rgb('373332'),rgb('544036')
    for row,centre in enumerate(path):
        centre = Vector(centre)
        for index in range(n):
            vertex = ob.data.vertices[row*n+index]
            d = (vertex.co-centre).normalized()
            facing = sat(.7*d.x + .35) if thumb else sat(.76*d.y*s + .43 + .41*d.z)
            k = ((0.,0.,.14,.78,.94,.23,0.,0.) if thumb else
                 (0.,.04,.57,.94,.99,.88,.67,.12,.03,0.,0.,0.))[row]
            distal = smooth(.63,.96,row/(len(path)-1))
            edge = 1. - abs(2*facing-1)
            color = [mix(mix(a,b,distal),c,k*facing) for a,b,c in zip(palm,ground,stretch)]
            gain = .89 + .15*facing + .17*edge + .1*distal
            if row in ((4,) if thumb else (3,5)):gain *= 1.-.17*facing
            data[row*n+index].color = (*lum(color,gain),1.)


def wrist(p,bind,s):
    """Thin hook-and-loop return. Ring and folded fabric share the cuff blend."""
    def strap(u,v):
        t = .41 + 2.11*u
        z = 90.47 + (v-.5)*(2.97-.39*(2*u-1)**6) + .23*sin(t+.63)
        return p(z,t,.425+.146*sin(pi*v)**.63+.094*smooth(.69,.95,u))
    patch('Woven cuff return',bind,strap,26,8,'58533e',reverse=s<0,
          tint=lambda u,v,pt:lum('5a553e',.72+.28*sin(pi*v)**.64+.08*sin(8.*u)))
    rad = lambda a: (a.x, a.y-21.63*s,0)
    for v in (.105,.89):
        line = [strap(u,v) for u in seq(.04,.955,24)]
        cord('Folded cuff hem',bind,line,.053,'4f4938',shell,5)
        thread('Cuff stitch',bind,[strap(u,v+.054*(1 if v<.5 else -1)) for u in seq(.05,.95,21)],
               pitch=.393, color='d1bc8e',outward=rad)
    for u in (.885,.91,.935):
        cord('Cuff bartack',bind,[strap(u,v)+Vector(rad(strap(u,v))).normalized()*.031
                                  for v in seq(.22,.78,8)],.055,'c68939',cloth,5)
    cord('Webbing return lip',bind,[strap(.994,v) for v in seq(.09,.91,8)],.066,'4e4838',shell,5)


def gauntlet(p, bind, s):
    """Strap stitched to the jacket sleeve, distinct from the glove below."""
    def tongue(u,v):
        t = .46+2.09*u
        z = 94.52+2.8*(v-.5)*(1.-.23*(u**7))+.074*sin(t+.63)
        return p(z,t,.62+.13*sin(pi*v)+.065*sin(3.*u+1.67*v))
    patch('Sleeve adjuster',bind,tongue,24,7,'5c5741',reverse=s<0)
    welt('Adjuster seam',bind,tongue,'494337',.057,15,slot=shell)
    normal = lambda a: (a.x,a.y-21.66*s,0)
    for v in (.115,.885):
        thread('Sleeve lock stitch',bind,[tongue(u,v) for u in seq(.05,.965,21)],.42,.09,'d2bf90',normal)
    for i in range(5):
        t = .83+i*.023
        pts = [tongue(t,v) for v in seq(.23,.77,7)]
        cord('Rescue ochre bartack',bind,pts,.063,'c88b42',cloth,5)
    # Two layers of bias tape surround the woven seam running down the inner sleeve.
    for t in (.49,2.62):
        def binding(u,v):
            z = mix(96.8,103.22,v)
            return p(z,t+.107*(u-.5)+.142*v,.076+.042*sin(pi*u))
        patch('Sleeve tape',bind,binding,3,26,'68634e',reverse=s<0)
        thread('Sleeve tape thread',bind,[binding(.46,v) for v in seq(.025,.975,26)],.48,.076,'ad9e74',normal)
