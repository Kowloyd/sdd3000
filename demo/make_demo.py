"""Renders the listening demo with the plugin's own DSP.

python3 make_demo.py <output folder> <path to the built OfflineRender>
"""
import json, sys, os, subprocess, numpy as np
from scipy.io import wavfile
import instruments as I
FS = 48000; out, RENDER = sys.argv[1:3]; os.makedirs(out + '/wav', exist_ok=True); os.makedirs(out + '/audio', exist_ok=True)

E, A, D = (40, 47, 52, 56, 59, 64), (45, 52, 57, 61, 64), (50, 57, 62, 66)
Cs = (49, 56, 61, 64, 68)
def arp(chords, step, d=1.6, v=.8): return [(i * step, n, d, v * (1 if i % 4 == 0 else .8)) for i, n in enumerate(sum(chords, []))]

def g_picked(): return I.guitar(arp([[52,59,64,68,66,64,59,64],[49,56,61,64,68,64,61,56],[45,52,57,61,64,61,57,52]], .25), 10)
def g_lead(): return I.guitar([(0,64,.7,.9),(.75,66,.4,.8),(1.12,68,1.1,.95),(2.25,71,.35,.8),(2.6,68,.9,.9),(3.6,66,.4,.8),(4.0,64,1.6,.95),(6,59,.35,.7),(6.35,64,1.6,.9)], 11)
def g_chords(): return I.guitar(I.strum(0,E,2)+I.strum(2,Cs,2)+I.strum(4,A,2)+I.strum(6,D,3), 10)
def g_funk():
    n = []
    for b in range(4):
        for s, v in ((0,.9),(3,.6),(4,.8),(7,.5),(10,.9),(11,.5),(14,.7)): n += I.strum(b*1.92+s*.12, (64,68,71) if b % 2 == 0 else (62,66,69), .16, v, .005)
    return I.guitar(n, 9.3)
def g_eighths():
    q = 60/112; r = [64,64,71,71,68,68,64,64]; notes = []
    for b, root in enumerate((0,0,-3,-5)):
        notes += [(b*4*q + i*q/2, n+root, .22, .95 if i % 2 == 0 else .75) for i, n in enumerate(r)]
    return I.guitar(notes, 4*4*q + 3.0, muted=False, damp=.996)
def ep(): return I.epiano([(t+.0*i, n, 1.8, .55) for t, c in ((0,(52,59,63,66,68)),(2,(49,56,59,64)),(4,(57,61,64,68)),(6,(54,57,61,64))) for i, n in enumerate(c)] + [(1.5,71,.4,.5),(3.5,68,.4,.5),(5.5,73,.4,.5)], 9.5)
def kit(): return I.drums(dict(k='x..x..x...x.....', s='....x.......x..o', h='x.x.x.x.x.x.x.x.'), 100, 3, 2)
def stab():
    return I.lead([(t, n, .13, .5) for t in (0,.75,1.5,3,3.75,4.5) for n in ((57,60,64) if t < 3 else (55,59,62))], 11, 2400)
def dub(): return stab()*.9 + np.pad(I.drums(dict(r='....x.......x...'), 80, 2), (0, 11*FS - 2*3*FS))[:11*FS] * .5
def singer(): return I.voice([(0,64,.75,.9,'a'),(.8,66,.35,.8,'e'),(1.2,68,1.3,1,'a'),(2.7,66,.45,.8,'o'),(3.2,64,.45,.8,'a'),(3.7,61,1.6,.95,'o'),(5.6,64,.45,.8,'e'),(6.1,66,1.7,1,'a')], 9.5)
def choir(): return I.pad([(0,(52,59,64,68),2.4),(2.5,(49,56,64,68),2.4),(5,(45,57,61,64),3)], 10)
def synth(): return I.lead([(0,52,.2,.8),(.25,64,.2,.7),(.5,59,.2,.7),(.75,68,.4,.8),(1.5,66,.2,.7),(1.75,64,.2,.7),(2,59,.6,.8),(3,49,.2,.8),(3.25,61,.2,.7),(3.5,56,.2,.7),(3.75,64,.4,.8),(4.5,66,.2,.7),(4.75,68,1.2,.8)], 9)
def b_line(): return I.bass([(i*.3, n, .28, .9) for i, n in enumerate((40,40,52,40,43,45,47,45)*3)], 9)
def hold_part():
    x = I.pad([(0,(52,59,64,68),.95)], 13, 3000) * .9
    solo = I.guitar([(2.4,71,.6,.9),(3.0,73,.3,.8),(3.3,76,1.4,.95),(5,75,.4,.8),(5.4,73,.4,.8),(5.8,71,1.4,.95),(7.5,68,.5,.85),(8,71,.4,.85),(8.4,64,2.4,.95)], 13)
    return x / np.abs(x).max() * .4 + solo / np.abs(solo).max() * .8

