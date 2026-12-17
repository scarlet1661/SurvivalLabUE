"""Original one-shots and looping ambience for the patrol and berth.
Offline only. One generator per event keeps other cues byte stable on revision.
"""
import hashlib
import sys
import wave
from pathlib import Path
import numpy as np

R = 48000
TAU = 2 * np.pi
BANK = tuple(f"report{gun}{take}" for gun in "abc" for take in "123")
AIR = ("apron", "canopy", "tidewall")
BED = ("shiproom", "baywash")
CONTACT = ("haulclip", "haulscrape", "haulcloth", "wheel", "wheelstop", "hatch", "steelplate", "loader")
CAST = ('wakecast','flashcast','searing','casthit')
ALL = BANK + AIR + BED + CONTACT + CAST


def time(seconds):
    return np.arange(round(R * seconds)) / R


class Voice:
    def __init__(self, label, duration):
        self.t = time(duration)
        seed = int.from_bytes(hashlib.sha256(("bay06-" + label).encode()).digest()[:8], "little")
        self.rng = np.random.default_rng(seed)

    def roll(self, a=0.93, b=1.07):
        return self.rng.uniform(a, b)

    def grain(self, centre, spread):
        n = len(self.t)
        sig = np.fft.rfft(self.rng.standard_normal(n))
        f = np.fft.rfftfreq(n, 1 / R)
        sig *= np.exp(-.5 * ((f - centre) / spread) ** 2) * (1 - np.exp(-(f / 56) ** 4))
        sig[f < 33] = 0.
        sig[f > 15800] = 0.
        x = np.fft.irfft(sig, n=n)
        return x / np.std(x)

    def hit(self, when, decay, rise=.0008):
        u = np.maximum(self.t - when, 0.)
        return -np.expm1(-u / rise) * np.exp(-u / decay)

    def rush(self, when, width, low, high):
        n = self.grain(low, .62 * low) + .55 * self.grain(high, .48 * high)
        return n * self.hit(when, width * .31, width * .13)

    def ring(self, when, decay, notes, edge=.0007):
        u = self.t - when
        return self.hit(when, decay, edge) * sum(
            a * np.sin(TAU * f * u) for f, a in notes)

    def knock(self, at, pitch=1.):
        return (self.ring(at, .033, [(pitch * 272, .39), (pitch * 541, .23), (pitch * 1299, .13)]) +
                self.hit(at, .0078, .00017) * (self.grain(3220, 2000) * .53 + self.grain(555, 450)))


def report(key):
    # Three distinct scales. Nonperiodic takes vary early diffusion,
    # action play, the glove catching the stock and a thin metal aftersound.
    a, b, c = {
        "a": (142, .97, 1.21),
        "b": (114, 1.10, 1.02),
        "c": (92, 1.19, .82),
    }[key[6]]
    v = Voice(key, .55)
    t = v.t
    a *= v.roll(.974, 1.023)
    attack = .77 * v.grain(3620 * c, 2900) + .48 * v.grain(7120, 2170)
    bark = .83 * v.grain(1110 * c, 750) + .65 * v.grain(496, 300)
    chest = np.sin(TAU * (a * .67 * t + a * .020 * -np.expm1(-t / .011)))
    hit = (.41 * attack * v.hit(.001, .0065, .00013)
           + bark * .63 * v.hit(.0016, .018 * b, .00038)
           + (.78 * chest + .42 * v.grain(a * 1.26, 114)) * v.hit(.0017, .032 * b, .0012))
    hit = .85 * np.tanh(1.25 * hit)
    body = hit.copy()
    for early, volume in ((.009, .30), (.017, -.22), (.034, .17), (.051, .115), (.084, -.07)):
        n = round(R * early * v.roll(.92, 1.08))
        body[n:] += volume * hit[:-n]
    body += (.19 * v.grain(195, 152) + .1 * v.grain(900, 602)) * v.hit(.009, .074 * b, .012)
    action = .044 * b * v.roll()
    body += .19 * v.knock(action, 1.3 * c) + .16 * v.knock(1.71 * action, .96 * c)
    body += .12 * v.rush(.08, .103, 213, 667)
    body += .048 * v.ring(.103 * v.roll(), .047, [(4632, .58), (2848, .47), (2661, .21)])
    return np.tanh(body * 1.05)


