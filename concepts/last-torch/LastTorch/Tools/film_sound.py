"""Mixes the sound of a film from the list Unreal wrote while filming:  film_sound.py <film folder with sound.txt> <folder of S_*.wav> <seconds> <out.wav> [boss]
The film is silent because it is drawn slower than it plays; this puts every sound back at the frame it belongs to. Give "boss" if the film starts inside the battle."""
import sys, wave
import numpy as np
film, wavs, secs, out = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4]; R = 44100; N = int(secs * R); mix = np.zeros(N + R); music = np.zeros(N)
def load(n): w = wave.open(f'{wavs}/S_{n}.wav'); return np.frombuffer(w.readframes(w.getnframes()), np.int16) / 32768.
rows = [(float(a), b, float(c)) for a, b, c in (l.split() for l in open(f'{film}/sound.txt') if l.strip())]; clips = {}
turns = [(0., 'music_boss' if 'boss' in sys.argv[5:] else 'music_run')] + [(t, n) for t, n, _ in rows if n.startswith('music')] + [(secs, None)]
for (t0, n), (t1, _) in zip(turns, turns[1:]):
    c = load(n); a, b = int(t0 * R), min(N, int(t1 * R) + R // 2); env = np.minimum(1, np.minimum(np.arange(b - a) / (.4 * R), (b - a - np.arange(b - a)) / (.6 * R))).clip(0); music[a:b] += np.resize(c, b - a) * env * (.50 if n == 'music_run' else .58)
for t, n, v in rows:
    if n.startswith('music'): continue
    c = clips.setdefault(n, load(n)); a = int(t * R)
    if a < N: m = min(len(c), len(mix) - a); mix[a:a + m] += c[:m] * v
loud = np.sqrt(np.convolve(mix[:N] ** 2, np.ones(4410) / 4410, 'same')); y = np.tanh((mix[:N] + music * (1 - .45 * np.clip(loud * 3, 0, 1))) * .95); y[-R // 2:] *= np.linspace(1, 0, R // 2)
w = wave.open(out, 'w'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((y * 32000).astype(np.int16).tobytes()); print(f'{len(rows)} sounds over {secs:.1f} s')
