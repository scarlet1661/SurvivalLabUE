"""Original waybill, hoist and weather layers. Numpy + standard library."""
import sys, wave
from pathlib import Path
import numpy as np
R=48000
rng=np.random.default_rng(578200)
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
pi=2*np.pi
def clock(d):
    return np.arange(round(R*d))/R
def band(t,c,w):
    f=np.fft.rfftfreq(len(t),1/R)
    v=np.fft.rfft(rng.normal(size=len(t)))
    v*=np.exp(-.5*((f-c)/w)**2)*(1-np.exp(-(f/45)**2))
    n=np.fft.irfft(v,n=len(t))
    return n/(np.std(n)+1e-7)
def save(label,a,pk=.75):
    a=a-a.mean()
    a*=pk/np.max(abs(a))
    assert np.isfinite(a).all() and .018<np.std(a)<.31
    with wave.open(str(out/('S_'+label+'.wav')),'wb') as file:
        file.setparams((1,2,R,0,'NONE',''))
        file.writeframes(np.int16(a*32767).tobytes())
    print(label,round(np.std(a),3),round(len(a)/R,3),flush=True)
def strike(t,when,note,duration,level):
    u=np.maximum(0,t-when)
    env=(1-np.exp(-u*200))*np.exp(-4*u/duration)
    phase=pi*(u*note+.01*np.sin(21*u))
    tone=np.sin(phase)+.33*np.sin(phase*2.002)+.07*np.sin(phase*4.26)
    return level*env*(tone+.095*band(t,note*3,680)*np.exp(-u*51))
def cue(label,d,notes,base=.4):
    t=clock(d)
    a=base*band(t,290,245)*np.exp(-t*37)*(1-np.exp(-t*700))
    for at,freq,dur,gain in notes:
        a+=strike(t,at,freq,dur,gain)
    # Short early reflections of the station roof, then a soft release.
    for offset,k in [(1519,.11),(2563,.095),(5863,.051),(7821,.045)]:
        a[offset:]+=a[:-offset]*k
    a*=np.minimum(1,13*(d-t))
    save(label,a)
cue('accept',.77,[(.01,196,.25,.5),(.056,587.33,.24,.48),(.17,783.99,.55,.5)])
cue('ping',.48,[(.004,880,.21,.27),(.086,659.26,.37,.35)],.09)
cue('award',1.48,[(.01,146.83,.92,.55),(.037,440,.77,.49),(.16,659.26,.64,.4),(.28,783.99,1.18,.51)])
cue('return',2.9,[(.007,98,1.9,.75),(.047,293.66,1.04,.51),(.21,392,1.72,.56),(.34,493.88,1.02,.32),(.48,587.33,1.6,.48),(.66,196,2.3,.72),(.78,880,1.2,.21)])
cue('loss',2.1,[(.01,130.81,1.42,.65),(.04,392,.87,.31),(.29,246.94,.94,.31),(.41,82.41,1.71,.74)])
# Periodic engine beats: independent detuned fans over a low air rumble.
t=clock(4)
fans=0
for i,f in enumerate((46,47.25,49,49.75)):
    ph=pi*(t*f+.23*np.sin(pi*.5*t+i))
    fans+=.42*np.sin(ph*2)+.19*np.cos(ph*6)+.1*np.sin(ph*11)
    fans+=.34*(.55+.45*np.cos(ph*2))*band(t,1550,980)
save('lift',fans+.62*band(t,99,53)+.26*band(t,365,182),.7)
t=clock(8)
gusts=.63+.2*np.sin(pi*t*.25)+.14*np.sin(pi*.625*t+.6)
save('ridgewind',gusts*(band(t,166,105)+.36*band(t,285,156)+.22*band(t,660,440))+
     (.24+.09*np.sin(pi*t*.375))*band(t,1510,1130)+.09*band(t,6250,2160),.63)
t=clock(2.45)
rattle=0
for n in range(9):
    u=np.maximum(0,t-.055-.245*n)
    rattle+=.32*band(t,720,404)*np.exp(-60*u)*(1-np.exp(-1000*u))
save('rail',np.minimum(1,t*7)*np.minimum(1,(2.45-t)*2.5)*(.26*band(t,97,54)+.09*band(t,537,384)+rattle)+
     strike(t,.08,185,2.33,.33)+strike(t,.13,233,1.95,.29)+strike(t,.11,278,1.97,.26))

# A capacitive click, a brief falling tone, and the tail of the transducer.
# The feedback transients remain distinct even under the wind and the hoist.
def damp(t,rate,edge=500):
    return (1-np.exp(-edge*t))*np.exp(-rate*t)*np.clip((t[-1]-t)*43,0,1)
t=clock(.28)
phase=pi*(t*220+8.4*(1-np.exp(-t*76)))
save('send',damp(t,26)*(.78*np.sin(phase)+.19*np.sin(phase*1.995))+
     damp(t,73,1250)*.71*band(t,2920,1710)+damp(t,19)*.22*band(t,480,183))
t=clock(.38)
save('block',damp(t,21)*(.56*band(t,1170,255)+.28*band(t,3770,499))+
     strike(t,.013,987.77,.304,.59)+strike(t,.02,659.26,.26,.4))
t=clock(.77)
save('guard',damp(t,7,29)*(.43*band(t,259,64)+.12*band(t,2175,737)+
     .38*np.sin(pi*(t*384-9*(1-np.exp(-t*20)))))+strike(t,.097,587.33,.6,.54))
t=clock(.95)
u=np.maximum(0,t-.724)
save('door',np.minimum(t*16,1)*np.clip((.8-t)*10,0,1)*(.34*band(t,206,110)+.11*band(t,950,283)+
     .14*np.sin(pi*(t*99-.6*np.cos(23*t))))+damp(u,27)*(.64*band(t,146,70)+.31*band(t,1577,580)))
t=clock(.52)
save('impact',damp(t,14)*(.82*np.sin(pi*(t*79+1.92*(1-np.exp(-t*57))))+.36*band(t,189,61))+
     damp(t,30)*.53*band(t,1633,902)+strike(t,.08,184,.325,.24))
