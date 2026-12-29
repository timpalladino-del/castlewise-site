"""Measures the staged Shadow fight:  python3 Tools/check_boss.py <frames.bin> [every nth frame]
Nothing of the monster may reach the houses, trees or lamps, its feet may not slide or sink, and each blow of the finish must really touch its face.
"""
import sys, os, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from multiprocessing import Pool
import boss_plan as plan, shadow_rig as rig
R = np.fromfile(sys.argv[1], np.float32).reshape(-1, plan.ROW); plan.load(R); T = R[:, 0]; Z0, WALL, BIG = plan.ARENA; CLEAR = WALL - 1.36 * BIG; TREES = 10.2
FACE = (rig.D['weight'] * np.isin(rig.D['bone'], [rig.I('Head'), rig.I('Jaw')])).sum(1) > .7
def look(i):
    t = float(T[i]); q = plan.monster(t); v, _ = rig.skin(q); x, y, z = -v[:, 1], v[:, 2], v[:, 0] + plan.dist(t); wide = np.abs(x)
    if not plan.there(t) or t >= plan.BURST: return None
    low = y < 7.; return t, wide.max(), wide[low].max() if low.any() else 0., y.min(), z.min(), [np.array(q['foot' + s]) + (q['x'], q['y'], q['z'] + plan.dist(t)) for s in 'LR']
def blow(t, j):
    i = int(np.argmin(abs(T - t))); r = R[i]; v, _ = rig.skin(plan.monster(float(T[i]))); a = r[10:].reshape(24, 7)[j, 4:7]; return float(np.linalg.norm(np.c_[-v[:, 1], v[:, 2], v[:, 0]][FACE] - a, axis=1).min())
if __name__ == '__main__':
    with Pool(4) as p: A = [a for a in p.map(look, range(0, len(R), int(sys.argv[2]) if len(sys.argv) > 2 else 3), 8) if a]
    w = max(A, key=lambda a: a[1]); l = max(A, key=lambda a: a[2]); d = min(A, key=lambda a: a[3]); f = min(A, key=lambda a: a[4]); hits = [blow(t, j) for t, j in zip(plan.HITS, (15, 22, 22))]
    slide = max([float(np.linalg.norm((b[5][s] - a[5][s])[[0, 2]])) for a, b in zip(A, A[1:]) for s in (0, 1) if a[5][s][1] < rig.FOOT('L')[1] * plan.SIZE + .02 and b[5][s][1] < rig.FOOT('L')[1] * plan.SIZE + .02 and plan.root(a[0])[1] is None and plan.root(b[0])[1] is None] or [0])
    ok = [(f'{len(A)} moments; widest {w[1]:.1f} m at {w[0]:.2f} s, houses start at {CLEAR:.1f}', w[1] < CLEAR), (f'below 7 m it reaches {l[2]:.1f} m at {l[0]:.2f} s, trees and lamps start at {TREES:.1f}', l[2] < TREES), (f'lowest point {d[3]:.2f} m at {d[0]:.2f} s', d[3] > -.75), (f'nearest the narrow street {f[4]:.0f} m at {f[0]:.2f} s, arena starts at {Z0:.0f}', f[4] > Z0 + 1), (f'most a standing foot slides between looks {slide:.3f} m', slide < .05), ('gap between fist or heel and its face at each blow ' + ', '.join(f'{h:.2f}' for h in hits) + ' m', max(hits) < .32)]
    for s, k in ok: print('ok  ' if k else 'FAIL', s)
    sys.exit(not all(k for _, k in ok))