# KORG's nine programs, settings read from the owner's manual setting chart (OM pp.21-23)
P = [
 dict(id='kratki-delay', name='Kratki delay', korg=1, src=g_lead, inst='Gitara, solo', s=dict(ms=90, fb=5, high=8000, bal=4)),
 dict(id='dugi-delay', name='Dugi delay', korg=2, src=g_lead, inst='Gitara, solo', s=dict(ms=400, fb=5, high=8000, bal=2.4)),
 dict(id='dupliranje', name='Dupliranje', korg=3, src=singer, inst='Sintetički glas', s=dict(ms=40, fb=0, low=250, high=8000, wave='TRI', intensity=4, freq=1.5, bal=4, stereo='WIDE')),
 dict(id='chorus', name='Chorus', korg=4, src=g_picked, inst='Gitara, arpeđo', s=dict(ms=20, fb=0, low=125, wave='TRI', intensity=3.5, freq=2, bal=5, stereo='WIDE')),
 dict(id='flanger', name='Flanger', korg=5, src=g_chords, inst='Gitara, akordi', s=dict(ms=3, fb=6.2, inv=True, low=125, wave='TRI', intensity=10, freq=1.3, bal=5.2)),
 dict(id='envelope-flanger', name='Envelope flanger', korg=6, src=kit, inst='Bubnjevi', s=dict(ms=6, fb=6.2, low=125, wave='ENV', intensity=10, bal=5.2)),
 dict(id='triler', name='Triler', korg=7, src=synth, inst='Sintisajzer', s=dict(ms=50, fb=5.5, high=8000, wave='SQR', intensity=5.5, freq=4, bal=2.5)),
 dict(id='savijeni-eho', name='Savijeni eho', korg=8, src=ep, inst='Električni klavir', s=dict(ms=350, fb=5, inv=True, wave='SQR', intensity=6.1, freq=2.9, bal=3.9)),
 dict(id='padobran', name='Padobran', korg=9, src=g_funk, inst='Gitara, ritam', s=dict(ms=150, fb=6.2, inv=True, wave='ENV', intensity=10, bal=4.8)),
 dict(id='osmine-s-tackom', name='Osmine s tačkom', src=g_eighths, inst='Gitara, osmine', s=dict(ms=402, fb=3.6, high=8000, wave='TRI', intensity=.5, freq=3, bal=4.6, stereo='SPLIT')),
 dict(id='vreo-ulaz', name='Vreo ulaz', src=g_lead, inst='Gitara, solo', s=dict(att=-10, level=5.5, ms=320, fb=3.5, high=8000, bal=3.2)),
 dict(id='warm-drive', name='Warm Drive eho', src=g_lead, inst='Gitara, solo', s=dict(att=-10, level=5, drive=True, ms=460, fb=4, high=4000, low=125, wave='TRI', intensity=.6, freq=3, bal=3.5)),
 dict(id='mracni-dub', name='Mračni dub', src=dub, inst='Dub akord i rim', s=dict(ms=562, fb=6.9, low=250, high=2000, wave='TRI', intensity=.8, freq=2, bal=5)),
 dict(id='siroki-ansambl', name='Široki ansambl', src=choir, inst='Sint-gudači', s=dict(ms=28, fb=2, wave='RND', intensity=3, freq=5, bal=5, stereo='WIDE')),
 dict(id='vibrato', name='Vibrato', src=ep, inst='Električni klavir', s=dict(ms=6, fb=0, wave='TRI', intensity=6, freq=7.6, bal=10)),
 dict(id='metalna-cijev', name='Metalna cijev', src=kit, inst='Bubnjevi', s=dict(ms=8, fb=6.7, inv=False, low=250, bal=5.5)),
 dict(id='negativni-bas', name='Negativni flanger na basu', src=b_line, inst='Bas', s=dict(ms=5, fb=4.5, inv=True, high=4000, wave='TRI', intensity=9, freq=2.2, bal=5, out_inv=True)),
 dict(id='hold-pejzaz', name='HOLD i solo', src=hold_part, inst='Sint i gitara', s=dict(ms=900, fb=0, bal=5.5, hold=1.12)),
]

