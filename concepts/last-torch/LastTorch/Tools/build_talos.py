"""Rigs Talos, the bronze giant, from ArtSource/Raw/talos.glb into ArtSource/Work/Talos.npz with his textures, and writes
Source/LastTorch/Sim/TorchGiant.inl.

    python3 Tools/build_talos.py
Game space: x right, y up, z ahead, metres; he faces +z, soles at y = 0, arms out to the sides. He is plates of bronze, so every
part moves as one stiff piece and only the seams between them give.
"""
import numpy as np, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util, types
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); src = open(os.path.join(HERE, 'build_beasts.py')).read().split('# ---- Hydra')[0]      # its load() and save()
B = types.ModuleType('beasts'); B.__file__ = os.path.join(HERE, 'build_beasts.py'); exec(compile(src, 'build_beasts.py', 'exec'), B.__dict__); smooth = B.smooth
SIZE = 30.
co, T, UV = B.load('talos'); P = np.c_[-co[:, 1], co[:, 2] + .5, co[:, 0]]; P[:, 1] -= P[:, 1].min()

# joints of his left side (x < 0); the right one mirrors them
J = {'Hips': ((0, .535, 0), None), 'Spine': ((0, .600, 0), 'Hips'), 'Chest': ((0, .655, -.005), 'Spine'), 'Neck': ((0, .795, -.005), 'Chest'), 'Head': ((0, .845, .012), 'Neck')}
SIDE = {'Clav': ((.045, .765, -.012), 'Chest'), 'Pad': ((.115, .770, -.015), 'Clav'), 'Arm': ((.135, .742, -.014), 'Clav'), 'Fore': ((.258, .737, -.012), 'Arm'), 'Hand': ((.402, .728, .036), 'Fore'), 'Fing': ((.452, .728, .052), 'Hand'), 'Tip': ((.473, .716, .060), 'Fing'), 'Thumb': ((.428, .722, .070), 'Hand'),
        'Thigh': ((.078, .505, 0), 'Hips'), 'Shin': ((.105, .285, .008), 'Thigh'), 'Foot': ((.125, .068, -.022), 'Shin'), 'Toe': ((.143, .022, .040), 'Foot')}
for s, k in ((-1, 'L'), (1, 'R')):
    for n, (p, up) in SIDE.items(): J[n + k] = ((p[0] * s, p[1], p[2]), up if up in J else up + k)
names = list(J); at = np.array([J[n][0] for n in names], float); parent = [names.index(J[n][1]) if J[n][1] else -1 for n in names]; I = {n: i for i, n in enumerate(names)}

