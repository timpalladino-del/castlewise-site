"""The Shadow's body: puts its joints where a pose asks and bends the skin. Game axes and metres; it faces the hero (-z)."""
import os, numpy as np
A = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'ArtSource', 'Polished', 'Shadow.npz')
D = dict(np.load(A)); NAMES = [str(n) for n in D['names']]; I = NAMES.index; JT = D['joints'].astype(float); PARENT = D['parent']; TALL = 19.
unit = lambda v: np.asarray(v, float) / max(1e-9, np.linalg.norm(v))
def turn(axis, deg):
    a = np.radians(deg); c, s = np.cos(a), np.sin(a); return {'x': np.array(((1, 0, 0), (0, c, -s), (0, s, c))), 'y': np.array(((c, 0, s), (0, 1, 0), (-s, 0, c))), 'z': np.array(((c, -s, 0), (s, c, 0), (0, 0, 1)))}[axis]
def align(a, b):
    a, b = unit(a), unit(b); v = np.cross(a, b); c = a @ b
    if c < -.9999: return -np.eye(3)
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0))); return np.eye(3) + k + k @ k / (1 + c)
def basis(f, p): f = unit(f); p = unit(np.asarray(p, float) - f * (f @ np.asarray(p, float))); return np.stack((f, p, np.cross(f, p)), 1)
def pull(u, s): u = unit(u)[:, None]; return np.eye(3) + (s - 1) * (u @ u.T)

BASE = dict(x=0., y=0., z=28., yaw=0., lean=8., twist=0., roll=0., neck=0., look=0., lookx=0., jaw=0., t=0., puff=1.,
            L=(6.2, 6.5, -4.), R=(-6.2, 6.5, -4.), Lf=(-.1, -.8, -.6), Lp=(-1, 0, 0), Rf=(.1, -.8, -.6), Rp=(1, 0, 0), sink=0., sway=0., footL=None, footR=None, toeL=0., toeR=0.)
FOOT = lambda s: JT[I('Foot' + s)] * TALL                      # where a foot stands, seen from the root

def solve(q):
    """Hands (L, R) are asked for relative to the root: x right, y up from the road, z ahead (negative is towards the hero)."""
    H = TALL * float(q['puff']); root = np.array((q['x'], q['y'], q['z']), float); Y = turn('y', q['yaw']); M = [None] * len(NAMES); P = np.zeros((len(NAMES), 3)); J = JT * H
    def put(n, m): i = I(n); p = PARENT[i]; P[i] = P[p] + M[p] @ (J[i] - J[p]); M[i] = m
    b = np.sin(q['t'] * 2.2); M[0] = Y @ turn('x', -q['lean'] * .35) @ turn('z', q['roll'] * .4); P[0] = root + Y @ np.array((.25 * np.sin(q['t'] * 1.6) + q['sway'], J[0, 1] - .25 + .14 * b - q['sink'], J[0, 2]))
    m = M[0]
    for n, k in (('Spine', .5), ('Chest', .5)): m = m @ turn('x', -q['lean'] * .65 * k - .8 * b) @ turn('y', q['twist'] * k) @ turn('z', q['roll'] * .6 * k); put(n, m)
    for n in ('Neck', 'Head'): m = m @ turn('x', q['neck'] * .5) @ turn('y', q['look'] * .5); put(n, m)
    put('Jaw', m @ turn('x', -q['jaw']))
    info = {}
    for s, g in (('L', 1), ('R', -1)):
        put('Clav' + s, M[I('Chest')]); put('Arm' + s, np.eye(3)); a, f, h = (I(k + s) for k in ('Arm', 'Fore', 'Hand')); goal = root + Y @ np.asarray(q[s], float); d = goal - P[a]; L = np.linalg.norm(d); l1, l2 = np.linalg.norm(J[f] - J[a]), np.linalg.norm(J[h] - J[f]); k = max(1., L / (.985 * (l1 + l2))); l1 *= k; l2 *= k; L = min(L, l1 + l2 - 1e-4)
        u = unit(d); c = (l1 * l1 - l2 * l2 + L * L) / (2 * L); off = np.sqrt(max(0, l1 * l1 - c * c)); pole = np.array((1.0 * g, .55, .25)); pole = unit(pole - u * (u @ pole)); P[f] = P[a] + u * c + pole * off; P[h] = goal
        for i, j in ((a, f), (f, h)): r = J[j] - J[i]; M[i] = align(r, P[j] - P[i]) @ pull(r, k)
        fr, pr = (-.05 * g, -.93, -.35), (-g, 0, 0); M[h] = Y @ basis(q[s + 'f'], q[s + 'p']) @ basis(fr, pr).T; info[s] = (P[a].copy(), P[f].copy(), P[h].copy(), k)
        # legs: each foot goes exactly where the plan puts it
        th, sh, ft = (I(v + s) for v in ('Thigh', 'Shin', 'Foot')); P[th] = P[0] + M[0] @ (J[th] - J[0]); goal = root + Y @ (J[ft] if q['foot' + s] is None else np.asarray(q['foot' + s], float)); d = goal - P[th]; L = np.linalg.norm(d); l1, l2 = np.linalg.norm(J[sh] - J[th]), np.linalg.norm(J[ft] - J[sh]); k = max(1., L / (.99 * (l1 + l2))); l1 *= k; l2 *= k; L = min(L, l1 + l2 - 1e-4)
        u = unit(d); c = (l1 * l1 - l2 * l2 + L * L) / (2 * L); off = np.sqrt(max(0, l1 * l1 - c * c)); pole = Y @ np.array((.35 * g, 0, -1.)); pole = unit(pole - u * (u @ pole)); P[sh] = P[th] + u * c + pole * off; P[ft] = goal
        for i, j in ((th, sh), (sh, ft)): r = J[j] - J[i]; M[i] = align(r, P[j] - P[i]) @ pull(r, k)
        M[ft] = Y @ turn('x', -q['toe' + s])
    m = M[0]
    for i, n in enumerate(('Tail1', 'Tail2', 'Tail3')): m = m @ turn('y', 13 * np.sin(q['t'] * 2.4 - i * .9)); put(n, m)
    info['Head'] = P[I('Head')] + M[I('Head')] @ np.array((0, .0 * H, -.17 * H)); info['Chest'] = P[I('Chest')].copy(); return np.array(M), P, J, info

def skin(q):
    M, P, J, info = solve(q); v = D['pos'].astype(float) * TALL * float(q['puff']); out = np.zeros_like(v)
    for k in range(4): b = D['bone'][:, k]; out += D['weight'][:, k:k + 1] * (np.einsum('nij,nj->ni', M[b], v - J[b]) + P[b])
    return np.c_[out[:, 2], -out[:, 0], out[:, 1]].astype(np.float32), info

FLAT = dict(f=(0, -.10, -1), p=(0, -1, .1))
def hand(s, at, f=None, p=None): r = {s: at}; r.update({s + 'f': f} if f else {}); r.update({s + 'p': p} if p else {}); return r
