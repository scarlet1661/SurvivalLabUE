"""Four short, original water contacts. Rebuild with Python + NumPy."""
from pathlib import Path
import wave
import numpy as np

HZ=24000

def make(index):
    rand=np.random.default_rng(0x59BA+index)
    n=int(HZ*rand.uniform(.31,.39))
    t=np.arange(n)/HZ
    def wash(hz):
        # Smooth a different broadband burst for each of the heel, wake and spray.
        f=np.fft.rfftfreq(n,1/HZ)
        noise=np.fft.rfft(rand.normal(size=n))
        gain=(1-np.exp(-(f/(hz*.29))**2))*np.exp(-(f/hz)**2)
        x=np.fft.irfft(noise*gain,n=n)
        return x/x.std()

    crest=rand.uniform(.02,.047)
    wake=np.maximum(t-crest,0)
    water=.47*wash(420)*(1-np.exp(-t*340))*np.exp(-t*25)
    water+=.26*wash(1470)*(1-np.exp(-wake*91))*np.exp(-wake*17)
    water+=.145*wash(5200)*np.exp(-t*15)*(.66+.34*np.cos(t*64))
    # Microbubbles gather just behind the sole. Vary pitch, decay, timing and density.
    for i in range(58):
        u=t-min(.24,rand.exponential(.054)+.006)
        f=rand.uniform(530,4700)
        env=np.where(u<0,0,np.exp(-u*rand.uniform(108,470)))
        water+=rand.uniform(.009,.11)*env*np.sin(2*np.pi*f*(u+u*u*rand.uniform(2,9)))
    water*=np.minimum(t/.001,1)*np.minimum((t[-1]-t)/.04,1)
    water=np.tanh(water*.95)
    return water*(.81/np.max(np.abs(water)))

def main():
    out=Path(__file__).resolve().parents[1]/'Import'/'Audio'
    out.mkdir(exist_ok=True,parents=True)
    for index in range(4):
        pcm=make(index)
        level=np.sqrt(np.mean(pcm**2))
        assert .043<level<.19 and np.all(np.isfinite(pcm))
        with wave.open(str(out/('S_wade%d.wav'%index)),'wb') as wav:
            wav.setparams((1,2,HZ,0,'NONE','not compressed'))
            wav.writeframes(np.rint(pcm*32767).astype('<i2').tobytes())
        print('wade%d duration %.3f s rms %.4f'%(index,len(pcm)/HZ,level))

if __name__=='__main__':main()
