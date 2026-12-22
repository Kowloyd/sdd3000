"""Offline Python prototype of the complete unit, for listening before the C++ exists.

Phases 1-3 repeat the plugin's equations (same component values, same converter).
Feedback, HIGH/LOW, INV, HOLD and modulation are a PREVIEW of Phases 4-5: the plugin
does not contain them yet. Classification of each choice: docs/AUTHENTICITY.md.
"""
import numpy as np
from scipy.signal import lfilter, resample_poly

FS = 48000
NOMINAL, SLOWEST, FASTEST = 64000.0, 40000.0, 78000.0   # service manual p.15 (provisional depth)
VOLTS, SWING, MEMORY = 13.798, 12.297, 65536
PI2 = 2 * np.pi

# ---- circuits -------------------------------------------------------------------
def pre(f):
    s = 1j * PI2 * f
    return 1 / (1 / 43e3 + s * 47e-12) * (1 / 43e3 + 1 / (22e3 + 1 / (s * 1e-9)))

def de(f):
    s = 1j * PI2 * f
    z = 1 / (1 / (510 + 1 / (s * 47e-9)) + 1 / 13e3)
    return z / (1200 + z) * 16 / 13

# Feedback network into the summing amplifier. R12 = 2.2k: with VR1 trimmed so that
# oscillation starts at 7, this mirrors the input pre-emphasis; 22k would not.
VR1 = 43e3 / (10 / 7) - 20e3
def feedback_net(f, r12=2.2e3):
    s = 1j * PI2 * f
    z = VR1 + 1 / (1 / 20e3 + 1 / (r12 + 1 / (s * 3.3e-9)))
    return 1 / (1 / 43e3 + s * 47e-12) / z

ANTI_ALIAS = [(13e3, 1.5e-9, 1e-9), (13e3, 1e-9, 680e-12), (10e3, 2.7e-9, 330e-12), (10e3, 6.8e-9, 120e-12)]
RECON = [(13e3, 1e-9, 680e-12), (10e3, 1e-9, 680e-12), (8.2e3, 5.6e-9, 220e-12)]

def sallen_key(c, fs):
    r, ca, cb = c
    w, Q = 1 / (r * np.sqrt(ca * cb) * fs), 0.5 * np.sqrt(ca / cb)
    q = 0.5 / Q
    a1, a2 = -2 * np.exp(-q * w) * np.cos(np.sqrt(1 - q * q) * w), np.exp(-2 * q * w)
    p1 = np.sin(w / 2) ** 2; p0 = 1 - p1
    A0, A1 = (1 + a1 + a2) ** 2, (1 - a1 + a2) ** 2
    B1 = max(0, ((A0 * p0 + A1 * p1 - 16 * a2 * p0 * p1) * Q * Q - A0 * p0) / p1)
    b0 = 0.5 * (np.sqrt(A0) + np.sqrt(B1))
    return [b0, np.sqrt(A0) - b0, 0], [1, a1, a2]

def shelf(target, pole, fs, match=12000.0):
    a1 = -np.exp(-PI2 * pole / fs); phi = np.sin(np.pi * match / fs) ** 2
    A0, A1 = (1 + a1) ** 2, (1 - a1) ** 2
    B0 = abs(target(0.001)) ** 2 * A0
    B1 = max(0, (abs(target(match)) ** 2 * (A0 * (1 - phi) + A1 * phi) - B0 * (1 - phi)) / phi)
    b0 = 0.5 * (np.sqrt(B0) + np.sqrt(B1))
    return [b0, np.sqrt(B0) - b0, 0], [1, a1, 0]

def hold_droop(fs):
    x = np.pi * 14000 / fs; a = (1 - np.sin(x) / x) / (2 * (1 - np.cos(2 * x)))
    return [a, 1 - 2 * a, a], [1, 0, 0]

def high_cut(hz, fs):
    return shelf(lambda f: 1 / (1 + 1j * f / hz), hz, fs, min(12000.0, 3 * hz))

