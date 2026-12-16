"""Mix original radio and tabletop foley. Input is a local provisional read or
replacement mono voice takes (16-bit PCM). Exports UE mono 24 kHz. No playback.
python Tools/watch_sound.py <dry-folder> Import/Watch
"""
import argparse
from pathlib import Path
import wave
import numpy as np

RATE=24000
rng=np.random.default_rng(1740)
def time(seconds):
    return np.arange(round(seconds*RATE))/RATE

def fade(t,attack=.012,release=.035):
    return np.minimum(1,t/attack)*np.minimum(1,(t[-1]-t)/release)

def shape(x,lo,hi):
    # FFT response of an analogue high- and low-pass pair, with padded edges.
    n=1<<(len(x)+2047).bit_length()
    f=np.fft.rfftfreq(n,1/RATE)
    y=np.fft.rfft(x,n)
    a=np.maximum(f,.5)
    return np.fft.irfft(y*(1+(lo/a)**6)**-.5*(1+(a/hi)**8)**-.5,n)[:len(x)]
def rms(x):
    return max(.00001,np.mean(x*x)**.5)
def grain(t,lo=560,hi=3700):
    x=shape(rng.standard_normal(len(t)),lo,hi)
    return x/rms(x)
def normalize(x,loud=.13):
    x-=np.mean(x)
    x=x*loud/rms(x)
    return .87*np.tanh(x/.87)
def add(out,at,layer):
    start=int(at*RATE)
    if start>=len(out):return
    n=min(len(out)-start,len(layer))
    out[start:start+n]+=layer[:n]
def metal(freq,decay=.018,tail=.15):
    t=time(tail)
    return (grain(t,200,6600)*.18+sum(np.sin(t*2*np.pi*freq*r)*a for r,a in [(1,.7),(2.17,.37),(4.07,.17)]))*np.exp(-t/decay)
def write(name,x):
    path=out/('S_'+name+'.wav')
    x*=fade(np.arange(len(x))/RATE,.002,.015)
    assert np.all(np.isfinite(x)) and np.max(abs(x))>0.05
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,RATE,len(x),'NONE','uncompressed'))
        f.writeframes((np.clip(x,-.92,.92)*32767).astype('<i2').tobytes())
    print(name,'%.3fs  peak %.2f  rms %.3f'%(len(x)/RATE,np.max(abs(x)),rms(x)))

def vocal(name,speed=1.,mode='dispatch'):
    with wave.open(str(dry/(name+'.wav'))) as f:
        assert f.getnchannels()==1 and f.getsampwidth()==2
        rate=f.getframerate()
        x=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').astype(float)/32768.
    p=np.flatnonzero(np.abs(x)>.004)
    x=x[max(0,p[0]-int(rate*.036)):p[-1]+int(rate*.092)]
    t=time(len(x)/rate/speed)
    clean=mode=='cabin'
    old=mode=='old'
    read=t*rate*speed
    if not clean:read+=rate*(.00045*np.sin(6*t)+.00012*np.sin(33*t))
    x=np.interp(read,np.arange(len(x)),x)*fade(t,.004,.04)
    x=normalize(shape(x,90 if clean else 285,7000 if clean else 3570),.16)
    if clean:
        # A nearby person, with two short returns from the port wall.
        y=x.copy()
        for delay,v in ((.018,.079),(.034,.051),(.048,.022)):add(y,delay,x*v)
        outv=np.pad(y,(int(.075*RATE),int(.1*RATE)))
    else:
        band=shape(x,950 if old else 1820,2200 if old else 2750)
        x=normalize(x+band*(.74 if old else .37),.166)
        x+=.003*grain(t)
        if name=='answer':x*=np.clip((t[-1]-.032-t)*123.,0,1)
        begin=.175 if old else .104
        u=time(t[-1]+begin+.2)
        z=grain(u,430,3360)
        outv=.006*z*fade(u,.008,.06)
        add(outv,.006,metal(850,.009)*.14)
        add(outv,.035,.028*z[:int(.079*RATE)]*fade(time(.079),.006,.018))
        add(outv,begin,x)
        for offset,g in [(.019,.062),(.061,.048),(.109,.028)]:add(outv,begin+offset,x*g)
        stop=begin+t[-1]
        add(outv,stop,metal(790,.013)*.15)
        if name=='answer':
            add(outv,stop-.045,metal(127,.054,.23)*.27)
            add(outv,stop+.024,metal(294,.029)*.15)
    write(name,normalize(outv,.142 if clean else .129))

def foley():
    t=time(1.16)
    x=grain(t,700,3000)*(.018+.01*np.cos(52*t))*fade(t,.07,.36)
    x+=.025*np.sin(2*np.pi*(510*t+1060*t*t))*np.exp(-((t-.41)/.145)**2)
    for i in range(10):
        add(x,.1+.058*i+.0011*i*i,metal(624+i*26,.008)*(.28 if i%3==0 else .15))
    add(x,.86,metal(283,.033)*.47)
    add(x,.907,metal(591,.01)*.21)
    write('tune',normalize(x,.077))
    t=time(1.28)
    x=.005*grain(t,350,1700)*fade(t)
    for i in range(7):
        u=time(.14)
        brush=grain(u,1540,5600)+.54*grain(u,340,1700)
        add(x,.081+i*.127,.064*brush*(.86+.14*np.sin(189*u))*fade(u,.049,.077))
    add(x,.03,metal(250,.016)*.32)
    add(x,1.067,metal(413,.02)*.34)
    add(x,1.12,metal(722,.012)*.18)
    write('rub',normalize(x,.087))
    t=time(2.8)
    x=(.14*grain(t,85,410)+.012*grain(t,660,3950))*(.52+.1*np.cos(24*t))*fade(t,.39,1.4)
    x+=.049*np.sin(2*np.pi*(69*t+4*np.sin(t)))*fade(t,.07,.76)
    for i in range(6):add(x,.29+.082*i,metal(128+i*4,.033)*.19)
    write('sluice',normalize(x,.093))
    t=time(.86)
    x=.003*grain(t,170,1200)
    for t0,freq in ((.022,351),(.115,550),(.41,190),(.452,326),(.726,1020)):
        add(x,t0,metal(freq,.033)*.46)
    write('repair',normalize(x,.082))

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('takes',type=Path)
    ap.add_argument('out',type=Path)
    args=ap.parse_args()
    dry,out=args.takes,args.out
    out.mkdir(parents=True,exist_ok=True)
    for cue in ['N1','N2','N3','E1','E2','E3']:vocal(cue,1.02)
    for cue in ['call','reply0']:vocal(cue,.924,'old')
    for cue in ['answer','reply1']:vocal(cue,.987)
    vocal('reply2',1.055,'cabin')
    foley()
