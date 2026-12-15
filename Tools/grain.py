"""Tileable concrete / paint grain. Linear masks in RGB, unique project seed."""
from pathlib import Path
import numpy as np
from PIL import Image
N=1024
g=np.random.default_rng(61027)
tex=np.zeros((N,N))
for n,a in [(6,.59),(16,.49),(36,.34),(146,.49),(370,.49),(768,.44)]:
    buf=g.normal(size=(n,n))
    q=np.arange(N)*n/N
    i=q.astype(int)
    t=q-i
    t=t*t*(3-2*t)
    j=(i+1)%n
    b=(1-t)*buf[:,i]+t*buf[:,j]
    tex+=a*((1-t[:,None])*b[i,:]+t[:,None]*b[j,:])
tex+=g.normal(0,.65,(N,N))
tex=np.clip(126+tex*33,3,251).astype('uint8')
p=Path(__file__).resolve().parents[1]/'Import/T_Grain.png'
p.parent.mkdir(exist_ok=True)
Image.fromarray(tex).convert('RGB').save(p)