x, y, z = P.T; a = np.abs(x); W = np.zeros((len(P), len(names))); mix = lambda A, B_, k: A * (1 - k)[:, None] + B_ * k[:, None]; only = lambda n: np.eye(len(names))[I[n]][None].repeat(len(P), 0)
# the trunk, from the belt up
body = mix(only('Hips'), only('Spine'), smooth(.585, .605, y)); body = mix(body, only('Chest'), smooth(.640, .668, y)); headish = (a < .062) & (y > .78); neck = smooth(.060, .045, a) * smooth(.775, .800, y + .25 * (z - .0)) ; body = mix(body, only('Neck'), neck * .8)
crest = ((a < .050) & (y > .815)) | ((a < .052) & (y > .775) & (z > .035)); body = np.where(crest[:, None], only('Head'), body)
W = body
along = lambda p, q: np.clip(((P - p) @ (q - p)) / ((q - p) @ (q - p)), -.5, 1.5)
for s, k in ((-1, 'L'), (1, 'R')):
    g = {n: at[I[n + k]] for n in SIDE}; mine = x * s > 0; e = x * s
    # arm: beyond the shoulder, in the tube round its axis
    u = along(g['Arm'], g['Fore']); off = np.linalg.norm(P - (g['Arm'] + np.clip(u, 0, 1)[:, None] * (g['Fore'] - g['Arm'])), axis=1)
    arm = mine * smooth(.118, .140, e) * (off < .062); A = only('Arm' + k); A = mix(A, only('Fore' + k), smooth(.252, .262, e)); A = mix(A, only('Hand' + k), smooth(.398, .408, e + .35 * (z - .036)))
    d = np.array([.85, -.08, .5]); d /= np.linalg.norm(d); w = (e - .402) * d[0] + (z - .036) * d[2]      # how far out along the hand
    thumb = (e > .405) & (z > .066 + .75 * np.maximum(0, e - .440)) & (e < .470); A = np.where(((w > .052) & ~thumb)[:, None], mix(only('Hand' + k), only('Fing' + k), smooth(.052, .060, w)), A); A = np.where(((w > .078) & ~thumb)[:, None], mix(only('Fing' + k), only('Tip' + k), smooth(.078, .086, w)), A); A = np.where(thumb[:, None], mix(only('Hand' + k), only('Thumb' + k), smooth(.062, .074, z)), A)
    W = mix(W, A, np.where(e > .215, 1., arm) * mine)
    pad = mine & (e > .085) & (e < .222) & (y > .745 + .20 * np.maximum(0, .135 - e)) & ((off > .049) | (y > .792)) & ~((e > .195) & (off < .047)); W = np.where(pad[:, None], only('Pad' + k), W)
    # leg and the plates of the skirt, which follow the thigh part of the way
    t = np.clip((.505 - y) / (.505 - .285), 0, 1); cx, cz = .078 + t * .027, t * .008; r = np.hypot((e - cx), z - cz); leg = mine & (y < .525); skirt = leg & (y > .385) & (r > .056 - .004 * t); L = only('Thigh' + k); L = mix(L, only('Shin' + k), smooth(.292, .278, y - .4 * (z - .01))); L = mix(L, only('Foot' + k), smooth(.078, .062, y)); L = mix(L, only('Toe' + k), smooth(.036, .050, z) * (y < .06))
    inner = leg & ~skirt & (y > .385); S = mix(only('Hips'), only('Thigh' + k), .72 * smooth(.535, .43, y) * smooth(.0, .05, e)); W = np.where(skirt[:, None], S, np.where((leg & ~skirt)[:, None], L, W))
# seams: let neighbours share a little, so that no plate tears from the next
_, w = np.unique(np.round(P / 2e-4).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); n = w.max() + 1; M = np.zeros((n, W.shape[1])); c = np.bincount(w, minlength=n)[:, None]; np.add.at(M, w, W); M /= c; t = w[T]; E = np.r_[t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]; E = np.r_[E, E[:, ::-1]]; deg = np.bincount(E[:, 0], minlength=n)[:, None] + 1e-9
for _ in range(2): N = np.zeros_like(M); np.add.at(N, E[:, 0], M[E[:, 1]]); M = .5 * M + .5 * N / deg
W = M[w]; B.save('Talos', 'talos', P * SIZE, T, UV, W, at * SIZE, names, parent, 2048)

with open(os.path.join(ROOT, 'Source', 'LastTorch', 'Sim', 'TorchGiant.inl'), 'w') as f:
    f.write('// Written by Tools/build_talos.py: the joints of Talos at rest, in metres.\n'); f.write('enum GiantJoint : size_t { ' + ', '.join('G' + n for n in names) + ', GiantJoints };\n')
    f.write('static const std::array<const char*, GiantJoints> GiantNames = { { ' + ', '.join(f'"{n}"' for n in names) + ' } };\n'); f.write('static const std::array<int, GiantJoints> GiantParent = { { ' + ', '.join(map(str, parent)) + ' } };\n')
    f.write('static const std::array<Vec3, GiantJoints> GiantRest = { {\n' + ''.join('\tVec3(%.4ff, %.4ff, %.4ff),\n' % tuple(p) for p in at * SIZE) + '} };\n')
