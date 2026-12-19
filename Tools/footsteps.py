"""Footfalls on three more surfaces. Original: synthesised from seeded noise, short grains and damped
modes. No recordings, downloads or models. Needs Python 3 and NumPy.
python -I -B -X utf8 Tools/footsteps.py [OUT_DIR]        (default: Import)
Writes OUT_DIR/Audio/S_gravel0-3, S_plate0-3, S_plank0-3 (32 kHz, mono, 16-bit PCM, like Import/Audio/S_sole*)
and OUT_DIR/treads.json.

gravel  outdoor crushed stone: the heel beds in softly, stones crunch under the heel and again as the toe rolls on,
        a few chips settle afterwards
plate   hollow steel walkway plate: rubber heel on steel over a cavity, a short low boom, one or two rattle ticks as the
        plate settles in its frame, toe contact and fine grit
plank   indoor floorboards on joists: dry heel knock and smaller toe knock, slight board give, dust and a shoe-upper rustle
Concrete keeps S_sole0-3 and water keeps S_wade0-3; neither is touched here.
Every file is set to the mean loudness of S_sole0-3 (TARGET), so the game's footfall gain applies unchanged."""
import sys, json, wave, hashlib
from pathlib import Path
import numpy as np

R = 32000
SURFACES = ('gravel', 'plate', 'plank')
TARGET = -20.30     # LUFS, highest 400 ms momentary (BS.1770 K weighting): the mean of Import/Audio/S_sole0-3
PEAK = .91          # the existing footfalls are peak-normalised to .91; nothing here may exceed it
SECONDS = dict(gravel=(.34, .39), plate=(.33, .37), plank=(.29, .33))


def weight(a):
    """BS.1770 K weighting, its published 48 kHz coefficients evaluated at the physical frequency."""
    n = 2 * len(a); f = np.fft.rfftfreq(n, 1 / R); z = np.exp(-2j * np.pi * f / 48000)
    h = ((1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1 - 1.69065929318241 * z + .73248077421585 * z * z) *
         (1 - 2 * z + z * z) / (1 - 1.99004745483398 * z + .99007225036621 * z * z))
    return np.fft.irfft(np.fft.rfft(a, n) * h, n)[:len(a)]


def loudness(a, window=.4):
    """Highest 400 ms momentary loudness, LUFS."""
    k = np.square(weight(np.r_[a, np.zeros(round(R * window))])); c = np.cumsum(np.r_[0, k]); n = round(R * window)
    return float(-.691 + 10 * np.log10(max(1e-12, np.max(c[n:] - c[:-n]) / n)))


def truepeak(a):
    n = len(a); return float(np.max(np.abs(np.fft.irfft(np.fft.rfft(a), 4 * n) * 4)))


def timing(a):
    """Onset (first sample above 10 % of the peak) and peak time, ms."""
    p = np.abs(a); top = p.max(); return float(np.argmax(p > .1 * top) / R * 1000), float(np.argmax(p) / R * 1000)


def tone(rand, n, lo, hi):
    """Band-limited noise with unit rms: smooth high-pass at lo (none if 0), smooth low-pass at hi."""
    f = np.fft.rfftfreq(2 * n, 1 / R)
    g = np.exp(-(f / hi) ** 2) * ((1 - np.exp(-(f / lo) ** 2)) if lo else 1)
    x = np.fft.irfft(np.fft.rfft(rand.normal(size=2 * n)) * g, 2 * n)[:n]
    return x / (x.std() + 1e-12)


def env(t, t0, rise, decay):
    u = np.maximum(t - t0, 0)
    return np.where(t > t0, (1 - np.exp(-u / rise)) * np.exp(-u * decay), 0.)


def modes(rand, t, t0, freqs, decays, amps, rise):
    """Damped partials struck at t0 with unrelated phases (a heel is not a point hammer); rise softens the strike."""
    u = np.maximum(t - t0, 0); out = np.zeros_like(t)
    for f, d, a in zip(freqs, decays, amps):
        out += a * np.exp(-u * d) * np.sin(2 * np.pi * f * u + rand.uniform(0, 2 * np.pi))
    return out * (t > t0) * (1 - np.exp(-u / rise))


def grains(x, rand, times, amps, flo, fhi, dlo, dhi):
    """Stone, grit and nail clicks: each a pair of very short inharmonic partials, 0.2 ms rise."""
    for t0, a in zip(times, amps):
        k = int(t0 * R)
        if k >= len(x): continue
        d = rand.uniform(dlo, dhi); f = np.exp(rand.uniform(np.log(flo), np.log(fhi)))
        L = min(len(x) - k, int(R * 7 / d) + 1); u = np.arange(L) / R
        s = np.sin(2 * np.pi * f * u + rand.uniform(0, 2 * np.pi)) + .6 * np.sin(2 * np.pi * f * rand.uniform(1.37, 2.31) * u + rand.uniform(0, 2 * np.pi))
        x[k:k + L] += a * np.exp(-u * d) * (1 - np.exp(-u * R / 6)) * s