def return_path(key):
    # An independent diffuse tail. Crossed metal spans, open pavement,
    # and water have different early arrivals and lengths.
    v = Voice(key, 1.11)
    delay, dur, top, wet = {"apron": (.055, .175, 1580, .26),
                            "canopy": (.016, .24, 2820, .45),
                            "tidewall": (.087, .213, 1280, .24)}[key]
    a = np.zeros_like(v.t)
    for k in range(7):
        dt = delay + k * (.033 + k * .004) * v.roll()
        a += v.hit(dt, .018 + .009 * k, .002 + k * .0027) * (
            v.grain(top * v.roll(), .74 * top) * wet + v.grain(428, 361)) * .74**k
    a += (.73 * v.grain(298, 207) + .24 * v.grain(753, 510)) * v.hit(delay, dur, .03)
    if key == "canopy":
        a += v.ring(.021, .12, [(216, .13), (389, .10), (1220, .046)])
    return a


def habitat(key):
    # All grains are periodic and all harmonics and modulation complete
    # a whole number of periods in a loop. No repeated stop/start crossfade.
    v = Voice(key, 8. if key == "shiproom" else 12.)
    phase = TAU * v.t / (len(v.t) / R)
    if key == "shiproom":
        p = 464 * phase + .28 * np.sin(3 * phase)
        motor = (.58 * np.sin(p) + .47 * np.sin(2*p + .31) +
                 .21 * np.sin(3*p) + .09 * np.sin(5*p)) * (1. + .08*np.sin(phase))
        return (motor + .61 * v.grain(123, 66) + .21 * v.grain(319, 168)
                + .085 * v.grain(1430, 844) * (1. + .09*np.cos(3*phase)))
    wash = .37 + .18 * np.sin(2 * phase + 2) + .16 * np.sin(3 * phase + .1) + .06 * np.cos(7 * phase)
    return (.34 * v.grain(151, 116) + .19 * v.grain(425, 318)
            + wash * (.62 * v.grain(726, 535) + .17 * v.grain(3100, 1660))
            + .1 * np.sin(904 * phase + .12 * np.sin(7 * phase)))


def contact(key):
    v = Voice(key, {"wheel": 1.66, "hatch": .94, "steelplate": 1.24,
                    "haulscrape": .57, "haulcloth": .58, "loader": .235}.get(key, .39))
    if key == "haulclip":
        return (v.rush(0., .11, 520, 1700)*.32 + .65*v.knock(.037, 1.6) +
                .45*v.knock(.059, 1.1) + .17*v.ring(.04, .06, [(1910,.85), (3160,.53)]))
    if key in ("haulscrape", "haulcloth"):
        t = v.t
        d = .49
        rub = np.sin(np.pi * np.minimum(t / d,1.))**1.4
        rough = .75 + np.clip(v.grain(61,24), -2., 2.) * .17
        if key == "haulcloth":
            return rub * rough * (.91*v.grain(270,190)+.37*v.grain(1270,819)+.13*v.grain(3900,1710)) + .25*v.knock(.19,.72)
        a = rub*rough*(.65*v.grain(139,80)+.63*v.grain(403,269)+.31*v.grain(1450,710))
        for k in range(14):
            a += v.knock(v.roll(.05,.44),v.roll(.43,.89)) * v.roll(.17,.53)
        return a
    if key == "wheel":
        a = v.rush(.008, .21, 243, 1377) * .28 + .55 * v.knock(.047, .94)
        for k in range(13):
            t=.785 - np.arcsin((6-k)/6) * .43
            a += .25*v.knock(t,.69*v.roll()) + .15*v.rush(t,.21,228,610)
            a += .057*v.ring(t,.085,[(v.roll()*714,.48),(v.roll()*406,.86)])
        return a
    if key == "wheelstop":
        return v.knock(.002,.59) + .45*v.knock(.047,.76) + .5*v.ring(.017,.093,[(145,.86),(347,.67)])
    if key == "hatch":
        t = v.t
        slide = np.sin(np.pi * np.clip((t-.03)/.69,0.,1.))
        return (.76*v.knock(.01,.65) + .64*v.knock(.68,.44) + .3*v.knock(.73,1.04)
                + (.4*v.grain(194,120) + .095*v.grain(1207,640)
                   + .14*np.sin(TAU*(t*87-5.*np.cos(4*t)))) * slide
                + v.ring(.69,.065,[(97,.58),(189,.35),(282,.18)]))
    if key == "steelplate":
        return (.59*v.knock(.002,1.29) + .49*v.knock(.014,.57) +
                v.ring(.003,.24,[(346,.54),(592,.33),(960,.15),(1089,.25),(1527,.16),(2621,.09)])
                + v.ring(.006,.074,[(2217,.41),(3957,.27),(5110,.11)])
                + .23*v.rush(.13,.26,275,749))
    if key == "loader":
        return (.41*v.rush(.004,.1,887,3100) + .59*v.knock(.028,1.68) +
                .32*v.knock(.055,.89) + v.ring(.035,.037,[(1488,.09),(2887,.12)]))
    raise KeyError(key)


