"""Original foley for the fictional rifles. Charging stroke and spent cases on hard ground.
python -I -B -X utf8 Tools/action_sound.py Import/Line  (48 kHz, mono, 16 bit)
Everything is synthesised here from seeded numpy noise and damped modes. No recordings, downloads or models.

Timing follows the game, so each file starts at its own cue:
  rackpull  FogReload cue at BoltPhase .28 of a .54 s rack; the carrier travels from .31 and stops at .59 -> 0.167 s
  rackhome  cue at .55; the hand lets go at .655 (0.057 s) and the carrier is home at .77 -> 0.119 s
  casedrop  one contact of one case with hard ground; FogCaseFlight bounces a case up to three times."""
import sys,wave
from pathlib import Path
import numpy as np
R=48000
RACK=.54
def at(phase,cue):return (phase-cue)*RACK
PULL_STOP=at(.59,.28);HOME_RELEASE=at(.655,.55);HOME=at(.77,.55)

def clock(d):return np.arange(round(R*d))/R
def smooth(a,b,x):x=np.clip((x-a)/(b-a),0,1);return x*x*(3-2*x)
def band(n,lo,hi,rng,tilt=0.):
    """Noise between lo and hi Hz with soft edges; tilt in dB per octave above lo."""
    f=np.fft.rfftfreq(n,1/R);v=np.fft.rfft(rng.normal(size=n))
    g=1/(1+(lo/np.maximum(f,1))**4)/(1+(f/hi)**4)*(np.maximum(f,lo)/lo)**(tilt/6.02)
    x=np.fft.irfft(v*g,n);return x/(np.std(x)+1e-12)
def modes(n,when,parts,rng,rise=.00012):
    """Damped sines (Hz, seconds to -60 dB, amplitude) struck at `when`."""
    t=clock(n/R)-when;on=t>=0;out=np.zeros(n);u=t[on]
    for f,decay,amp in parts:
        out[on]+=amp*np.exp(-6.91*u/decay)*np.sin(2*np.pi*f*u+rng.uniform(0,2*np.pi))
    out[on]*=np.minimum(1,u/rise);return out
def tick(n,when,width,lo,hi,rng,amp=1.):
    """A contact transient: a band of noise lasting about `width` seconds."""
    t=clock(n/R)-when;e=np.where(t>=0,np.exp(-np.maximum(t,0)/width),0)*np.minimum(1,np.maximum(t,0)/.00008)
    return amp*e*band(n,lo,hi,rng)
def grain(n,rate,rng):
    """Slowly wandering roughness for sliding metal, 0..2."""
    x=np.abs(band(n,rate*.4,rate,rng));return x/x.mean()

def rackpull(take):
    rng=np.random.default_rng(18100+take);n=round(.34*R);t=clock(.34);out=np.zeros(n)
    # The glove closes on the handle, then its latch lets go.
    out+=.11*np.exp(-np.maximum(t-.002,0)/.016)*smooth(0,.004,t)*band(n,140,1150,rng)
    out+=modes(n,.0095+.0018*take,[(2280+90*take,.012,.22),(3870,.008,.16),(6050,.004,.07)],rng)
    # The carrier rides back against its spring; loudness follows its speed.
    x=smooth(.31,.59,.28+t/RACK);v=np.gradient(x)*R*RACK;v=v/v.max()
    rub=band(n,1700,7600,rng,-2.)*(.65+.35*grain(n,520+60*take,rng))
    out+=.085*v**.8*rub
    hum=np.cumsum(2*np.pi*(185+75*x)/R);out+=.025*v*np.sin(hum)*(1+.3*np.sin(3*hum))
    # It hits the rear stop, then the parts settle.
    s=PULL_STOP+.0006*(take-.5)
    out+=tick(n,s,.0007,900,14000,rng,.5)
    out+=modes(n,s,[(1150-40*take,.075,.5),(2380,.055,.42),(3720+120*take,.04,.33),(5240,.025,.22),
                    (7900,.014,.12),(305+15*take,.06,.34)],rng)
    out+=modes(n,s+.0105+.0035*take,[(2650,.02,.09),(4400,.012,.06)],rng)
    return out

