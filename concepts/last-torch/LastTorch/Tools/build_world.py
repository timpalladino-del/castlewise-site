"""Blender step: makes the whole world of the first stretch and writes it for Unreal.

    python3 Tools/build_world.py [step ...]      (pip install bpy scipy pillow)   steps: textures land sea roads props things powers figures scenery

Everything is laid out round the same road the hero runs on (Tools/course.py). Game space is metres, x right, y up, z ahead.
Out: ArtSource/World/*.fbx, *.jpg, manifest.json (the Unreal import checks itself against it), Content/LastTorch/Data/Scenery.txt
(what stands where), and ArtSource/Work/mesh_*.npz, which Tools/preview.py draws.
"""
import bpy, json, math, os, sys, shutil
import numpy as np
from scipy.spatial import cKDTree, Delaunay
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import course
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(ROOT, 'ArtSource', 'World'); WORK = os.path.join(ROOT, 'ArtSource', 'Work'); RAW = os.path.join(ROOT, 'ArtSource', 'Raw'); DATA = os.path.join(ROOT, 'Content', 'LastTorch', 'Data')
for d in (OUT, WORK, DATA): os.makedirs(d, exist_ok=True)
manifest = {}; B = lambda v: np.c_[v[:, 2], -v[:, 0], v[:, 1]]; rgb = lambda h: np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)])
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1))
C = course.build(); KEYS = ('Cliffs', 'Ocean', 'Underworld', 'Causeway', 'Harbour'); FINE = {k: np.array([np.interp(np.arange(0, len(C[k]['pos']) - 1 + 1e-6, .1), np.arange(len(C[k]['pos'])), C[k]['pos'][:, j]) for j in range(3)]).T for k in KEYS}; TREE = {k: cKDTree(FINE[k][:, [0, 2]]) for k in KEYS}

# ---------------------------------------------------------------- noise
def noise(x, z, size, seed=0):
    """Smooth random hills, -1..1."""
    x, z = np.asarray(x, float) / size + seed * 17.13, np.asarray(z, float) / size - seed * 9.7; i, j = np.floor(x).astype(np.int64), np.floor(z).astype(np.int64); u, v = x - i, z - j
    def g(a, b): h = (a * 374761393 + b * 668265263 + seed * 1442695040) & 0xFFFFFFFF; h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF; t = (h ^ (h >> 16)) / 4294967296. * 2 * np.pi; return np.cos(t), np.sin(t)
    f = lambda t: t * t * t * (t * (6 * t - 15) + 10); d = lambda a, b: (lambda q: q[0] * (u - a) + q[1] * (v - b))(g(i + a, j + b)); U, V = f(u), f(v)
    return 1.5 * ((d(0, 0) * (1 - U) + d(1, 0) * U) * (1 - V) + (d(0, 1) * (1 - U) + d(1, 1) * U) * V)
def fbm(x, z, size, seed=0, n=4): return sum(noise(x, z, size / 2 ** k, seed + k) * .5 ** k for k in range(n)) / 1.6
def ridge(x, z, size, seed=0, n=4): return sum((1 - np.abs(noise(x, z, size / 2 ** k, seed + k)) * 1.6) * .5 ** k for k in range(n)) / 1.9

# ---------------------------------------------------------------- the lie of the land
END = C['Causeway']['pos'][-1]; SPLIT, JOIN = C['Cliffs']['pos'][-1], C['Causeway']['pos'][0]; LONG = {k: (len(C[k]['pos']) - 1) * course.STEP for k in KEYS}
ZC = lambda s: np.interp(s, np.arange(len(C['Cliffs']['pos'])) * course.STEP, C['Cliffs']['pos'][:, 2])                # how far ahead a place on the cliff road lies
GORGE = 900; HALL = (760, 940); ISLAND = 850                          # the three big places: a bridge over a cleft in the cliffs, the great hall of the dead, the island in the middle of the sea road
ARENA = JOIN[2] + 500
def aside(road, s, off): c = C[road]; i = min(len(c['pos']) - 1, int(round(s / course.STEP))); p, h = c['pos'][i], c['heading'][i]; return p[0] + math.cos(h) * off, p[2] - math.sin(h) * off
ISLES = [(-70, ARENA + 185, 26, 26), (136, ARENA + 235, 40, 40), (-157, ARENA + 365, 62, 62), (108, ARENA + 450, 26, 22), (-58, ARENA + 605, 28, 30), (193, ARENA + 675, 72, 78), (-120, ARENA + 825, 50, 46), (118, ARENA + 920, 34, 30), (-322, ARENA + 630, 90, 88), (338, ARENA + 1030, 120, 120), (-242, ARENA + 1180, 110, 96),
         (-150, 520, 34, 5), (-260, 260, 50, 34), (-210, 760, 44, 40), (-250, 1010, 66, 56), (-150, 1330, 32, 30), (-300, 1560, 90, 84), (-215, 1900, 46, 40), (-205, 2230, 44, 42), (-262, 2620, 84, 78), (-190, 2980, 38, 36), (-20, 2120, 11, 20), (-14, 2790, 12, 24), (-92, JOIN[2] + 215, 38, 36), (124, JOIN[2] + 290, 44, 46), (-178, JOIN[2] + 450, 60, 58)] + [(*aside('Ocean', 1180, o), 21, 5) for o in (-47, 47)]

def near(k, x, z): d, i = TREE[k].query(np.c_[x, z]); return d, FINE[k][i, 1], i * course.STEP * .1

OFF = lambda z: np.interp(z, [-300, -20, 30, 110, 150, 200, 240, 330, *ZC([430, 540, 620, 700, 800, 1000, 1090, 1180, 1290, 1380, 1460, 1560, 1660, 1760, 1800])], [40, 24, 13, 12, 22, 22, 12.5, 12, 13, 26, 36, 22, 13, 13, 26, 15, 12, 24, 12, 14, 28, 24, 27])
OLD = lambda z: np.interp(z, [-400, 330, SPLIT[2] - 32, SPLIT[2] + 158, JOIN[2] - 160, JOIN[2] + 40, 9000], [-400, 330, 370, 560, 560, 760, 6411])      # how the coast bends at the crossroads and at the headland, whatever the length of the roads between
def gorge(x, z):
    """A cleft in the cliffs, open to the sea and closed inland. 1 inside; and how far away its edge is."""
    r = x - np.interp(z, C['Cliffs']['pos'][:, 2], C['Cliffs']['pos'][:, 0]); w = np.interp(r, [-60, 0, 90, 175], [84, 63, 42, 15]); d = np.abs(z - ZC(GORGE) - 13 * noise(x, 0 * x, 62, 92) * sm(20, 70, np.abs(r))) + 5 * fbm(x, z, 24, 91); out = np.maximum(d - w, r - 168 + 6 * fbm(x, z, 24, 93)); return 1 - sm(-6, 6, out), out
def land(x, z):
    """Height, and how grassy, how deep in the underworld, and how sheltered each point is."""
    x, z = np.asarray(x, float), np.asarray(z, float); oz = OLD(z); rx = np.interp(z, C['Cliffs']['pos'][:, 2], C['Cliffs']['pos'][:, 0]); coast = np.interp(oz, [-400, 380, 430, 470, 540, 640, 742], [0, 0, 2, 10, 16, 17, 14]) + (SPLIT[0] - 25.4) * sm(380, 470, oz) + np.where(oz < 400, rx - OFF(z), (rx - OFF(z)) * (1 - sm(380, 440, oz))) + 13 * noise(0 * z, z, 210, 78) * sm(480, 555, oz) * sm(640, 565, oz)
    dn = near('Cliffs', x, z)[0]; wob = (9 * fbm(x, z, 70, 3) + 3.2 * fbm(x, z, 17, 5)) * (.28 + .72 * sm(14, 60, dn)); inland = np.minimum(x - coast + wob, 738 + .3 * np.maximum(0, x - 30) - oz + wob * .8)
    dC, yC, sC = near('Cliffs', x, z); dO, yO, sO = near('Ocean', x, z); dU, yU, sU = near('Underworld', x, z); dW, yW, sW = near('Causeway', x, z); right = np.maximum(0, x - rx)
    hills = (ridge(x, z, 150, 11) - .28) * 92 * sm(34, 190, right) * (1 - .6 * sm(700, 760, oz)); far = ridge(x, z, 420, 21) * 150 * sm(170, 620, right)
    top = 30.6 + (yC - 30.9) * sm(230, 50, dC) + 2.6 * fbm(x, z, 46, 7) + np.maximum(0, hills) + far; top = top * (1 - .25 * sm(640, 742, oz) * (1 - sm(60, 160, x)))
    edge = sm(-7, 7, inland + 1.5 * noise(x, z, 6, 9)); step = top * edge; step += 2.2 * np.sin(step * .9 + 2 * noise(x, z, 20, 4)) * edge * (1 - edge) * 3; h = np.where(inland > -7, step, 0) - 13 * (1 - sm(-34, -5, inland))
    gc, gd = gorge(x, z); h = h * (1 - gc) + np.minimum(h, -12.6) * gc; LU = LONG['Underworld']; hall = sm(HALL[0] - 50, HALL[0] + 20, sU) * sm(HALL[1] + 50, HALL[1] - 20, sU)
    under = sm(55 + 40 * hall, 10 + 30 * hall, dU) * sm(30, 110, sU) * sm(LU, LU - 40, sU)
    for ix, iz, r, ih in ISLES: d = np.hypot(x - ix, (z - iz)) + .28 * r * fbm(x, z, r * .9, 31) + 2 * noise(x, z, 9, 8); e = sm(r, r * .78, d); h = np.maximum(h, -13 + 13 * sm(r * 1.5, r, d) + (ih * (.62 + .38 * sm(r * .8, 0, d)) + 3 * noise(x, z, 14, 6)) * e)
    dE = np.hypot(x - END[0], z - END[2]) + 6 * fbm(x, z, 40, 12) + 1.6 * noise(x, z, 8, 2); h = np.maximum(h, -13 + 13 * sm(78, 50, dE) + (END[1] - .25) * sm(50, 41, dE) + 42 * np.maximum(0, ridge(x, z, 60, 15) - .1) * sm(8, 46, z - END[2] - 10) * sm(70, 40, dE))
    ix, iz = aside('Ocean', ISLAND, 0); d = np.hypot(x - ix, (z - iz) * .86) + 11 * fbm(x, z, 46, 94) + 1.5 * noise(x, z, 8, 95); rest = sm(64, 54, d); h = np.maximum(h, -13 + 13 * sm(96, 64, d) + (4.1 + 11 * np.maximum(0, ridge(x, z, 44, 96) - .12) * sm(15, 34, dO) * sm(64, 44, d)) * rest)      # the island on the sea road
    # cuttings for the four roads
    flat = lambda d, a, b: 1 - sm(a, b, d)
    w = flat(dC, 6, 19) * (oz < 408) * (1 - gc); h = h * (1 - w) + (yC - .16) * w
    wall = np.maximum(top, yU + 24 * sm(20, 110, sU) * sm(LU + 5, LU - 50, sU) + 5 * fbm(x, z, 22, 17) + 3); lip = 7.4 + (4.2 + 2.6 * fbm(x, z, 16, 19)) * sm(30, 90, sU) + 32 * hall; cw = sm(3, 22, sU); u = np.where(dU < lip, yU - .16, yU + (wall - yU) * sm(0, 1, (dU - lip) / (10 + 4 * noise(x, z, 11, 23)))); near_ = 1 - sm(24 + 34 * hall, 36 + 34 * hall, dU); inC = (dU < 36 + 34 * hall) & (inland > -4); h = np.where(inC, h * (1 - cw * near_) + u * cw * near_, h)
    k = flat(dO, 8, 15) * (sO > 4); h = np.where(k > 0, np.minimum(h, (yO - .22 - (.18 + 3.4 * sm(14, 44, sO)) * (1 - rest)) * k + h * (1 - k)), h); k = flat(dW, 9, 17) * (z < END[2] - 52); h = np.where(k > 0, np.minimum(h, (yW - .4 - 4.5 * sm(4, 30, sW)) * k + h * (1 - k)), h)
    k = flat(dW, 6, 16) * (z >= END[2] - 52); h = h * (1 - k) + np.minimum(h, yW - .16) * k
    return h, under, np.minimum(np.minimum(dC, dO), np.minimum(dU, dW)), np.where(np.abs(gd) < 60, np.minimum(inland, gd), inland)

# ---------------------------------------------------------------- meshes
class Mesh:
    def __init__(s): s.P, s.T, s.U, s.K, s.M, s.N, s.n, s.mats = [], [], [], [], [], [], 0, []
    def add(s, P, T, mat, col=(1, 1, 1), uv=None, N=None, away=None):
        P = np.asarray(P, float); T = np.asarray(T, int).reshape(-1, 3)
        if away is not None: c = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); f = (c * (P[T].mean(1) - away)).sum(1) > 0; T = T.copy(); T[f] = T[f][:, ::-1]                # game axes: seen from outside the corners run the other way
        col = np.broadcast_to(np.asarray(col, float), (len(P), 3)) if np.ndim(col) < 2 else np.asarray(col, float)
        if mat not in s.mats: s.mats.append(mat)
        s.P.append(P); s.T.append(T + s.n); s.U.append(np.zeros((len(P), 2)) if uv is None else np.asarray(uv, float)); s.K.append(col); s.M.append(np.full(len(T), s.mats.index(mat))); s.N.append(np.full((len(P), 3), np.nan) if N is None else np.broadcast_to(np.asarray(N, float), (len(P), 3))); s.n += len(P); return s
    def done(s): return [np.concatenate(a) for a in (s.P, s.T, s.U, s.K, s.M, s.N)]
    def grid(s, G, mat, col=(1, 1, 1), uv=None, flip=False, away=None):
        """A sheet of points [rows, columns, 3]."""
        G = np.asarray(G, float); r, c = G.shape[:2]; i, j = np.meshgrid(np.arange(r - 1), np.arange(c - 1), indexing='ij'); a = (i * c + j).ravel(); q = np.c_[a, a + 1, a + c + 1, a, a + c + 1, a + c]; q = q.reshape(-1, 3); q = q[:, ::-1] if flip else q
        col = np.asarray(col, float); col = col.reshape(-1, 3) if col.ndim == 3 else col; return s.add(G.reshape(-1, 3), q, mat, col, None if uv is None else np.asarray(uv).reshape(-1, 2), away=away)
    def lathe(s, prof, mat, col=(1, 1, 1), n=20, at=(0, 0, 0), flutes=0, depth=.06, axis='y'):
        """Turns a list of (radius, height) round the upright axis."""
        a = np.linspace(0, 2 * np.pi, n + 1); G = np.array([[(r * (1 - (depth * (abs(math.sin(t * flutes / 2)) < .5) if flutes else 0)) * math.sin(t), y, r * (1 - (depth * (abs(math.sin(t * flutes / 2)) < .5) if flutes else 0)) * math.cos(t)) for t in a] for r, y in prof]); G = G[..., [1, 0, 2]] if axis == 'x' else G
        uv = np.array([[(t / 2 / np.pi * 2, y) for t in a] for r, y in prof]); return s.grid(G + np.array(at), mat, col, uv, flip=axis != 'x')
    def box(s, lo, hi, mat, col=(1, 1, 1), bevel=.04):
        lo, hi = np.array(lo, float), np.array(hi, float); c, h = (lo + hi) / 2, (hi - lo) / 2; b = min(bevel, h.min() * .5)
        for ax in range(3):
            for sg in (-1, 1):
                o = [k for k in range(3) if k != ax]; p = [np.array([0., 0, 0]) for _ in range(4)]
                for q, (u, v) in zip(p, ((-1, -1), (1, -1), (1, 1), (-1, 1))): q[ax] = sg * h[ax]; q[o[0]] = u * (h[o[0]] - b); q[o[1]] = v * (h[o[1]] - b)
                f = [(0, 1, 2), (0, 2, 3)]; n = np.cross(p[1] - p[0], p[2] - p[0]); f = f if n[ax] * sg > 0 else [t[::-1] for t in f]; s.add(np.array(p) + c, f, mat, col)
        if b > 0:                                                   # chamfers: one strip along each of the twelve edges, one corner at each of the eight
            for ax in range(3):
                o = [k for k in range(3) if k != ax]
                for su in (-1, 1):
                    for sv in (-1, 1):
                        p = []
                        for e, w in ((-1, 0), (1, 0), (1, 1), (-1, 1)): q = np.zeros(3); q[ax] = e * (h[ax] - b); q[o[0]] = su * (h[o[0]] - (b if w else 0)); q[o[1]] = sv * (h[o[1]] - (0 if w else b)); p.append(q)
                        f = [(0, 1, 2), (0, 2, 3)]; n = np.cross(p[1] - p[0], p[2] - p[0]); f = f if n[o[0]] * su + n[o[1]] * sv > 0 else [t[::-1] for t in f]; s.add(np.array(p) + c, f, mat, col)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    for sz in (-1, 1): g = np.array([sx, sy, sz]); p = np.array([g * (h - b * (1 - np.eye(3)[k])) for k in range(3)]); s.add(p + c, [(0, 1, 2)] if np.dot(np.cross(p[1] - p[0], p[2] - p[0]), g) > 0 else [(2, 1, 0)], mat, col)
        return s
    def put(s, o, at=(0, 0, 0), yaw=0., scale=1., tint=None, pitch=0., roll=0.):
        P, T, U, K, M, N = o.done(); R = turn(yaw, pitch, roll)
        for m in range(len(o.mats)): t = T[M == m]; u, inv = np.unique(t, return_inverse=True); s.add((P[u] * scale) @ R.T + np.array(at), inv.reshape(-1, 3), o.mats[m], K[u] if tint is None else K[u] * tint, U[u], N[u] @ R.T)
        return s
def turn(yaw, pitch=0., roll=0.):
    c, s_ = math.cos(yaw), math.sin(yaw); Y = np.array([[c, 0, s_], [0, 1, 0], [-s_, 0, c]]); c, s_ = math.cos(pitch), math.sin(pitch); X = np.array([[1, 0, 0], [0, c, -s_], [0, s_, c]]); c, s_ = math.cos(roll), math.sin(roll); Z = np.array([[c, -s_, 0], [s_, c, 0], [0, 0, 1]]); return Y @ X @ Z

def scene(cm=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    try: bpy.ops.preferences.addon_enable(module='io_scene_fbx')
    except Exception: pass
    if cm: bpy.context.scene.unit_settings.scale_length = .01
def fbx(name, objects, kinds):
    for o in bpy.data.objects: o.select_set(o in objects)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + '.fbx'), use_selection=True, object_types=kinds, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', mesh_smooth_type='FACE', use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False, colors_type='LINEAR', primary_bone_axis='Y', secondary_bone_axis='X')
def note(name, P, tris, slots, **more):
    p = B(P) * 100; lo, hi = p.min(0), p.max(0); manifest[name] = {'min': [round(float(v), 1) for v in (lo[0], -hi[1], lo[2])], 'max': [round(float(v), 1) for v in (hi[0], -lo[1], hi[2])], 'tris': int(tris), 'slots': slots, **more}; print(f'{name:20s}{tris:8d} tris  {slots}', flush=True)

def outwards(P, T, N, M, slots):
    """Turns every triangle to face out. Game axes are left-handed next to Blender's, so this is settled once, here, in Blender's terms:
    where normals were given they decide; otherwise each connected piece must enclose a positive volume, and a flat piece faces up."""
    from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
    Q = B(P); c = np.cross(Q[T[:, 1]] - Q[T[:, 0]], Q[T[:, 2]] - Q[T[:, 0]]); flip = np.zeros(len(T), bool); given = ~np.isnan(N[T]).any((1, 2)); g = B(np.nan_to_num(N))[T].mean(1); flip[given] = (c * g).sum(1)[given] < 0
    free = ~given & ~np.isin(M, [i for i, x in enumerate(slots) if x in ('Sky', 'Far', 'Road', 'Border', 'Mosaic', 'Falls', 'Leaf', 'Wave', 'Shield') + PAINTED or (x == 'Rock' and 'Road' in slots)])
    if free.any():
        _, w = np.unique(np.round(P / .002).astype(np.int64), axis=0, return_inverse=True); t = w.ravel()[T[free]]; n = w.max() + 1; _, lab = connected_components(coo_matrix((np.ones(2 * len(t)), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), (n, n)), directed=False); k = lab[t[:, 0]]; m = k.max() + 1; f = T[free]
        area = np.linalg.norm(c[free], axis=1); mid = Q[f].mean(1); A = np.bincount(k, area, m) + 1e-12; cen = np.stack([np.bincount(k, area * mid[:, i], m) / A for i in range(3)], 1); vol = np.bincount(k, ((mid - cen[k]) * c[free]).sum(1), m); up = np.bincount(k, c[free][:, 2], m); flat = np.abs(vol) < 1e-3 * A ** 1.5; flip[free] = np.where(flat, up < 0, vol < 0)[k]
    T = T.copy(); T[flip] = T[flip][:, ::-1]; return T
PAINTED = ('Goddess', 'Colossus', 'Temple', 'Olive', 'Boulder', 'Coral', 'Crystal', 'Dolphin', 'Fallen', 'Mast', 'DarkColumn', 'Garland', 'Yardarm', 'Lintel', 'Lion', 'Treasure', 'Seahorse', 'Tripod', 'Thunder', 'Amphora')

def dim(P, T, N=None, rays=40, reach=2.2, seed=1, floor=None):
    """How much open sky each corner sees, 0..1: the soft shade that gathers in creases and under ledges."""
    from mathutils.bvhtree import BVHTree; key = np.round(P / 2e-3).astype(np.int64); _, i, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); Q = P[i]; t = inv[T]; t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]; tree = BVHTree.FromPolygons(Q.tolist(), t.tolist())
    c = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]); n = np.zeros_like(P); [np.add.at(n, T[:, k], c) for k in range(3)]; n /= np.maximum(1e-9, np.linalg.norm(n, axis=1, keepdims=True)); n = n if N is None else np.where(np.isnan(N), n, N); _, pick, back = np.unique(np.round(np.c_[P / 2e-3, n * 2]).astype(np.int64), axis=0, return_index=True, return_inverse=True); out = np.ones(len(P)); g = np.random.default_rng(seed); d = g.normal(size=(rays, 3)); d /= np.linalg.norm(d, axis=1, keepdims=True)
    for j in pick:
        e = d * np.sign(d @ n[j])[:, None] * .98 + n[j] * .25; o = P[j] + n[j] * .02; hit = 0.; w = np.maximum(0, e @ n[j]) + .05
        for v, q in zip(e, w):
            if floor is not None and v[1] < -1e-3 and (o[1] - floor) / -v[1] < reach: hit += q * (1 - (o[1] - floor) / -v[1] / reach) * .8; continue
            h = tree.ray_cast(o.tolist(), v.tolist(), reach)[3]; hit += q * (1 - h / reach) ** .6 if h else 0
        out[j] = 1 - hit / w.sum()
    return np.clip(out[pick][back.ravel()] * 1.12, 0, 1)

