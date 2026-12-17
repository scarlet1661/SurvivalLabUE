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

    def spray(self, levels, decays, rise=.0003):
        # Octave bands from 62 Hz up. Each one dies at its own rate, the top
        # first, which is what separates a discharge from a puff of noise.
        n = len(self.t)
        f = np.maximum(np.fft.rfftfreq(n, 1 / R), 1.)
        out = np.zeros(n)
        for k, (level, decay) in enumerate(zip(levels, decays)):
            sig = np.fft.rfft(self.rng.standard_normal(n))
            sig *= np.exp(-.5 * (np.log2(f / (62.5 * 2**k)) / .42) ** 2)
            sig[f < 33] = 0.
            x = np.fft.irfft(sig, n=n)
            out += 10**(level / 20) * x / np.std(x) * self.hit(0., decay, rise)
        return out

    def blast(self, when, width):
        # Pressure jump, then the short negative phase behind it.
        u = (self.t - when) / width
        return np.where(u < 0, 0., (1 - u) * np.exp(-np.maximum(u, 0.)))

    def clack(self, at, modes, weight, grit):
        # Steel on steel: inharmonic partials under a very short contact.
        bars = [(f * self.roll(.985, 1.015), a * self.roll(.75, 1.25)) for f, a in modes]
        return weight * (self.ring(at, .006, bars[1:], .00012) + self.ring(at, .013, bars[:1], .0003) +
                         .5 * self.grain(grit, .5 * grit) * self.hit(at, .0035, .0001))

    def knock(self, at, pitch=1.):
        return (self.ring(at, .033, [(pitch * 272, .39), (pitch * 541, .23), (pitch * 1299, .13)]) +
                self.hit(at, .0078, .00017) * (self.grain(3220, 2000) * .53 + self.grain(555, 450)))


# Light, general and heavy rifle. Blast width ms, chest note and its length,
# octave levels in dB from 62 Hz to 8 kHz, their decay scale, bolt travel to the
# rear stop and back into battery, receiver partials, contact grit, loudness.
RIFLES = {
    "a": (.23, 148, .015, (-32, -22, -14, -10, -8, -5.5, -4.5, -7), .74, .027, .058,
          ((1240, .5), (2380, .55), (3910, .4), (6120, .22)), 5200, .35, -16.4),
    "b": (.40, 104, .026, (-25, -16, -10, -7.5, -8, -8.5, -9.5, -13), 1., .036, .079,
          ((640, .6), (1430, .5), (2560, .33), (4020, .16)), 3000, .248, -16.2),
    "c": (.62, 63, .046, (-15, -9.5, -8.5, -10, -11, -9.5, -9.5, -12.5), 1.42, .049, .112,
          ((310, .8), (790, .5), (1660, .34), (2890, .18)), 1700, .269, -16.0),
}


def report(key):
    # Order of events at the shoulder: pressure jump, its bounce off the
    # ground, burning gas, then the bolt. Takes move all of them slightly.
    wide, note, chest, tone, long, rear, home, steel, grit, metal, _ = RIFLES[key[6]]
    v = Voice(key, .62)
    t = v.t
    wide *= .001 * v.roll(.92, 1.08)
    note *= v.roll(.975, 1.025)
    tilt = v.rng.uniform(-1.1, 1.1)
    tone = [g + v.rng.uniform(-.62, .62) + tilt * (k - 3.5) / 3.5 for k, g in enumerate(tone)]
    gas = [long * d for d in (.040, .032, .025, .018, .0125, .0088, .0062, .0042)]
    front = 5.6 * v.blast(.0004, wide)
    shot = front + 1.16 * v.spray(tone, gas, .00010)
    # The first crack scatters back from several distances before the action
    # closes. Use a different diffuse return for each receiver profile.
    wavelet = Voice(key[:7] + '-scatter', .62)
    kick = {'a':(3270,7020), 'b':(1650,4000), 'c':(590,1650)}[key[6]]
    channel = (.75*wavelet.grain(kick[0], .64*kick[0]) + .56*wavelet.grain(kick[1], .66*kick[1]))
    shot += channel * (1.01 * wavelet.hit(.0007, .0053*long, .00013) +
                       .48 * wavelet.hit(.0038, .008*long, .0005) +
                       .11 * wavelet.hit(.0170, .011*long, .0016))
    # Keep the diffuse low-mid layer independent of the take's early reflections.
    bass = Voice(key[:7] + '-bloom', .62)
    spread = {'a': (-14,-7,-3,-2,-5,-10,-18,-26),
              'b': (-6,-2,-1,-4,-8,-14,-21,-30),
              'c': (-2,-1,-3,-6,-9,-12,-19,-25)}[key[6]]
    shot += {'a':.248, 'b':.315, 'c':.415}[key[6]] * bass.spray(spread, [long**.63 * g for g in (.054,.048,.042,.032,.019,.011,.008,.006)], .003)
    sweep = note * (t + .011 * -np.expm1(-t / .009))
    shot += .27 * np.sin(TAU * sweep) * v.hit(.0011, chest, .0016)
    body = shot.copy()
    for delay, level, top in ((.0052, .43, 5400), (.0113, -.24, 3750), (.0207, .18, 2400), (.0380, .095, 1560)):
        n = round(R * delay * v.roll(.87, 1.13))
        body[n:] += level * v.roll(.8, 1.2) * soften(shot, top)[:-n]
    # The quiet run-out fills the gap between shots without a second thump.
    body += .104 * v.spray((-12, -8, -5, -3, -3, -5, -11, -18), [.16 * long**.5 * g for g in (1, .95, .85, .7, .55, .42, .3, .2)], .012)
    # Irregular, filtered early reflections behind the report. Fill the
    # interval following the crack without replaying the initial impulse.
    scattered = wavelet.spray((-16, -12, -8, -6, -5, -3, -7, -14),
                               (.12,.12,.115,.110,.089,.072,.055,.036),.008)
    body += .10 * scattered * (.55 + 1.25 * wavelet.hit(.052,.074,.013))
    # Bolt sounds sit in the space the gas leaves, not on top of the blast.
    rear *= v.roll(.93, 1.07)
    home *= v.roll(.94, 1.06)
    body += metal * v.clack(rear, steel, .72 * v.roll(.8, 1.2), grit)
    body += metal * v.clack(home, [(f * .86, a) for f, a in steel], v.roll(.85, 1.15), .7 * grit)
    body += .22 * metal * v.clack(home + .0085 * v.roll(), [(f * 1.31, a) for f, a in steel], v.roll(.6, 1.2), 1.2 * grit)
    return body


