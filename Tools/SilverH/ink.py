"""Two artist-facing paint layers created in native UV coordinates.
Both are packed with the original. No pixels are extracted from concept art."""
from studio import *

def build(name,rgba):
    img=bpy.data.images.new(name,width=rgba.shape[1],height=rgba.shape[0],alpha=True,float_buffer=False)
    img.colorspace_settings.name='sRGB'
    img.pixels.foreach_set(np.clip(rgba,0,1).astype('f').ravel())
    img.update()
    img.pack()
    return img

def petal():
    n=1024
    y,x=np.mgrid[0:n,0:n]
    y=(y+.5)*.25-128;x=(x+.5)*.25-128
    u=abs(x)
    paint=np.zeros((n,n,4),np.float32)
    def dab(c,a):
        a=np.clip(a,0,1)
        old=paint[:,:,3]*(1-a)
        for i in range(3):paint[:,:,i]=(paint[:,:,i]*old+int(c[2*i:2*i+2],16)/255*a)/np.maximum(1e-7,a+old)
        paint[:,:,3]=a+old
    def on(cx,cy,rx,ry,tilt=0,sym=True):
        w=(u if sym else x)-cx
        return np.exp(-(w/rx)**2-((y-cy-w*tilt)/ry)**2)
    def arc(cx,cy,rx,ry,g,tilt=.0):
        a=(u-cx)/rx
        return np.exp(-a**6-((y-cy-(g*a+tilt)*a)/ry)**2)
    # Map coordinates follow the revised jaw volume and the moving lip seam.
    dab('ee6b81',.19*on(44,-19,15.8,8.2,.10)+.045*on(35,-23,20,14))
    dab('b65772',.17*on(43,-10,10,3.2,.27)+.18*on(46,10,12,6,.11))
    dab('f7b2ae',.12*on(20,4,6,3,.70))
    for i in range(4):
        dab('c15362',.12*on(37+i*2.3,-22+.31*i,.46,1.44,2.))
    dab('fff3e9',.66*on(42.5,-14.3,1.54,.61,.115)+.36*on(45.6,-13.6,.63,.42))
    dab('ec897b',.144*on(.1,-34,6.1,4.1))
    dab('aa4952',.195*on(1.4,-37.9,2.9,1.31,.08))
    dab('fff5ed',.9*on(-1.8,-32.7,1.36,.84,-.20,False))
    dab('cc5655',.08*on(.3,-54,10,3.2))
    dab('772537',.74*arc(4.6,-53.8,4.1,.55,-.21,-.19))
    dab('5c1933',.41*on(8.62,-53.7,1.06,.70))
    dab('fff4ed',.54*on(-1.61,-56.07,1.54,.42,.06,False))
    dab('b65b67',.19*on(.0,-60.1,4.39,.87))
    return build('Petal · complexion details',paint)
def weave():
    n=384
    y,x=np.mgrid[0:n,0:n]
    a=math.tau*x/12;b=math.tau*y/12
    noise=np.random.default_rng(241).normal(0,.052,(n,n))
    cross=.74+.2*np.sin(a)*np.cos(b*.5)+.18*np.cos(a*.5)*np.sin(b)+.08*np.sin(2*a-b)+noise
    fine=.76+.09*np.cos(b*1.5-a)+.095*np.sin(1.5*a+1.5*b)+.045*np.cos(3.5*a-2*b)+.84*noise
    twill=.72+.215*np.cos(a*1.5-b*.5)+.122*np.sin(a*.5+2*b)+noise
    return build('Shuttle · grain RGB',np.dstack([cross,fine,twill,np.ones_like(twill)]))
