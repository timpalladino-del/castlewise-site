"""The road of the first stretch: one cliff road that forks, two different roads, and one causeway where they meet again.
Both the game core and the Blender world read it from here, so the hero always runs exactly where the road was built.

    python3 Tools/course.py        writes Source/LastTorch/Sim/TorchCourse.inl

Axes: x right, y up, z ahead, metres. A heading of +90 degrees points along +x.
"""
import numpy as np, os
STEP = 2.0
LANE = 2.2
HALF = 4.3                        # half width of the paved road

def ease(t): return t * t * t * (t * (6 * t - 15) + 10)

def track(keys, s):
    """Smooth curve through (distance, value) keys with level ends at every key."""
    s = np.asarray(s, float); out = np.full(s.shape, float(keys[0][1]))
    for (a, va), (b, vb) in zip(keys, keys[1:]): out = np.where(s >= a, va + (vb - va) * ease(np.clip((s - a) / (b - a), 0, 1)), out)
    return out

def mirrored(keys, L):            # second half undoes the first, so both roads end at the same place and heading
    return keys + [(L - a, -v) for a, v in reversed(keys)]

TURN = [(0, 0), (80, -42), (130, -42)]
SEGMENTS = {
    # name: length, heading keys, height keys
    'Cliffs': (420, [(0, 0), (40, 0), (150, 27), (185, 27), (300, -20), (330, -20), (400, 0), (420, 0)], [(0, 31), (110, 35), (235, 28), (330, 31), (420, 31)]),
    'Ocean': (380, mirrored(TURN, 380), [(0, 31), (18, 31), (170, 2.6), (300, 2.6), (380, 6)]),
    'Underworld': (380, mirrored([(a, -v) for a, v in TURN], 380), [(0, 31), (18, 31), (150, 9), (300, 7), (380, 6)]),
    'Causeway': (1000, [(0, 0), (120, 0), (260, 7), (420, -6), (600, 6), (760, -4), (880, 0), (960, 0)], [(0, 6), (880, 6), (960, 9)]),
    # the long night: along the harbour of the village and out on the mole, far from the other roads, with the village on her left and the sea on her right
    'Harbour': (1300, [(0, 0), (90, 0), (260, 8), (440, -7), (640, 6), (840, -6), (1030, 4), (1150, 0), (1300, 0)], [(0, 6), (200, 6.6), (420, 6), (700, 6.5), (980, 6), (1300, 6)]),
}

def build():
    out = {}; start = {'Cliffs': (0., 0.), 'Harbour': (-1500., 250.)}
    for name, (L, hk, yk) in SEGMENTS.items():
        n = int(L / STEP) + 1; s = np.arange(n) * STEP; y = track(yk, s); fine = np.arange(int(L / .1) + 1) * .1; h = np.radians(track(hk, fine)); slope = np.gradient(track(yk, fine), .1); flat = np.sqrt(np.maximum(0, 1 - np.clip(slope, -.8, .8) ** 2))
        x0, z0 = start[name]; dx, dz = np.sin(h) * flat * .1, np.cos(h) * flat * .1
        x = x0 + np.r_[0, np.cumsum((dx[1:] + dx[:-1]) / 2)]; z = z0 + np.r_[0, np.cumsum((dz[1:] + dz[:-1]) / 2)]; k = np.arange(n) * int(STEP / .1)
        out[name] = dict(pos=np.c_[x[k], y, z[k]], heading=h[k], slope=slope[k])
        if name == 'Cliffs': start['Ocean'] = start['Underworld'] = (x[-1], z[-1])
        if name == 'Ocean': start['Causeway'] = (x[-1], z[-1])
    a, b = out['Ocean']['pos'][-1], out['Underworld']['pos'][-1]; out['Causeway']['pos'][:, 0] += (a[0] + b[0]) / 2 - a[0]; out['Causeway']['pos'][:, 2] += (a[2] + b[2]) / 2 - a[2]
    # heights differ a little on the way down, so the two roads arrive a little apart: share the difference over their last stretch
    for name in ('Ocean', 'Underworld'):
        p = out[name]['pos']; gap = out['Causeway']['pos'][0] - p[-1]; w = ease(np.clip((np.arange(len(p)) * STEP - 100) / 260, 0, 1))[:, None]; p += gap * w
    return out

if __name__ == '__main__':
    C = build(); here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    with open(os.path.join(here, 'Source', 'LastTorch', 'Sim', 'TorchCourse.inl'), 'w') as f:
        f.write('// Written by Tools/course.py: x, y, z and heading in radians every %g metres.\n' % STEP)
        for name, c in C.items():
            f.write(f'static const float {name}Path[][4] = {{\n' + ''.join('\t{%.3ff, %.3ff, %.3ff, %.5ff},\n' % (*p, h) for p, h in zip(c['pos'], c['heading'])) + '};\n')
    for n, c in C.items(): p = c['pos']; d = np.linalg.norm(np.diff(p, axis=0), axis=1); print(f"{n:11s} {len(p)} points  from {p[0].round(1)} to {p[-1].round(1)}  x {p[:,0].min():.0f}..{p[:,0].max():.0f}  step {d.min():.2f}..{d.max():.2f}  steepest {np.abs(c['slope']).max():.2f}")