def low_cut(hz, fs):
    a = np.exp(-PI2 * hz / fs); g = (1 + a) / 2
    return [g, -g, 0], [1, -a, 0]

def sections(fs, low, high):
    src = 1 / (1 / 1200 + 1 / 13e3)
    fb_pole = 1 / (PI2 * 3.3e-9 * (2.2e3 + 1 / (1 / 20e3 + 1 / VR1)))
    out = [hold_droop(fs)] + [sallen_key(c, fs) for c in RECON] + [shelf(de, 1 / (PI2 * (510 + src) * 47e-9), fs)]
    if high: out.append(high_cut(high, fs))
    if low: out.append(low_cut(low, fs))
    return dict(pre=[shelf(pre, 1 / (PI2 * 22e3 * 1e-9), fs)], fb=[shelf(feedback_net, fb_pole, fs)],
                aa=[sallen_key(c, fs) for c in ANTI_ALIAS], out=out)

class Bank:
    def __init__(self): self.z = {}
    def run(self, x, coeffs, tag):
        for i, (b, a) in enumerate(coeffs):
            x, self.z[tag, i] = lfilter(b, a, x, zi=self.z.get((tag, i), np.zeros(2)))
        return x

# ---- converter ------------------------------------------------------------------
STEP = 4 * (15 / 1.432) / 10e3 * 2.49e3 / 4096 / (1 + 2 / 6.2)
def convert(v):
    step = np.where(np.abs(v) > 15 * 4.75 / 22.95, STEP * 4.01, STEP)
    return np.clip(np.round(v / step), -2048, 2047) * step

# ---- stages at the host rate ----------------------------------------------------
def shaped(x, curve):
    if np.max(np.abs(x)) == 0: return x
    up = resample_poly(x, 8, 1)
    return x - resample_poly(up - curve(up), 1, 8)[:len(x)]

def supply(v): return np.clip(v, -SWING, SWING)
def warm(v, knee=3.3, bias=0.18):
    o = np.tanh(bias); return knee * (np.tanh(v / knee + bias) - o) / (1 - o * o)

def preamp(x, att, level, drive):
    r = {4: 163.3e3, -10: 33.3e3, -30: 3.3e3}[att]
    b, a = low_cut(1 / (PI2 * r * 4.7e-6), FS)
    v = lfilter(b, a, x * VOLTS) * (100e3 * level / 10 / r)
    v = shaped(v, warm if drive else supply)
    b, a = low_cut(1.0, FS)
    return lfilter(b, a, v)

# ---- modulation -----------------------------------------------------------------
def lfo_hz(knob): return 0.1 * 160 ** (knob / 10)       # 10 s at 0, 16 Hz at 10; law between is an estimate

def clock_curve(v1, wave, intensity, freq, seed=1):
    n = len(v1); phase = lfo_hz(freq) * np.arange(n) / FS + 0.25
    if wave == 'TRI':
        u = 1 - np.abs(2 * (phase % 1) - 1); c = u ** 1.6                # rounded at the slow end, sharp at the fast end
    elif wave == 'SQR':
        c = lfilter([0.02], [1, -0.98], (phase % 1 < 0.5) * 1.0)
    elif wave == 'RND':
        values = np.random.default_rng(seed).random(int(phase[-1]) + 2)
        k = 1 - np.exp(-1 / (FS * 0.082)); c = lfilter([k], [1, k - 1], values[phase.astype(int)] - .5) + .5   # R167 || R208, C65
    else:                                                                 # ENV: x10 rectifier, R150/R166 divider
        e = np.minimum(np.abs(v1) * 10 * 2.4 / 7.1, 2.2); fall = np.exp(-1 / (FS * 1.44)); c = np.empty(n); y = 0.0
        for i, w in enumerate(e.tolist()):
            y = y + 0.02 * (w - y) if w > y else y * fall
            c[i] = y
        c = np.minimum(c / 2.0, 1.0)
    full = SLOWEST + (FASTEST - SLOWEST) * c
    return NOMINAL + intensity / 10 * (full - NOMINAL)

