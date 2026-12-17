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
    if "--handling-only" in sys.argv and label not in "webbing hardcase foil glass slosh bundle paper loose module".split():return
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

# Field accents are broadband and short; leave long musical tones to the
# station, rewards and route. Three cloth/solid layers remain separable.
def damp(t,rate,edge=500):
    return (1-np.exp(-edge*t))*np.exp(-rate*t)*np.clip((t[-1]-t)*43,0,1)

def echo(x,reflections):
    y=x.copy()
    for ms,g in reflections:
        n=round(ms*.001*R)
        y[n:]+=x[:-n]*g
    return y

t=clock(.28)
a=band(t,1820,1500)*damp(t,93,4400)+band(t,226,192)*damp(t,31,1800)*.9
a=np.tanh(.94*a)
save('send',echo(a,[(7,.16),(27,.2),(51,-.13),(77,.105),(112,-.056),(159,.036)])*np.clip((.28-t)*42,0,1))
t=clock(.38)
a=.54*band(t,710,383)*damp(t,55)+.74*band(t,177,102)*damp(t,32)
for lag,note in ((.016,1780),(.035,376)):
    a+=.34*band(t,note,note*.6)*damp(np.maximum(0,t-lag),47)
save('block',echo(a,[(29,.10),(64,-.08)]),.64)
t=clock(.77)
a=band(t,310,210)*damp(t,8,25)+.5*band(t,1223,823)*damp(np.maximum(0,t-.073),12,30)
a+=.14*band(t,3270,1740)*damp(np.maximum(0,t-.129),24,61)
save('guard',a,.52)
t=clock(.95)
u=np.maximum(0,t-.724)
save('door',np.minimum(t*16,1)*np.clip((.8-t)*10,0,1)*(.34*band(t,206,110)+.11*band(t,950,283)+
     .14*np.sin(pi*(t*99-.6*np.cos(23*t))))+damp(u,27)*(.64*band(t,146,70)+.31*band(t,1577,580)))
t=clock(.52)
save('impact',damp(t,14)*(.82*np.sin(pi*(t*79+1.92*(1-np.exp(-t*57))))+.36*band(t,189,61))+
     damp(t,30)*.53*band(t,1633,902)+strike(t,.08,184,.325,.24))

# Original diegetic kit foley. A band-limited cloth scrape with many
# short fibres, a pair of irregular latch contacts, and a damped body.
def brush(t,start,d,body):
    q=(t-start)/d
    envelope=np.sin(np.pi*np.clip(q,0,1))**1.65
    grains=.62+.17*np.sin(2*pi*(21*t+12*t*t))+.16*band(t,93,56)
    return envelope*grains*(.58*band(t,body,body*.62)+.27*band(t,4100,1805))

def click(t,at,weight,size):
    q=np.maximum(0,t-at)
    # Fast plastic contact plus three inharmonic, quickly dying partials.
    ring=sum(g*np.sin(2*pi*q*f/size)*damp(q,k,3100)
             for f,k,g in ((816,140,.46),(2163,120,.21),(3937,84,.13)))
    return weight*(ring+.38*band(t,651/size,112/size)*damp(q,112,1800)+
        .55*band(t,3450/size,1050/size)*damp(q,364,4100)+
        .28*band(t,243/size,102)*damp(q,64,800))

for name,d,body,points in (
    ('fasten',.39,1290,[(.033,.36,1.25),(.137,.4,1.26),(.174,.82,1.18),(.19,.28,.77)]),
    ('loosen',.36,2130,[(.012,.59,.94),(.057,.37,1.11)]),
    ('clasp',.26,1860,[(.021,.82,.62),(.09,1.04,.87),(.109,.34,.67)]),
    ('place',.21,980,[(.016,.79,1.98),(.042,.22,1.3)])):
    t=clock(d)
    a=brush(t,.002,d*.79,body)*(.31 if name in ('fasten','loosen') else .116)
    if name=='loosen':
        for j in range(28):
            at=.08+.0041*j+.00008*j*j+rng.uniform(0,.0025)
            a+=click(t,at,rng.uniform(.08,.18)*(1-j/40),rng.uniform(.76,1.11))
    if name=='place':
        a+=.47*band(t,126,45)*damp(np.maximum(0,t-.008),41)
    if name=='fasten':
        a+=.17*brush(t,.202,.148,840)
    for args in points:a+=click(t,*args)
    x=echo(np.tanh(a),[(8,.078),(19,-.043),(41,.032)])*np.clip((d-t)*73,0,1)
    save(name,x,.64)