def heel(rand, n, t, t0, a, decay=18):
    """The shoe's own weight, the band where S_sole carries its energy."""
    return a * tone(rand, n, 110, 380) * env(t, t0, .005, decay)


def upper(rand, n, t, at, a):
    """The shoe upper flexing as the foot rolls off: a soft broadband rustle, no pitch."""
    return a * tone(rand, n, 1500, 6000) * env(t, at, .02, 14)


def gravel(rand, n, t):
    t0 = .008 + .004 * rand.random(); toe = t0 + rand.uniform(.07, .1)
    x = heel(rand, n, t, t0, .42) + heel(rand, n, t, toe, .24, 26)
    x += .2 * tone(rand, n, 400, 1800) * (env(t, t0, .003, 28) + .6 * env(t, toe, .004, 34))       # stones shifting in the bed
    g = np.zeros(n)
    h = t0 + rand.gamma(2., .013, rand.integers(95, 135)); grains(g, rand, h, np.minimum(rand.lognormal(-1.9, .5, len(h)), .3), 900, 6000, 500, 2200)
    o = toe + rand.gamma(2., .009, rand.integers(45, 70)); grains(g, rand, o, .75 * np.minimum(rand.lognormal(-1.9, .5, len(o)), .3), 900, 6000, 500, 2200)
    s = toe + rand.uniform(.04, .22, rand.integers(6, 12)); grains(g, rand, s, .3 * rand.lognormal(-1.9, .5, len(s)), 1200, 5000, 700, 2000)
    return x + g + .035 * tone(rand, n, 1200, 4500) * env(t, t0 + .02, .015, 22) + upper(rand, n, t, toe + .03, .03)


def plate(rand, n, t):
    t0 = .008 + .004 * rand.random(); toe = t0 + rand.uniform(.062, .095)
    ratios = np.array([1, 1.52, 2.27, 2.61, 3.43, 4.08, 4.95, 5.6, 6.8, 8.1, 9.7, 11.9, 14.6, 17.2, 21.3, 26.])
    fs = rand.uniform(175, 205) * ratios * rand.uniform(.97, 1.03, len(ratios))
    fs = np.r_[fs, fs[0] * rand.uniform(3.2, 40, 24)]                                           # the dense upper modes of a steel plate
    ds = 42 * (fs / 165) ** .55 * rand.uniform(.85, 1.15, len(fs)); fc = rand.uniform(2200, 3000)
    boom, db = rand.uniform(112, 132), rand.uniform(16, 20)                                     # the cavity under the plate
    x = modes(rand, t, t0, np.r_[boom, fs], np.r_[db, ds], np.r_[.55, rand.uniform(.5, 1, len(fs)) * np.where(np.arange(len(fs)) < 16, 1, .5) / (1 + (fs / fc) ** 2)], .003)
    x += .6 * modes(rand, t, toe, np.r_[boom, fs], np.r_[db * 1.1, ds * 1.1], np.r_[.45, rand.uniform(.5, 1, len(fs)) / (1 + (fs / (1.3 * fc)) ** 2)], .0025)
    x += heel(rand, n, t, t0, .38, 20)                                                          # the heel itself
    tick = t0 + rand.uniform(.012, .028)                                                        # plate settles in its frame
    x += .18 * tone(rand, n, 1500, 7000) * env(t, tick, .0003, 700)
    if rand.random() > .5: x += .11 * tone(rand, n, 1500, 7000) * env(t, tick + rand.uniform(.006, .012), .0003, 800)
    g = np.zeros(n)
    for c, k in ((t0, rand.integers(14, 22)), (toe, rand.integers(10, 16))):
        w = c + rand.gamma(1.5, .006, k); grains(g, rand, w, rand.lognormal(-3., .5, k), 2500, 8500, 1500, 4000)
    s = toe + rand.uniform(.04, .24, rand.integers(5, 10)); grains(g, rand, s, .3 * rand.lognormal(-3., .5, len(s)), 3000, 9000, 1500, 4000)
    x += g + .03 * tone(rand, n, 2500, 8000) * env(t, toe + .005, .004, 45)                    # grit under the toe
    return x + .025 * tone(rand, n, 1200, 4500) * env(t, t0 + .02, .015, 22) + upper(rand, n, t, toe + .03, .055)


