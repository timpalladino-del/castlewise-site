"""Does anything that stands about get in the way?  check_world.py <folder with ocean.txt and underworld.txt from `tests path ...`> [ocean|underworld]
Measures every piece of scenery against the places the camera really goes and against the space she runs in, and the unused road against the used one."""
import os, sys
import numpy as np
from scipy.spatial import cKDTree
here = os.path.dirname(os.path.abspath(__file__)); work = here + '/../ArtSource/Work/'; bad = 0
def mesh(name):
    z = np.load(f'{work}mesh_{name}.npz'); p, t = z['pos'].astype(float), z['tri']; T = p[t]; out = [p]
    size = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1); n = np.clip((size / size.sum() * 60000).astype(int), 1, 400); i = np.repeat(np.arange(len(t)), n); r = np.random.default_rng(1).random((len(i), 2)); f = r.sum(1) > 1; r[f] = 1 - r[f]
    return np.vstack([p, T[i, 0] + (T[i, 1] - T[i, 0]) * r[:, :1] + (T[i, 2] - T[i, 0]) * r[:, 1:]])
def turn(yaw, pitch, roll):                                          # the same order as LastTorchDirector::BuildWorld, in (ahead, right, up)
    def q(axis, a): v = np.zeros(4); v[axis] = np.sin(a / 2); v[3] = np.cos(a / 2); return v
    def mul(a, b): return np.r_[a[3] * b[:3] + b[3] * a[:3] + np.cross(a[:3], b[:3]), a[3] * b[3] - a[:3] @ b[:3]]
    x, y, z, w = mul(mul(q(2, yaw), q(1, pitch)), q(0, roll)); return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
rows = [l.split() for l in open(here + '/../Content/LastTorch/Data/Scenery.txt')]; kinds = {}
for road in sys.argv[2:] or ('ocean', 'underworld'):
    P = np.loadtxt(f'{sys.argv[1]}/{road}.txt'); S, eye, at, right = P[:, 0], P[:, 1:4], P[:, 4:7], np.c_[P[:, 7], 0 * P[:, 0], P[:, 8]]; eyes = cKDTree(eye)
    run = np.vstack([at + right * a + [0, h, 0] for a in (-2.8, -1.4, 0, 1.4, 2.8) for h in (.5, 1.5, 2.6, 3.4)]); mid = np.tile(S < S.max() - 14, 20) | np.repeat(np.abs([a for a in (-2.8, -1.4, 0, 1.4, 2.8) for h in range(4)]) < 1, len(S)); run[~mid] = at[0]; runs = cKDTree(run);   # the last steps are taken in the middle
    flat = cKDTree(at[:, [0, 2]])
    for r in rows:
        k, x, y, z, yaw, pitch, roll, s = r[0], *map(float, r[1:])
        if k in ('GrassA', 'GrassB', 'Poppy', 'Daisy', 'Iris'): continue
        if k not in kinds: kinds[k] = mesh('SM_' + k); kinds[k + 'R'] = np.linalg.norm(kinds[k], axis=1).max()
        if flat.query((x, z))[0] > kinds[k + 'R'] * s + 12: continue
        V = (kinds[k][:, [2, 0, 1]] @ turn(*np.radians([yaw, pitch, roll])).T)[:, [1, 2, 0]] * s + [x, y, z]
        for what, tree, need in (('the camera', eyes, .8), ('her', runs, .5)):
            d, i = tree.query(V, distance_upper_bound=need)
            if d.min() < need: n = i[d.argmin()] % len(S); bad += 1; print(f'{road}: {k} at {x:.0f},{z:.0f} (size {s:.1f}) is {d.min():.2f} m from {what} at S = {S[n]:.0f}')
    # the road not taken must not lie on top of the one she runs on
    other = 'Ocean' if road == 'underworld' else 'Underworld'
    o = np.argsort(S, kind='stable'); fine = np.arange(S.min(), S.max(), .1); at, S = np.stack([np.interp(fine, S[o], at[o, k]) for k in range(3)], 1), fine; flat = cKDTree(at[:, [0, 2]])      # steps of 10 cm, so that a slope does not look like a lump
    V = np.vstack([mesh(f[5:-4]) for f in sorted(os.listdir(work)) if f.startswith(f'mesh_SM_Road_{other}_') and not f.endswith('_End.npz')]); d, i = flat.query(V[:, [0, 2]], distance_upper_bound=4.4); on = np.flatnonzero((d < 4.4) & (i < len(S))); over = V[on, 1] - at[i[on], 1]; on = on[(over > .09) & (over < 6)]
    if len(on): q = S[i[on]]; bad += 1; print(f'{road}: the {other} road covers hers between S = {q.min():.0f} and {q.max():.0f}, by up to {(V[on, 1] - at[i[on], 1]).max():.2f} m')
print(*(sys.argv[2:]), '- nothing in the way' if not bad else f'- {bad} THINGS IN THE WAY'); sys.exit(bad > 0)
