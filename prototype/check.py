"""Prototype against the figures measured from the C++ engine and KORG's manual."""
import numpy as np, rackmodel as m
n = 48000; t = np.arange(n) / 48000
amp = lambda y, f: abs(np.sum(y[n//2:] * np.hanning(n - n//2) * np.exp(-2j*np.pi*f*t[n//2:]))) 
g = {f: 20*np.log10(amp(m.render(.05*np.sin(2*np.pi*f*t), ms=10, bal=10)[:,0], f) / amp(.05*np.sin(2*np.pi*f*t), f)) for f in (20,1000,5000,10000,15000,17000)}
print('effect response re 1 kHz (C++: +0.20 -0.78 -1.68 -1.67 -3.84):', {f: round(v-g[1000],2) for f,v in g.items()})
click = np.zeros(48000*4); click[100:140] = .2*np.hanning(40)
peaks = {}
for fb in (3, 5, 6.8, 7.4):
    y = np.abs(m.render(click, ms=200, fb=fb, bal=10)[:,0]); peaks[fb] = [round(20*np.log10(y[100+9600*k:100+9600*k+3000].max()/y[9700:12700].max()),1) for k in (2,5,15)]
print('repeat levels 2,5,15 vs 1:', peaks)
for knob in (0, 5, 10): print('LFO', knob, round(m.lfo_hz(knob), 2), 'Hz')
burst = np.where(t < .1, .13*np.sin(2*np.pi*1000*t), 0); burst = np.concatenate([burst, np.zeros(96000)]); v = m.preamp(burst, 4, 5, False)
c = m.clock_curve(v, 'ENV', 10, 0); volts = 2 + 2*(c-40000)/38000
print('ENV: peak %.2f V (manual about 4), after 2 s %.2f V (manual 2.5)' % (volts.max(), volts[96000]))