def soften(a, top):
    f = np.fft.rfftfreq(2 * len(a), 1 / R)
    return np.fft.irfft(np.fft.rfft(a, 2 * len(a)) / (1 + (f / top) ** 2), 2 * len(a))[:len(a)]


def return_path(key):
    # Every return is the same short discharge, filtered by what it crossed.
    # Apron: open ground, then a late wash off the ridge. Canopy: a low roof,
    # dense and bright at once, gone early. Tidewall: two facing concrete walls.
    walls, wash, share, decay, rise, length = {
        "apron": (((.058, .72, 1700), (.103, .30, 1200), (.247, .34, 760), (.311, .22, 640), (.462, .18, 500)),
                  (-16, -10, -5, -3, -4, -9, -19, -32), .245, (.32, .34, .34, .28, .22, .15, .07, .05), .045, 1.22),
        "canopy": (((.011, .62, 6200), (.019, .55, 5200), (.028, .48, 4800), (.041, .40, 3900), (.057, .31, 3300), (.079, .22, 2700)),
                   (-17, -9, -5, -3, -2.5, -4, -8, -15), .27, (.12, .15, .17, .175, .16, .125, .085, .05), .006, .98),
        "tidewall": (((.052, .60, 2500), (.118, .52, 2000), (.183, .40, 1600), (.249, .29, 1300), (.316, .21, 1050), (.383, .14, 850)),
                     (-17, -10, -6, -4, -4, -7, -15, -25), .24, (.24, .28, .28, .245, .20, .145, .075, .05), .034, 1.22),
    }[key]
    v = Voice(key, length)
    t = v.t
    shot = .8 * v.blast(.0004, .0005) + .8 * v.spray((-14, -8, -6, -6, -7, -9, -12, -17), (.022, .020, .017, .013, .010, .007, .005, .004))
    a = np.zeros_like(t)
    for at, level, top in walls:
        # Rough surfaces spread one return over several milliseconds.
        for k in range(5):
            n = round(R * (at * v.roll(.985, 1.015) + k * .0023 * v.roll(.6, 1.4) * (1 + at * 9)))
            a[n:] += level * (.62, .5, .38, .27, .18)[k] * v.roll(.8, 1.2) * soften(shot, top)[:len(t) - n]
    a += share * v.spray(wash, decay, rise)
    if key == "canopy":
        a += .10 * v.ring(.013, .085, [(173, .5), (291, .4), (468, .3), (757, .2)], .004)
    return a


def loud(a):
    # ITU-R BS.1770 weighting over the loudest 400 ms.
    n = 2 * (len(a) + round(.4 * R))
    z = np.exp(-1j * TAU * np.fft.rfftfreq(n, 1 / R) / R)
    gain = ((1.53512485958697 - 2.69169618940638*z + 1.19839281085285*z*z) / (1 - 1.69065929318241*z + .73248077421585*z*z) *
            (1 - z)**2 / (1 - 1.99004745483398*z + .99007225036621*z*z))
    total = np.cumsum(np.r_[0., np.fft.irfft(np.fft.rfft(a, n) * gain, n)**2])
    w = round(.4 * R)
    return -.691 + 10 * np.log10(np.max(total[w:] - total[:-w]) / w)


def finish(key, a):
    # Equal loudness at a fixed peak. Only the drive moves, so no take or
    # rifle wins by level and the first millisecond stays the highest point.
    goal, peak = (RIFLES[key[6]][-1], .92) if key in BANK else ({"apron": -17.2, "canopy": -15.0, "tidewall": -16.3}[key], .69)
    a = a - a.mean()
    a = a / np.max(np.abs(a))
    low, high = .2, 30.
    for _ in range(26):
        drive = (low * high) ** .5
        x = np.tanh(drive * a)
        x *= peak / np.max(np.abs(x))
        low, high = (drive, high) if loud(x) < goal else (low, drive)
    return x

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
        if key in BANK + AIR:
            a = finish(key, a)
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
