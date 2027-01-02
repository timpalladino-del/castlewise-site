"""Builds the sounds that are put together from parts: the rising notes of the embers, the strike of lightning, the charge before it, the rolling stone.

    python3 Tools/make_pickups.py <folder with the raw takes em2 th0 th1 th2 ch0 ro0 ro1 .wav, 44100 Hz, one channel>

Small speakers cannot play the lowest notes of thunder, so every boom also gets overtones they can play."""
import os, sys, wave
import numpy as np
R = 44100; raw = sys.argv[1]; out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'ArtSource', 'Sound'); rng = np.random.default_rng(3)
def load(n):
    w = wave.open(os.path.join(raw, n + '.wav')); return np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float) / 32768
def save(n, a, peak):
    a = a * peak / np.abs(a).max(); k = min(len(a), int(.02 * R)); a[-k:] *= np.linspace(1, 0, k); w = wave.open(os.path.join(out, f'S_{n}.wav'), 'w'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((a * 32767).astype(np.int16).tobytes()); w.close()
def speed(a, k): return np.interp(np.arange(0, len(a) - 1, k), np.arange(len(a)), a)                    # faster and higher by k
def band(a, lo, hi, soft=.35):
    F = np.fft.rfft(a, len(a) + R // 4); f = np.maximum(1, np.fft.rfftfreq(len(a) + R // 4, 1 / R)); o = np.log2(f); g = 1 / (1 + np.exp(-(o - np.log2(lo)) / (soft * .25))) / (1 + np.exp((o - np.log2(hi)) / (soft * .25))); return np.fft.irfft(F * g)[:len(a)]
def lay(parts):
    n = max(int(t * R) + len(a) for a, t, _ in parts); s = np.zeros(n)
    for a, t, v in parts: i = int(t * R); s[i:i + len(a)] += a * v
    return s
unit = lambda a: a / np.abs(a).max(); fall = lambda n, t: np.exp(-np.arange(n) / R / t)

# the embers: one warm kalimba note, climbing the scale the music is in, with a small bright octave and a breath of flame
note = load('em2'); note = note[max(0, np.argmax(np.abs(note) > .03) - 60):]; base = 498.
for i, f in enumerate((440., 523.25, 587.33, 659.26, 783.99, 880., 1046.5, 1174.66)):
    k = f / base; body = unit(speed(note, k))[:int(.62 * R)]; high = unit(speed(note, k * 2))[:int(.34 * R)]; puff = band(rng.normal(size=int(.16 * R)), 700, 3200); puff = unit(puff * np.minimum(1, np.arange(len(puff)) / (.012 * R)) * fall(len(puff), .045))
    low = np.sin(2 * np.pi * f / 2 * np.arange(int(.22 * R)) / R) * fall(int(.22 * R), .06) * np.minimum(1, np.arange(int(.22 * R)) / (.004 * R))
    save('ember' + (str(i) if i else ''), lay([(body, 0, 1.), (high, .012, .20), (puff, 0, .10), (low, 0, .22)]), .60)

# lightning: the tear, the crack, the boom, and the roll away
def crack(seed):
    g = np.random.default_rng(seed); n = int(.34 * R); a = np.zeros(n)
    for t, v in [(0, 1.)] + [(g.uniform(.008, .16), g.uniform(.25, .8)) for _ in range(9)]:
        i = int(t * R); m = n - i; b = g.normal(size=m) * fall(m, g.uniform(.006, .022)); a[i:] += b * v                    # several return strokes, each a dry snap
    return unit(band(a, 650, 9000))
for i, (src, k) in enumerate((('th0', 1.7), ('th1', 1.9), ('th2', 1.8))):
    deep = unit(speed(load(src), k)); deep = np.concatenate([deep, np.zeros(int(.3 * R))]); grit = unit(band(np.tanh(deep * 5), 110, 900)); tail = unit(band(load(src), 60, 1800)); n = len(tail); rumble = band(rng.normal(size=n), 90, 520) * fall(n, .9) * (.6 + .4 * np.sin(2 * np.pi * np.cumsum(rng.uniform(1.5, 6, n)) / R)) * np.minimum(1, np.arange(n) / (.05 * R))
    save('thunder' + (str(i) if i else ''), np.tanh(1.5 * lay([(crack(11 + i), 0, .95), (deep, .018, .85), (grit, .018, .62), (tail, .05, .35), (unit(rumble), .06, .34)])), .97)
c = load('ch0'); c = c[int(.19 * R):]; save('charge', np.tanh(2.2 * unit(c) * np.linspace(.5, 1.2, len(c))), .62)
a, b = unit(load('ro0')), unit(load('ro1')); n = min(len(a), len(b)); r_ = a[:n] + .8 * b[:n]; save('roll', np.tanh(1.8 * unit(r_ + .6 * band(np.tanh(4 * unit(r_)), 100, 700))), .85)
# the end of a stretch of road: three notes of the same scale, and the bowl catching
up = lambda f: unit(speed(note, f / base)); save('shrine', lay([(up(440.), 0, .8), (up(659.26), .10, .8), (up(880.), .20, 1.), (up(1318.5), .30, .35)]), .66); save('chain', lay([(up(659.26), 0, .7), (up(880.), .055, .8), (up(1318.5), .11, .8)]), .55)
