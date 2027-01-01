"""Mixes the sound of a film from the lists Unreal wrote while filming:  film_sound.py <folder of S_*.wav> <out.wav> <film folder> [<film folder> ...]
The film is silent because it is drawn slower than it plays; this puts every sound back at the frame it belongs to. Several folders are pieces of one film, in order."""
import os, sys, wave
import numpy as np
wavs, out, films = sys.argv[1], sys.argv[2], sys.argv[3:]; R = 44100; rows = []; at = 0.
for f in films:
    rows += [(at + float(a), b, float(c)) for a, b, c in (l.split() for l in open(f + '/sound.txt') if l.strip())]; at += sum(n.endswith('.png') for n in os.listdir(f)) / 30
secs = at; N = int(secs * R); mix = np.zeros(N + R); music = np.zeros(N + R); clips = {}
def load(n): w = wave.open(f'{wavs}/S_{n}.wav'); return np.frombuffer(w.readframes(w.getnframes()), np.int16) / 32768.
turns = [(0., 'music_run')]
for t, n, _ in sorted(rows, key=lambda r: r[0]):
    if n.startswith('music') and n != turns[-1][1]: turns.append((t, n))
turns.append((secs, None))
for (t0, n), (t1, _) in zip(turns, turns[1:]):
    if t1 <= t0: continue
    c = load(n); a, b = int(t0 * R), min(N, int(t1 * R) + R // 2); env = np.minimum(1, np.minimum(np.arange(b - a) / (.4 * R), (b - a - np.arange(b - a)) / (.6 * R))).clip(0); music[a:b] += np.resize(c, b - a) * env * (.50 if n == 'music_run' else .58)
for t, n, v in rows:
    if n.startswith('music'): continue
    c = clips.setdefault(n, load(n)); a = int(t * R)
    if a < N: m = min(len(c), len(mix) - a); mix[a:a + m] += c[:m] * v
k = np.cumsum(np.r_[0, mix[:N] ** 2]); h = 2205; i = np.arange(N); loud = np.sqrt((k[np.minimum(N, i + h)] - k[np.maximum(0, i - h)]) / (2 * h))
y = np.tanh((mix[:N] + music[:N] * (1 - .45 * np.clip(loud * 3, 0, 1))) * .95); y[-R // 2:] *= np.linspace(1, 0, R // 2)
w = wave.open(out, 'w'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((y * 32000).astype(np.int16).tobytes()); print(f'{len(rows)} sounds over {secs:.1f} s, music {[(round(t, 1), n) for t, n in turns[:-1]]}')