def unit(x, balance=None, flip=False, **s):
    """One pass through the unit. The panel's own numbers go in; mono comes out."""
    a = dict(ms=s['ms'], fb=s.get('fb', 0), inv=int(s.get('inv', False)), low=[0, 125, 250, 500].index(s.get('low', 0)), high=[0, 8000, 4000, 2000].index(s.get('high', 0)),
             wave=['TRI', 'SQR', 'RND', 'ENV'].index(s.get('wave', 'TRI')), int=s.get('intensity', 0), freq=s.get('freq', 0), bal=s['bal'] if balance is None else balance,
             outInv=int(s.get('out_inv', False) != flip), att=[4, -10, -30].index(s.get('att', 4)), level=s.get('level', 5), drive=int(s.get('drive', False)), holdAt=s.get('hold', -1))
    x.astype('<f4').tofile(out + '/in.f32')
    subprocess.run([RENDER, out + '/in.f32', out + '/out.f32'] + [f'{k}={v}' for k, v in a.items()], check=True)
    return np.fromfile(out + '/out.f32', '<f4').astype(float)

def render(x, stereo='MIX', **s):
    """The rear panel's outputs: +MIX alone, +MIX with -MIX, or DIRECT with +MIX."""
    mix = unit(x, **s)
    return np.stack([unit(x, balance=0, **s) if stereo == 'SPLIT' else mix, mix if stereo != 'WIDE' else unit(x, flip=True, **s)], 1)

def finish(dry, wet):
    """One gain per clip and per version: equal loudness, so that A/B compares sound and not level."""
    def level(y):
        b = y.reshape(-1, y.shape[-1]); fr = int(.4 * FS); e = np.array([np.mean(b[i:i+fr] ** 2) for i in range(0, len(b) - fr, fr // 2)])
        r = np.sqrt(np.mean(e[e > e.max() * .02])); return min(10 ** (-17 / 20) / r, .89 / np.abs(b).max())
    return dry * level(dry), wet * level(wet)

meta, tour = [], []
for p in P:
    x = p['src'](); x = x / np.abs(x).max() * .32
    wet = render(x, **p['s']); dry = np.stack([x, x], 1)
    raw = float(np.abs(wet).max()); assert np.isfinite(wet).all()
    fade = np.linspace(1, 0, FS // 2)[:, None]; wet[-FS // 2:] *= fade; dry[-FS // 2:] *= fade
    dry, wet = finish(dry, wet)
    for kind, y in (('dry', dry), ('wet', wet)): wavfile.write(f"{out}/wav/{p['id']}-{kind}.wav", FS, (y * 32767).astype(np.int16))
    for kind in ('dry', 'wet'): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', f"{out}/wav/{p['id']}-{kind}.wav", '-c:a', 'libmp3lame', '-b:a', '160k', f"{out}/audio/{p['id']}-{kind}.mp3"], check=True)
    cut = int(2.6 * FS); short = dry[:cut].copy(); short[-4800:] *= np.linspace(1, 0, 4800)[:, None]
    tour += [short, np.zeros((FS // 3, 2)), wet, np.zeros((FS // 2, 2))]
    env = np.abs(wet).max(1); bars = [round(float(env[i:i + len(env) // 90].max()), 2) for i in range(0, len(env) - len(env) // 90, len(env) // 90)]
    meta.append(dict(id=p['id'], name=p['name'], korg=p.get('korg'), inst=p['inst'], seconds=round(len(x) / FS, 1), settings=p['s'], bars=bars))
    print(f"{p['id']:18s} {len(x)/FS:5.1f}s  peak in unit {raw:.2f}  LR corr {np.corrcoef(wet.T)[0,1]:+.2f}", flush=True)
y = np.concatenate(tour); wavfile.write(f'{out}/wav/obilazak.wav', FS, (y * 32767).astype(np.int16))
subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', f'{out}/wav/obilazak.wav', '-c:a', 'libmp3lame', '-b:a', '192k', f'{out}/RackDelay-audio-demo.mp3'], check=True)
os.remove(out + '/in.f32'); os.remove(out + '/out.f32')
json.dump(meta, open(out + '/presets.json', 'w'), ensure_ascii=False, indent=1); print('tour', round(len(y) / FS), 's')