# Close, unpitched handling details. Independent from the station music seed.
# A gesture has contact, a short material response, then a quiet settling sound.
rng=np.random.default_rng(900174)
def pulse(t,at,d):
    u=np.clip((t-at)/d,0,1)
    return np.sin(np.pi*u)**1.7

def shell(t,at,c,size=1.,level=1.):
    u=np.maximum(0,t-at)
    return level*(.68*band(t,c,.42*c)*damp(u,58/size,1830)+
        .32*band(t,c*3,.65*c)*damp(u,94/size,2350)+
        .23*np.sin(pi*c*u)*damp(u,45/size,2020))

def handling(name,t,a):
    x=echo(np.tanh(a),[(5,.065),(12,-.04),(17,.058),(33,.031)])
    x*=np.minimum(1,t*720)*np.minimum(1,(t[-1]-t)*58)
    # Similar perceived levels at the same in-game gain, without hard clipping.
    peak=np.clip(.099*np.max(abs(x))/np.std(x),.46,.72)
    save(name,x,peak)

t=clock(.326)
handling('webbing',t,.56*brush(t,.002,.185,896)+.44*brush(t,.115,.184,485)+
         shell(t,.128,201,1.4,.55)+click(t,.176,.31,1.73))
t=clock(.216)
handling('hardcase',t,shell(t,.009,185,1.28,.75)+.18*brush(t,.003,.116,1603)+
         click(t,.017,.62,1.35)+click(t,.078,.27,1.27)+shell(t,.086,317,.68,.21))
t=clock(.262)
a=brush(t,.003,.176,2594)*.58+brush(t,.096,.151,738)*.39
for at in np.sort(rng.uniform(.003,.18,32)):
    a+=pulse(t,at,rng.uniform(.0011,.009))*band(t,3544,1819)*rng.uniform(.1,.4)
handling('foil',t,a+shell(t,.091,346,.69,.39))
t=clock(.297)
a=shell(t,.009,561,.44,.68)+shell(t,.066,380,.93,.25)
for f,strength,d in ((1638,.144,32),(3576,.118,48),(5311,.075,55)):
    for at,level,offset in ((.011,1,1),(.068,.39,.978)):
        u=np.maximum(t-at,0)
        a+=level*strength*np.sin(pi*f*u*offset)*damp(u,d,2001)
handling('glass',t,a+.36*brush(t,.013,.136,618)+shell(t,.097,286,1.12,.3))
t=clock(.39)
a=shell(t,.007,148,1.92,.48)+brush(t,.009,.143,800)*.32+brush(t,.127,.135,1161)*.16
for at,d,body in ((.012,.16,349),(.097,.21,209),(.25,.11,416)):
    a+=.177*pulse(t,at,d)*band(t,body,body*.78)
for at in rng.uniform(.03,.295,33):
    u=np.maximum(t-at,0)
    f=rng.uniform(320,1570)
    a+=.076*np.sin(pi*f*u*(1+1.03*u))*damp(u,78,558)
handling('slosh',t,a)
t=clock(.229)
handling('bundle',t,shell(t,.021,211,1.39,.79)+click(t,.051,.48,1.53)+
         click(t,.096,.18,1.42)+.17*brush(t,.003,.166,677))
t=clock(.224)
a=.37*brush(t,.007,.112,1999)+.22*brush(t,.084,.116,2770)
for at in (.022,.05,.059,.063,.081,.135):
    a+=.26*pulse(t,at,.018)*band(t,850,405)
handling('paper',t,a+shell(t,.085,266,.61,.25))
t=clock(.276)
a=.14*brush(t,.003,.165,1464)+shell(t,.008,281,.93,.46)
for at in (.013,.022,.041,.068,.078,.093,.136,.146,.155):
    a+=click(t,at,.36*(1-at*4.3),rng.uniform(.56,.88))
handling('loose',t,a)
t=clock(.254)
handling('module',t,shell(t,.007,259,1.01,.81)+click(t,.012,.53,.92)+
         shell(t,.041,443,.76,.23)+brush(t,.02,.16,1299)*.193+click(t,.148,.21,1.29))

# Keep the one-command bank export complete on clean workstations.
if "--handling-only" not in sys.argv:
    from pulse_mix import build
    build(out)
