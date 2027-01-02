"""Mixes the sound of a film from the lists Unreal wrote while filming:  film_sound.py <folder of S_*.wav> <out.wav> <film folder> [<film folder> ...]
The film is silent because it is drawn slower than it plays; this puts every sound back at the frame it belongs to. Several folders are pieces of one film, in order.
A line is "<second> <sound> <volume>", or "<second> ~<track> <volume>" where a track of music or air has reached that volume."""
import os, sys, wave
import numpy as np
wavs, out, films = sys.argv[1], sys.argv[2], sys.argv[3:]; R = 44100; rows = []; at = 0.
for f in films:
    rows += [(at + float(a), b, float(c)) for a, b, c in (l.split() for l in open(f + '/sound.txt') if l.strip())]; at += sum(n.endswith('.png') for n in os.listdir(f)) / 30
secs = at; N = int(secs * R); mix = np.zeros((N + R, 2), np.float32); clips = {}; START = {'music_run': 14., 'music_under': 6.}      # as in Sim/TorchMix.h
def load(n):
    """Read by hand: the recorded sounds have the longer kind of header, which older Pythons refuse."""
    b = open(f'{wavs}/S_{n}.wav', 'rb').read(); i = 12; wide = x = None
    while i + 8 <= len(b):
        name, size = b[i:i + 4], int.from_bytes(b[i + 4:i + 8], 'little'); part = b[i + 8:i + 8 + size]; i += 8 + size + size % 2
        if name == b'fmt ':
            wide, rate, bits = int.from_bytes(part[2:4], 'little'), int.from_bytes(part[4:8], 'little'), int.from_bytes(part[14:16], 'little')
            if rate != R or bits != 16: sys.exit(f'S_{n}.wav is {rate} Hz with {bits} bits, expected {R} and 16')
        elif name == b'data': x = np.frombuffer(part[:len(part) // (2 * wide) * 2 * wide], np.int16).astype(np.float32).reshape(-1, wide) / 32768.
    return x if wide == 2 else np.repeat(x, 2, 1)
used = []
for n in sorted({b for _, b, _ in rows if b[0] == '~'}):
    K = sorted((t, v) for t, b, v in rows if b == n); t = [0.] + [k[0] for k in K] + [secs + 1]; v = [0.] + [max(0., k[1]) for k in K] + [max(0., K[-1][1])]; n = n[1:]; env = np.interp(np.arange(N) / R, t, v).astype(np.float32)
    on = env > 0; c = None; edge = np.flatnonzero(np.diff(np.r_[0, on.astype(np.int8), 0]))
    for a, b in zip(edge[::2], edge[1::2]):      # it starts from its beginning every time it comes back
        if b - a < 50 or env[a:b].max() < .01: continue
        c = load(n) if c is None else c; i = (np.arange(b - a) + int(START.get(n, 0) * R)) % len(c); mix[a:b] += c[i] * env[a:b, None]; used.append((round(a / R, 1), n))
spoken = 0
for t, n, v in rows:
    if n[0] == '~': continue
    c = clips.setdefault(n, load(n)) if n not in clips else clips[n]; a = int(t * R); spoken += n.startswith('vo_')
    if a < N: m = min(len(c), len(mix) - a); mix[a:a + m] += c[:m] * v
y = np.tanh(mix[:N] * 1.15); y[-R // 2:] *= np.linspace(1, 0, R // 2)[:, None]
w = wave.open(out, 'w'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(R); w.writeframes((y * 32000).astype(np.int16).tobytes()); print(f'{len(rows)} lines over {secs:.1f} s, {spoken} spoken, loudest {abs(y).max():.2f}, tracks {sorted(used)}')