def export(name, m, smooth=42, weld=True, shade=None, part=False):
    P, T, U, K, M, N = m.done(); T = outwards(P, T, N, M, m.mats); scene()
    if shade:                                                        # shade = (how far it looks, height of the ground or None, strength)
        # the world turned inside out? corners run the other way in game axes, so the way out is told by the finished triangles
        a = dim(P, T[:, ::-1], N, reach=shade[0], floor=shade[1]); K = K * (1 - shade[2] * (1 - a))[:, None]
    if part: np.savez(os.path.join(WORK, 'mesh_' + name + '.npz'), pos=P.astype(np.float32), tri=T.astype(np.int32), uv=U.astype(np.float32), col=K.astype(np.float32), mat=M.astype(np.int8), slots=m.mats, nor=N.astype(np.float32)); print(f'{name:20s}{len(T):8d} tris  (a part)', flush=True); return
    slots = [x + '_Near' if x in ('Marble', 'Bronze', 'Gold', 'Glow', 'Glass', 'Leaf') + PAINTED + (('Wood', 'Window') if 'Harbour' in name else ()) and name.startswith(('SM_Low', 'SM_High', 'SM_Block', 'SM_Gate')) else x for x in m.mats]; me = bpy.data.meshes.new(name)
    if weld and np.isnan(N).all():                                   # join what touches, so light runs smoothly over it
        key = np.round(np.c_[P / 1e-3, U / 1e-3, K / .01]).astype(np.int64); _, i, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); P, U, K, N, T = P[i], U[i], K[i], N[i], inv[T]
    ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2]); T, M = T[ok], M[ok]; np.savez(os.path.join(WORK, 'mesh_' + name + '.npz'), pos=P.astype(np.float32), tri=T.astype(np.int32), uv=U.astype(np.float32), col=K.astype(np.float32), mat=M.astype(np.int8), slots=slots, nor=N.astype(np.float32))
    me.from_pydata(B(P).tolist(), [], T.tolist()); L = T.ravel(); me.uv_layers.new(name='UVMap').data.foreach_set('uv', U[L].astype(np.float32).ravel()); me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', np.c_[np.clip(K[L], 0, 1), np.ones(len(L))].astype(np.float32).ravel())
    for t in slots: me.materials.append(bpy.data.materials.new(t))
    me.polygons.foreach_set('material_index', M.astype(np.int32)); me.polygons.foreach_set('use_smooth', np.ones(len(T), bool)); me.update()
    me.set_sharp_from_angle(angle=math.radians(smooth))
    if not np.isnan(N).all(): me.normals_split_custom_set_from_vertices([tuple(v) for v in B(np.nan_to_num(N))])      # where none was given the angle decides
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); fbx(name, [o], {'MESH'}); note(name, P, len(T), slots)

# ---------------------------------------------------------------- steps
def scatter(want, box, sizes, rng):
    """Random points whose spacing follows want(x, z)."""
    out = []
    for k, s in enumerate(sizes): x, z = np.meshgrid(np.arange(box[0], box[1], s), np.arange(box[2], box[3], s)); x, z = x.ravel() + rng.uniform(-.36, .36, x.size) * s, z.ravel() + rng.uniform(-.36, .36, z.size) * s; w = want(x, z); ok = (w >= s * (1 if k else 0)) & (w < (sizes[k + 1] if k + 1 < len(sizes) else 1e9)); out.append(np.c_[x[ok], z[ok]])
    return np.concatenate(out)

def step_land():
    rng = np.random.default_rng(4)
    def want(x, z):
        h, u, d, i = land(x, z); s = np.where(d < 44, 2., np.where(d < 110, 4.6, np.where(d < 280, 10., 24.))); s = np.where((np.abs(i) < 11) & (d < 190), np.minimum(s, 2.9), s); isl = h > -12.4; return np.where(isl | (i > -40), np.where(isl & (i < -34) & (d < 420), np.minimum(s, 4.), s), 60.)
    q = scatter(want, (-460, 900, -260, END[2] + 330), (2., 2.9, 4., 4.6, 10., 24., 60.), rng); h, u, d, inl = land(q[:, 0], q[:, 1]); T = Delaunay(q).simplices; P = np.c_[q[:, 0], h, q[:, 1]]; T = T[P[T, 1].max(1) > -5]
    a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]; n = np.cross(b - a, c - a); T[n[:, 1] < 0] = T[n[:, 1] < 0][:, ::-1]; n[n[:, 1] < 0] *= -1; N = np.zeros_like(P); [np.add.at(N, T[:, k], n) for k in range(3)]; N /= np.maximum(1e-9, np.linalg.norm(N, axis=1, keepdims=True)); ny = N[:, 1]
    steep = sm(.86, .5, ny) * sm(8.2, 12, d); bump = 1.9 * fbm(P[:, 0] + P[:, 1] * 1.7, P[:, 2] - P[:, 1] * 1.3, 11, 41) + .9 * noise(P[:, 0] - P[:, 1] * 2.2, P[:, 2] + P[:, 1] * 2., 3.6, 43); P += N * (bump * steep)[:, None]
    dirt = sm(.25, .5, fbm(P[:, 0], P[:, 2], 13, 51)) * .55 + sm(7.6, 5.2, d + 1.3 * noise(P[:, 0], P[:, 2], 3, 52)) * .75; grass = sm(.74, .88, ny) * (1 - np.clip(dirt, 0, 1)) * sm(1.2, 3.5, P[:, 1]) * (1 - sm(.1, .5, u)); shade = np.clip(.62 + .38 * sm(0, 22, P[:, 1]) - .30 * u + .10 * noise(P[:, 0], P[:, 2], 26, 53), 0, 1)
    low = np.zeros(len(P))
    for r_, w_ in ((5., .5), (14., .5)): low += w_ * np.mean([np.clip((land(P[:, 0] + r_ * math.cos(a), P[:, 2] + r_ * math.sin(a))[0] - P[:, 1]) / r_, 0, 1.6) for a in np.arange(0, 6.28, .7854)], 0)
    shade = np.clip(shade * (1 - .62 * np.clip(low * 1.25, 0, 1)), 0, 1); K = np.c_[grass, u, shade]; z = P[T, 2].mean(1); dd = d[T].min(1); tag = np.where(dd > 150, 90 + (z // 600).astype(int), np.clip((z + 260) // 140, 0, 60).astype(int))
    for t in np.unique(tag): u_, i = np.unique(T[tag == t], return_inverse=True); m = Mesh(); m.add(P[u_], i.reshape(-1, 3), 'Land', K[u_], np.c_[P[u_, 0], P[u_, 2]] / 7, N[u_]); export(f'SM_Land_{t:02d}', m, 70)
    # mountains on the horizon (the host carries them along with the camera, round the point (30, 850)): painted ranges one behind the other. Each sinks into the sea at both ends, so no range ever repeats or mirrors beside itself
    m = Mesh(); rng_ = np.random.default_rng(21)
    for k, n, r0, wide, tall in ((1., 7, 5600., 1.30, .200), (0., 6, 3700., .98, .168)):
        for i in range(n):
            mid, r, flip = 2 * math.pi * (i + .5 * k) / n + rng_.uniform(-.06, .06), r0 + 160 * (i % 3), (i + int(k)) % 2; u = np.linspace(0, 1, 33); H_ = r * tall * rng_.uniform(.84, 1.14); a_ = mid + (u - .5) * wide; sink = H_ * 1.02 * (1 - sm(0, .30, u) * sm(0, .30, 1 - u)); X, Z = r * np.sin(a_) + 30, r * np.cos(a_) + 850; low_ = -.05 * H_ - sink
            G = np.stack([np.stack([X, low_ + H_ * 1.05 * t_, Z], -1) for t_ in (0., 1.)], 1); m.grid(G, 'Far', np.broadcast_to((k, 0., 1.), G.shape), np.stack([np.stack([.01 + .98 * (1 - u if flip else u), 0 * u + v_], -1) for v_ in (.002, .998)], 1))
    export('SM_Mountains', m, 180, weld=False)

def step_falls():
    """Sheets of water that come over the edge of the high ground and drop into the sea, or into the dark."""
    m = Mesh(); made = 0
    for road, s_, side, wide, far in (('Ocean', 44, 1, 5., 90), ('Ocean', 92, 1, 8., 130), ('Ocean', 150, 1, 5.5, 170), ('Ocean', 214, 1, 9., 190), ('Ocean', 290, 1, 6.5, 190), ('Ocean', 400, 1, 11., 190), ('Ocean', 530, 1, 7., 190), ('Ocean', 660, 1, 13., 190), ('Ocean', 800, 1, 8., 200), ('Ocean', 960, 1, 12., 200), ('Ocean', 1090, 1, 7., 200), ('Ocean', 1240, 1, 14., 200), ('Ocean', 1390, 1, 9., 200), ('Ocean', 1520, 1, 7., 170),
                                      ('Cliffs', 120, 1, 6., 200), ('Cliffs', 884, 1, 9., 260), ('Cliffs', 902, 1, 16., 260), ('Cliffs', 921, 1, 7., 260), ('Cliffs', 1180, 1, 7., 220), ('Cliffs', 1480, 1, 9., 220),
                                      ('Underworld', 196, -1, 4.5, 40), ('Underworld', 268, 1, 4., 40), ('Underworld', 430, -1, 5., 40), ('Underworld', 610, 1, 5., 40), ('Underworld', 800, -1, 12., 80), ('Underworld', 852, 1, 16., 80), ('Underworld', 905, -1, 9., 80), ('Underworld', 1080, 1, 5., 40), ('Underworld', 1250, -1, 5.5, 40), ('Underworld', 1430, 1, 5., 40)):
        c = C[road]; i = int(s_ / course.STEP); p, h = c['pos'][i], c['heading'][i]; o = np.arange(8.6, far, .5); X, Z = p[0] + math.cos(h) * o * side, p[2] - math.sin(h) * o * side; y = land(X, Z)[0]; base = 0. if road != 'Underworld' else p[1]; up = np.flatnonzero((y > base + 17) & (np.gradient(y, o) < .9))
        if not len(up): print('no fall at', road, s_); continue
        t = up[0]; foot = np.flatnonzero(y[:t] < base + 1.2); f = foot[-1] if len(foot) else 0; top = y[t] + .25; d = np.array([math.cos(h) * side, 0, -math.sin(h) * side]); w = np.array([-d[2], 0, d[0]])
        prof = [(o[t] + 4., top + .05), (o[t] + 1.4, top)]; prev = o[t] + 1.4
        for v in np.linspace(.04, 1, 20): yy = top + (base - .4 - top) * v; face = np.interp(yy, np.maximum.accumulate(y[f:t + 1]), o[f:t + 1]) if t > f else o[t]; prev = min(prev, face - 1.1 - 1.2 * math.sqrt(v)); prof.append((prev, yy))
        q = np.linspace(-1, 1, 9); G = np.array([[p * [1, 0, 1] + d * (oo - .5 * (1 - u * u)) + w * u * wide / 2 * (1 + .25 * j / len(prof)) + [0, yy, 0] for u in q] for j, (oo, yy) in enumerate(prof)]); run = np.r_[0, np.cumsum(np.linalg.norm(np.diff([(a, b) for a, b in prof], axis=0), axis=1))]
        m.grid(G, 'Falls', np.broadcast_to((1, 0, 1) if road == 'Underworld' else (0, 0, 1), G.shape), np.stack([np.broadcast_to((q * .5 + .5) * wide / 6, G.shape[:2]), np.broadcast_to(run[:, None] / max(1, run[-1]), G.shape[:2])], -1)); made += 1
    export('SM_Falls', m, 180); print(made, 'falls')

def step_sea():
    rng = np.random.default_rng(9); piers = np.array([p[[0, 2]] for k in ('Ocean', 'Causeway') for p in C[k]['pos'][::7]]); pt = cKDTree(piers)
    def want(x, z): h, u, d, i = land(x, z); return np.where((h > -11) & (d < 260), 4.5, np.where(d < 70, 7., np.where(h > -12, 12., 45.)))
    q = np.concatenate([scatter(want, (-520, 760, -300, END[2] + 390), (4.5, 7., 12., 45.), rng), np.array([(-300 + r * math.cos(a), 2500 + r * math.sin(a)) for r in (3100, 3600, 4300, 5400, 7200, 10500) for a in np.arange(0, 6.28, .1)])]); h = land(q[:, 0], q[:, 1])[0]; T = Delaunay(q).simplices; keep = h[T].min(1) < 2.5; T = T[keep]; u_, T = np.unique(T, return_inverse=True); T = T.reshape(-1, 3); q, h = q[u_], h[u_]      # corners that no triangle uses would only confuse the import
    a, b, c = q[T[:, 0]], q[T[:, 1]], q[T[:, 2]]; f = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]) > 0; T[f] = T[f][:, ::-1]; dp = pt.query(q)[0]; foam = np.maximum(sm(-4.5, -.4, h), .55 * sm(6.5, 3.5, dp)); m = Mesh(); m.add(np.c_[q[:, 0], np.zeros(len(q)), q[:, 1]], T, 'Sea', np.c_[foam, np.maximum(sm(-13, -3, h), .5 * sm(22, 6, dp)), np.ones(len(q))], q / 9, (0, 1, 0)); export('SM_Sea', m)