# ---- resampling across the clock boundary ----------------------------------------
def sinc_read(x, pos, half=24, cutoff=1.0):
    out = np.empty(len(pos)); j = np.arange(-half + 1, half + 1)
    pad = np.concatenate([np.zeros(half), x, np.zeros(half + 1)])
    for s in range(0, len(pos), 60000):
        p = pos[s:s + 60000]; i = np.floor(p).astype(int); d = (p - i)[:, None] - j
        w = cutoff * np.sinc(cutoff * d) * np.i0(9 * np.sqrt(np.maximum(0, 1 - (d / half) ** 2))) / np.i0(9)
        idx = np.clip(i[:, None] + j + half, 0, len(pad) - 1)
        out[s:s + 60000] = np.sum(w * pad[idx], 1)
    return out

# ---- the unit ---------------------------------------------------------------------
def render(x, ms=250, fb=0, inv=False, low=0, high=0, wave='TRI', intensity=0, freq=0, bal=5, out_inv=False,
           att=4, level=5, drive=False, stereo='MIX', hold=None, clean=False):
    """x: mono float at 48 kHz. Returns stereo. Knobs are numbered 0-10 like the front panel."""
    v1 = preamp(x, att, level, drive)
    clock = clock_curve(v1, wave, intensity, freq) if intensity else np.full(len(x), NOMINAL)
    phi = np.concatenate([[0], np.cumsum(clock / FS)])[:-1]
    ticks = np.arange(int(phi[-1]))
    times = np.interp(ticks, phi, np.arange(len(x)))
    vin = sinc_read(v1, times, cutoff=min(1, 20500 / 24000))

    N = int(round(ms * 64)); moving = intensity > 0
    block = max(1, min(max(N, 1), 128 if moving else 4096))
    mem = np.zeros(len(ticks) + 1); wet = np.zeros(len(ticks)); bank = Bank(); cache = {}
    tick_clock = np.interp(times, np.arange(len(x)), clock)
    sign = -1.0 if inv else 1.0
    hold_at = len(ticks) if hold is None else int(np.searchsorted(times, hold * FS))
    k = 0
    while k < len(ticks):
        end = min(k + block, len(ticks), hold_at if k < hold_at else len(ticks)); idx = np.arange(k, end)
        if k == hold_at:                                  # blend the loop's end into its start: no click at the seam
            L, F = 1023 * 64, 2560; j = np.arange(hold_at - F, hold_at); w = np.linspace(0, 1, F)
            mem[j] = mem[j] * (1 - w) + np.where(j >= L, mem[np.maximum(j - L, 0)], 0) * w
        key = int(round(tick_clock[k] / 100)); c = cache.setdefault(key, sections(key * 100.0, low, high))
        frozen = k >= hold_at
        length = 1023 * 64 if frozen else N
        src = idx - length
        read = np.where(src >= 0, mem[np.maximum(src, 0)], 0.0)
        e = bank.run(read * (1 + 2 / 6.2) / 4.01, c['out'], 'out')
        v = bank.run(vin[k:end], c['pre'], 'pre')
        if fb: v = v + sign * fb / 10 * bank.run(e, c['fb'], 'fb')
        s = supply(bank.run(supply(v), c['aa'], 'aa') * 2.8)
        mem[k:end] = read if frozen else (s if clean else convert(s))
        wet[k:end] = e; k = end

    effect = sinc_read(wet, phi, half=32, cutoff=min(1, 21000 / 32000))
    b = bal / 10; plus = v1 * (1 - b) + effect * b; minus = v1 * (1 - b) - effect * b
    if out_inv: plus = minus
    pair = dict(MIX=(plus, plus), WIDE=(plus, minus), SPLIT=(v1, plus))[stereo]
    amp = lambda v: shaped(v * 360 / 110, supply) / VOLTS
    return np.stack([amp(pair[0]), amp(pair[1])] if pair[0] is not pair[1] else [amp(pair[0])] * 2, 1)