def thrown(key):
    v = Voice(key, {"wakecast":1.86, "flashcast":.92, "searing":1.4, "casthit":.26}[key])
    if key == "searing":
        # Short, low level hearing wash. No continuous piercing test tone.
        return (.38*v.rush(.01,1.03,480,1060) +
                v.hit(.01,.38,.044) * (.17*v.grain(1542,82)+.1*v.grain(2459,122)))
    if key == "casthit":
        return (.62*v.knock(.001,.53)+.18*v.knock(.033,1.22)+.12*v.rush(.01,.23,713,2420) +
                v.ring(.002,.046,[(442,.45),(718,.12),(1682,.18)]))
    if key == "flashcast":
        return (.63*v.grain(3060,1990)*v.hit(.001,.036) +
                .75*v.grain(430,290)*v.hit(.002,.065) +
                .49*v.ring(.003,.037,[(184,.74),(125,.63)]) +
                .42*v.rush(.019,.42,660,2800) + .16*v.rush(.115,.6,320,720))
    power = v.hit(.002,.065) * v.grain(1710,1240)
    pressure = v.hit(.006,.162) * (.93*v.grain(168,100) + .8*v.grain(95,38))
    chest = 1.23*np.sin(TAU * (56*v.t + .67*(1-np.exp(-v.t*34)))) * v.hit(.005,.149)
    returns = (.68*v.rush(.056,.41,260,510) + .5*v.rush(.125,.47,131,454) +
               .37*v.rush(.216,.97,96,210) + .26*v.rush(.37,.95,80,330))
    chips = sum(.088*v.knock(at,v.roll(.63,1.51)) for at in (.151,.211,.308,.39,.449,.624,.734,.92))
    return np.tanh(.53*(power+pressure+chest+returns+chips))


def build(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    dry = {}
    for key in ALL:
        if key in BANK:
            a, peak = report(key), .92
        elif key in AIR:
            a, peak = return_path(key), .69
        elif key in BED:
            a, peak = habitat(key), .78
        elif key in CAST:
            a, peak = thrown(key), .53 if key=='searing' else .86
        else:
            a, peak = contact(key), .75
        a -= a.mean()
        if key not in BED:
            a[:8] *= np.linspace(0, 1, 8)
            a[-816:] *= np.linspace(1, 0, 816)
        a *= peak / np.max(np.abs(a))
        rms = np.sqrt(np.mean(a*a))
        assert np.all(np.isfinite(a)) and .014 < rms < .3, (key, rms)
        if key in BANK:
            dry[key] = a
            assert np.sqrt(np.mean(a[:1920]**2)) > 4*rms/3
            assert np.sqrt(np.mean(a[4800:9600]**2)) > .01
        if key in BED:
            assert abs(a[-1]-a[0]) < 5*np.std(np.diff(a))
        with wave.open(str(out/('S_'+key+'.wav')), 'wb') as f:
            f.setparams((1,2,R,0,'NONE',''))
            f.writeframes(np.rint(a*32767).astype('<i2').tobytes())
        print(key, "%.3fs rms %.3f"%(len(a)/R, rms))
    corr = np.corrcoef(list(dry.values())) - np.identity(len(BANK))
    assert np.max(abs(corr)) < .75
    print("PULSE_MIX_OK",len(ALL),"max correlation %.3f"%np.max(abs(corr)))


if __name__ == "__main__":
    build(sys.argv[1])