TINT = {'Cliffs': (1, 1, 1), 'Ocean': (.86, 1, 1), 'Underworld': (.66, .64, .80), 'Causeway': (.86, .90, .96), 'Harbour': (1.02, .96, .90)}
def step_roads():
    for name in os.environ.get('ROADS', '').split() or KEYS:
        c = C[name]; L = (len(c['pos']) - 1) * course.STEP; s = np.arange(0, L + .01, 1.); P = np.array([np.interp(s, np.arange(len(c['pos'])) * course.STEP, c['pos'][:, k]) for k in range(3)]).T; h = np.interp(s, np.arange(len(c['pos'])) * course.STEP, c['heading']); R = np.c_[np.cos(h), 0 * h, -np.sin(h)]; t = np.array(TINT[name]); rng = np.random.default_rng(5); m = Mesh()
        prof = np.array([(-4.45, .02), (-3.80, .025), (-3, .03), (-1.1, .05), (1.1, .05), (3, .03), (3.80, .025), (4.45, .02)]); worn = lambda q, sg: .35 + .65 * sm(-.45, -.1, noise(q, q * 0 + 7 * sg, 11, 44)); G = P[:, None] + R[:, None] * prof[None, :, :1] + np.array([0, 1, 0]) * prof[None, :, 1:]; shade = .93 + .07 * noise(s[:, None] + 0 * prof[:, 0], prof[:, 0][None] * 3 + 0 * s[:, None], 9, 3); fade = (sm(8, 60, s) * (1 - sm(L - 75, L - 8, s)))[:, None, None] if name in ('Ocean', 'Underworld') else 1.; both = {'Ocean': 'Underworld', 'Underworld': 'Ocean'}.get(name)
        if name == 'Ocean': d_, y_, a_ = near(both, G[..., 0].ravel(), G[..., 2].ravel()); hi = (d_ < 4.6) & (a_ < 120) & (G[..., 1].ravel() > y_ + .04); G[..., 1] = np.where(hi, (G[..., 1].ravel() + y_) / 2 + .01, G[..., 1].ravel()).reshape(G.shape[:2])
        cut = s[(s > L / 2) & (near(both, P[:, 0], P[:, 2])[0] < 10.)][0] if both else 1e9        # from here the two roads grow together; this piece is only shown to who came this way
        G[..., 1] -= (.02 * (1 - fade[..., 0]) if name == 'Underworld' else 0); edge = np.array([.55, .86, 1, 1, 1, 1, .86, .55])[None]; KK = np.broadcast_to((shade * edge)[..., None] * (1 - fade + t * fade + (np.array(TINT['Causeway']) - 1) * (sm(L - 75, L - 8, s)[:, None, None] if both else 0)), G.shape); UV = np.stack([np.broadcast_to(prof[:, 0] / 6.6, G.shape[:2]), np.broadcast_to(s[:, None] / 6.6, G.shape[:2])], -1); m.grid(G[:, 1:7], 'Road', KK[:, 1:7], UV[:, 1:7])
        for sg, c0, c1 in ((-1, 0, 1), (1, 7, 6)): bu = np.stack([np.stack([s / 3.47 * sg, 0 * s + .996], -1), np.stack([s / 3.47 * sg, 0 * s + .004], -1)], 1); e_ = np.stack([G[:, c0], G[:, c1]], 1); m.grid(e_, 'Border', np.stack([KK[:, c0] * 1.25, KK[:, c1] * 1.12], 1), bu, flip=sg > 0)
        for c_s in {'Cliffs': (17, 148, 272, 372, 520, 620, 790, 1012, 1140, 1310, 1500, 1660, 1752), 'Ocean': (62, 180, 320, 480, 640, 790, 850, 910, 1060, 1180, 1340, 1500, 1600), 'Underworld': (62, 205, 360, 520, 640, 780, 850, 920, 1060, 1140, 1320, 1480, 1600), 'Causeway': (26, 132, 260, 400, 500, 632, 800, 970, 1140, 1300, 1430, 1466), 'Harbour': (30, 160, 320, 500, 660, 920, 1200, 1480, 1680, 1784)}[name]:
            rr, aa = np.meshgrid(np.r_[.001, .8, 1.6, 2.4, 3.05], np.linspace(0, 2 * np.pi, 49), indexing='ij'); off, along = rr * np.sin(aa), c_s + rr * np.cos(aa); q = np.array([np.interp(along, s, P[:, k]) for k in range(3)]).transpose(1, 2, 0); hh = np.interp(along, s, h); yy = np.interp(off, prof[:, 0], prof[:, 1]); D = q + np.stack([np.cos(hh) * off, yy + .014, -np.sin(hh) * off], -1); m.grid(D, 'Mosaic', np.broadcast_to(np.interp(c_s, s, fade.ravel() if np.ndim(fade) else 0 * s)[..., None] * (t - 1) + 1, 3), np.stack([.5 + .4915 * rr / 3.05 * np.sin(aa), .5 + .4915 * rr / 3.05 * np.cos(aa)], -1), away=D.mean((0, 1)) - [0, 5, 0])
        for sg in (-1, 1):                                          # kerb stones, each a little different, a few missing on the land roads
            a = 0.
            while a < L - 1.5:
                n = rng.uniform(1.3, 2.3); b = min(L, a + n); mid = (a + b) / 2
                kp = np.array([np.interp(mid, s, P[:, 0]) + math.cos(np.interp(mid, s, h)) * sg * 4.68, np.interp(mid, s, P[:, 2]) - math.sin(np.interp(mid, s, h)) * sg * 4.68]); other = min(TREE[q].query(kp)[0] for q in KEYS if q != name)
                if other > 5.0 and (name in ('Ocean', 'Causeway', 'Harbour') or rng.random() > .18):
                    q = np.array([np.interp(mid, s, P[:, k]) for k in range(3)]); hh = np.interp(mid, s, h); st = Mesh().box((-.34, -.5, -n / 2 + .03), (.34, .24 + rng.uniform(-.06, .08), n / 2 - .03), 'Marble', np.array([.93, .89, .80]) * (t + (np.array(TINT['Causeway']) - t) * (sm(L - 75, L - 8, mid) if both else 0)) * rng.uniform(.86, 1.05), .07); m.put(st, q + np.array([math.cos(hh), 0, -math.sin(hh)]) * sg * (4.68 + rng.uniform(-.04, .07)), hh + rng.uniform(-.03, .03), roll=rng.uniform(-.04, .04), pitch=-math.asin(np.clip(np.interp(mid, np.arange(len(c['slope'])) * course.STEP, c['slope']), -.6, .6)))
                a = b
        if name in ('Ocean', 'Causeway', 'Cliffs'):                  # a stone viaduct with round arches, down into the sea
            span, pier, col = (22., 4.4, np.array([.96, .90, .80])) if name == 'Cliffs' else (14., 3.2, np.array([.92, .90, .84]) * t); a0, end = {'Ocean': (42., L), 'Causeway': (6., L - 40), 'Cliffs': (GORGE - 88., GORGE + 88.1)}[name]; foot = .5 if name != 'Cliffs' else 1.6
            for k in range(int((end - a0) / span)):
                q = a0 + k * span + np.r_[0, np.linspace(pier, span, 11)]; c_ = a0 + k * span + (pier + span) / 2; rad = (span - pier) / 2; drop = np.where(q <= a0 + k * span + pier + 1e-6, 30, 1.25 + rad - np.sqrt(np.maximum(0, rad * rad - (q - c_) ** 2))); drop[-1] = drop[1] = 1.25 + rad; p = np.array([np.interp(q, s, P[:, i]) for i in range(3)]).T; hh = np.interp(q, s, h); r = np.c_[np.cos(hh), 0 * hh, -np.sin(hh)]; up = np.array([0, 1, 0]); seg = slice(1, None)
                for sg in (-1, 1):
                    o = p + r * sg * 4.55; top, low = o - up * .3, o - up * drop[:, None]; m.grid(np.stack([top[seg], low[seg]]), 'Rock', col, away=p.mean(0) - up)
                    pr = np.array([top[0], top[1], top[1] * [1, 0, 1] + [0, -9, 0], top[0] * [1, 0, 1] + [0, -9, 0]]); pr[2:] += r[:2][::-1] * sg * foot; m.add(pr, [(0, 1, 2), (0, 2, 3)], 'Rock', col * .95, away=p[:2].mean(0) * [1, 0, 1])
                lo = p - up * drop[:, None]; m.grid(np.stack([lo[seg] - r[seg] * 4.55, lo[seg] + r[seg] * 4.55]), 'Rock', col * .55, away=p.mean(0) + up * 20)
                for i, f in ((0, 1), (1, 0)): e = p[i] - up * (.3 if i == 0 else drop[1]); w = np.array([e - r[i] * 4.55, e + r[i] * 4.55, (e + r[i] * (4.55 + foot)) * [1, 0, 1] + [0, -9, 0], (e - r[i] * (4.55 + foot)) * [1, 0, 1] + [0, -9, 0]]); m.add(w, [(0, 1, 2), (0, 2, 3)], 'Rock', col * .7, away=p[:2].mean(0) * [1, 0, 1])
        # long roads are cut into pieces so that what is behind is not drawn
        V, T, U, K, M_, N = m.done(); mid_ = V[T].mean(1); z = mid_[:, 2]; z0 = P[0, 2]; end_ = TREE[name].query(mid_[:, [0, 2]])[1] * course.STEP * .1 >= cut
        for i in list(range(int((P[-1, 2] - z0) // 170) + 1)) + (['End'] if both else []):
            o = Mesh(); on = end_ if i == 'End' else ~end_ & (z >= z0 + 170 * i - (1e9 if i == 0 else 0)) & (z < z0 + 170 * (i + 1) + (1e9 if i == int((P[-1, 2] - z0) // 170) else 0))
            for j, mt in enumerate(m.mats):
                tt = T[on & (M_ == j)]
                if len(tt): u_, inv = np.unique(tt, return_inverse=True); o.add(V[u_], inv.reshape(-1, 3), mt, K[u_], U[u_])
            if o.n: export(f'SM_Road_{name}_{i}', o, 50)

# ---- what stands about ----
MARBLE, BRONZE, GOLD = np.array([.93, .88, .78]), np.array([.62, .38, .18]), np.array([1., .74, .26])
def column(h=7., r=.55, broken=0.):
    m = Mesh(); m.box((-r * 1.5, 0, -r * 1.5), (r * 1.5, .28, r * 1.5), 'Marble', MARBLE, .05); m.lathe([(r * 1.42, .28), (r * 1.48, .38), (r * 1.3, .52), (r * 1.18, .60), (r * .9, .61)], 'Marble', MARBLE, 24); n = 48; y = np.linspace(.6, h - .7, 8); prof = [(r * (1.08 - .18 * t), yy) for t, yy in zip(np.linspace(0, 1, 8), y)]; a = np.linspace(0, 2 * np.pi, n + 1); jag = np.repeat(np.random.default_rng(3).normal(0, 1, (5, n // 4)), 4, 1); jag = (jag + np.roll(jag, 1, 1) + np.roll(jag, 2, 1)) / 3; jag = np.c_[jag, jag[:, :1]]; slope = lambda k, q: broken * (.52 + .40 * k * np.sin(a + 1.1) + q * .085 * jag[int(4 * k)]); cut = slope(1., 1.)      # snapped off at a slant, with a rough face
    G = np.array([[(rr * (1 - .075 * (i % 4 < 2)) * math.sin(t), yy - (cut[i] if k == 7 else 0), rr * (1 - .075 * (i % 4 < 2)) * math.cos(t)) for i, t in enumerate(a)] for k, (rr, yy) in enumerate(prof)]); m.grid(G, 'Marble', MARBLE, flip=True)
    if broken: rr = prof[-1][0]; m.grid(np.array([G[-1]] + [np.stack([rr * k * np.sin(a), y[-1] - slope(k, 1.1) * (1 if k else 0) - (broken * .52 if not k else 0), rr * k * np.cos(a)], -1) for k in (.78, .5, .26, .001)]), 'Marble', MARBLE * .90, flip=True); return m
    t = h - .7; m.lathe([(r * .92, t), (r * 1.05, t + .06), (r * .95, t + .12), (r * 1.3, t + .34), (r * 1.36, t + .42)], 'Marble', MARBLE, 24); m.box((-r * 1.42, t + .42, -r * 1.42), (r * 1.42, h, r * 1.42), 'Marble', MARBLE, .05); return m

def leaves(m, P, N, size, cols, rng, droop=.3):
    for p, n, c in zip(P, N, cols):
        n = n / np.linalg.norm(n); u = np.cross(n, rng.normal(size=3)); u /= np.linalg.norm(u); v = np.cross(n, u); w = n * (1 - droop) + v * .6; s = size * rng.uniform(.7, 1.3); q = np.array([p - u * s * .32, p + u * s * .32, p + w * s + u * s * .05, p + w * s * .55 - u * s * .44 + n * s * .1]); m.add(q, [(0, 1, 2), (0, 2, 3)], 'Leaf', np.array([c * .8, c * .8, c * 1.12, c]), [(0, 0), (0, 0), (0, .35), (0, .2)], n)

def part(name, size=(1., 1., 1.), tint=1.):
    """A painted piece made by the props step, stretched to size."""
    z = np.load(os.path.join(WORK, 'mesh_SM_' + name + '.npz')); k = np.array(size, float); n = z['nor'].astype(float) / k; n /= np.maximum(1e-9, np.linalg.norm(n, axis=1, keepdims=True)); return Mesh().add(z['pos'].astype(float) * k, z['tri'], str(z['slots'][0]), z['col'].astype(float) * tint, z['uv'], n)
def span(name): z = np.load(os.path.join(WORK, 'mesh_SM_' + name + '.npz'))['pos']; return z.min(0).astype(float), z.max(0).astype(float)

def step_props():
    from PIL import Image
    for name, src, tris, size, whole in (('Goddess', 'goddess', 24000, 16., 1), ('Colossus', 'colossus', 26000, 92., 1), ('Temple', 'temple', 20000, 30., 1), ('Olive', 'olive', 7500, 6.2, 1), ('Boulder', 'rock', 4200, 1., 1), ('Coral', 'arch', 22000, 1., 1), ('Crystal', 'crystal', 3600, 1., 1), ('Dolphin', 'dolphin', 4200, 2.6, 1),
                                         ('Fallen', 'fallen', 7000, 1., 0), ('Mast', 'mast', 8000, 1., 0), ('DarkColumn', 'darkcolumn', 7000, 1., 0), ('Garland', 'garland', 8000, 1., 0), ('Yardarm', 'yardarm', 9000, 1., 0), ('Lintel', 'lintel', 9000, 1., 0), ('Lion', 'lion', 12000, 1., 0), ('Treasure', 'treasure', 13000, 1., 0), ('Seahorse', 'seahorse', 11000, 1., 0), ('Tripod', 'brazier', 8000, 1., 0), ('Thunder', 'bolt', 6000, 1., 0), ('Amphora', 'amphora', 7000, 1., 0), ('Pebble', 'rock', 220, 1., 0)):
        if not os.path.exists(os.path.join(RAW, src + '.glb')): print('no', src); continue
        scene(); bpy.ops.import_scene.gltf(filepath=os.path.join(RAW, src + '.glb'), merge_vertices=True); o = next(o for o in bpy.data.objects if o.type == 'MESH'); o.data.transform(o.matrix_world); o.matrix_world.identity(); o.parent = None; bpy.context.view_layer.objects.active = o
        if len(o.data.polygons) > tris * 1.02: k = o.modifiers.new('d', 'DECIMATE'); k.ratio = tris / len(o.data.polygons); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data = me
        me = o.data; turned = lambda v: np.c_[-v[:, 1], v[:, 2], v[:, 0]]; n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get('co', co); g = turned(co.reshape(-1, 3)); mid = (g.min(0) + g.max(0)) / 2; g -= [mid[0], g[:, 1].min() if name != 'Dolphin' and whole else mid[1], mid[2]]; g *= size; me.calc_loop_triangles(); T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('vertices', T); LT = np.zeros(len(T), int); me.loop_triangles.foreach_get('loops', LT); uv = np.zeros(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', uv); nor = np.zeros(len(me.loops) * 3); me.corner_normals.foreach_get('vector', nor); nor = turned(nor.reshape(-1, 3))[LT]      # its own normals: the bumps were baked against these
        for i in bpy.data.images if name != 'Pebble' else ():
            k = {'Color': 'Color', 'NormalGL': 'Normal', 'ORM': 'ORM'}.get(i.name.split('_')[0])
            if k: i.scale(1024, 1024) if k == 'ORM' and i.size[0] > 1024 else None; i.file_format = 'JPEG'; i.filepath_raw = os.path.join(OUT, f'T_{name}_{k}.jpg'); i.save(quality=88)
        y = g[:, 1][T]; tall = g[:, 1].max() - g[:, 1].min(); foot = (.50 + .50 * sm(0, .16 * tall, y - g[:, 1].min())) if name in ('Goddess', 'Colossus', 'Temple', 'Coral', 'Boulder', 'Crystal', 'Olive') else np.ones(len(T))
        m = Mesh(); m.add(g[T], np.arange(len(T)).reshape(-1, 3), 'Boulder' if name == 'Pebble' else name, np.repeat(foot[:, None], 3, 1), uv.reshape(-1, 2)[LT], nor); export('SM_' + name, m, 180, part=not whole)
    rng = np.random.default_rng(12); export('SM_Column', column(), shade=(1.6, 0., .75)); export('SM_ColumnBroken', column(4.4, .55, 1.1), shade=(1.6, 0., .75))
    # grass and flowers: normals point up so a meadow is lit as one soft surface
    def blades(m, n, r, h, root, tip, wide=.020, bend=(.15, .65)):
        """Each blade is a tapering strip in three steps that leans over more and more towards its tip."""
        for _ in range(n):
            a, q = rng.uniform(0, 6.28), r * math.sqrt(rng.random()); b = a + rng.normal() * .9; H = h * rng.uniform(.5, 1.2) * (1.12 - .5 * q / r); d = np.array([math.cos(b), 0, math.sin(b)]); w = np.array([-d[2], 0, d[0]]) * wide * (.7 + H) * rng.uniform(.7, 1.3); o = np.array([math.cos(a) * q, -.05, math.sin(a) * q]); l = rng.uniform(*bend) * H; v = rng.uniform(0, 1); hue = np.array([1 + .16 * (v - .5), 1, 1 - .2 * (v - .5)])
            at = lambda k: o + d * l * k ** 2.1 + np.array([0, H * (k - .12 * k * k * l / H), 0]); col = lambda k: (root * .55 + (root - root * .55) * min(1, k * 3) + (tip - root) * max(0, (k - .25) / .75) ** 1.1) * hue; P, K, V_ = [], [], []
            for k, f in ((0, 1.), (.38, .92), (.72, .62)): P += [at(k) - w * f, at(k) + w * f]; K += [col(k)] * 2; V_ += [(0, k)] * 2
            P.append(at(1.)); K.append(col(1.) * 1.06); V_.append((0, 1)); m.add(P, [(0, 1, 3), (0, 3, 2), (2, 3, 5), (2, 5, 4), (4, 5, 6)], 'Leaf', K, V_, (0, 1, 0))
    G0, G1 = np.array([.27, .43, .12]), np.array([.60, .74, .26]); m = Mesh(); blades(m, 44, .66, .34, G0, G1)
    for _ in range(16):                                              # clover between the blades
        a, q = rng.uniform(0, 6.28), .6 * math.sqrt(rng.random()); o = np.array([math.cos(a) * q, rng.uniform(.04, .11), math.sin(a) * q]); z_ = rng.uniform(.03, .055); t0 = rng.uniform(0, 6.28); c = np.array([.30, .52, .17]) * rng.uniform(.8, 1.15)
        for i in range(3): e, f = (np.array([math.cos(t0 + i * 2.094 + u), .12, math.sin(t0 + i * 2.094 + u)]) for u in (-.5, .5)); g_ = (e + f) / 2; m.add([o, o + e * z_, o + g_ * z_ * 1.25, o + f * z_], [(0, 1, 2), (0, 2, 3)], 'Leaf', [c * .7, c, c * 1.15, c], [(0, 0), (0, .2), (0, .25), (0, .2)], (0, 1, 0))
    export('SM_GrassA', m); m = Mesh(); blades(m, 30, .48, .62, G0 * [1.1, 1, .9], np.array([.78, .78, .36]), .018, (.25, .8))
    for _ in range(7):                                               # a few stand up in seed
        a, q = rng.uniform(0, 6.28), .4 * math.sqrt(rng.random()); H = rng.uniform(.55, .85); o = np.array([math.cos(a) * q, 0, math.sin(a) * q]); t = o + [rng.uniform(-.14, .14), H, rng.uniform(-.14, .14)]; w = np.array([.007, 0, .002]); straw = np.array([.86, .76, .42]); m.add([o - w, o + w, t + w * .6, t - w * .6], [(0, 1, 2), (0, 2, 3)], 'Leaf', [G0, G0, straw, straw], [(0, 0), (0, 0), (0, .9), (0, .9)], (0, 1, 0))
        for i in range(5): y_ = t - (t - o) * .045 * i; x_ = np.array([math.cos(i * 2.4 + a), .6, math.sin(i * 2.4 + a)]); m.add([y_, y_ + x_ * .030 + [0, .015, 0], y_ + [0, .055, 0]], [(0, 1, 2)], 'Leaf', straw * rng.uniform(.8, 1.1), [(0, .9)] * 3, (0, 1, 0))
    export('SM_GrassB', m)
    for name, pc, cc, n, h, r in (('Poppy', '#e8321c', '#2a1712', 13, .52, .085), ('Daisy', '#fffaf0', '#f6b91e', 17, .36, .07), ('Iris', '#8a5cf0', '#f3d34a', 14, .46, .075)):
        m = Mesh(); blades(m, 20, .6, .30, G0, G1); pc, cc = rgb(pc[1:]), rgb(cc[1:])
        for _ in range(n):
            a, q = rng.uniform(0, 6.28), .65 * math.sqrt(rng.random()); H = h * rng.uniform(.75, 1.2); o = np.array([math.cos(a) * q, 0, math.sin(a) * q]); t = o + [rng.uniform(-.06, .06), H, rng.uniform(-.06, .06)]; w = np.array([.008, 0, 0]); m.add([o - w, o + w, t], [(0, 1, 2)], 'Leaf', G0 * 1.3, [(0, 0), (0, 0), (0, 1)], (0, 1, 0)); up = np.array([rng.uniform(-.5, .5), 1, rng.uniform(-.9, .1)]); up /= np.linalg.norm(up); x = np.cross(up, [0, 0, 1]); x /= np.linalg.norm(x); y = np.cross(x, up); k = 6
            for i in range(k): A = 6.283 * i / k; d = x * math.cos(A) + y * math.sin(A); e = x * math.cos(A + 1.57) + y * math.sin(A + 1.57); m.add([t, t + d * r * .7 + e * r * .42 + up * r * .25, t + d * r * 1.25 + up * r * .34, t + d * r * .7 - e * r * .42 + up * r * .25], [(0, 1, 2), (0, 2, 3)], 'Leaf', [pc * .72, pc, pc * 1.1, pc], [(0, 1)] * 4, (0, 1, 0))
            m.add([t + up * r * .2 + (x * math.cos(i * 1.257) + y * math.sin(i * 1.257)) * r * .26 for i in range(5)], [(0, 1, 2), (0, 2, 3), (0, 3, 4)], 'Leaf', cc, [(0, 1)] * 5, (0, 1, 0))
        export('SM_' + name, m)
    # cypress and flowering bush
    m = Mesh(); m.lathe([(.16, -.3), (.12, .8)], 'Leaf', (.30, .20, .12), 8); y = rng.beta(1.1, 1.3, 900); a = rng.uniform(0, 6.28, 900); R = .78 * np.sin(np.pi * np.clip(y, .02, 1) ** .62) ** .8 * rng.uniform(.72, 1.06, 900); P = np.c_[R * np.cos(a), .5 + 6.6 * y, R * np.sin(a)]; N = np.c_[np.cos(a), .9 + 0 * a, np.sin(a)]; leaves(m, P, N, .52, [np.array([.10, .25, .13]) * (.75 + .5 * v) + [.05 * v, .09 * v, 0] for v in rng.random(900)], rng, .1); export('SM_Cypress', m)
    for name, petal in (('BushPink', (.95, .22, .52)), ('BushGreen', (.34, .52, .18))):
        m = Mesh(); n = 620; d = rng.normal(size=(n, 3)); d[:, 1] = np.abs(d[:, 1]) * .9; d /= np.linalg.norm(d, axis=1, keepdims=True); rr = .95 + .2 * noise(d[:, 0] * 3, d[:, 2] * 3, 1, 5) + .1 * noise(d[:, 1] * 9, d[:, 0] * 9, 1, 6); P = d * (rr * rng.uniform(.8, 1.05, n))[:, None] * [1.05, .85, 1.05]; cols = [np.array(petal) * rng.uniform(.75, 1.1) if rng.random() < .55 else np.array([.17, .36, .12]) * rng.uniform(.8, 1.4) for _ in range(n)]; leaves(m, P, d + [0, .3, 0], .30, cols, rng); export('SM_' + name, m)
    # a bridge of rock over the underworld road
    m = Mesh(); a = np.linspace(-.25, math.pi + .25, 30); b = np.linspace(0, 2 * np.pi, 17); G = np.array([[((11.5 + r_ * math.cos(q)) * math.cos(t), (12.5 + r_ * math.cos(q)) * math.sin(t) - 1.5, r_ * math.sin(q) * 1.15) for q in b] for t in a for r_ in [2.1 + .9 * abs(math.cos(t)) + .5 * math.sin(t * 7)]]); d = fbm(G[..., 0] * 1.3 + G[..., 2] * .8, G[..., 1] * 1.3 - G[..., 2], 3.6, 71); d[:, -1] = d[:, 0]; c_ = np.array([[(11.5 * math.cos(t), 12.5 * math.sin(t) - 1.5, 0)] for t in a]); v = G - c_; G = c_ + v * (1 + .42 * d[..., None]); m.grid(G, 'Rock', (.52, .46, .66)); export('SM_Bridge', m, 50, shade=(3., None, .6))
    # the beacon at the end of the road: steps, a ring of columns, and a bowl as wide as a house
    m = Mesh()
    for i in range(5): m.lathe([(9.6 - i * .9, .36 * i), (9.6 - i * .9, .36 * (i + 1)), (8.7 - i * .9, .36 * (i + 1))], 'Marble', MARBLE * (1 - .02 * i), 40)
    m.lathe([(5.2, 1.8), (0.01, 1.8)], 'Marble', MARBLE, 40); m.lathe([(2.4, 1.8), (2.5, 2.1), (1.5, 2.5), (1.25, 4.6), (1.7, 5.1), (1.6, 5.3)], 'Marble', MARBLE, 32); m.lathe([(.9, 5.2), (1.6, 5.35), (3.1, 6.1), (3.75, 7.2), (3.95, 7.35), (3.8, 7.5), (3.4, 7.3), (2.6, 6.6), (.01, 6.3)], 'Bronze', BRONZE * 1.1, 96, flutes=48, depth=.035)
    for r, y, k in ((1.64, 5.37, .07), (3.16, 6.12, .09), (3.84, 7.16, .10), (4.02, 7.42, .13)): m.lathe([(r - .05, y - k), (r + k * .8, y - k * .5), (r + k, y), (r + k * .8, y + k * .5), (r - .05, y + k)], 'Gold', GOLD, 72)
    for i in range(24):                                              # a band of sun rays and round shields under the rim
        t = math.pi * 2 * (i + .5) / 24; r, y = 3.56, 6.66; at = (r * math.sin(t), y, r * math.cos(t))
        if i % 2: m.put(Mesh().lathe([(.01, .12), (.10, .10), (.12, .05), (.25, .04), (.29, 0)], 'Gold', GOLD, 20), at, t, pitch=1.5708 + .55)
        else: f = Mesh(); f.add(np.array([(-.17, -.36, 0), (.17, -.36, 0), (0, .40, 0), (0, -.1, .11)]), [(0, 1, 3), (1, 2, 3), (2, 0, 3), (1, 0, 2)], 'Gold', GOLD * .92); m.put(f, at, t, pitch=.55)
    for i in range(8): t = math.pi * 2 * (i + .5) / 8; m.put(column(6.4, .42), (4.6 * 1.62 * math.sin(t), 0, 4.6 * 1.62 * math.cos(t)), t)
    export('SM_Beacon', m, shade=(2.4, 0., .7))
    # the guardian of the causeway: a round pier out of the sea, a stepped foot, and the sea horse
    m = Mesh(); m.lathe([(2.35, -11), (2.1, -6), (1.95, -.75), (2.2, -.6), (2.2, -.15), (2.05, 0), (.01, 0)], 'Marble', MARBLE * [.84, .90, .92], 40); m.lathe([(1.5, 0), (1.5, .22), (1.38, .30), (1.2, .34), (1.14, .95), (1.2, 1.02), (1.34, 1.10), (1.34, 1.24), (.01, 1.24)], 'Marble', MARBLE * [.9, .95, .96], 40)
    for y, r in ((.40, 1.215), (.92, 1.175), (-.38, 2.235)): m.lathe([(r - .05, y - .05), (r + .03, y - .03), (r + .045, y), (r + .03, y + .03), (r - .05, y + .05)], 'Gold', GOLD, 40)
    m.put(part('Seahorse', (3.5,) * 3), (0, 1.22 - span('Seahorse')[0][1] * 3.5, 0), 0.); export('SM_Guardian', m, shade=(1.8, None, .7))

def step_things():
    """What is on the road: things in the way, things to pick up, and the fire bowls beside it."""
    rng = np.random.default_rng(21); W = 4.2
    drum = lambda L, r, col: Mesh().lathe([(r * .55, -L / 2), (r * .98, -L / 2), (r, -L / 2 + .07), (r, L / 2 - .07), (r * .98, L / 2), (r * .55, L / 2)], 'Marble', col, 40, flutes=20, depth=.09, axis='x')
    def rubble(m, n, x0, x1, r, mat='Marble', col=MARBLE):
        for _ in range(n): s = rng.uniform(*r); c = Mesh().box((-s, -s * .7, -s * .8), (s, s * .7, s * .8), mat, col * rng.uniform(.8, 1.05), s * .3); m.put(c, (rng.uniform(x0, x1), s * .5, rng.uniform(-.7, .7)), rng.uniform(0, 6), pitch=rng.uniform(-.4, .4), roll=rng.uniform(-.4, .4))
    crystal = lambda m, at, h, lean, tw: m.put(part('Crystal'), (at[0], at[1] - h * .06, at[2]), tw, h, roll=lean)
    def stones(m, n, x0, x1, r, tint=(1, 1, 1), deep=.7):
        for _ in range(n): k = rng.uniform(*r); m.put(part('Pebble'), (rng.uniform(x0, x1), k * .30, rng.uniform(-deep, deep)), rng.uniform(0, 6), k, np.array(tint) * rng.uniform(.8, 1.08), rng.uniform(-.5, .5), rng.uniform(-.5, .5))
    for skin, col, log, beam, block, tint in (('Cliffs', MARBLE, 'Fallen', 'Garland', 'Lion', (1, 1, 1)), ('Ocean', np.array([.72, .86, .85]), 'Mast', 'Yardarm', 'Treasure', (.86, 1, 1)), ('Underworld', np.array([.46, .42, .60]), 'DarkColumn', 'Lintel', None, (.62, .54, .86))):
        # jump it: a fallen column, or a mast, right across the road
        lo, hi = span(log); L = 2.16; r = max(hi[1], hi[2], -lo[1], -lo[2]); k = .435 / r; m = Mesh()
        for j in range(4): m.put(part(log, (L / (hi[0] - lo[0]), k, k)), (-1.5 * L + j * L, .425, rng.uniform(-.05, .05)), (0 if j % 2 else math.pi) + rng.uniform(-.02, .02), pitch=(0., 2.1, 4.0, 1.1)[j])
        stones(m, 15, -W, W, (.14, .42), tint)
        if skin == 'Cliffs': leaves(m, np.c_[rng.uniform(-W, W, 90), rng.uniform(.0, .10, 90), rng.choice([-1, 1], 90) * rng.uniform(.40, .62, 90)], np.tile([0, 1., 0], (90, 1)), .17, [np.array([.24, .46, .14]) * rng.uniform(.7, 1.3) for _ in range(90)], rng)
        if skin == 'Underworld': [crystal(m, (rng.uniform(-W, W), .02, rng.choice([-1, 1]) * rng.uniform(.35, .55)), rng.uniform(.45, .95), rng.uniform(-.4, .4), rng.uniform(0, 6)) for _ in range(8)]
        export(f'SM_Low_{skin}', m, shade=(.9, 0., .85))
        # slide under it: a beam at head height on two posts
        lo, hi = span(beam); L = 3.12; y0, y1 = {'Cliffs': (1.38, 2.60), 'Ocean': (1.36, 2.54), 'Underworld': (1.24, 2.64)}[skin]; m = Mesh()
        for j in range(3): m.put(part(beam, (L / (hi[0] - lo[0]), (y1 - y0) / (hi[1] - lo[1]), 1.05 * L)), ((j - 1) * L, y0 - lo[1] * (y1 - y0) / (hi[1] - lo[1]), 0), math.pi if j % 2 else 0)
        lo, hi = span(log); q = 1.72; k = .36 / max(hi[1], hi[2])
        for sg in (-1, 1): m.box((sg * 4.36 - .52, 0, -.52), (sg * 4.36 + .52, .22, .52), 'Marble', col, .05); m.put(part(log, (q / (hi[0] - lo[0]), k, k)), (sg * 4.36, .18 + q / 2, 0), sg * .7, roll=math.pi / 2)
        stones(m, 7, -W - .6, -W + .5, (.2, .5), tint); stones(m, 7, W - .5, W + .6, (.2, .5), tint); export(f'SM_High_{skin}', m, shade=(1.2, 0., .8))
        # go round it: one lane wide
        m = Mesh()
        if block: lo, hi = span(block); k = 1.90 / (hi[0] - lo[0]); ky = k * {'Lion': 1.0, 'Treasure': 1.12}[block]; m.box((-.98, 0, -.74), (.98, .10, .74), 'Marble', col * .95, .04); m.put(part(block, (k, ky, k)), (0, .08 - lo[1] * ky, 0), math.pi); stones(m, 9, -1., 1., (.16, .44), tint, .85)
        else: [crystal(m, (x, 0, zz), h, l, rng.uniform(0, 6)) for x, zz, h, l in ((0, .05, 2.3, .03), (-.52, -.12, 1.35, .22), (.55, -.1, 1.45, -.2), (-.1, -.5, .8, .1))]; stones(m, 12, -.95, .95, (.2, .6), tint, .6)
        export(f'SM_Block_{skin}', m, shade=(1.1, 0., .85))
    for i in range(3): z = part('Pebble', np.array([(1., .8, .7), (.7, 1., .8), (.8, .7, 1.)][i]) * (.60, .44, .34)[i]); P, T, U, K, M, N = z.done(); m = Mesh(); m.add(P - (P.min(0) + P.max(0)) / 2, T, 'Boulder', K * 1.15, U, N); export(f'SM_Chunk{i}', m, 180)
    m = Mesh(); m.put(drum(1.86, .98, MARBLE * [1.25, 1.2, 1.1]))      # a drum of a fallen column that comes rolling down the road: its middle is its axle
    for sg in (-1, 1): m.lathe([(.001, sg * .85), (.16, sg * .85), (.17, sg * .80), (.30, sg * .80), (.31, sg * .86), (.56, sg * .88)][::1 if sg < 0 else -1], 'Marble', MARBLE * [.92, .86, .76], 40, axis='x')
    export('SM_Roller', m, shade=(.8, 0., .9))
    lo, hi = span('Tripod'); k = 1.60 / (hi[1] - lo[1]); m = Mesh(); m.put(part('Tripod', (k,) * 3), (0, -lo[1] * k, 0)); export('SM_Brazier', m, shade=(.9, 0., .8))
    m = Mesh(); m.lathe([(.001, -.26), (.026, -.25), (.024, .1), (.03, .22)], 'Wood', (.34, .20, .11), 12); [m.lathe([(.031, y), (.036, y + .012), (.031, y + .025)], 'Gold', GOLD, 14) for y in (-.18, .05)]; m.lathe([(.03, .20), (.05, .235), (.046, .26), (.085, .35), (.098, .41), (.082, .415), (.05, .36), (.001, .34)], 'Gold', GOLD, 18); m.lathe([(.090, .345), (.103, .352), (.103, .366), (.092, .374)], 'Gold', GOLD * .8, 24); m.lathe([(.055, .245), (.064, .255), (.055, .268)], 'Gold', GOLD * .8, 20)
    for y in np.linspace(-.15, .02, 7): m.lathe([(.027, y - .010), (.0325, y), (.027, y + .010)], 'Wood', np.array([.50, .24, .12]) * (1 if int(round(y * 1000)) % 2 else .8), 12)                       # leather wound round the grip
    for t in np.arange(0, 6.28, .7854):                              # laurel leaves round the cup, curling out at the tip
        v = np.linspace(0, 1, 7); w = .030 * np.sin(np.pi * np.clip(v * .92 + .06, 0, 1)) ** .8; rr = .052 + .052 * v + .035 * v ** 3; yy = .25 + .19 * v - .02 * v ** 4; L = np.array([[((r_ + .004 - abs(q) * .006) * math.sin(t) + q * w_ * math.cos(t), y_, (r_ + .004 - abs(q) * .006) * math.cos(t) - q * w_ * math.sin(t)) for q in (-1, 0, 1)] for r_, y_, w_ in zip(rr, yy, w)])
        m.grid(L, 'Gold', GOLD, flip=False); m.grid(L - [0, .002, 0], 'Gold', GOLD * .6, flip=True)
    export('SM_Torch', m)
    m = Mesh(); m.put(part('Thunder', (1.75,) * 3)); export('SM_Bolt', m); m = Mesh(); m.put(part('Amphora', (1.32,) * 3), (0, .08, 0)); export('SM_Relic', m)
    # gateways that show which road is which
    for name, col, mat, log, beam in (('GateOcean', np.array([.78, .93, .92]), 'Glow', 'Mast', 'Yardarm'), ('GateUnderworld', np.array([.44, .38, .60]), 'Glass', 'DarkColumn', 'Lintel')):
        m = Mesh(); lo, hi = span(log); k = .95 / max(hi[1], hi[2])
        for sg in (-1, 1):
            x = sg * 6.7; m.box((x - 1.5, -.6, -1.5), (x + 1.5, .55, 1.5), 'Marble', col, .12); m.box((x - 1.25, .5, -1.25), (x + 1.25, .95, 1.25), 'Marble', col * 1.05, .1)
            for j in range(3): m.put(part(log, (3.1 / (hi[0] - lo[0]), k, k)), (x, .9 + 3.05 * (j + .5), 0), sg * 1.1 + j * 2.2, roll=math.pi / 2)
            m.box((x - 1.35, 10.0, -1.35), (x + 1.35, 10.45, 1.35), 'Marble', col * 1.05, .1)
            if mat == 'Glow': m.put(part('Seahorse', (4.2,) * 3), (x, 12.15 - span('Seahorse')[0][1] * 4.2, 0), math.pi)
            else: crystal(m, (x, 12.3, 0), 3.2, 0, sg)
        lo, hi = span(beam); ky = 2.5 / (hi[1] - lo[1])
        for j in range(3): m.put(part(beam, (5.6 / (hi[0] - lo[0]), ky, 5.6)), ((j - 1) * 5.6, 10.2 - lo[1] * ky, 0), math.pi if j % 2 else 0)
        export('SM_' + name, m, shade=(2.2, 0., .7))
    # the sky: half a globe; each painting covers half of it and is mirrored round the back
    m = Mesh(); a = np.linspace(-math.pi, math.pi, 97); e = np.radians(np.r_[-14, -3, np.linspace(0, 90, 26)]); R = 9000.; G = np.array([[(R * math.cos(q) * math.sin(t), R * math.sin(q), R * math.cos(q) * math.cos(t)) for t in a] for q in e]); u = np.array([[((t / math.pi + .5) if abs(t) <= math.pi / 2 + 1e-6 else (1.5 - t / math.pi if t > 0 else -t / math.pi - .5)) for t in a] for q in e]); v = np.array([[float(np.clip(math.degrees(q) / 78, .004, .996)) for t in a] for q in e]); m.grid(G, 'Sky', (1, 1, 1), np.stack([u, v], -1)); export('SM_Sky', m, 180)

def step_powers():
    """The gifts of the gods: winged sandals, the trident and its wave, and the shield with the face on it."""
    from PIL import Image
    src = os.path.join(ROOT, 'ArtSource', 'Paint', 'shield.jpg')
    if os.path.exists(src):
        im = Image.open(src).convert('RGB').resize((1024, 1024), Image.LANCZOS); im.save(os.path.join(OUT, 'T_Shield.jpg'), quality=93); h = np.asarray(im.convert('L').filter(__import__('PIL.ImageFilter', fromlist=['x']).GaussianBlur(1.6)), float) / 255; keep('T_Shield_Normal.jpg', bumps(h, 5.))
    def tube(m, pts, r, mat, col, n=9, flat=1.):
        """A strap or a cord along a line of points; r may change on the way."""
        p = np.asarray(pts, float); t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); r = np.broadcast_to(r, len(p)); ref = np.array([0, 0, 1.]) if abs(t[:, 2]).mean() < .7 else np.array([0, 1., 0]); u = np.cross(t, ref); u /= np.linalg.norm(u, axis=1, keepdims=True); v = np.cross(t, u); a = np.linspace(0, 2 * np.pi, n + 1)
        G = p[:, None] + r[:, None, None] * (np.cos(a)[None, :, None] * u[:, None] + flat * np.sin(a)[None, :, None] * v[:, None]); return m.grid(G, mat, col)
    # ---- a wing: three rows of feathers, root at the origin, reaching out (+x), up and back
    WHITE, TIP = np.array([1., .95, .84]), np.array([1., .80, .40])
    def feather(m, root, way, long, wide, lift, mat, a, b):
        way = np.array(way, float); way /= np.linalg.norm(way); side = np.cross(way, [0, .25, 1.]); side /= np.linalg.norm(side); up = np.cross(side, way); t = np.linspace(0, 1, 10); q = np.linspace(-1, 1, 7); w = wide * np.sin(np.pi * np.clip(t * .86 + .09, 0, 1)) ** .62
        G = np.array([[np.array(root) + way * long * T + side * w_ * Q * (1 - .12 * Q) + up * (lift * (1 - (2 * T - 1) ** 2) * .5 - .22 * abs(Q) * w_ - .30 * long * T * T * .25) for Q in q] for T, w_ in zip(t, w)]); K = np.array([[(np.array(a) * (1 - T) + np.array(b) * T) * (.80 + .20 * (1 - abs(Q))) * (1.06 if Q == 0 else 1) for Q in q] for T in t]); under = (G - up * .007)[:, ::-1][:, 1:-1]; m.grid(np.concatenate([G, under, G[:, :1]], 1), mat, np.concatenate([K, K[:, ::-1][:, 1:-1] * .72, K[:, :1]], 1))
    def wing(sg):
        m = Mesh(); arm = lambda t: np.array([sg * (.02 + .30 * t), .03 + .17 * max(t, 0) ** .8, -.02 - .05 * t])
        fan = lambda t, a, b: (sg * math.cos(math.radians(a + (b - a) * t)), math.sin(math.radians(a + (b - a) * t)), -.34 + .12 * t)
        for i in range(8): t = i / 7.; feather(m, arm(.30 + .70 * t), fan(t, 104, 30), .29 + .15 * t, .040, .02, 'Feather', WHITE, WHITE * (.96, .93, .9))        # the long ones
        for i in range(8): t = i / 7.; feather(m, arm(.12 + .84 * t) + [0, .008, .012], fan(t, 98, 32), .18 + .07 * t, .036, .02, 'Feather', WHITE, TIP * 1.05)
        for i in range(8): t = i / 7.; feather(m, arm(.02 + .94 * t) + [0, .014, .022], fan(t, 90, 32), .10 + .03 * t, .030, .02, 'Feather', GOLD * 1.15, GOLD * 1.25)
        for i in range(8): t = i / 7.; feather(m, arm(.10 + .84 * t) + [0, .008, -.016], fan(t, 98, 32), .17 + .06 * t, .035, .02, 'Feather', WHITE, TIP * 1.05); feather(m, arm(.02 + .94 * t) + [0, .014, -.028], fan(t, 90, 32), .10 + .03 * t, .029, .02, 'Feather', GOLD * 1.15, GOLD * 1.25)
        tube(m, [arm(t) + [0, .010, .0] for t in np.linspace(-.04, 1.06, 14)], np.r_[np.linspace(.020, .024, 7), np.linspace(.022, .006, 7)], 'Gold', GOLD * 1.05, 10); return m
    L, R = wing(-1), wing(1); export('SM_WingL', L, 60); export('SM_WingR', R, 60)
    # ---- a pair of sandals side by side, toes ahead
    def sandal(sg):
        m = Mesh(); z = .005 - .305 * np.cos(np.linspace(0, np.pi, 30)); half = np.interp(z, [-.30, -.18, .02, .15, .31], [.090, .088, .080, .112, .100]) * np.sqrt(np.clip(1 - np.clip((abs(z - .005) - .205) / .100, 0, 1) ** 2, 0, 1)) + .0004; mid = np.interp(z, [-.30, 0, .31], [0, .012 * sg, -.018 * sg]); hgt = np.interp(z, [-.30, -.12, .05, .31], [.055, .050, .012, 0.])
        for y0, y1, grow, mat, col in ((-.030, .000, 1.06, 'Wood', np.array([.36, .17, .08])), (.000, .020, 1., 'Gold', GOLD), (.020, .032, .92, 'Wood', np.array([.46, .24, .10]))):
            q = np.linspace(0, 1, 9); top = np.array([[(a + (2 * k - 1) * b * grow, h + y1, c) for k in q] for a, b, c, h in zip(mid, half, z, hgt)]); bot = top.copy(); bot[..., 1] += y0 - y1; m.grid(top, mat, col); m.grid(bot, mat, col * .6, flip=True); m.grid(np.stack([bot[:, 0], top[:, 0]], 1), mat, col * .8); m.grid(np.stack([top[:, -1], bot[:, -1]], 1), mat, col * .8)
        arc = lambda zc, w, h, lean=0., n=17: [(math.cos(a) * w + np.interp(zc, z, mid), np.interp(zc, z, hgt) + .01 + math.sin(a) * h, zc + lean * math.sin(a)) for a in np.linspace(0, math.pi, n)]
        for zc, w, h, lean in ((.19, .104, .085, -.02), (.10, .096, .115, -.03), (.01, .086, .140, -.05)): tube(m, arc(zc, w, h, lean), .0135, 'Wood', np.array([.42, .19, .08]), 9, 2.2); tube(m, arc(zc + .022, w + .003, h + .003, lean), .0052, 'Gold', GOLD)
        tube(m, [(0, .09 + .01, .17), (0, .135, .09), (0, .165, .0), (0, .205, -.06)], .013, 'Gold', GOLD, 9)
        ring = lambda y, r: [(math.cos(a) * r, y + .012 * math.cos(a * 2), -.155 + math.sin(a) * r * 1.16) for a in np.linspace(0, 2 * math.pi, 25)]
        tube(m, ring(.205, .078), .015, 'Gold', GOLD, 9, 1.9); tube(m, ring(.150, .082), .011, 'Wood', np.array([.42, .19, .08]), 9, 1.8)
        back = np.array([[(math.cos(a) * (.084 - .006 * t), .05 + .17 * t, -.165 + math.sin(a) * (.100 - .006 * t)) for a in np.linspace(math.pi * 1.12, math.pi * 1.88, 13)] for t in np.linspace(0, 1, 6)]); m.grid(back, 'Wood', np.array([.38, .17, .07])); m.grid(back * (.95, 1, .97), 'Wood', np.array([.40, .20, .10]), flip=True)
        m.put(L if sg < 0 else R, (sg * .080, .165, -.17), 0, 1.15); m.put(R if sg < 0 else L, (-sg * .078, .165, -.17), 0, .62); return m
    m = Mesh(); m.put(sandal(-1), (-.19, 0, 0), .10, 1.25); m.put(sandal(1), (.19, .05, .05), -.10, 1.25, pitch=-.16); export('SM_Sandals', m, 50, shade=(.35, None, .6))
    # ---- the trident, a little taller than she is
    SEA = np.array([.10, .62, .66]); m = Mesh(); m.lathe([(.001, -1.02), (.038, -.98), (.066, -.91), (.040, -.84), (.033, -.80), (.035, .30), (.040, .34)], 'Gold', GOLD, 16)
    for y in np.linspace(-.42, .02, 9): m.lathe([(.035, y - .024), (.045, y), (.035, y + .024)], 'Bronze', SEA * (1.1, 1, 1), 14)
    for y, w in ((-.80, .060), (-.50, .058), (.10, .060), (.33, .076)): m.lathe([(.024, y - .03), (w, y - .012), (w, y + .012), (.024, y + .03)], 'Gold', GOLD * 1.05, 18)
    m.lathe([(.001, .36), (.052, .38), (.078, .43), (.052, .48), (.001, .50)], 'Glow', (.20, .95, 1.), 18)                       # a drop of the sea, held in the fork
    for sg in (-1, 1): tube(m, [(sg * (.02 + .31 * math.sin(a)), .36 + .20 * (1 - math.cos(a)) , 0) for a in np.linspace(0, math.pi / 2, 12)] + [(sg * (.33 - .03 * t), .56 + .40 * t, 0) for t in np.linspace(.1, 1, 7)], np.r_[np.full(12, .046), np.linspace(.044, .030, 7)], 'Gold', GOLD, 11)
    tube(m, [(0, .50 + .62 * t, 0) for t in np.linspace(0, 1, 9)], np.linspace(.046, .032, 9), 'Gold', GOLD, 11)
    def barb(x, y, k):
        for s2 in (-1, 1): a = np.array([(x, y + .30 * k, 0), (x + s2 * .088 * k, y - .03 * k, 0), (x + s2 * .030 * k, y + .012 * k, 0), (x, y, 0)]); f = np.array([(x, y + .08 * k, .034 * k)]); b = np.array([(x, y + .08 * k, -.034 * k)]); m.add(np.r_[a, f], [(0, 1, 4), (1, 2, 4), (2, 3, 4)], 'Gold', GOLD * 1.12, away=(x, y + .08 * k, -.2)); m.add(np.r_[a, b], [(0, 1, 4), (1, 2, 4), (2, 3, 4)], 'Gold', GOLD * .95, away=(x, y + .08 * k, .2))
    barb(0, 1.10, 1.3); barb(-.30, .94, 1.1); barb(.30, .94, 1.1)
    for sg in (-1, 1): tube(m, [(sg * (.05 + .10 * t) , .44 + .10 * math.sin(t * 3.1), .0 + .0 * t) for t in np.linspace(0, 1, 8)], np.linspace(.016, .006, 8), 'Bronze', SEA, 8)
    M_ = Mesh(); M_.put(m, (0, 0, 0), 0, .94, roll=-.34); export('SM_Trident', M_, 50, shade=(.3, None, .5))
    # ---- the shield: painted in front (+z), hammered bronze with a leather grip behind
    m = Mesh(); rr = np.array([0, .06, .13, .20, .27, .34, .385, .40, .425, .455, .47]); zz = .135 * (1 - (rr / .47) ** 2); zz[7:] = zz[6] - np.array([-.004, -.002, .008, .040]); a = np.linspace(0, 2 * np.pi, 65); cx, cy, ux, uy = 510 / 1024, 499 / 1024, 505 / 1024, 496 / 1024
    G = np.array([[(r_ * math.sin(t), r_ * math.cos(t), z_) for t in a] for r_, z_ in zip(rr, zz)]); U = np.stack([cx - G[..., 0] / .472 * ux, 1 - cy + G[..., 1] / .472 * uy], -1); m.grid(G, 'Shield', (1, 1, 1), U, away=(0, 0, -3.)); B_ = G.copy(); B_[..., 2] -= .016
    m.grid(B_, 'Bronze', np.array([[BRONZE * (.75 + .25 * math.cos(9 * r_ / .05)) for t in a] for r_ in rr]), away=(0, 0, 3.)); tube(m, [(math.cos(t) * .470, math.sin(t) * .470, zz[-1] - .010) for t in np.linspace(0, 2 * np.pi, 65)], .017, 'Gold', GOLD * 1.05, 9)
    for y in (-.13, .13): tube(m, [(-.16 + .32 * t, y, .10 - .16 * math.sin(math.pi * t) - .03) for t in np.linspace(0, 1, 11)], .014, 'Wood', (.44, .22, .11), 9, 2.)
    export('SM_Shield', m, 50)
    # ---- the wave she rides: low in front, a broad back under her feet, two walls of water curling away from her, and a long foaming tail
    zs = np.r_[np.linspace(2.5, .5, 15), np.linspace(.15, -1.0, 6), np.linspace(-1.5, -6.6, 15)]; us = np.linspace(-1, 1, 61)
    def wave(grow=0.):
        rows = []
        for zc in zs:
            h = np.interp(zc, [-6.6, -4.2, -1.1, .2, .9, 1.6, 2.2, 2.5], [.03, .34, .98, 1.02, .90, .46, .10, .0]); w = 1.55 + np.interp(zc, [-6.6, 0, 2.5], [1.35, .35, -.55]); row = []
            for u in us:
                k = abs(u); s = 1. if u > 0 else -1.; wob = .05 * math.sin(zc * 2.3 + u * 5) + .03 * math.sin(zc * 5.1 - u * 9)
                if k < .70: q = k / .70; x = w * q; y = h * (1 + .95 * q ** 3.2)
                else: q = (k - .70) / .30; e = q * 3.5; r = .36 * h; x = w + r * (1 - math.cos(e)) * .9 + .10 * q; y = h * 1.95 + r * math.sin(e) * .95 - .05 * q        # the lip goes over
                row.append((s * (x + grow), max(-.25, y + wob * h + grow - .10 * (h < .05)), zc))
            rows.append(row)
        return np.array(rows)
    G = wave(); v = np.linspace(0, 1, len(zs)); deep, lit, foam = np.array([.01, .20, .30]), np.array([.05, .62, .66]), np.array([.86, 1., 1.])
    hi = np.clip(G[..., 1] / 1.9, 0, 1)[..., None]; white = np.clip(np.clip((abs(us)[None] - .86) * 6, 0, 1) * .9 + np.clip((v[:, None] - .80) * 2.2, 0, .5) + np.clip((.10 - v[:, None]) * 9, 0, .8), 0, 1)[..., None]; K = (deep * (1 - hi) + lit * hi) * (1 - white) + foam * white
    m = Mesh(); m.grid(G, 'Wave', K, away=(0, -9., 0)); G2 = wave(.035); uv = np.stack([np.broadcast_to(us * 1.5 + 1.5, G.shape[:2]), np.broadcast_to(v[:, None] * .93 + .05, G.shape[:2])], -1); m.grid(G2, 'Falls', (0, 0, 0), uv); export('SM_Wave', m, 80)

def loose(name, H, names):
    """What the wind may take: red for curls and feather tips, green for the hem of the tunic, blue a number that differs from place to place. Smooth over the body, so no seam opens."""
    smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); P = H['pos'].astype(float); x, y, z = P.T; on = lambda n: (H['weight'] * (H['bone'] == names.index(n))).sum(1); K = np.zeros((len(P), 3))
    if name == 'Hero':
        out = np.linalg.norm((P - (.012, 1.55, .088)) * (1, .9, 1), axis=1); K[:, 0] = smooth(.140, .245, out) * smooth(1.36, 1.44, y) * smooth(.3, .8, on('Head') + on('Hair'))
        K[:, 1] = smooth(.05, .30, on('Hips')) * smooth(.86, .63, y) * (np.abs(x) < .24)
    if name == 'Griffin': K[:, 0] = .45 * smooth(.26, .52, np.abs(x)) * smooth(.3, .8, on('TipL') + on('TipR'))
    K[:, 2] = np.clip(.5 + .9 * x / 1.0 + .25 * (y - .9) + .5 * z, 0, 1); print(name, 'loose', (K[:, :2] > .3).sum(0)); return K

def step_figures():
    for name in ('Hero', 'Hydra', 'Griffin', 'Talos'):
        H = dict(np.load(os.path.join(WORK, name + '.npz'))); _, first, same = np.unique(np.round(H['pos'] / 1e-4).astype(np.int64), axis=0, return_index=True, return_inverse=True); H.update({k: H[k][first] for k in ('pos', 'bone', 'weight')}, tri=same.ravel()[H['tri']]); flat_ = (H['tri'][:, 0] == H['tri'][:, 1]) | (H['tri'][:, 1] == H['tri'][:, 2]) | (H['tri'][:, 0] == H['tri'][:, 2]); H['uv'] = H['uv'].reshape(-1, 3, 2)[~flat_]; H['tri'] = H['tri'][~flat_]; scene(cm=True); v = B(H['pos'].astype(float)) * 100; J = B(H['joints'].astype(float)) * 100; names = [str(x) for x in H['names']]; parent = [int(p) for p in H['parent']]
        me = bpy.data.meshes.new('SK_' + name); me.from_pydata(v.tolist(), [], H['tri'].tolist()); me.uv_layers.new(name='UVMap').data.foreach_set('uv', H['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', np.c_[loose(name, H, names), np.ones(len(v))][H['tri'].ravel()].astype(np.float32).ravel()); me.materials.append(bpy.data.materials.new(name)); me.update()
        ob = bpy.data.objects.new('SK_' + name, me); bpy.context.scene.collection.objects.link(ob); ad = bpy.data.armatures.new('Rig'); ao = bpy.data.objects.new('Rig', ad); bpy.context.scene.collection.objects.link(ao); bpy.context.view_layer.objects.active = ao; ao.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
        for i, n in enumerate(names): b = ad.edit_bones.new(n); b.head = J[i]; b.tail = J[i] + (0, 0, 8); b.parent = ad.edit_bones[names[parent[i]]] if parent[i] >= 0 else None
        bpy.ops.object.mode_set(mode='OBJECT'); groups = [ob.vertex_groups.new(name=n) for n in names]
        for k in range(4):
            for i, (g, w) in enumerate(zip(H['bone'][:, k], H['weight'][:, k])):
                if w > .004: groups[g].add([i], float(w), 'ADD')
        ob.parent = ao; ob.modifiers.new('Rig', 'ARMATURE').object = ao; fbx('SK_' + name, [ao, ob], {'MESH', 'ARMATURE'}); note('SK_' + name, H['pos'].astype(float), len(H['tri']), [name], joints=names)

def wavy(N, slope, seed, lo=1, hi=1e9, stretch=(1, 1)):
    """Random relief that fits its tile exactly: every wave goes round a whole number of times. 0..1, middle .5"""
    r = np.random.default_rng(seed); fx, fy = np.meshgrid(np.fft.fftfreq(N, 1 / N) * stretch[0], np.fft.fftfreq(N, 1 / N) * stretch[1]); f = np.hypot(fx, fy); k = np.where((f >= lo) & (f <= hi), np.maximum(f, 1e-9) ** -slope, 0); h = np.fft.ifft2(np.fft.fft2(r.normal(size=(N, N))) * k).real; return np.clip(h / h.std() * .17 + .5, 0, 1)
def cells(N, n, seed, warp=.0):
    """Distance to the nearest edge between random cells, and a number for each cell; fits its tile."""
    r = np.random.default_rng(seed); p = r.random((n, 2)); P = np.concatenate([p + [i, j] for i in (-1, 0, 1) for j in (-1, 0, 1)]); y, x = np.mgrid[0:N, 0:N] / N; q = np.c_[(x + warp * (wavy(N, 1.6, seed + 1) - .5)).ravel(), (y + warp * (wavy(N, 1.6, seed + 2) - .5)).ravel()]; d, i = cKDTree(P).query(q, k=2, workers=-1); return (d[:, 1] - d[:, 0]).reshape(N, N) * math.sqrt(n), (r.random(n)[i[:, 0] % n]).reshape(N, N)
def bumps(h, k):
    """A picture of slopes from a picture of heights (painted for OpenGL: green is up)."""
    n = np.dstack([-(np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True); return n * .5 + .5
def keep(name, a, q=92):
    from PIL import Image
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, name), quality=q)

def step_textures():
    from PIL import Image
    src = os.environ.get('LASTTORCH_PAINT')                          # folder with the full-size paintings; the JPEGs made from them are kept with the project
    if src:
        for n, t in (('grass', 'Grass'), ('road', 'Road'), ('cliff', 'Cliff')):
            if os.path.exists(os.path.join(src, n + '.png')): Image.open(os.path.join(src, n + '.png')).convert('RGB').save(os.path.join(OUT, f'T_{t}.jpg'), quality=90)
        for n, t in (('sky1', 'SkyGold'), ('sky2', 'SkyStorm')):
            if os.path.exists(os.path.join(src, n + '.png')): Image.open(os.path.join(src, n + '.png')).convert('RGB').resize((4096, 2048), Image.LANCZOS).save(os.path.join(OUT, f'T_{t}.jpg'), quality=92)
        if os.path.exists(os.path.join(src, 'mosaic.png')):           # the round floor picture, without the black round it
            im = np.asarray(Image.open(os.path.join(src, 'mosaic.png')).convert('RGB').resize((1024, 1024), Image.LANCZOS), float) / 255; keep('T_Mosaic.jpg', im)
        if os.path.exists(os.path.join(src, 'mountains.png')):        # the far ranges: the foot of the picture melts away into the haze
            im = np.asarray(Image.open(os.path.join(src, 'mountains.png')).convert('RGBA'), float) / 255; v = np.linspace(0, 1, im.shape[0])[:, None]; rgb_ = im[..., :3].copy(); al = im[..., 3]
            solid = al > .9; idx = np.where(solid.any(0), solid.argmax(0), im.shape[0] - 1); rows = np.arange(im.shape[0])[:, None]; rgb_ = np.where((rows < idx[None])[..., None], rgb_[np.minimum(idx + 2, im.shape[0] - 1), np.arange(im.shape[1])][None], rgb_)        # no pale fringe along the ridges
            keep('T_Mountains.png', np.dstack([rgb_, al * (1 - sm(.80, .985, v))]))
    # bumps worked out from the paintings: dark joints are low
    for t, k in (('Road', 3.2), ('Cliff', 3.6), ('Grass', 1.2), ('Mosaic', 1.6)):
        g = np.asarray(Image.open(os.path.join(OUT, f'T_{t}.jpg')).convert('L').resize((1024, 1024), Image.LANCZOS), float) / 255; blur = lambda a, n: sum(np.roll(a, (i, j), (0, 1)) for i in range(-n, n + 1) for j in range(-n, n + 1)) / (2 * n + 1) ** 2; g = .5 * blur(g, 1) + .5 * blur(g, 4); keep(f'T_{t}_Normal.jpg', bumps(g, k * 4))
    # the one grey picture that everything borrows from: clouds, sharp ridges, fine grain
    N = 1024; A = wavy(N, 1.75, 1, 2); R = 1 - np.abs(wavy(N, 1.7, 2, 3) - .5) * 4.2; F = wavy(N, 1.1, 3, 10); keep('T_Noise.jpg', np.dstack([A, np.clip(R, 0, 1), F]), 95)
    # old marble: soft clouds, a few thin veins, pits and chips, and warm stains
    cloud, fine, e1, e2 = wavy(N, 1.9, 11, 2), wavy(N, .9, 12, 24), cells(N, 9, 13, .22)[0], cells(N, 42, 14, .12)[0]; pits = np.clip((wavy(N, .7, 15, 40) - .78) * 9, 0, 1); chips = np.clip((wavy(N, 1.5, 16, 8) - .80) * 10, 0, 1)
    vein = np.clip(1 - e1 / .05, 0, 1) * np.clip((wavy(N, 1.6, 17, 3) - .38) * 4, 0, 1); hair = np.clip(1 - e2 / .03, 0, 1) * np.clip((wavy(N, 1.6, 18, 3) - .58) * 6, 0, 1); g = .80 + .36 * (cloud - .5) + .22 * (fine - .5) - .30 * vein - .26 * hair - .30 * pits - .16 * chips; stain = np.clip((wavy(N, 1.8, 19, 2) - .52) * 3, 0, 1)[..., None]
    keep('T_Marble.jpg', g[..., None] * ((1 - stain) * np.array([1.0, .985, .96]) + stain * np.array([1.0, .93, .80]))); keep('T_Marble_Normal.jpg', bumps(cloud * .5 + fine * .10 - .20 * vein - .22 * hair - .25 * pits - .30 * chips, 9))
    # a border of small cut stones for the edge of the road: running waves in gold on deep blue, between thin lines of brick red and cream
    w, h, z = 128, 24, 16; M = np.zeros((h, w, 3)); blue, teal, gold, red, cream = np.array([.07, .17, .36]), np.array([.08, .36, .44]), np.array([.93, .68, .24]), np.array([.66, .24, .15]), np.array([.88, .81, .66]); yy, xx = np.mgrid[0:h, 0:w] + .5; M[:] = blue
    for k in range(4):                                               # each wave climbs, curls over and closes on itself
        cx, cy = 32 * k + 20., 10.6; t = np.linspace(0, 1, 500); ang = -2.5 + t * 7.0; rad = 6.6 * (1 - t) ** .8 + .2; pts = np.c_[cx + rad * np.cos(ang), cy + rad * np.sin(ang)]; q = np.linspace(0, 1, 160); sweep = np.c_[pts[0, 0] + (cx - 25. - pts[0, 0]) * (1 - q), 19. + (pts[0, 1] - 19.) * sm(.25, 1, q) ** 1.2]; d = cKDTree(np.vstack([np.vstack([pts, sweep]) + [o, 0] for o in (-w, 0, w)])).query(np.c_[xx.ravel(), yy.ravel()])[0].reshape(h, w); M[d < 1.15] = gold
    M[(yy > 20) & (yy < 21)] = teal
    M[0] = M[-1] = cream; M[1] = M[-2] = red; r = np.random.default_rng(6); M = M * r.uniform(.88, 1.10, (h, w, 1)) + r.normal(0, .010, (h, w, 3)); worn = r.random((h, w)) < .012; M[worn] = np.array([.50, .45, .38]) * r.uniform(.8, 1.1, (worn.sum(), 1))
    B_ = np.repeat(np.repeat(M, z, 0), z, 1); H_, W_ = h * z, w * z; v, u = np.mgrid[0:H_, 0:W_]; n1 = np.tile(wavy(1024, 1.3, 7, 30), (1, W_ // 1024))[:H_]; jx, jy = (r.uniform(-1.3, 1.3, (h, w)).repeat(z, 0).repeat(z, 1), r.uniform(-1.3, 1.3, (h, w)).repeat(z, 0).repeat(z, 1)); ex = np.minimum((u % z) + .5 + jx, z - (u % z) - .5 - jx); ey = np.minimum((v % z) + .5 + jy, z - (v % z) - .5 - jy); e = np.minimum(ex, ey) + (n1 - .5) * 2.4; tile = sm(.9, 2.3, e); light = 1 + .16 * sm(5, 1.5, (v % z) + 0.) - .16 * sm(z - 5, z - 1.5, (v % z) + 0.)
    keep('T_Border.jpg', B_ * light[..., None] * (.9 + .25 * (n1 - .5))[..., None] * tile[..., None] + (1 - tile[..., None]) * (B_ * .55 + np.array([.05, .05, .07]))); keep('T_Border_Normal.jpg', bumps(tile * .5, 1.6))
    # the sea: rows of waves with narrow crests and broad hollows, and the foam that gathers where they meet
    fx, fy = np.meshgrid(np.fft.fftfreq(N, 1 / N), np.fft.fftfreq(N, 1 / N)); f = np.maximum(np.hypot(fx, fy), 1e-9); rng = np.random.default_rng(3); part = lambda lo, hi, p, spread: np.fft.ifft2(np.fft.fft2(rng.normal(size=(N, N))) * np.where((f >= lo) & (f < hi), f ** -p * (.06 + np.abs((fx * .30 + fy * .95) / f) ** spread), 0)).real; unit = lambda a: a / a.std()
    crest = lambda a: 1 - np.sqrt(unit(a) ** 2 + .05) * .62; h = 1.0 * crest(part(2, 9, 1.6, 7)) + .55 * crest(part(7, 22, 1.5, 4)) + .26 * crest(part(18, 60, 1.4, 2)) + .10 * unit(part(50, 200, 1.3, 1)); h = (h - h.min()) / (h.max() - h.min()); keep('T_Sea_Normal.jpg', bumps(h, 16), 94)
    d1, d2 = cells(N, 120, 23, .10)[0], cells(N, 620, 24, .07)[0]; lace = np.clip(1 - d1 / .22, 0, 1) ** 1.4 + .55 * np.clip(1 - d2 / .30, 0, 1) ** 1.6 * np.clip((wavy(N, 1.7, 25, 2) - .3) * 2.2, 0, 1); keep('T_Sea_Foam.jpg', np.dstack([np.clip(lace, 0, 1), wavy(N, 1.9, 26, 2), h]), 93)
    # falling water: long threads, and clots that fall with them
    th = wavy(N, 1.15, 31, 3, stretch=(1, 9)); cl = wavy(N, 1.5, 32, 3, stretch=(1, 2.6)); keep('T_Falls.jpg', np.dstack([np.clip((th - .30) * 1.7, 0, 1), np.clip((cl - .35) * 2., 0, 1), wavy(N, 1.7, 33, 3)]), 93)
    v, w = np.mgrid[0:64, 0:128]; e = 90 - (v + .5) / 64 * 180; k = lambda a, b: np.clip((e - a) / (b - a), 0, 1)[..., None]; C_ = np.array([.62, .52, .44]) * (1 - k(-25, 2)) + k(-25, 2) * (np.array([1.15, .98, .84]) * (1 - k(5, 60)) + np.array([.78, .88, 1.12]) * k(5, 60)); m_ = C_.max(2); ex = np.ceil(np.log2(m_)).astype(int); rgbe = np.dstack([np.clip(C_ / 2. ** ex[..., None] * 256, 0, 255), ex + 128]).astype(np.uint8)
    with open(os.path.join(OUT, 'T_Ambient.hdr'), 'wb') as f: f.write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 64 +X 128\n' + rgbe.tobytes())
    print('textures done')

# ---------------------------------------------------------------- the harbour of the long night
WHITE, TILE, STONE, WOODS = np.array([.95, .92, .86]), np.array([.72, .33, .19]), np.array([.66, .60, .52]), [np.array(c) for c in ((.16, .36, .56), (.20, .46, .44), (.62, .22, .16), (.30, .40, .22), (.66, .46, .20))]
def harbour(s, o, y=None):
    """A point s metres along the harbour road and o metres to its right (the sea), and the heading there."""
    c = C['Harbour']; n = np.arange(len(c['pos'])) * course.STEP; s, o = np.broadcast_arrays(np.asarray(s, float), np.asarray(o, float)); q = np.clip(s, 0, n[-1]); p = [np.interp(q, n, c['pos'][:, k]) for k in range(3)]; h = np.interp(q, n, c['heading']); e = s - q
    return np.stack([p[0] + np.cos(h) * o + np.sin(h) * e, p[1] if y is None else np.broadcast_to(y, s.shape), p[2] - np.sin(h) * o + np.cos(h) * e], -1), h
def slope_up(s, o):
    """How high the village ground lies above the road: a broad quay, then terraces one behind the other, and the bare hill behind them."""
    o = -np.asarray(o, float); s = np.asarray(s, float); n = 6 * noise(s, o, 90, 61); t = np.maximum(0, o - 17.5 + 2.2 * noise(s, o * 0, 40, 62)); k = np.floor(t / 11.5); f = t / 11.5 - k; step = 3.3 * (k + sm(0, .10, f)) * (t > 0); hill = 27 * sm(60, 150, o + n) + 62 * sm(110, 300, o + n * 3) * (.45 + .75 * ridge(s, o, 170, 63)); h = np.where(k < 5, step, 3.3 * 5 + 3.3 * sm(0, .1, t / 11.5 - 5)) + hill
    far = 1 - sm(330, 470, o + 3 * n); reach = 1 - sm(1585, 1650, s + .10 * o + 1.5 * n); back = sm(-330, -150, s - .2 * o + 2 * n); return (h + .0) * np.minimum(far, back) , np.minimum(np.minimum(far, reach), back)
def step_harbour():
    rng = np.random.default_rng(41); S = np.arange(-340, 1721, 4.); E = np.r_[-4.6, -7., -10, -13, -16, np.arange(-17, -78, -1.25), np.arange(-80, -130, -4), np.arange(-134, -240, -9), np.arange(-250, -520, -22)]; s, o = np.meshgrid(S, E, indexing='ij'); up, on = slope_up(s, o); P, h = harbour(s, o); base = P[..., 1]
    lift = np.where(o > -16.5, np.maximum(0, 0 * o), up); y = (base - .16 + lift) ; y = y * on + (-12.) * (1 - on); y += np.where(o < -60, 1.6 * fbm(P[..., 0], P[..., 2], 24, 64) * on, 0); P[..., 1] = y; gs, go = np.gradient(P, axis=0), np.gradient(P, axis=1); N = np.cross(go, gs); N /= np.maximum(1e-9, np.linalg.norm(N, axis=-1, keepdims=True)); N *= np.sign(N[..., 1:2] + 1e-9); flat = sm(.72, .90, N[..., 1]); paved = sm(-19, -14, o); dirt = sm(.05, .45, fbm(P[..., 0], P[..., 2], 15, 65)) * .8; grass = flat * (1 - np.clip(dirt + paved, 0, 1)) * sm(1., 3.5, y) * sm(-19, -24, o); shade = np.clip(.80 + .16 * sm(6, 40, y) + .08 * noise(P[..., 0], P[..., 2], 26, 66), 0, 1) * (1 - .35 * (1 - flat))
    K = np.stack([grass, 0 * grass, shade], -1)
    for i in range(0, len(S) - 1, 60): j = slice(i, i + 61); m = Mesh(); m.grid(P[j], 'Land', K[j], np.stack([P[j][..., 0], P[j][..., 2]], -1) / 7); m.N[-1] = N[j].reshape(-1, 3); export(f'SM_Land_H{i // 60}', m, 70)
    # the quay: flagstones beside the road on the village side, a wall down into the sea on the other, and the mole with sea on both sides and a round end
    m = Mesh(); q = np.arange(-40, 1801, 2.); c0 = np.array(TINT['Harbour']); prof = [(4.5, .03), (5.5, .03)]
    def strip(off, mat, col, uv=6.6, ss=q): G = np.stack([harbour(ss, a)[0] + [0, b, 0] for a, b in off], 1); run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.array(off), axis=0), axis=1))]; m.grid(G, mat, np.asarray(col) * (.93 + .07 * noise(ss[:, None], run[None] * 2, 9, 3))[..., None], np.stack([np.broadcast_to(run / uv, G.shape[:2]), np.broadcast_to(ss[:, None] / uv, G.shape[:2])], -1), away=harbour(ss, 0)[0].mean(0) - [0, 300, 0] if mat == 'Road' else None)
    strip([(-4.9, .01), (-8, .0), (-12, -.02), (-17.6, -.04)], 'Road', c0 * .90, ss=q[q <= 1612]); strip([(4.9, .01), (5.6, .01)], 'Road', c0 * .9); far = q[q >= 1590]
    for sg, qq in ((1, q), (-1, far)):
        for z_ in np.arange(qq[0], qq[-1] - .1, 2.):                 # big coping stones along the edge
            p, h_ = harbour(z_ + 1, sg * 6.0); m.put(Mesh().box((-.48, -.55, -.97), (.48, .16 + rng.uniform(-.03, .03), .97), 'Marble', STONE * rng.uniform(1.02, 1.25), .07), p, float(h_), roll=rng.uniform(-.015, .015))
        for a, b, tn in (((6.34, -.4), (6.62, -2.9), 1.), ((6.62, -2.9), (6.9, -5.6), .80), ((6.9, -5.6), (7.5, -13.), .55)): G = np.stack([harbour(qq, sg * r)[0] + [0, v, 0] for r, v in (a, b)], 1); m.grid(G, 'Rock', np.array([.92, .88, .82]) * tn, away=harbour(qq, 0)[0].mean(0))
        for z_ in np.arange(qq[0] + 9, qq[-1], 18.):                 # buttresses, and iron rings for the boats
            p, h_ = harbour(z_, sg * 6.95); m.put(Mesh().box((-.55, -13, -.8), (.45, -.9, .8), 'Rock', np.array([.86, .82, .76]), .12), p, float(h_)); p, h_ = harbour(z_ + 4, sg * 6.62); m.put(Mesh().lathe([(.20, -.03), (.25, 0), (.20, .03), (.17, 0), (.20, -.03)], 'Bronze', BRONZE, 14), p + [0, -1.5, 0], float(h_), roll=math.pi / 2)
    p, h_ = harbour(1800, 0); R0 = 15.; centre = p + [0, 0, 12.5]; m.lathe([(R0, -13), (R0 - .5, -.5)], 'Rock', np.array([.9, .86, .80]), 56, at=centre); m.lathe([(R0 - .1, -.5), (R0 - .1, .14), (R0 - 1., .16)], 'Marble', STONE * 1.15, 56, at=centre)
    a, r = np.meshgrid(np.linspace(0, 2 * np.pi, 57), np.r_[.01, 4, 8, 11, R0 - .9], indexing='ij'); G = centre + np.stack([r * np.sin(a), 0 * r + .015, r * np.cos(a)], -1); m.grid(G, 'Road', c0 * .95, G[..., [0, 2]] / 6.6, away=centre - [0, 9, 0])
    V, T, U, KK, M_, NN = m.done(); z = V[T].mean(1)[:, 2]
    for i, lo in enumerate(np.arange(150, 2160, 170.)):
        o_ = Mesh(); on_ = (z >= lo) & (z < lo + 170)
        for j, mt in enumerate(m.mats):
            tt = T[on_ & (M_ == j)]
            if len(tt): u_, inv = np.unique(tt, return_inverse=True); o_.add(V[u_], inv.reshape(-1, 3), mt, KK[u_], U[u_])
        if o_.n: export(f'SM_Road_Quay_{i}', o_, 50)
    # foam and green shallows along the stones, laid over the wide sea
    m = Mesh(); off = np.array([6.2, 8, 10.5, 14, 20, 32, 48]); f = np.array([1., .7, .34, .12, 0, 0, 0]); g = np.array([.95, .8, .6, .42, .26, .08, 0.])
    for sg, qq in ((1, np.arange(-60, 1790, 3.)), (-1, np.arange(1596, 1790, 3.))): G = np.stack([harbour(qq, sg * r_, .05)[0] for r_ in off], 1); m.grid(G, 'Sea', np.broadcast_to(np.stack([f, g, 0 * f + 1], -1), G.shape), G[..., [0, 2]] / 9, away=G.mean((0, 1)) - [0, 50, 0])
    a, r = np.meshgrid(np.linspace(-.2, math.pi + .2, 40), off + 8.3, indexing='ij'); G = centre * [1, 0, 1] + np.stack([r * np.cos(a), 0 * r + .05, r * np.sin(a)], -1); m.grid(G, 'Sea', np.broadcast_to(np.stack([f, g, 0 * f + 1], -1), G.shape), G[..., [0, 2]] / 9, away=G.mean((0, 1)) - [0, 50, 0]); m.N = [np.broadcast_to((0., 1., 0.), v.shape).copy() for v in m.P]; export('SM_Sea_Harbour', m, 180)

def house(k):
    """Five houses with their fronts to +x, the street running along z. Window panes carry a number of their own in the colour, so that they light up one after another."""
    rng = np.random.default_rng(70 + k); m = Mesh(); Q = math.pi / 2
    wood = WOODS[k]; wall = [WHITE, WHITE * [1, .99, .97], WHITE * [1., .90, .74], WHITE * [.98, .95, .90], WHITE * [1., .84, .76]][k]
    def arch(w, h, n=10): a = np.linspace(0, math.pi, n + 1); r = w / 2; return np.r_[[(-r, 0)], np.c_[-r * np.cos(a), h - r + r * np.sin(a)], [(r, 0)]]
    def face(o, pts, x, mat, col, uv=None): c = pts.mean(0); o.add(np.r_[[(x, c[1], c[0])], np.c_[np.full(len(pts), x), pts[:, 1], pts[:, 0]]], [(0, i + 1, i + 2) for i in range(len(pts) - 1)] + [(0, len(pts), 1)], mat, col, N=(1, 0, 0))
    def trim(o, pts, x0, x1, t, mat, col):                            # a band round an opening
        c = np.array([0, pts[:, 1].max() * .5]); d = pts - c; d /= np.linalg.norm(d, axis=1, keepdims=True); q = pts + d * t; G = np.array([[(x0, a[1], a[0]), (x1, a[1], a[0]), (x1, b[1], b[0]), (x0, b[1], b[0])] for a, b in zip(pts, q)]); o.grid(G, mat, col)
    def window(w=.95, h=1.35, shut=True, box=False, round_=False):
        o = Mesh(); pts = arch(w, h) if round_ else np.array([(-w / 2, 0), (-w / 2, h), (w / 2, h), (w / 2, 0)]); face(o, pts, .025, 'Window', (rng.random(), rng.random(), .0)); trim(o, pts, 0, .10, .10, 'Plaster', STONE * 1.25); o.box((0, -.13, -w / 2 - .16), (.20, -.01, w / 2 + .16), 'Plaster', STONE * 1.3, .02)
        o.box((.02, 0, -.025), (.07, h, .025), 'Wood', wood * .8, 0); [o.box((.02, y - .02, -w / 2), (.065, y + .02, w / 2), 'Wood', wood * .8, 0) for y in (h * .38, h * .72)]
        if shut:
            for sg in (-1, 1):
                z0 = sg * (w / 2 + .08 + w * .26); o.box((.01, .0, z0 - w * .26), (.06, h, z0 + w * .26), 'Wood', wood, .015); [o.box((.06, y, z0 - w * .20), (.085, y + .055, z0 + w * .20), 'Wood', wood * 1.18, 0) for y in np.arange(.08, h - .1, .15)]
        if box: o.box((.12, -.30, -w / 2), (.40, -.06, w / 2), 'Wood', (.42, .22, .12), .02); n = 34; leaves(o, np.c_[rng.uniform(.14, .42, n), rng.uniform(-.10, .14, n), rng.uniform(-w / 2, w / 2, n)], np.tile([.6, .8, 0], (n, 1)), .17, [np.array((.95, .25, .45) if rng.random() < .5 else (.28, .50, .18)) * rng.uniform(.8, 1.2) for _ in range(n)], rng)
        return o
    def door(w=1.25, h=2.4):
        o = Mesh(); pts = arch(w, h); face(o, pts, .03, 'Wood', wood * .9); trim(o, pts, 0, .14, .16, 'Plaster', STONE * 1.3); [o.box((.03, .05, z - .012), (.055, h - .35 * abs(z) * 2 / w - .1, z + .012), 'Wood', wood * .55, 0) for z in np.linspace(-w / 2 + .2, w / 2 - .2, 4)]; [o.box((.03, y, -w / 2), (.07, y + .09, w / 2), 'Bronze', BRONZE * .8, 0) for y in (.5, 1.5)]; o.box((-.1, -.02, -w / 2 - .3), (.55, .16, w / 2 + .3), 'Plaster', STONE * 1.2, .03); o.box((-.1, -.16, -w / 2 - .5), (.95, .07, w / 2 + .5), 'Plaster', STONE * 1.1, .03); return o
    def lamp(): o = Mesh(); o.box((0, -.03, -.03), (.42, .03, .03), 'Bronze', BRONZE * .7, 0); o.lathe([(.02, .02), (.13, -.06), (.15, -.09), (.02, -.09)], 'Bronze', BRONZE * .8, 8, at=(.38, 0, 0)); o.lathe([(.09, -.10), (.12, -.20), (.08, -.36), (.01, -.38)], 'Window', (rng.random(), rng.random(), 1.), 8, at=(.38, 0, 0)); return o
    def roof(x0, x1, z0, z1, y, rise, over=.38):                      # ridge along z, rows of round tiles
        mid = (x0 + x1) / 2; n = int((z1 - z0 + 2 * over) / .36); zz = np.linspace(z0 - over, z1 + over, n * 3 + 1); bump = .075 * np.abs(np.sin(np.pi * np.arange(n * 3 + 1) / 3)); rows = 7
        for sg, xe in ((-1, x0 - over), (1, x1 + over)):
            G, K = [], []
            for r in range(rows):
                for e in (0, 1): t = (r + e) / rows; x = mid + (xe - mid) * t; yy = y + rise * (1 - t) - (over * rise / (x1 - x0) * 2) * t + .05 * e; G.append(np.c_[np.full(len(zz), x), yy + bump, zz]); K.append(TILE * (.86 + .22 * np.repeat(np.random.default_rng(r * 7 + k).random(n + 1), 3)[:len(zz)])[:, None] * (1. if e else .72))
            m.grid(np.array(G), 'Plaster', np.array(K), away=np.array([mid, y - 9, (z0 + z1) / 2]))
            m.box((min(xe, xe - sg * .10), y - over * rise / (x1 - x0) * 2 - .07, z0 - over), (max(xe, xe - sg * .10), y - over * rise / (x1 - x0) * 2 + .05, z1 + over), 'Wood', (.40, .24, .14), 0)
        for z_ in np.arange(z0 - over, z1 + over - .2, .40): m.put(Mesh().lathe([(.13, -.21), (.15, .21)], 'Plaster', TILE * rng.uniform(.8, 1.1), 8, axis='x'), (mid, y + rise + .04, z_ + .2), Q)
        for z_, sg in ((z0, -1), (z1, 1)): m.add([(x0, y - .02, z_), (x1, y - .02, z_), (mid, y + rise, z_)], [(0, 1, 2)], 'Plaster', wall, N=(0, 0, sg))
    def body(x0, x1, z0, z1, y, h, foot=True): m.box((x0, y, z0), (x1, y + h, z1), 'Plaster', wall * rng.uniform(.97, 1.02), .06); foot and m.box((x0 - .08, y - 1.2, z0 - .08), (x1 + .08, y + .55, z1 + .08), 'Plaster', STONE * 1.05, .05)
    def flat(x0, x1, z0, z1, y): [m.box(a, b, 'Plaster', wall * 1.02, .05) for a, b in (((x1 - .22, y, z0), (x1, y + .55, z1)), ((x0, y, z0), (x0 + .22, y + .55, z1)), ((x0 + .20, y, z0), (x1 - .20, y + .548, z0 + .22)), ((x0 + .20, y, z1 - .22), (x1 - .20, y + .548, z1)))]
    F = lambda o, y, z, x=0.: m.put(o, (x, y, z)); A = lambda o, y, x, z: m.put(o, (x, y, z), Q)      # on the front; on the side that she sees as she comes
    def pergola(x0, x1, z0, z1, y, h=2.3):
        for z_ in np.linspace(z0, z1, 3): m.box((x1 - .09, y, z_ - .09), (x1 + .09, y + h, z_ + .09), 'Wood', (.44, .28, .16), .02)
        for z_ in np.arange(z0 - .2, z1 + .3, .45): m.box((x0, y + h, z_ - .05), (x1 + .35, y + h + .12, z_ + .05), 'Wood', (.48, .31, .18), 0)
        n = 260; leaves(m, np.c_[rng.uniform(x0, x1 + .4, n), y + h + rng.uniform(-.25, .32, n), rng.uniform(z0 - .3, z1 + .3, n)], np.tile([.2, 1., 0], (n, 1)), .36, [np.array((.66, .20, .62) if rng.random() < .34 else (.24, .44, .15)) * rng.uniform(.7, 1.25) for _ in range(n)], rng)
        for z_ in np.linspace(z0 + .6, z1 - .6, 3): m.lathe([(.01, .16), (.11, .08), (.13, 0), (.09, -.12), (.01, -.14)], 'Window', (rng.random(), rng.random(), 1.), 8, at=((x0 + x1) / 2 + .2, y + h - .32, z_))
    if k == 0:                                                       # two floors under a tiled roof, a balcony over the door
        body(-6.4, 0, -4, 4, 0, 6.1); roof(-6.4, 0, -4, 4, 6.1, 1.75); F(door(), 0, 1.2); F(window(box=True), .95, -1.7); [F(window(round_=True, shut=False, h=2.2, w=1.1), 3.25, 1.2), F(window(box=True), 3.6, -1.9)]; F(lamp(), 2.95, .1)
        m.box((0, 3.0, -.3), (1.25, 3.2, 2.7), 'Plaster', STONE * 1.25, .04); [m.box((.06 + .9 * i, 2.55, z_ - .1), (.36 + .5 * i, 3.0, z_ + .1), 'Wood', (.40, .24, .14), 0) for i in (0,) for z_ in (0., 2.4)]
        for a, b in [((1.2, z_), (1.2, z_)) for z_ in np.linspace(-.25, 2.65, 13)] + [((x_, e), (x_, e)) for x_ in (.3, .75) for e in (-.25, 2.65)]: m.box((a[0] - .018, 3.2, a[1] - .018), (a[0] + .018, 4.05, a[1] + .018), 'Bronze', BRONZE * .55, 0)
        for lo, hi in (((1.17, 4.03, -.3), (1.24, 4.10, 2.7)), ((0, 4.03, -.29), (1.2, 4.10, -.22)), ((0, 4.03, 2.62), (1.2, 4.10, 2.69))): m.box(lo, hi, 'Bronze', BRONZE * .6, 0)
        [A(window(box=i == 1), y_, x_, -4) for i, (x_, y_) in enumerate(((-1.7, 1.0), (-1.7, 3.7), (-4.4, 3.7)))]; m.box((-5.2, 6.3, 1.5), (-4.5, 8.7, 2.3), 'Plaster', wall, .05)
    elif k == 1:                                                     # white cubes and a blue dome
        body(-7, 0, -4.4, 4.4, 0, 4.3); flat(-7, 0, -4.4, 4.4, 4.3); body(-6.6, -1.4, -3.9, 1.0, 4.3, 3.4, False); dome = np.array([.14, .34, .62]); m.lathe([(2.35, 7.6), (2.35, 8.0), (2.45, 8.06), (2.45, 8.16), (2.3, 8.2)], 'Plaster', wall, 28, at=(-4, 0, -1.45)); a = np.linspace(0, Q, 11); m.lathe([(2.3 * math.cos(t) + .005, 8.18 + 2.15 * math.sin(t)) for t in a], 'Plaster', dome, 28, at=(-4, 0, -1.45)); m.lathe([(.12, 10.3), (.16, 10.4), (.05, 10.5), (.04, 11.0), (.01, 11.1)], 'Gold', GOLD, 10, at=(-4, 0, -1.45))
        F(door(), 0, -1.6); F(window(box=True), 1.1, 1.0); F(window(box=True), 1.1, 3.0); F(lamp(), 2.9, -.55); F(window(round_=True, shut=False), 5.3, -2.6, -1.4); F(window(round_=True, shut=False), 5.3, -.4, -1.4); A(window(), 1.2, -1.9, -4.4); A(window(), 1.2, -4.8, -4.4); A(window(round_=True, shut=False), 5.4, -4.0, -3.9); pergola(-1.3, -.3, 1.3, 4.0, 4.3, 2.1)
    elif k == 2:                                                     # three narrow floors with a shop below
        body(-6, 0, -3, 3, 0, 8.9); roof(-6, 0, -3, 3, 8.9, 1.6); m.box((-.05, 3.05, -3.06), (.10, 3.25, 3.06), 'Plaster', STONE * 1.25, .03); m.box((-.05, 5.95, -3.06), (.10, 6.12, 3.06), 'Plaster', STONE * 1.25, .03); F(door(1.1, 2.3), 0, -1.75); F(window(2.2, 1.5, False), 1.0, 1.1); F(lamp(), 2.75, -.75)
        [F(window(box=i % 2 == 0), 3.95 + 2.8 * (i // 2), -1.45 + 2.9 * (i % 2)) for i in range(4)]; [A(window(), y_, x_, -3) for x_, y_ in ((-1.6, 3.9), (-4.2, 3.9), (-1.6, 6.7), (-4.2, 1.1))]
        z_ = np.linspace(-.45, 2.65, 9); G = np.array([[(x_, y_ - .05 * (i % 2) * (x_ > 1.4), zz) for i, zz in enumerate(z_)] for x_, y_ in ((.02, 2.98), (.9, 2.72), (1.65, 2.42), (1.68, 2.16))])
        for i in range(8): c_ = np.array((.78, .20, .15) if i % 2 else (.96, .92, .82)); m.grid(G[:, i:i + 2], 'Wood', c_, away=np.array([0, 0, 1.])); m.grid(G[:, i:i + 2] - [0, .02, 0], 'Wood', c_ * .55, away=np.array([0, 9, 1.]))
        [m.box((1.58, 0, e - .03), (1.64, 2.4, e + .03), 'Wood', (.40, .25, .15), 0) for e in (-.4, 2.6)]
        for i in range(4): b = (.35 + .0 * i, .0, -.15 + .72 * i); m.box(b, (b[0] + .75, .55, b[2] + .64), 'Wood', (.52, .36, .20), .02); [m.lathe([(.001, .09), (.08, .05), (.09, 0), (.001, -.08)], 'Leaf', np.array(((.95, .52, .10), (.80, .16, .12), (.60, .70, .20), (.92, .78, .22))[i]), 6, at=(b[0] + rng.uniform(.12, .62), .60, b[2] + rng.uniform(.1, .54))) for _ in range(9)]
    elif k == 3:                                                     # the tavern: three arches, and a terrace with vines above them
        body(-7.5, -2.6, -6, 6, 0, 4.0); body(-7.5, -3.4, -6, 1.2, 4.0, 3.2, False); roof(-7.5, -3.4, -6, 1.2, 7.2, 1.3); m.box((-2.7, 3.55, -6), (0, 4.0, 6), 'Plaster', wall, .05); m.box((-2.7, -.5, -6.1), (.3, .08, 6.1), 'Plaster', STONE * 1.15, .04)
        pts = arch(3.3, 3.25, 14)
        for z0 in (-4, 0, 4):
            for x_ in (0., -.55): top = np.c_[pts[:, 0], np.full(len(pts), 3.6)]; G = np.array([[(x_, a[1], a[0] + z0) for a in (p, t)] for p, t in zip(pts[1:-1], top[1:-1])]); m.grid(G, 'Plaster', wall, away=np.array([-.27, 2, z0]))
            m.grid(np.array([[(0, p[1], p[0] + z0), (-.55, p[1], p[0] + z0)] for p in pts]), 'Plaster', wall * .9, away=np.array([-.27, 9., z0])); m.put(lamp(), (-.5, 3.3, z0 + .0), 0)
        for z0 in (-6, -2, 2, 6): w0, w1 = max(-6, z0 - .36), min(6, z0 + .36); m.box((-.55, 0, w0), (0, 3.6, w1), 'Plaster', wall, .03); m.box((-.62, 0, w0 - .04), (.07, .45, w1 + .04), 'Plaster', STONE * 1.2, .03); m.box((-.62, 1.85, w0 - .04), (.05, 1.98, w1 + .04), 'Plaster', STONE * 1.25, .02)
        F(door(1.3, 2.5), .08, 0, -2.6); F(window(1.4, 1.5, False), 1.0, -4, -2.6); F(window(1.4, 1.5, False), 1.0, 4, -2.6); flat(-3.4, 0, -6, 6, 4.0); pergola(-3.2, -.4, -5.4, 5.4, 4.0, 2.5); [F(window(round_=True, shut=False), 4.7, z_, -3.4) for z_ in (-4.4, -1.8)]; A(window(), 1.1, -5, -6); A(window(), 5.0, -5.4, -6)
        for z_ in (-4, 4): m.lathe([(.35, .08), (.06, .12), (.05, .75), (.55, .78), (.55, .84), (.01, .85)], 'Wood', (.46, .30, .18), 14, at=(-1.5, 0, z_)); [m.box((-1.5 + .8 * math.sin(t) - .18, .08, z_ + .8 * math.cos(t) - .18), (-1.5 + .8 * math.sin(t) + .18, .52, z_ + .8 * math.cos(t) + .18), 'Wood', (.50, .33, .19), .02) for t in (.6, 2.7, 4.8)]
    else:                                                            # steps up the front to the upper door, a blue jar on every step
        body(-6.2, 0, -4.2, 4.2, 0, 3.1); flat(-6.2, 0, -4.2, 4.2, 3.1); body(-6.2, -1.9, -4.2, 2.2, 3.1, 3.3, False); roof(-6.2, -1.9, -4.2, 2.2, 6.4, 1.45)
        for i in range(10): m.box((0, -.3, -4.1 + .42 * i), (1.15, .31 * (i + 1), -3.68 + .42 * i), 'Plaster', wall * (.96 if i % 2 else 1.), .03)
        m.box((0, -.3, .1), (1.15, 3.1, 1.3), 'Plaster', wall, .04)
        for i in range(1, 10, 2): m.lathe([(.07, 0), (.12, .08), (.15, .22), (.09, .33), (.12, .38), (.10, .38)], 'Plaster', (.74, .36, .22), 12, at=(.98, .31 * (i + 1), -3.9 + .42 * i)); n = 12; leaves(m, np.c_[.98 + rng.normal(0, .07, n), .31 * (i + 1) + rng.uniform(.38, .58, n), -3.9 + .42 * i + rng.normal(0, .07, n)], np.tile([.2, 1, 0], (n, 1)), .17, [np.array((.95, .30, .40) if rng.random() < .6 else (.28, .5, .18)) for _ in range(n)], rng)
        F(door(1.15, 2.3), 3.1, .2, -1.9); F(window(round_=True, shut=False), 4.1, -2.4, -1.9); F(door(1.5, 2.5), 0, 2.9); F(window(box=True), 1.0, 3.95) if False else None; F(lamp(), 2.75, 1.95); A(window(), 1.0, -2.0, -4.2); A(window(box=True), 4.2, -3.0, -4.2); A(window(), 1.0, -4.6, -4.2)
    export(f'SM_House{k}', m, 40, shade=(1.5, -.1, .62))

def step_quay():
    """Small things of the harbour: boats, mooring posts, barrels, a market stall, the lighthouse that fell, and what lies in her way."""
    rng = np.random.default_rng(91); hullc = np.array([.20, .42, .60])
    def boat(m, L=5.2, W_=1.9, col=hullc, sail=False, cut=0.):
        t = np.linspace(-1, 1, 17); a = np.linspace(-1, 1, 11); w = W_ / 2 * np.maximum(0, 1 - np.abs(t) ** 2.6) ** .75 + .02; keel = .05 + .55 * np.abs(t) ** 3.2; rim = .78 + .42 * np.abs(t) ** 2.4; hull = lambda q, g: np.array([[(w[i] * q * math.sin(u * 1.5) / math.sin(1.5), keel[i] + g + (rim[i] - keel[i]) * (1 - math.cos(u * 1.5)) / (1 - math.cos(1.5)), t[i] * L / 2 * (1 - .02 * (q < 1))) for u in a] for i in range(len(t))]); G = hull(1., 0.); K = np.broadcast_to(col, G.shape).copy(); K[:, [0, -1]] = (.94, .90, .80); K[:, [1, -2]] = (.86, .26, .16) if col[2] > .4 else (.95, .78, .30); m.grid(G, 'Wood', K, away=np.array([0, 1.6, 0])); I_ = hull(.93, .05); m.grid(I_, 'Wood', (.50, .34, .20), away=np.array([0, -60, 0]))
        for e in (0, -1): m.grid(np.stack([G[:, e], I_[:, e] + [0, -.02, 0]], 1) + [0, .01, 0], 'Wood', (.62, .44, .26), away=np.array([0, -9, 0]))
        for z_ in (-.30, .05, .38): j = int(np.argmin(abs(t - z_ * 2 * .9))); m.box((-w[j] * .92, .56, t[j] * L / 2 - .12), (w[j] * .92, .62, t[j] * L / 2 + .12), 'Wood', (.58, .40, .24), .01)
        for sg in (-1, 1): m.put(Mesh().box((-.035, -.035, -1.35), (.035, .035, 1.1), 'Wood', (.66, .50, .32), .01).box((-.02, -.12, 1.05), (.02, .12, 1.65), 'Wood', (.66, .50, .32), .01), (sg * .34, .72, -.1), sg * .10, pitch=.03)
        e = .17; [m.lathe([(.001, .02), (e * .5, .02), (e * .55, 0), (.001, 0)], 'Marble', (.96, .94, .88), 10, at=(0, 0, 0)) for _ in range(0)]
        return m
    m = Mesh(); boat(m); export('SM_Boat', m, 50, shade=(1., None, .6)); m = Mesh(); boat(m, 6.8, 2.3, np.array([.74, .24, .16])); m.lathe([(.075, .2), (.06, 3.4), (.03, 5.2), (.001, 5.25)], 'Wood', (.52, .36, .22), 10, at=(0, 0, .5)); m.put(Mesh().lathe([(.10, -1.5), (.17, -1.2), (.19, 0), (.17, 1.2), (.10, 1.5)], 'Marble', (.93, .88, .76), 10, axis='x'), (0, 4.1, .58), .0, roll=.06); m.lathe([(.05, .30), (.12, .22), (.14, .10), (.10, 0), (.02, -.02)], 'Window', (.3, .6, 1.), 8, at=(0, 1.55, -3.15)); m.box((-.025, .9, -3.18), (.025, 1.9, -3.13), 'Wood', (.4, .26, .16), 0); export('SM_BoatMast', m, 50, shade=(1., None, .6))
    m = Mesh(); m.lathe([(.26, -.1), (.24, .5), (.20, .62), (.30, .74), (.31, .86), (.18, .95), (.001, .97)], 'Bronze', BRONZE * .55, 16)
    for i in range(3): r = .27 + .03 * (i % 2); a = np.linspace(0, 2 * np.pi, 17); b = np.linspace(0, 2 * np.pi, 7); m.grid(np.array([[((r + .045 * math.cos(q)) * math.sin(t), .16 + .085 * i + .045 * math.sin(q), (r + .045 * math.cos(q)) * math.cos(t)) for q in b] for t in a]), 'Wood', (.72, .58, .38))
    export('SM_Bollard', m, 50, shade=(.6, 0., .7))
    def barrel(o, at, lay=False, tint=1., yaw=0.):
        b = Mesh(); pr = [(.24, 0), (.29, .02), (.345, .28), (.36, .46), (.345, .64), (.29, .90), (.24, .92), (.235, .87), (.001, .87)]; b.lathe(pr, 'Wood', np.array([.50, .32, .17]) * tint, 20, flutes=20, depth=.03); [b.lathe([(r - .01, y - .035), (r + .015, y - .03), (r + .015, y + .03), (r - .01, y + .035)], 'Bronze', BRONZE * .6, 20) for y, r in ((.12, .312), (.34, .354), (.58, .354), (.80, .312))]; o.put(b, at, yaw, roll=Q_ if lay else 0.)
    Q_ = math.pi / 2
    def crate(o, at, s=(.9, .62, .7), yaw=0., tint=1.):
        x, y, z = np.array(s) / 2; c = np.array([.60, .42, .24]) * tint; b = Mesh(); b.box((-x * .94, 0, -z * .94), (x * .94, 2 * y * .97, z * .94), 'Wood', c * .62, 0)
        for sg in (-1, 1):
            for j in range(4): h = 2 * y * (j + .06) / 4; b.box((-x, h, sg * z - .02), (x, h + 2 * y * .21, sg * z + .02), 'Wood', c * rng.uniform(.85, 1.1), .008); b.box((sg * x - .02, h, -z), (sg * x + .02, h + 2 * y * .21, z), 'Wood', c * rng.uniform(.85, 1.1), .008)
            for e in (-1, 1): b.box((sg * x - .05, 0, e * z - .05), (sg * x + .05, 2 * y + .01, e * z + .05), 'Wood', c * 1.15, .01)
        for j in range(4): b.box((-x, 2 * y * .96, -z + 2 * z * (j + .05) / 4), (x, 2 * y, -z + 2 * z * (j + .92) / 4), 'Wood', c * rng.uniform(.9, 1.15), .008)
        o.put(b, at, yaw)
    def rope(o, p, q, sag, r=.022, n=12, col=(.74, .60, .40)):
        t = np.linspace(0, 1, n); P = np.array(p)[None] * (1 - t)[:, None] + np.array(q)[None] * t[:, None]; P[:, 1] -= sag * 4 * t * (1 - t); d = np.gradient(P, axis=0); d /= np.linalg.norm(d, axis=1, keepdims=True); u = np.cross(d, [0, 0, 1.]); u /= np.linalg.norm(u, axis=1, keepdims=True); v = np.cross(d, u); a = np.linspace(0, 2 * np.pi, 6); o.grid(P[:, None] + r * (np.cos(a)[None, :, None] * u[:, None] + np.sin(a)[None, :, None] * v[:, None]), 'Wood', col); return P
    m = Mesh(); [barrel(m, a) for a in ((0, 0, 0), (.78, 0, .1), (.35, 0, .72))]; barrel(m, (.38, .92, .28), tint=1.1); crate(m, (-.95, 0, .3), yaw=.2); crate(m, (-.9, .62, .28), (.7, .45, .55), yaw=-.25); [m.lathe([(.001, .0), (.10, .02), (.16, .14), (.20, .34), (.15, .52), (.07, .60), (.07, .70), (.11, .74)], 'Plaster', TILE * 1.05, 14, at=a) for a in ((-.3, 0, -.5), (.1, 0, -.62), (-1.5, 0, -.2))]; export('SM_Cargo', m, 45, shade=(.9, 0., .7))
    m = Mesh()                                                       # a market stall, closed for the night, with its lamp burning
    for z_ in (-1.5, 1.5): [m.box((x_ - .05, 0, z_ - .05), (x_ + .05, h, z_ + .05), 'Wood', (.44, .28, .17), .01) for x_, h in ((-.9, 2.9), (.9, 2.35))]
    m.box((-.85, .78, -1.55), (.95, .88, 1.55), 'Wood', (.56, .38, .22), .02); z_ = np.linspace(-1.75, 1.75, 11)
    for i in range(10): c_ = np.array((.16, .40, .62) if i % 2 else (.96, .92, .82)); G = np.array([[(x_, y_, zz) for zz in z_[i:i + 2]] for x_, y_ in ((-1.05, 2.98), (0, 2.74), (1.15, 2.36), (1.2, 2.08))]); m.grid(G, 'Wood', c_, away=np.array([0, 0, 0.])); m.grid(G - [0, .02, 0], 'Wood', c_ * .5, away=np.array([0, 9, 0.]))
    for i in range(3): crate(m, (.35, .88, -1.05 + i * 1.02), (.7, .28, .85)); [m.lathe([(.001, .08), (.08, .04), (.08, -.02), (.001, -.07)], 'Leaf', np.array(((.95, .52, .10), (.82, .18, .12), (.55, .68, .20))[i]), 6, at=(.35 + rng.uniform(-.28, .28), 1.20, -1.05 + i * 1.02 + rng.uniform(-.34, .34))) for _ in range(12)]
    m.lathe([(.01, .18), (.11, .10), (.13, 0), (.09, -.12), (.01, -.14)], 'Window', (.1, .4, 1.), 8, at=(.5, 2.1, 0)); export('SM_Stall', m, 45, shade=(1.1, 0., .7))
    # the old lighthouse at the end of the mole: only its foot still stands
    m = Mesh(); [m.lathe([(8.6 - i * .8, .34 * i), (8.6 - i * .8, .34 * (i + 1)), (7.8 - i * .8, .34 * (i + 1))], 'Marble', STONE * 1.2, 40) for i in range(3)]; n = 48; a = np.linspace(0, 2 * np.pi, n + 1); jag = 5.2 + 1.8 * np.sin(a + .6) + .9 * np.sin(3 * a + 1) + np.r_[np.repeat(rng.uniform(-.7, .7, 16), 3), 0]; jag[-1] = jag[0]
    for r0, r1, fl in ((5.1, 4.55, False), (4.1, 3.8, True)): G = np.array([[((r0 + (r1 - r0) * v) * math.sin(t), 1.0 + (j_ - 1.) * v, (r0 + (r1 - r0) * v) * math.cos(t)) for t, j_ in zip(a, jag)] for v in np.linspace(0, 1, 9)]); course_ = np.array([[1. - .14 * ((i + (j // 4) % 2) % 2) for j in range(n + 1)] for i in range(9)]); m.grid(G, 'Marble', np.array([.90, .86, .78]) * course_[..., None], away=np.array([0, 3, 0]) if not fl else np.array([0, 3, 0]))
    G = np.array([[(r_ * math.sin(t), j_, r_ * math.cos(t)) for t, j_ in zip(a, jag)] for r_ in (4.55, 3.8)]); m.grid(G, 'Marble', STONE * 1.3, away=np.array([0, -9, 0]))
    for _ in range(26): t, r_, s_ = rng.uniform(0, 6.28), rng.uniform(5.8, 9.5), rng.uniform(.25, .75); m.put(Mesh().box((-s_, -s_ * .6, -s_ * .7), (s_, s_ * .6, s_ * .7), 'Marble', np.array([.88, .84, .76]) * rng.uniform(.85, 1.05), .08), (r_ * math.sin(t), .35 + s_ * .4, r_ * math.cos(t)), rng.uniform(0, 6), pitch=rng.uniform(-.5, .5), roll=rng.uniform(-.5, .5))
    export('SM_OldLight', m, 40, shade=(2., 0., .7))
    # jump it: fish crates and barrels tipped over across the road
    m = Mesh(); x = -4.3
    while x < 4.2:
        if rng.random() < .45: barrel(m, (x + .95, .36, rng.uniform(-.1, .1)), True, rng.uniform(.9, 1.15)); x += .98
        else: w_ = rng.uniform(.8, 1.05); crate(m, (x + w_ / 2, 0, rng.uniform(-.06, .06)), (w_, rng.uniform(.58, .76), .72), rng.uniform(-.07, .07), rng.uniform(.9, 1.15)); x += w_ + .04
    for _ in range(26): c_ = (rng.uniform(-4, 4), .06, rng.choice([-1, 1]) * rng.uniform(.5, .95)); m.put(Mesh().lathe([(.001, -.17), (.05, -.10), (.065, 0), (.045, .10), (.012, .16), (.06, .22)], 'Bronze', (.62, .70, .76), 6, axis='x'), c_, rng.uniform(0, 6))
    export('SM_Low_Harbour', m, 45, shade=(.9, 0., .85))
    # slide under it: the boom of a harbour crane with a net full of cargo and sheets hung out to dry
    m = Mesh(); [m.box((sg * 4.55 - .5, 0, -.5), (sg * 4.55 + .5, .24, .5), 'Marble', STONE * 1.2, .05) for sg in (-1, 1)]; [m.lathe([(.17, .2), (.15, 3.3), (.18, 3.34), (.10, 3.5), (.001, 3.52)], 'Wood', (.50, .33, .20), 12, at=(sg * 4.55, 0, 0)) for sg in (-1, 1)]; m.put(Mesh().lathe([(.10, -4.9), (.13, -4.6), (.14, 0), (.13, 4.6), (.10, 4.9)], 'Wood', (.56, .38, .22), 12, axis='x'), (0, 2.72, 0)); cols_ = ((.96, .93, .86), (.82, .24, .18), (.96, .93, .86), (.20, .44, .62), (.95, .78, .34))
    for i, (x0, x1) in enumerate(((-4.1, -2.5), (-2.35, -.95), (-.8, .8), (.95, 2.35), (2.5, 4.1))):
        u = np.linspace(0, 1, 9); v = np.linspace(0, 1, 6); G = np.array([[(x0 + (x1 - x0) * a_, 2.66 - (1.22 + .05 * math.sin(a_ * 9 + i)) * b_, .10 * math.sin(a_ * 11 + i * 2) * b_ + .05 * math.sin(b_ * 5 + i)) for a_ in u] for b_ in v]); c_ = np.array(cols_[i]); KK = np.array([[c_ * (.86 + .14 * math.cos(a_ * 11 + i * 2)) * (1.0 if b_ < .78 or i % 2 == 0 else .8) for a_ in u] for b_ in v]); m.grid(G, 'Wood', KK, away=np.array([0, 2, 9.])); m.grid(G + [0, 0, .03], 'Wood', KK * .9, away=np.array([0, 2, -9.]))
        for x_ in (x0 + .12, x1 - .12): m.box((x_ - .03, 2.60, -.17), (x_ + .03, 2.90, .17), 'Wood', (.78, .60, .36), 0)
    for sg in (-1, 1): m.lathe([(.01, .22), (.13, .12), (.16, 0), (.11, -.15), (.01, -.17)], 'Window', (.0, .5, 1.), 10, at=(sg * 4.55, 3.0, -.32))
    export('SM_High_Harbour', m, 45, shade=(1.1, 0., .7))
    # go round it: a cart stacked with jars and barrels
    m = Mesh(); m.box((-.86, .52, -.95), (.86, .62, .85), 'Wood', (.56, .38, .22), .02); [m.box((-.90 if sg < 0 else .84, .62, -.95), (-.84 if sg < 0 else .90, .98, .85), 'Wood', WOODS[0] * 1.1, .015) for sg in (-1, 1)]
    for sg in (-1, 1):
        r_ = .50; w = Mesh(); a = np.linspace(0, 2 * np.pi, 25); w.grid(np.array([[(h_, rr * math.cos(t), rr * math.sin(t)) for rr, h_ in ((r_ - .09, -.045), (r_, -.045), (r_, .045), (r_ - .09, .045), (r_ - .09, -.045))] for t in a]), 'Wood', (.46, .29, .17)); w.lathe([(.10, -.09), (.10, .09), (.001, .10)], 'Bronze', BRONZE * .7, 12, axis='x'); [w.put(Mesh().box((-.025, .06, -.03), (.025, r_ - .06, .03), 'Wood', (.60, .42, .25), 0), (0, 0, 0), 0, pitch=j * math.pi / 4) for j in range(8)]; m.put(w, (sg * .98, r_, -.1))
    [barrel(m, a_, tint=t_) for a_, t_ in (((-.42, .62, -.45), 1.), ((.42, .62, -.45), 1.12), ((.0, .62, .35), .92))]; barrel(m, (.0, 1.54, -.3), tint=1.08); [m.lathe([(.001, .0), (.10, .02), (.16, .14), (.20, .34), (.15, .52), (.07, .60), (.07, .70), (.11, .74)], 'Plaster', TILE * 1.1, 14, at=a_) for a_ in ((-.60, .62, .30), (.62, .62, .35), (-.3, .62, .62), (.34, .62, .66))]; m.put(Mesh().box((-.04, -.04, 0), (.04, .04, 1.1), 'Wood', (.56, .38, .22), .01), (-.5, .55, .8), pitch=.38).put(Mesh().box((-.04, -.04, 0), (.04, .04, 1.1), 'Wood', (.56, .38, .22), .01), (.5, .55, .8), pitch=.38); export('SM_Block_Harbour', m, 45, shade=(1., 0., .8))

def step_nail():
    """What Zeus drove into Talos: a square-cut spike of storm metal with a wide head, pointing out of his chest along z."""
    n_ = Mesh(); m = n_; blue = np.array([.30, .78, 1.]); iron = np.array([.34, .40, .52])
    m.lathe([(.0, -2.1), (.10, -1.7), (.20, -.9), (.25, -.02)], 'Glow', blue, 6); m.lathe([(.25, -.05), (.52, .0), (.74, .07), (.80, .18), (.74, .30), (.52, .38), (.50, .44), (.30, .50), (.0, .52)], 'Bronze', iron, 8)
    m.lathe([(.60, .345), (.66, .355), (.60, .39), (.54, .395)], 'Glow', blue, 24); m.lathe([(.26, .50), (.24, .54), (.0, .56)], 'Glow', blue * 1.1, 8); m = Mesh(); m.put(n_, pitch=math.pi / 2); z = m.done()[0][:, 2]; assert z.max() < .6 and z.min() < -2, (z.min(), z.max()); export('SM_Nail', m, 32)


def step_planks():
    """What a smashed crate or barrel leaves: boards with torn ends, and a stave with a bit of its hoop."""
    rng = np.random.default_rng(77)
    for i, (L, w, t, bow) in enumerate(((1.05, .17, .035, 0.), (.66, .23, .04, 0.), (.80, .13, .03, .10))):
        m = Mesh(); n = 7; x = np.linspace(-w / 2, w / 2, n); torn = lambda sg: np.array([(a, sg * (L / 2 - (rng.uniform(.10, .26) if k % 2 else rng.uniform(0, .07)) * L * .6)) for k, a in enumerate(x)]); A, B_ = torn(-1), torn(1); wood = np.array([.58, .40, .23]) * (1., 1.1, .9)[i]; y = lambda z: bow * (1 - (2 * z / L) ** 2)
        rows = np.array([[(x[k], 0., (1 - u) * A[k, 1] + u * B_[k, 1]) for k in range(n)] for u in np.linspace(0, 1, 7)]); rows[..., 1] = y(rows[..., 2]); hi, lo = rows + [0, t / 2, 0], rows - [0, t / 2, 0]; grain = np.array([[wood * (.86 + .28 * ((k * 7 + 3) % 5) / 4) for k in range(n)] for _ in range(7)])
        m.grid(hi, 'Wood', grain, away=np.array([0, -9., 0])); m.grid(lo, 'Wood', grain * .8, away=np.array([0, 9., 0])); pale = np.array([.86, .68, .44])
        for e, c in ((hi[0], lo[0]), (hi[-1], lo[-1])): m.grid(np.array([e, c]), 'Wood', pale, away=np.zeros(3))
        for k in (0, -1): m.grid(np.array([hi[:, k], lo[:, k]]), 'Wood', wood * .7, away=np.zeros(3))
        if i == 2: m.box((-w / 2 - .012, bow * .8 - .03, .12), (w / 2 + .012, bow * .8 + .05, .19), 'Bronze', BRONZE * .6, 0)
        else: [m.box((a - .012, t / 2 - .005, z - .012), (a + .012, t / 2 + .012, z + .012), 'Bronze', BRONZE * .5, 0) for a, z in ((-w * .25, .0), (w * .22, .03))]
        export(f'SM_Plank{i}', m, 20)


def harbour_scenery():
    rng = np.random.default_rng(55); rows = []
    def put(kind, s_, o, dy=0., yaw=0., k=1., pitch=0., roll=0.): p, h = harbour(s_, o); rows.append((kind, *(p + [0, dy, 0]), math.degrees(float(h) + yaw), math.degrees(pitch), math.degrees(roll), k))
    size = {0: 8.8, 1: 9.4, 2: 6.8, 3: 12.8, 4: 9.}; last = -1
    a = -34.                                                         # the front row, along the quay
    while a < 1584:
        k = int(rng.choice([q for q in range(5) if q != last])); last = k; w = size[k]; set_ = rng.uniform(0, 1.6); put(f'House{k}', a + w / 2, -(9.6 + set_), 0, rng.uniform(-.03, .03), rng.uniform(.98, 1.08)); gap = rng.uniform(.5, 1.4) if rng.random() < .6 else rng.uniform(3.2, 5.); e = a + w + gap / 2
        if gap > 3: put(rng.choice(['Cypress', 'Olive', 'Stall']), e, -(10.2 + rng.uniform(0, 1)), 0, 0., rng.uniform(.8, 1.05))
        if rng.random() < .55: put('Cargo', a + rng.uniform(1, w - 1), -8.1, 0, rng.uniform(-.4, .4), rng.uniform(.85, 1.1))
        if rng.random() < .30: put('BushPink', a + rng.uniform(1, w - 1), -8.3, -.1, 0, rng.uniform(.4, .6))
        a += w + gap
    for t in range(6):                                               # the terraces above it
        a = -50. + rng.uniform(0, 8); o = -(17.5 + 11.5 * t + 1.6)
        while a < 1575 - 26 * t:
            k = int(rng.choice([0, 1, 2, 4])); w = size[k]; lift = float(slope_up(a + w / 2, o - 4.5)[0]); on = float(slope_up(a + w / 2, o - 4.5)[1])
            if rng.random() < .80 - .09 * t and on > .97: put(f'House{k}', a + w / 2, o, lift - .25, rng.uniform(-.06, .06), rng.uniform(.9, 1.08))
            elif on > .9: put(rng.choice(['Cypress', 'Olive', 'BushPink', 'Cypress']), a + w / 2, o - rng.uniform(1, 5), lift - .3, rng.uniform(0, 6), rng.uniform(.9, 1.5))
            a += w + rng.uniform(.8, 3.6)
    n = 0
    for _ in range(6000):                                            # the hill behind
        s_, o = rng.uniform(-200, 1560), -rng.uniform(92, 300); up, on = slope_up(s_, o)
        if on < .97 or n > 420: continue
        n += 1; put(rng.choice(['Cypress', 'Olive', 'Olive', 'BushGreen', 'Boulder']), s_, o, float(up) - .5, rng.uniform(0, 6), rng.uniform(1., 1.9))
    for s_, o, k in ((330, -190, 1.1), (1060, -215, 1.5)): put('Temple', s_, o, float(slope_up(s_, o)[0]) - 1.5, math.pi / 2, k)
    for s_ in np.arange(-20, 1788, 9.): put('Bollard', s_, 5.55, .02, rng.uniform(0, 6))
    for s_ in np.arange(1600, 1788, 9.): put('Bollard', s_, -5.55, .02, rng.uniform(0, 6))
    s_ = -10.
    while s_ < 1580:
        big = rng.random() < .4; p, h = harbour(s_, rng.uniform(8.3, 9.0) + .3 * big); rows.append(('BoatMast' if big else 'Boat', p[0], -.28, p[2], math.degrees(float(h) + rng.uniform(-.10, .10) + (math.pi if rng.random() < .3 else 0)), rng.uniform(-1.5, 1.5), rng.uniform(-3, 3), rng.uniform(.9, 1.1))); s_ += rng.uniform(7.6, 15)
    p, h = harbour(1806, -21); rows.append(('OldLight', p[0], -.6, p[2], 20., 0, 0, .78))      # beside the end of the mole, so that there is room for someone to kneel
    for s_ in np.arange(1610, 1790, 6.):                             # rocks along the foot of the mole
        for sg in (-1, 1): r_ = rng.uniform(1.6, 3.4); p, h = harbour(s_ + rng.uniform(-2, 2), sg * rng.uniform(8.6, 10.2)); rows.append(('Boulder', p[0], -.35 * r_, p[2], rng.uniform(0, 360), rng.uniform(-14, 14), rng.uniform(-14, 14), r_))
    return rows

def step_scenery():
    rng = np.random.default_rng(33); rows = []; meadow = []; H = lambda x, z: float(land([x], [z])[0][0])
    def put(kind, x, y, z, yaw=0., s=1., pitch=0., roll=0.): rows.append((kind, x, y, z, math.degrees(yaw), math.degrees(pitch), math.degrees(roll), s))
    def beside(road, s, off): c = C[road]; i = min(len(c['pos']) - 1, int(round(s / course.STEP))); p, h = c['pos'][i], c['heading'][i]; return p[0] + math.cos(h) * off, p[1], p[2] - math.sin(h) * off, h
    def ground(x, z): h, u, d, i = (a[0] for a in land([x], [z])); g = [land([x + a], [z + b])[0][0] for a, b in ((.8, 0), (-.8, 0), (0, .8), (0, -.8))]; return h, u, d, max(abs(g[0] - g[1]), abs(g[2] - g[3])) / 1.6
    # meadow: worked out all at once. Thick beside the road, thinner further off and further on
    n = 200000; s = rng.uniform(0, LONG['Cliffs'] + 10, n); off = (5.15 + 30 * rng.random(n) ** 2.0) * rng.choice([-1, 1], n); c = C['Cliffs']; i = np.clip((s / 2).astype(int), 0, len(c['pos']) - 1); x = c['pos'][i, 0] + np.cos(c['heading'][i]) * off; z = c['pos'][i, 2] - np.sin(c['heading'][i]) * off + rng.uniform(-1, 1, n); h, u, d, inl = land(x, z); g = (np.abs(land(x + .7, z)[0] - land(x - .7, z)[0]) + np.abs(land(x, z + .7)[0] - land(x, z - .7)[0])) / 1.4; dirt = fbm(x, z, 13, 51); ok = (g < 1.5) & (d > 5.25) & (h > 20) & (dirt < .34) & (rng.random(n) < .30 + .7 * sm(-.3, .25, -dirt)) & (u < .1)
    patch = fbm(x, z, 19, 81); kindp = noise(x, z, 34, 83); picks = np.flatnonzero(ok)[:50000]
    fade = sm(39, 16, np.abs(off))
    for k in picks:
        if patch[k] > .10 and rng.random() < .62: kind = 'Poppy' if kindp[k] > .12 else 'Iris' if kindp[k] < -.25 else 'Daisy'
        else: kind = 'GrassB' if noise(x[k], z[k], 12, 85) > .2 and rng.random() < .7 else 'GrassA'
        put(kind, x[k], h[k] - .02, z[k], rng.uniform(0, 6.28), rng.uniform(.85, 1.5) * (.45 + .55 * fade[k]))
    def grove(kind, n, lo, hi, size, sink=0., tries=40, zmax=SPLIT[2] + 23, left=.35, s0=4, s1=LONG['Cliffs'] - 2):
        made = 0
        for _ in range(n * tries):
            if made >= n: break
            s_ = rng.uniform(s0, s1); o = rng.uniform(lo, hi) * (-1 if rng.random() < left else 1); X, _, Z, _ = beside('Cliffs', s_, o); h, u, d, sl = ground(X, Z)
            if h < 22 or d < lo - .5 or sl > (.75 if s0 < 300 or s0 > 400 and s1 < 1700 else 1.3) or Z > zmax: continue
            put(kind, X, h - sink, Z, rng.uniform(0, 6.28), rng.uniform(*size)); made += 1
    for a_, b_, k_ in ((4, 418, 1.), (430, 830, 1.), (980, 1330, .9), (1330, 1700, .8)):     # an olive wood, an open meadow, a hill of cypresses, a field of stones
        w_ = {4: (1, 1, 1, 1, 1), 430: (1.5, .5, 1.5, 1, .6), 980: (.5, 1.9, 1, 1, .8), 1330: (.5, .6, .5, 1.1, 2.4)}[a_]
        for (kind, n, lo, hi, size, sink, left), w in zip((('Olive', 46, 10, 75, (.8, 1.35), .15, .35), ('Cypress', 64, 9, 90, (.85, 1.6), .1, .25), ('BushPink', 42, 7.2, 30, (.6, 1.25), .1, .35), ('BushGreen', 60, 7, 40, (.5, 1.2), .1, .35), ('Boulder', 46, 8, 46, (.7, 2.6), .25, .35)), w_): grove(kind, int(n * w * k_), lo, hi, size, sink, left=left, s0=a_, s1=b_)
    for kind, n, lo, hi, size in (('BushGreen', 26, 6.8, 30, (.6, 1.4)), ('BushPink', 16, 6.8, 26, (.6, 1.2)), ('Cypress', 9, 10, 34, (.9, 1.5)), ('Olive', 6, 11, 32, (.8, 1.2)), ('Boulder', 14, 7.2, 28, (.6, 1.9))): grove(kind, n, lo, hi, size, .15, left=.5, s0=LONG['Cliffs'] - 75, s1=LONG['Cliffs'] - 2)      # the shoulders of the crossroads
    for s_ in [*range(16, 404, 31), *range(440, 800, 52), *range(1010, 1300, 26), *range(1340, 1790, 62)]:      # ruined colonnade: here and there, and dense on the temple hill
        for sg in (-1, 1):
            if rng.random() < .8: X, _, Z, hh = beside('Cliffs', s_ + rng.uniform(-2, 2), sg * 7.3); put('Column' if rng.random() < .6 else 'ColumnBroken', X, H(X, Z) - .05, Z, hh, rng.uniform(.9, 1.12), rng.uniform(-.03, .03), rng.uniform(-.03, .03))
    for X, Z, yaw, s_ in ((86, 205, -2.2, 1.), (64, 338, -2.5, .85), (-2, 312, 2.9, .5), (SPLIT[0] + 103, SPLIT[2] + 38, -2.6, 1.3)): put('Temple', X, H(X, Z) - 1.2 * s_, Z, yaw, s_)
    for s_, o, k in ((470, 62, 1.), (588, -23, .55), (700, 70, 1.15), (806, 40, .8), (1030, 46, 1.), (1096, -22, .5), (1150, 58, 1.35), (1236, 44, .9), (1300, 96, 1.5), (1410, 66, 1.), (1560, 78, 1.2), (1668, -24, .55), (1700, 60, .9)):
        X, Z = aside('Cliffs', s_, o); g = [H(X + a * k, Z + b * k) for a in (-9, 0, 9) for b in (-13, 0, 13)]
        if min(g) > 20: put('Temple', X, min(H(X, Z), np.mean(g)) - 1.2 * k, Z, C['Cliffs']['heading'][int(s_ / 2)] - math.copysign(math.pi / 2, o) - .5 * math.copysign(1, o), k)
    for s_ in (*range(1016, 1120, 22), 626, 648, 1146, 1168):        # statues that watch her go by, and two at the start of every stretch
        for sg in (-1, 1): X, Y, Z, hh = beside('Cliffs', s_, sg * 7.4); put('Guardian', X, H(X, Z) - .08, Z, hh + math.pi)
    put('Temple', 25, H(25, -38) - .9, -38, -.59, .95)
    for X, Z, k in ((3.9, -14.4, 1.), (11.6, -9.2, 1.), (8.2, -22.5, 1.05), (17.5, -16.2, 1.05)): put('Column', X, H(X, Z) - .1, Z, -.59, k)
    for X, Z in ((1.5, -19), (20, -11), (9, -31), (33, -24)): put('Cypress', X, H(X, Z) - .1, Z, X, 1.3)
    for X, Z in ((5.6, -12.2), (9.9, -9.4), (2.4, -11.5), (13.5, -13.5)): put('BushPink', X, H(X, Z) - .1, Z, X, .9)
    n = 9000; x = rng.uniform(-9, 32, n); z = rng.uniform(-34, 2, n); h = land(x, z)[0]; d = near('Cliffs', x, z)[0]; kindp = noise(x, z, 9, 84); path = np.abs((x * .83 + z * .56)) < 1.5
    for k in np.flatnonzero((d > 5.0) & (h > 20) & ~path)[:4600]: put(('Poppy' if kindp[k] > .2 else 'Daisy' if kindp[k] < -.2 else 'GrassA') if rng.random() < .5 else 'GrassB', x[k], h[k] - .02, z[k], rng.uniform(0, 6.28), rng.uniform(.85, 1.4))
    gx, gz = C['Cliffs']['pos'][-1, 0], C['Cliffs']['pos'][-1, 2] + 64; put('Goddess', gx, H(gx, gz) - .4, gz, math.pi, 1.35)
    put('Colossus', -150, 1, 520, math.pi - .35, 1.)
    for o in (-47, 47): X, Z = aside('Ocean', 1180, o); put('Colossus', X, 1, Z, C['Ocean']['heading'][590] + math.pi - .55 * math.copysign(1, o), .92)      # two more stand in the sea on either side of the road
    for road, kind in (('Ocean', 'GateOcean'), ('Underworld', 'GateUnderworld')): X, Y, Z, hh = beside(road, 46, 0); put(kind, X, Y - .2, Z, hh)
    # cliffs, shores and islands get boulders, so that no edge is a smooth slope
    n = 74000; x = rng.uniform(-340, 270, n); z = rng.uniform(-60, END[2] + 190, n); h, u, d, inl = land(x, z); g = (np.abs(land(x + 1.5, z)[0] - land(x - 1.5, z)[0]) + np.abs(land(x, z + 1.5)[0] - land(x, z - 1.5)[0])) / 3; w = ((g > 1.1) & (h > -3) & (h < 15) & (d > 13) & (u < .05) & (d < 330)) | ((h > -4) & (h < 1.5) & (d > 11))
    for k in np.flatnonzero(w)[:1050]: r_ = rng.uniform(3., 8.5) * (1 + .5 * (d[k] > 90)); put('Boulder', x[k], h[k] - .32 * r_, z[k], rng.uniform(0, 6.28), r_, rng.uniform(-.25, .25), rng.uniform(-.25, .25))
    for ix, iz, r, ih in ISLES:
        if ih == 5: continue
        for _ in range(int(r / 2.4)): a, q = rng.uniform(0, 6.28), r * .62 * math.sqrt(rng.random()); X, Z = ix + q * math.cos(a), iz + q * math.sin(a); put(rng.choice(['Cypress', 'Olive', 'Cypress']), X, H(X, Z) - .3, Z, rng.uniform(0, 6.28), rng.uniform(1.2, 2.2))
        if r > 36: put('Temple', ix, H(ix, iz) - 1, iz, math.atan2(33 - ix, 60.), .7 + r / 110)
    # the sea road
    for s_, k in ((206, 42.), (296, 39.), (392, 40.), (684, 40.), (1016, 41.), (1346, 42.), (1430, 39.), (1520, 41.)): X, Y, Z, hh = beside('Ocean', s_, 0); put('Coral', X, Y - 4.6, Z, hh, k)       # Tools/check_world.py knows whether the camera fits through
    for _ in range(330): s_ = rng.uniform(60, LONG['Ocean'] - 5); o = rng.uniform(9, 60) * rng.choice([-1, 1]); X, _, Z, hh = beside('Ocean', s_, o); h = H(X, Z); put('Coral' if rng.random() < .28 else 'Boulder', X, -2.2, Z, rng.uniform(0, 6.28), rng.uniform(4, 11)) if h < -3 else None
    # a city the sea has taken: columns, roofs and statues that still look out of the water, thickest before the island
    for _ in range(120): s_ = rng.choice([rng.uniform(430, 790), rng.uniform(920, 1420)]); o = rng.uniform(11, 74) * rng.choice([-1, 1]); X, _, Z, hh = beside('Ocean', s_, o); put('ColumnBroken' if rng.random() < .45 else 'Column', X, -rng.uniform(.5, 5), Z, rng.uniform(0, 6.28), rng.uniform(1.3, 2.9), rng.uniform(-.2, .2), rng.uniform(-.2, .2)) if H(X, Z) < -3 else None
    for s_, o, k, y in ((470, -44, .9, .4), (545, 36, .8, -.5), (610, -60, 1.3, .8), (700, 52, 1., -.3), (752, -38, .7, .2), (960, 48, 1.1, -.6), (1070, -56, 1.2, .5), (1290, 44, .9, -.4), (1400, -50, 1., .7)): X, _, Z, hh = beside('Ocean', s_, o); put('Temple', X, -2.4 * k, Z, hh - math.copysign(math.pi / 2, o) + y, k, rng.uniform(-.06, .06), rng.uniform(-.06, .06)) if H(X, Z) < -3 else None
    for s_ in range(560, 760, 40):
        for sg in (-1, 1): X, Y, Z, hh = beside('Ocean', s_, sg * 15.); put('Guardian', X, -1.2, Z, hh + math.pi, 1.9)
    # the island in the middle: a garden with a temple on either side of the road
    for o, k in ((-36, 1.05), (33, .9)): X, Z = aside('Ocean', ISLAND + 6, o); put('Temple', X, H(X, Z) - .9, Z, C['Ocean']['heading'][ISLAND // 2] - math.copysign(math.pi / 2, o), k)
    for _ in range(420):
        s_, o = rng.uniform(ISLAND - 66, ISLAND + 66), (5.6 + 52 * rng.random() ** 1.5) * rng.choice([-1, 1]); X, Z = aside('Ocean', s_, o); h, u, d, sl = ground(X, Z)
        if h > 1.6 and sl < .9 and not 20 < abs(o) < 50 or h > 1.6 and sl < .9 and abs(s_ - ISLAND - 6) > 20: put(rng.choice(['Cypress', 'Olive', 'BushPink', 'BushGreen', 'Boulder'] if abs(o) > 9 else ['BushPink', 'BushGreen', 'GrassA', 'Poppy']), X, h - .12, Z, rng.uniform(0, 6.28), rng.uniform(.8, 1.4))
    for s_ in range(ISLAND - 48, ISLAND + 49, 12):
        for sg in (-1, 1): X, Y, Z, hh = beside('Ocean', s_, sg * 7.2); put('Column' if rng.random() < .75 else 'ColumnBroken', X, H(X, Z) - .1, Z, hh, rng.uniform(.9, 1.1))
    for _ in range(5200): s_, o = rng.uniform(ISLAND - 62, ISLAND + 62), (5.2 + 30 * rng.random() ** 1.8) * rng.choice([-1, 1]); X, Z = aside('Ocean', s_, o); meadow.append((X, Z))
    M_ = np.array(meadow); mh, mu, md, mi = land(M_[:, 0], M_[:, 1])
    for k in np.flatnonzero((mh > 2.2) & (md > 5.2))[:3600]: put(rng.choice(['GrassA', 'GrassA', 'GrassB', 'Daisy', 'Iris']), M_[k, 0], mh[k] - .02, M_[k, 1], rng.uniform(0, 6.28), rng.uniform(.8, 1.3))
    # the underworld: crystals along the foot of the walls, bigger ones high up, and bridges of rock overhead
    L_ = LONG['Underworld']; wide = lambda s_: 32 * float(sm(HALL[0] - 50, HALL[0] + 20, s_) * sm(HALL[1] + 50, HALL[1] - 20, s_))
    for _ in range(980): s_ = rng.uniform(40, L_ - 14); o = (7.2 + abs(rng.normal()) * (3.4 + .45 * wide(s_))) * rng.choice([-1, 1]); X, Y, Z, hh = beside('Underworld', s_, o); put('Crystal', X, min(H(X, Z), Y + 3) - .15, Z, rng.uniform(0, 6.28), rng.uniform(.8, 3.1), 0, -np.sign(o) * rng.uniform(-.1, .35))
    for _ in range(330): s_ = rng.uniform(70, L_ - 40); o = (rng.uniform(15, 23) + wide(s_)) * rng.choice([-1, 1]); X, Y, Z, hh = beside('Underworld', s_, o); put('Crystal', X, H(X, Z) - .6, Z, rng.uniform(0, 6.28), rng.uniform(3, 7.5), 0, -np.sign(o) * rng.uniform(.1, .5))
    for s_, k in ((92, 1.45), (168, 1.7), (240, 1.5), (306, 1.6), (388, 1.45), (452, 1.7), (540, 1.55), (600, 1.7), (660, 1.5), (1034, 1.6), (1110, 1.5), (1176, 1.7), (1262, 1.5), (1340, 1.65), (1420, 1.5), (1500, 1.7), (1584, 1.5)): X, Y, Z, hh = beside('Underworld', s_, 0); put('Bridge', X, Y, Z, hh + rng.uniform(-.2, .2), k)
    # the great hall: two rows of giant columns, and the house of Hades on either side
    for s_ in range(HALL[0] - 6, HALL[1] + 12, 22):
        for o in (-15.5, 15.5, -30, 30): X, Y, Z, hh = beside('Underworld', s_, o); put('Column', X, H(X, Z) - .3, Z, hh, (2.9 if abs(o) < 20 else 3.7) * rng.uniform(.96, 1.04))
    for o, k in ((-40, 1.25), (40, 1.25)): X, Y, Z, hh = beside('Underworld', 850, o); put('Temple', X, H(X, Z) - .9, Z, hh - math.copysign(math.pi / 2, o), k)
    for s_ in (596, 1092, *range(HALL[0] - 16, HALL[1] + 20, 36)):
        for sg in (-1, 1): X, Y, Z, hh = beside('Underworld', s_, sg * 8.2); put('Guardian', X, H(X, Z) - .1, Z, hh + math.pi, 1.15)
    for s_ in (14, 40, *range(112, 480, 72), 1190, 1226, 1262, 1298, 1334, 1370, 1406):            # guardians on both sides, kept out of the water where the Hydra fights
        for sg in (-1, 1): X, Y, Z, hh = beside('Causeway', s_, sg * 7.2); put('Guardian', X, Y, Z, hh + math.pi)
    # what the sea has taken: leaning giant columns, rocks and arches, far enough out for the Hydra
    for _ in range(78): s_ = rng.uniform(30, 1400); o = rng.uniform(34, 120) * rng.choice([-1, 1]); X, _, Z, hh = beside('Causeway', s_, o); h = H(X, Z); (put('ColumnBroken' if rng.random() < .55 else 'Column', X, -rng.uniform(3, 9), Z, rng.uniform(0, 6.28), rng.uniform(2.2, 4.2), rng.uniform(-.28, .28), rng.uniform(-.28, .28)) if rng.random() < .6 else put('Coral' if rng.random() < .3 else 'Boulder', X, -2.6, Z, rng.uniform(0, 6.28), rng.uniform(6, 15))) if h < -3 else None
    for s_, o, k, y in ((120, 44, 1., -.5), (230, -50, 1.2, .4), (360, 46, .9, .2), (596, -46, 1.1, .5), (830, 62, 1.3, .9), (1060, -58, 1.2, .7)): X, _, Z, hh = beside('Causeway', s_, o); put('Temple', X, -2.2, Z, hh + y, k, .05, .06) if H(X, Z) < -3 else None
    X, Y, Z, hh = beside('Causeway', LONG['Causeway'] - 16, 0); put('Beacon', X, Y - .05, Z, hh); ex, ez = END[0], END[2]
    for _ in range(46): a, q = rng.uniform(0, 6.28), rng.uniform(15, 44); X, Z = ex + q * math.cos(a), ez + 6 + q * math.sin(a); h, u, d, sl = ground(X, Z); put(rng.choice(['Cypress', 'Olive', 'BushPink', 'Cypress']), X, h - .2, Z, rng.uniform(0, 6.28), rng.uniform(.9, 1.7)) if h > 4 and d > 8.5 and sl < .9 else None
    for sg in (-1, 1): [put('Column', *(lambda b: (b[0], b[1] - .1, b[2], b[3]))(beside('Causeway', s_, sg * 6.9))) for s_ in (1438, 1452, 1466)]
    # nothing may stand in a road that it was not meant for
    def clear(r):
        if r[0] in ('Guardian', 'Bridge', 'Coral', 'GateOcean', 'GateUnderworld', 'Beacon', 'Colossus'): return True
        for k in KEYS:
            d, i = TREE[k].query((r[1], r[3]))
            if d < 5.0 + (.5 * r[7] if r[0] in ('Crystal', 'Boulder', 'BushPink', 'BushGreen') else 0) and abs(FINE[k][i, 1] - r[2]) < 6: return False
        return True
    rows = [r for r in rows if clear(r)] + harbour_scenery()
    with open(os.path.join(DATA, 'Scenery.txt'), 'w') as f: f.write(''.join('%s %.2f %.2f %.2f %.1f %.1f %.1f %.3f\n' % r for r in rows))
    from collections import Counter; print(len(rows), 'pieces of scenery', dict(Counter(r[0] for r in rows)))

for i_ in range(5): globals()[f'step_house{i_}'] = lambda k=i_: house(k)
STEPS = {k[5:]: v for k, v in list(globals().items()) if k.startswith('step_')}
if __name__ == '__main__':
    want = sys.argv[1:] or list(STEPS)
    for w in want: STEPS[w]()
    f = os.path.join(OUT, 'manifest.json'); part = f + '.' + '_'.join(want)[:60]; json.dump(manifest, open(part, 'w'))
    import fcntl
    with open(os.path.join(WORK, 'lock'), 'w') as l: fcntl.flock(l, fcntl.LOCK_EX); old = json.load(open(f)) if os.path.exists(f) else {}; old.update(json.load(open(part))); json.dump(old, open(f, 'w'), indent=1, sort_keys=True); os.remove(part); open(os.path.join(DATA, 'World.txt'), 'w').write(''.join(n + '\n' for n in sorted(old) if n.startswith(('SM_Land_', 'SM_Road_', 'SM_Sea', 'SM_Mountains', 'SM_Falls', 'SM_Sky')))); print(len(old), 'meshes in the manifest')