def rackhome(take):
    rng=np.random.default_rng(18200+take);n=round(.36*R);t=clock(.36);out=np.zeros(n)
    # Fingers slip off the handle just before release.
    out+=.05*np.exp(-np.maximum(t-HOME_RELEASE+.012,0)/.012)*smooth(HOME_RELEASE-.016,HOME_RELEASE-.01,t)*band(n,300,2600,rng)
    # Spring drive forward: fast, bright, with the coil singing.
    x=smooth(.655,.77,.55+t/RACK);v=np.gradient(x)*R*RACK;v=v/v.max()   # x: how far it has run home
    out+=.11*v**.7*band(n,2300,9200,rng,-1.)*(.6+.4*grain(n,700+80*take,rng))
    coil=np.cumsum(2*np.pi*(1180-190*x-40*take)/R);ring=np.where(t<HOME,v,np.exp(-(t-HOME)/.03)*.5)
    out+=.05*ring*(np.sin(coil)+.4*np.sin(2.31*coil))
    # Home: a heavier lock-up than the rear stop, then the handle returns and rattles once.
    h=HOME+.0007*(take-.5)
    out+=tick(n,h,.0009,600,12000,rng,.62)
    out+=modes(n,h,[(188+12*take,.11,.62),(332,.075,.45),(870+50*take,.06,.42),(1960,.045,.36),(3140,.03,.28),
                    (4700,.018,.18)],rng)
    out+=modes(n,h+.0165+.002*take,[(2900,.03,.16),(4380,.018,.1),(640,.03,.08)],rng)
    out+=modes(n,h+.034+.004*take,[(3200,.015,.06),(5100,.01,.04)],rng)
    return out

# Spent cases. Side contacts ring as a thin tube; base or mouth contacts are short and dull.
CASES=[dict(ring=4720,decay=.09,tock=1250,touches=[(0,1.)]),
       dict(ring=5330,decay=.07,tock=1480,touches=[(0,1.)]),
       dict(ring=3640,decay=.035,tock=980,touches=[(0,1.)],dull=1),
       dict(ring=4980,decay=.08,tock=1320,touches=[(0,1.),(.012,.5)]),
       dict(ring=4410,decay=.065,tock=1160,touches=[(0,.75),(.0072,1.)]),
       dict(ring=5760,decay=.045,tock=1600,touches=[(0,1.),(.006,.42),(.0145,.25)],dull=1)]
def casedrop(i):
    c=CASES[i];rng=np.random.default_rng(18300+i);n=round(.22*R);out=np.zeros(n)
    ratios=(1.,1.53,2.21,2.96) if not c.get('dull') else (1.,1.71,2.63)
    for when,k in c['touches']:
        w=.002+when
        out+=k*tick(n,w,.0005,1500,9000,rng,.55)                       # grit between brass and concrete
        out+=k*modes(n,w,[(c['tock'],.012,.4)],rng)                     # the knock itself
        out+=k*modes(n,w,[(c['ring']*r*(1+.004*rng.normal()),c['decay']/(1+.45*j),.36/(1+.6*j))
                          for j,r in enumerate(ratios)],rng)
    return out

NAMES=[f'rackpull{k}' for k in (0,1)]+[f'rackhome{k}' for k in (0,1)]+[f'casedrop{k}' for k in range(6)]
def make(name):
    a=rackpull(int(name[-1])) if name.startswith('rackpull') else rackhome(int(name[-1])) if name.startswith('rackhome') else casedrop(int(name[-1]))
    return finish(name,a)
def finish(name,a):
    """DC removed, short edge fades, then the level: mechanism peaks at .8; cases sit at one loudness (see check.py)."""
    a=a-a.mean();a[:16]*=np.linspace(0,1,16);a[-round(.008*R):]*=np.linspace(1,0,round(.008*R))
    a=a*(.8 if name.startswith('rack') else .6)/np.max(np.abs(a))
    if name.startswith('casedrop'):a=a*CASE_TRIM[int(name[-1])]
    a[0]=a[-1]=0.
    return np.rint(a*32767)/32767
# Per variant trims that put all six cases at the same 400 ms loudness.
CASE_TRIM=(0.656,0.718,0.894,0.508,0.641,1.000)
def write(path,a):
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,R,0,'NONE','not compressed'));f.writeframes(np.int16(np.rint(a*32767)).tobytes())
if __name__=='__main__':
    out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
    for name in NAMES:
        a=make(name);assert np.isfinite(a).all();write(out/f'S_{name}.wav',a)
        print(name,round(len(a)/R,3),'s','peak',round(float(np.max(np.abs(a))),3),flush=True)