def plank(rand, n, t):
    t0 = .008 + .004 * rand.random(); toe = t0 + rand.uniform(.07, .1)
    ratios = np.array([1, 2.12, 2.9, 3.7, 4.9, 6.3, 8., 10.3, 13.1, 16.4, 21., 27.])
    fs = rand.uniform(220, 260) * ratios * rand.uniform(.97, 1.03, len(ratios))                 # the board's own bending modes
    ds = 45 * (fs / 220) ** .6 * rand.uniform(.85, 1.15, len(fs)); fc = rand.uniform(1200, 1500)
    joist, dj = rand.uniform(88, 102), rand.uniform(45, 55)                                      # the void under the boards
    x = modes(rand, t, t0, np.r_[joist, fs], np.r_[dj, ds], np.r_[.25, rand.uniform(.5, 1, len(fs)) / (1 + (fs / fc) ** 2)], .0022)
    x += .5 * modes(rand, t, toe, np.r_[joist, fs], np.r_[dj, ds], np.r_[.2, rand.uniform(.5, 1, len(fs)) / (1 + (fs / fc) ** 2)], .0018)
    x += heel(rand, n, t, t0, .36, 20) + .1 * tone(rand, n, 800, 3500) * env(t, t0, .0002, 900)
    x += .06 * tone(rand, n, 60, 200) * env(t, t0 + .004, .02, 14)                              # the board gives a little
    g = np.zeros(n)
    for c, k in ((t0, rand.integers(8, 14)), (toe, rand.integers(6, 10))):
        w = c + rand.gamma(1.5, .007, k); grains(g, rand, w, rand.lognormal(-3.2, .5, k), 2500, 8000, 1500, 3500)
    if rand.random() > .5: grains(g, rand, [toe + rand.uniform(.03, .07)], [.07], 1200, 4000, 1000, 1500)   # a nail shifts
    s = toe + rand.uniform(.04, .22, rand.integers(4, 8)); grains(g, rand, s, rand.lognormal(-3.4, .5, len(s)), 2500, 8000, 1500, 3500)
    return x + g + .035 * tone(rand, n, 1200, 4500) * env(t, t0 + .02, .015, 22) + upper(rand, n, t, toe + .03, .06)


def finish(x):
    n = len(x); f = np.fft.rfftfreq(2 * n, 1 / R)
    x = np.fft.irfft(np.fft.rfft(x, 2 * n) * (1 - np.exp(-(f / 28) ** 2)), 2 * n)[:n]           # nothing below 28 Hz, no DC
    x = x - x.mean()
    a, b = round(R * .0006), round(R * .016)
    x[:a] *= np.linspace(0, 1, a); x[-b:] *= .5 + .5 * np.cos(np.linspace(0, np.pi, b))
    x = x - x.mean(); x *= 10 ** ((TARGET - loudness(x)) / 20); x[0] = x[-1] = 0
    assert np.isfinite(x).all()
    return x


def make(surface, index):
    """Draw the variant from its own seed; a draw whose true peak at TARGET would pass .9 is replaced by the next draw."""
    for draw in range(64):
        rand = np.random.default_rng([0xF007, SURFACES.index(surface), index, draw])
        n = round(R * rand.uniform(*SECONDS[surface])); t = np.arange(n) / R
        x = finish(globals()[surface](rand, n, t))
        if truepeak(x) <= .9: return x, draw
    raise RuntimeError('no draw under the peak limit: %s%d' % (surface, index))


def pcm(x): return np.rint(np.clip(x, -1, 1) * 32767).astype('<i2')


def write(path, x):
    with wave.open(str(path), 'wb') as w:
        w.setparams((1, 2, R, 0, 'NONE', 'not compressed')); w.writeframes(pcm(x).tobytes())


def main(root):
    out = root / 'Audio'; out.mkdir(parents=True, exist_ok=True); files = []
    for s in SURFACES:
        for i in range(4):
            x, draw = make(s, i); path = out / ('S_%s%d.wav' % (s, i)); write(path, x); q = pcm(x) / 32768.
            on, pk = timing(q)
            files.append(dict(cue='%s%d' % (s, i), surface=s, seed=[0xF007, SURFACES.index(s), i, draw], file='Audio/' + path.name, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                              seconds=round(len(q) / R, 4), lufs=round(loudness(q), 2), peak=round(float(np.abs(q).max()), 3),
                              truepeak=round(truepeak(q), 3), onset_ms=round(on, 1), peak_ms=round(pk, 1)))
            print('%-8s %.3f s  %.2f LUFS  peak %.3f  onset %.1f ms  peak at %.1f ms' % (files[-1]['cue'], len(q) / R, files[-1]['lufs'], files[-1]['peak'], on, pk))
    manifest = dict(rate=R, format='PCM 16-bit mono', loudness_target_lufs=TARGET, peak_limit=PEAK,
                    surfaces=dict(
                        concrete=dict(cue='sole', files='Import/Audio/S_sole0-3.wav（保留原样）', gain=1.0, note='现有水泥、沥青、室内硬地'),
                        gravel=dict(cue='gravel', gain=1.0, note='户外碎砾、碎石路肩、铁道道砟'),
                        plate=dict(cue='plate', gain=1.0, note='空心钢板：走道板、舱口盖、栈桥、集装箱顶'),
                        plank=dict(cue='plank', gain=1.0, note='室内木板：木地板、木楼梯、木栈道'),
                        water=dict(cue='wade', files='Import/Audio/S_wade0-3.wav（保留原样）', note='按现有方式叠加在任一地表之上')),
                    rule='与 sole 同一调用：Cue(<cue>%d, Force*(1-.56*Water), .944+.024*(Sole%5))，<cue> 由脚下地表决定；fold 与 wade 层不变',
                    files=files)
    (root / 'treads.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=1), 'utf-8')
    print('FOOT_GEN OK', len(files), 'files ->', root)


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / 'Import')
