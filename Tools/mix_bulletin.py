"""Offline, deterministic mono newsreel. Run watch_voice.ps1 -Bulletin -Destination Saved/Bulletin first."""
from pathlib import Path
import re, wave
import numpy as np

base=Path(__file__).resolve().parents[1]
folder=base/'Saved/Bulletin'
story=(base/'Source/SurvivalLab/FogBulletin.h').read_text('utf8')
rate=32000
duration=float(re.search(r'Length=([.\d]+)f',story)[1])
t=np.arange(round(rate*duration))/rate
random=np.random.default_rng(1740)
pi2=np.pi*2
def sine(hz,phase=0):return np.sin(pi2*(hz*t+phase))
def fade(at,span):return np.clip((t-at)/span,0,1)
def gate(at,to,taper=.035):return fade(at,taper)*(1-fade(to-taper,taper))
def air(freq):
    s=np.arange(0,duration+1/freq,1/freq)
    return np.interp(t,s,random.standard_normal(len(s)))
def ring(at,hz,amount,fall):
    env=fade(at,.005)*np.exp(-fall*np.maximum(0,t-at))
    return amount*env*(sine(hz)+.43*sine(2.012*hz)+.13*sine(5.32*hz))
def horn(at,hz,to):
    env=gate(at,to,.4)*(.76+.1*sine(1.5))
    return env*(sine(hz)+.42*sine(1.504*hz)+.25*sine(2*hz)+.13*sine(3.01*hz))

# Wind and waves remain after the power fails. Close radio has its own noise floor.
mix=(air(130)*.024+air(1100)*.008+air(7000)*.004)*(.82+.34*sine(.183)+.21*sine(.07))
mix+=.092*horn(.06,143,2.2)+.108*horn(37.24,116,40.85)
mix+=.021*sine(54,.023*sine(.54))*gate(.01,11.56,.3)
mix+=.018*sine(82.5,.015*sine(1.2))*gate(13.2,33.2,.8)+.01*sine(165)*gate(17.,33.2)
for at,hz in [(.2,988),(.37,659),(4.94,880),(8.78,659),(9.15,784),(10.,988),(11.56,880),(35.5,493),(38.5,370),(38.86,494)]:
    mix+=ring(at,hz,.052,2.3)
mix*=1-gate(11.57,12.92)
mix+=air(8900)*(.09*gate(11.56,11.76,.01)+.043*gate(11.93,12.11,.012)+.009*gate(12.15,13.31))
for at in [15.,18.,20.28,27.53,28.2,29.,29.86,30.74,31.63,35.,35.17,35.32]:
    mix+=.13*gate(at,at+.069,.012)*air(1250)+ring(at,79,.105,20)
mix+=.021*sine(50)*gate(23.,31.64)+.009*sine(100)*gate(23.,31.64)

lines=re.findall(r'\{([\d.]+)f,([\d.]+)f,TEXT\("\w+"\),TEXT\("([^"]+)"\)',story)
assert len(lines)==8
for n,(start,end,text) in enumerate(lines):
    with wave.open(str(folder/f'line{n}.wav')) as f:
        assert f.getnchannels()==1 and f.getsampwidth()==2
        source=f.getframerate()
        x=np.frombuffer(f.readframes(f.getnframes()),'<i2').astype(float)/32768.
    audible=np.flatnonzero(abs(x)>.002)
    x=x[max(0,audible[0]-500):audible[-1]+600]
    ratio=max(1,len(x)/source/(float(end)-float(start)))
    assert ratio<1.12,(n,ratio)
    x=np.interp(np.arange(0,len(x),source*ratio/rate),np.arange(len(x)),x)
    x-=.98*np.convolve(x,np.ones(215)/215,'same')
    x=np.convolve(x,np.hanning(13)/6,'same')
    x=.49*np.tanh(x*.38/np.sqrt(np.mean(x*x)))
    x[:230]*=np.linspace(0,1,230)
    x[-620:]*=np.linspace(1,0,620)
    off=round(float(start)*rate)
    mix[off:off+len(x)]+=x
    print(n,text,round((off+len(x))/rate,3),round(ratio,3))
mix*=gate(0,duration,.24)
out=np.tanh(1.41*mix)
print('news duration, peak and RMS',duration,abs(out).max(),np.sqrt(np.mean(out*out)))
with wave.open(str(folder/'S_bulletin.wav'),'wb') as f:
    f.setparams((1,2,rate,0,'NONE',''))
    f.writeframes((out*32767).astype('<i2').tobytes())
