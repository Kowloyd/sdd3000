"""Small synthesised instruments, so the demo contains no third-party samples."""
import numpy as np
from scipy.signal import lfilter, butter, sosfilt
FS = 48000; rng = np.random.default_rng(3)
hz = lambda n: 440 * 2 ** ((n - 69) / 12)
def bp(x, lo, hi, o=2): return sosfilt(butter(o, [lo, hi], 'band', fs=FS, output='sos'), x)
def lp(x, f, o=2): return sosfilt(butter(o, f, fs=FS, output='sos'), x)
def hp(x, f, o=2): return sosfilt(butter(o, f, 'high', fs=FS, output='sos'), x)

def place(events, seconds):
    out = np.zeros(int(seconds * FS))
    for t, s in events:
        i = int(t * FS); s = s[:max(0, len(out) - i)]; out[i:i + len(s)] += s
    return out

def pluck(note, dur, vel=1.0, bright=.55, damp=.9975, muted=False):
    f = hz(note); n = int(dur * FS); period = FS / f - .5 * 1; N = int(period); frac = period - N
    burst = lp(rng.uniform(-1, 1, N + 1), 2500 + 6000 * bright * vel, 1)
    x = np.zeros(n); x[:N + 1] = burst - burst.mean()
    d = int(N * .17); x[d:] -= .8 * x[:-d]
    g = damp ** (110 / f * 1.0) if not muted else .93
    loop = np.convolve([1 - frac, frac], [.5 + .0 * bright, .5]) * g
    a = np.zeros(N + 4); a[0] = 1; a[N:N + 3] = -loop
    y = lfilter([1], a, x); rel = int(.03 * FS)
    y[-rel:] *= np.linspace(1, 0, rel); return y * vel

def cabinet(x, top=5200): return lp(hp(x, 90), top, 2) + .5 * bp(x, 1800, 3400, 1)

def guitar(notes, seconds, top=5200, **k):
    return cabinet(place([(t, pluck(n, d, v, **k)) for t, n, d, v in notes], seconds), top)

def strum(t, chord, d, v=.8, gap=.012): return [(t + i * gap, n, d, v * (1 - .04 * i)) for i, n in enumerate(chord)]

def epiano(notes, seconds):
    ev = []
    for t, n, d, v in notes:
        s = np.arange(int((d + .3) * FS)) / FS; f = hz(n)
        e = np.exp(-s * 1.5) * np.minimum(1, s / .002) * np.where(s > d, np.exp(-(s - d) * 25), 1)
        ev.append((t, v * e * (np.sin(2*np.pi*f*s + 1.3 * v * np.exp(-s*4) * np.sin(2*np.pi*f*s)) + .22 * np.exp(-s * 18) * np.sin(2*np.pi*f*7.02*s))))
    return place(ev, seconds)

def saw(f, n, ph=0.):
    p = np.cumsum(np.broadcast_to(f, n) / FS) + ph; out = np.zeros(n); top = int(9000 / np.max(f))
    for k in range(1, min(top, 45) + 1): out += np.sin(2*np.pi*k*p) / k
    return out * .6

def pad(chords, seconds, cut=2600):
    ev = []
    for t, ch, d in chords:
        n = int((d + .9) * FS); s = np.arange(n) / FS
        e = np.minimum(1, s / .35) * np.where(s > d, np.exp(-(s - d) * 5), 1); y = np.zeros(n)
        for m in ch:
            for det in (-.06, .05): y += saw(hz(m + det), n, rng.random())
        ev.append((t, lp(y, cut) * e / len(ch)))
    return place(ev, seconds)

def lead(notes, seconds, cut=3200):
    ev = []
    for t, n, d, v in notes:
        L = int((d + .08) * FS); s = np.arange(L) / FS; f = hz(n) * (1 + .005 * np.sin(2*np.pi*5.4*s) * np.minimum(1, s / .35))
        y = saw(f, L) - .5 * saw(f, L, .4); e = np.minimum(1, s / .008) * np.where(s > d, np.maximum(0, 1 - (s - d) / .08), 1)
        ev.append((t, lp(y, cut) * e * v))
    return place(ev, seconds)

def voice(notes, seconds):
    ev = []
    for t, n, d, v, vowel in notes:
        L = int(d * FS); s = np.arange(L) / FS; f = hz(n) * (1 + .009 * np.sin(2*np.pi*5.2*s) * np.minimum(1, s / .4) - .05 * np.exp(-s * 25))
        src = saw(f, L) + .05 * rng.normal(size=L); fm = dict(a=(750, 1150, 2700), o=(480, 850, 2600), e=(500, 1800, 2550))[vowel]
        y = sum(g * bp(src, c * .92, c * 1.09, 1) for c, g in zip(fm, (1, .7, .35))) + .12 * lp(src, 400)
        ev.append((t, y * v * np.minimum(1, s / .06) * np.minimum(1, (d - s) / .1)))
    return place(ev, seconds)

def kick():
    s = np.arange(int(.35 * FS)) / FS; return np.sin(2*np.pi*(48*s + 16*(1-np.exp(-s*32))/1.0*.25*4/4)) * np.exp(-s * 11) + .25*np.exp(-s*400)
def snare():
    s = np.arange(int(.25 * FS)) / FS; return .55*np.sin(2*np.pi*185*s)*np.exp(-s*24) + .6*hp(rng.normal(size=len(s)), 1500)*np.exp(-s*19)*.6
def hat(o=False):
    s = np.arange(int((.3 if o else .07) * FS)) / FS; return .3*hp(rng.normal(size=len(s)), 7000)*np.exp(-s*(11 if o else 65))
def rim():
    s = np.arange(int(.06 * FS)) / FS; return .8*(np.sin(2*np.pi*1720*s)+.6*np.sin(2*np.pi*2480*s))*np.exp(-s*95)

def drums(pattern, bpm, bars, tail=0):
    step = 60 / bpm / 4; ev = []
    for b in range(bars):
        for sound, hits in pattern.items():
            for i, c in enumerate(hits):
                if c != '.': ev.append(((b * 16 + i) * step, dict(k=kick, s=snare, h=hat, o=lambda: hat(True), r=rim)[sound]() * (1 if c == 'x' else .5)))
    return place(ev, bars * 16 * step + tail)

def bass(notes, seconds): return lp(guitar(notes, seconds, top=1800, bright=.25, damp=.999), 1200) * 1.4
