"""Blender step: makes the whole world of the first stretch and writes it for Unreal.

    python3 Tools/build_world.py [step ...]      (pip install bpy scipy pillow)   steps: textures land sea roads props things figures scenery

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
C = course.build(); KEYS = ('Cliffs', 'Ocean', 'Underworld', 'Causeway'); FINE = {k: np.array([np.interp(np.arange(0, len(C[k]['pos']) - 1 + 1e-6, .1), np.arange(len(C[k]['pos'])), C[k]['pos'][:, j]) for j in range(3)]).T for k in KEYS}; TREE = {k: cKDTree(FINE[k][:, [0, 2]]) for k in KEYS}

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
END = C['Causeway']['pos'][-1]
ISLES = [(-78, 905, 26, 26), (128, 955, 40, 40), (-165, 1085, 62, 62), (100, 1170, 26, 22), (-66, 1325, 28, 30), (185, 1395, 72, 78), (-128, 1545, 50, 46), (110, 1640, 34, 30), (-150, 520, 34, 5), (-260, 260, 50, 34), (-210, 760, 44, 40), (-330, 1350, 90, 88), (330, 1750, 120, 120), (-250, 1900, 110, 96)]

def near(k, x, z): d, i = TREE[k].query(np.c_[x, z]); return d, FINE[k][i, 1], i * course.STEP * .1

OFF = lambda z: np.interp(z, [-300, -20, 30, 110, 150, 200, 240, 330, 372, 420], [40, 24, 13, 12, 22, 22, 12.5, 12, 24, 27])
def land(x, z):
    """Height, and how grassy, how deep in the underworld, and how sheltered each point is."""
    x, z = np.asarray(x, float), np.asarray(z, float); rx = np.interp(z, C['Cliffs']['pos'][:, 2], C['Cliffs']['pos'][:, 0]); coast = np.interp(z, [-400, 380, 430, 470, 540, 640, 742], [0, 0, 2, 10, 16, 17, 14]) + np.where(z < 400, rx - OFF(z), (rx - OFF(z)) * (1 - sm(380, 440, z)))
    dn = near('Cliffs', x, z)[0]; wob = (9 * fbm(x, z, 70, 3) + 3.2 * fbm(x, z, 17, 5)) * (.28 + .72 * sm(14, 60, dn)); inland = np.minimum(x - coast + wob, 738 + .3 * np.maximum(0, x - 30) - z + wob * .8)
    dC, yC, sC = near('Cliffs', x, z); dO, yO, sO = near('Ocean', x, z); dU, yU, sU = near('Underworld', x, z); dW, yW, sW = near('Causeway', x, z); right = np.maximum(0, x - rx)
    hills = (ridge(x, z, 150, 11) - .28) * 92 * sm(34, 190, right) * (1 - .6 * sm(700, 760, z)); far = ridge(x, z, 420, 21) * 150 * sm(170, 620, right)
    top = 30.6 + 2.6 * fbm(x, z, 46, 7) + np.maximum(0, hills) + far; top = top * (1 - .25 * sm(640, 742, z) * (1 - sm(60, 160, x)))
    edge = sm(-7, 7, inland + 1.5 * noise(x, z, 6, 9)); step = top * edge; step += 2.2 * np.sin(step * .9 + 2 * noise(x, z, 20, 4)) * edge * (1 - edge) * 3; h = np.where(inland > -7, step, 0) - 13 * (1 - sm(-34, -5, inland))
    under = sm(55, 10, dU) * sm(30, 110, sU) * sm(380, 340, sU)
    for ix, iz, r, ih in ISLES: d = np.hypot(x - ix, (z - iz)) + .28 * r * fbm(x, z, r * .9, 31) + 2 * noise(x, z, 9, 8); e = sm(r, r * .78, d); h = np.maximum(h, -13 + 13 * sm(r * 1.5, r, d) + (ih * (.62 + .38 * sm(r * .8, 0, d)) + 3 * noise(x, z, 14, 6)) * e)
    dE = np.hypot(x - END[0], z - END[2]) + 6 * fbm(x, z, 40, 12) + 1.6 * noise(x, z, 8, 2); h = np.maximum(h, -13 + 13 * sm(78, 50, dE) + (END[1] - .25) * sm(50, 41, dE) + 42 * np.maximum(0, ridge(x, z, 60, 15) - .1) * sm(8, 46, z - END[2] - 10) * sm(70, 40, dE))
    # cuttings for the four roads
    flat = lambda d, a, b: 1 - sm(a, b, d)
    w = flat(dC, 6, 19) * (z < 408); h = h * (1 - w) + (yC - .16) * w
    wall = np.maximum(top, yU + 24 * sm(20, 110, sU) * sm(385, 330, sU) + 5 * fbm(x, z, 22, 17) + 3); lip = 7.4 + (4.2 + 2.6 * fbm(x, z, 16, 19)) * sm(30, 90, sU); cw = sm(3, 22, sU); u = np.where(dU < lip, yU - .16, yU + (wall - yU) * sm(0, 1, (dU - lip) / (10 + 4 * noise(x, z, 11, 23)))); inC = (dU < 36) & (inland > -4); h = np.where(inC, h * (1 - cw * flat(dU, 24, 36)) + u * cw * flat(dU, 24, 36), h)
    k = flat(dO, 8, 15) * (sO > 4); h = np.where(k > 0, np.minimum(h, (yO - .4 - 3.4 * sm(14, 44, sO)) * k + h * (1 - k)), h); k = flat(dW, 9, 17) * (z < END[2] - 52); h = np.where(k > 0, np.minimum(h, (yW - .4 - 4.5 * sm(4, 30, sW)) * k + h * (1 - k)), h)
    k = flat(dW, 6, 16) * (z >= END[2] - 52); h = h * (1 - k) + np.minimum(h, yW - .16) * k
    return h, under, np.minimum(np.minimum(dC, dO), np.minimum(dU, dW)), inland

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
    free = ~given & ~np.isin(M, [i for i, x in enumerate(slots) if x in ('Sky', 'Far', 'Road', 'Leaf', 'Crystal') or (x == 'Rock' and 'Road' in slots)]) if not any(x in PAINTED for x in slots) else np.zeros(len(T), bool)
    if free.any():
        _, w = np.unique(np.round(P / .002).astype(np.int64), axis=0, return_inverse=True); t = w.ravel()[T[free]]; n = w.max() + 1; _, lab = connected_components(coo_matrix((np.ones(2 * len(t)), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), (n, n)), directed=False); k = lab[t[:, 0]]; m = k.max() + 1; f = T[free]
        area = np.linalg.norm(c[free], axis=1); mid = Q[f].mean(1); A = np.bincount(k, area, m) + 1e-12; cen = np.stack([np.bincount(k, area * mid[:, i], m) / A for i in range(3)], 1); vol = np.bincount(k, ((mid - cen[k]) * c[free]).sum(1), m); up = np.bincount(k, c[free][:, 2], m); flat = np.abs(vol) < 1e-3 * A ** 1.5; flip[free] = np.where(flat, up < 0, vol < 0)[k]
    T = T.copy(); T[flip] = T[flip][:, ::-1]; return T
PAINTED = ('Goddess', 'Colossus', 'Temple', 'Olive', 'Boulder', 'Coral', 'Dolphin')

def export(name, m, smooth=42, weld=True):
    P, T, U, K, M, N = m.done(); T = outwards(P, T, N, M, m.mats) if name != 'SM_Crystal' else T; slots = [x + '_Near' if x in ('Marble', 'Bronze', 'Gold', 'Glow', 'Glass', 'Leaf') and name.startswith(('SM_Low', 'SM_High', 'SM_Block', 'SM_Gate')) else x for x in m.mats]; scene(); me = bpy.data.meshes.new(name)
    if weld and np.isnan(N).all():                                   # join what touches, so light runs smoothly over it
        key = np.round(np.c_[P, U, K] / [2e-3] * 3 + [1e-4] * 5 + [1e-2] * 3).astype(np.int64) if False else np.round(np.c_[P / 1e-3, U / 1e-3, K / .01]).astype(np.int64); _, i, inv = np.unique(key, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); P, U, K, N, T = P[i], U[i], K[i], N[i], inv[T]
    ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2]); T, M = T[ok], M[ok]; np.savez(os.path.join(WORK, 'mesh_' + name + '.npz'), pos=P.astype(np.float32), tri=T.astype(np.int32), uv=U.astype(np.float32), col=K.astype(np.float32), mat=M.astype(np.int8), slots=slots)
    me.from_pydata(B(P).tolist(), [], T.tolist()); L = T.ravel(); me.uv_layers.new(name='UVMap').data.foreach_set('uv', U[L].astype(np.float32).ravel()); me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', np.c_[np.clip(K[L], 0, 1), np.ones(len(L))].astype(np.float32).ravel())
    for t in slots: me.materials.append(bpy.data.materials.new(t))
    me.polygons.foreach_set('material_index', M.astype(np.int32)); me.polygons.foreach_set('use_smooth', np.ones(len(T), bool)); me.update()
    if np.isnan(N).all(): me.set_sharp_from_angle(angle=math.radians(smooth))
    else: me.normals_split_custom_set_from_vertices([tuple(v) for v in B(np.where(np.isnan(N), [0, 1, 0], N))])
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
        h, u, d, i = land(x, z); s = np.where(d < 44, 2., np.where(d < 110, 4., np.where(d < 280, 9., 24.))); s = np.where((np.abs(i) < 11) & (d < 190), np.minimum(s, 2.9), s); isl = h > -12.4; return np.where(isl | (i > -40), np.where(isl & (i < -34) & (d < 420), np.minimum(s, 4.), s), 60.)
    q = scatter(want, (-460, 900, -260, 2040), (2., 2.9, 4., 9., 24., 60.), rng); h, u, d, inl = land(q[:, 0], q[:, 1]); T = Delaunay(q).simplices; P = np.c_[q[:, 0], h, q[:, 1]]; T = T[P[T, 1].max(1) > -5]
    a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]; n = np.cross(b - a, c - a); T[n[:, 1] < 0] = T[n[:, 1] < 0][:, ::-1]; n[n[:, 1] < 0] *= -1; N = np.zeros_like(P); [np.add.at(N, T[:, k], n) for k in range(3)]; N /= np.maximum(1e-9, np.linalg.norm(N, axis=1, keepdims=True)); ny = N[:, 1]
    steep = sm(.86, .5, ny) * sm(8.2, 12, d); bump = 1.9 * fbm(P[:, 0] + P[:, 1] * 1.7, P[:, 2] - P[:, 1] * 1.3, 11, 41) + .9 * noise(P[:, 0] - P[:, 1] * 2.2, P[:, 2] + P[:, 1] * 2., 3.6, 43); P += N * (bump * steep)[:, None]
    dirt = sm(.25, .5, fbm(P[:, 0], P[:, 2], 13, 51)) * .55 + sm(7.6, 5.2, d + 1.3 * noise(P[:, 0], P[:, 2], 3, 52)) * .75; grass = sm(.74, .88, ny) * (1 - np.clip(dirt, 0, 1)) * sm(1.2, 3.5, P[:, 1]) * (1 - sm(.1, .5, u)); shade = np.clip(.62 + .38 * sm(0, 22, P[:, 1]) - .30 * u + .10 * noise(P[:, 0], P[:, 2], 26, 53), 0, 1)
    K = np.c_[grass, u, shade]; z = P[T, 2].mean(1); dd = d[T].min(1); tag = np.where(dd > 150, 90 + (z // 600).astype(int), np.clip((z + 260) // 140, 0, 30).astype(int))
    for t in np.unique(tag): u_, i = np.unique(T[tag == t], return_inverse=True); m = Mesh(); m.add(P[u_], i.reshape(-1, 3), 'Land', K[u_], np.c_[P[u_, 0], P[u_, 2]] / 7, N[u_]); export(f'SM_Land_{t:02d}', m, 70)
    # mountains on the horizon
    m = Mesh(); a = np.linspace(-math.pi, math.pi, 260)
    for r, h0, sd in ((2600, 330, 61), (3600, 620, 62)): y = np.maximum(.06, .15 + ridge(a * 900, a * 0 + r, 420, sd) * .9) * h0 * (.55 + .45 * sm(-.2, .7, np.sin(a + .4) + .3 * np.cos(a * 3))); G = np.array([[(r * k * math.sin(t) + 30, v * yy - 20, r * k * math.cos(t) + 850) for t, yy in zip(a, y)] for v, k in ((1, 1.05), (.62, 1.01), (.3, .97), (0, .92))]); G[1:3, :, 1] *= 1 + .22 * np.array([noise(a * 700, a * 0 + q, 60, sd + 5) for q in (1, 2)]); m.grid(G, 'Far', (.5, 0, 1 if r > 3000 else .6), flip=True)
    export('SM_Mountains', m, 60)

def step_sea():
    rng = np.random.default_rng(9); piers = np.array([p[[0, 2]] for k in ('Ocean', 'Causeway') for p in C[k]['pos'][::7]]); pt = cKDTree(piers)
    def want(x, z): h, u, d, i = land(x, z); return np.where((h > -11) & (d < 260), 4.5, np.where(d < 70, 7., np.where(h > -12, 12., 45.)))
    q = np.concatenate([scatter(want, (-520, 760, -300, 2100), (4.5, 7., 12., 45.), rng), np.array([(30 + r * math.cos(a), 900 + r * math.sin(a)) for r in (1500, 1900, 2600, 3600, 5200, 8000) for a in np.arange(0, 6.28, .1)])]); h = land(q[:, 0], q[:, 1])[0]; T = Delaunay(q).simplices; keep = h[T].min(1) < 2.5; T = T[keep]
    a, b, c = q[T[:, 0]], q[T[:, 1]], q[T[:, 2]]; f = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]) > 0; T[f] = T[f][:, ::-1]; dp = pt.query(q)[0]; foam = np.maximum(sm(-4.5, -.4, h), .55 * sm(6.5, 3.5, dp)); m = Mesh(); m.add(np.c_[q[:, 0], np.zeros(len(q)), q[:, 1]], T, 'Sea', np.c_[foam, np.maximum(sm(-13, -3, h), .5 * sm(22, 6, dp)), np.ones(len(q))], q / 9, (0, 1, 0)); export('SM_Sea', m)

TINT = {'Cliffs': (1, 1, 1), 'Ocean': (.86, 1, 1), 'Underworld': (.50, .44, .66), 'Causeway': (.84, .88, .96)}
def step_roads():
    for name in KEYS:
        c = C[name]; L = (len(c['pos']) - 1) * course.STEP; s = np.arange(0, L + .01, 1.); P = np.array([np.interp(s, np.arange(len(c['pos'])) * course.STEP, c['pos'][:, k]) for k in range(3)]).T; h = np.interp(s, np.arange(len(c['pos'])) * course.STEP, c['heading']); R = np.c_[np.cos(h), 0 * h, -np.sin(h)]; t = np.array(TINT[name]); rng = np.random.default_rng(5); m = Mesh()
        prof = np.array([(-4.45, .02), (-3, .03), (-1.1, .05), (1.1, .05), (3, .03), (4.45, .02)]); G = P[:, None] + R[:, None] * prof[None, :, :1] + np.array([0, 1, 0]) * prof[None, :, 1:]; shade = .93 + .07 * noise(s[:, None] + 0 * prof[:, 0], prof[:, 0][None] * 3 + 0 * s[:, None], 9, 3); fade = (sm(8, 60, s) * (1 - sm(L - 75, L - 8, s)))[:, None, None] if name in ('Ocean', 'Underworld') else 1.; both = {'Ocean': 'Underworld', 'Underworld': 'Ocean'}.get(name)
        if name == 'Ocean': d_, y_, a_ = near(both, G[..., 0].ravel(), G[..., 2].ravel()); hi = (d_ < 4.6) & (a_ < 120) & (G[..., 1].ravel() > y_ + .04); G[..., 1] = np.where(hi, (G[..., 1].ravel() + y_) / 2 + .01, G[..., 1].ravel()).reshape(G.shape[:2])
        cut = s[(s > L / 2) & (near(both, P[:, 0], P[:, 2])[0] < 10.)][0] if both else 1e9        # from here the two roads grow together; this piece is only shown to who came this way
        G[..., 1] -= (.02 * (1 - fade[..., 0]) if name == 'Underworld' else 0); m.grid(G, 'Road', shade[..., None] * (1 - fade + t * fade + (np.array(TINT['Causeway']) - 1) * (sm(L - 75, L - 8, s)[:, None, None] if both else 0)), np.stack([np.broadcast_to(prof[:, 0] / 6.6, G.shape[:2]), np.broadcast_to(s[:, None] / 6.6, G.shape[:2])], -1))
        for sg in (-1, 1):                                          # kerb stones, each a little different, a few missing on the land roads
            a = 0.
            while a < L - 1.5:
                n = rng.uniform(1.3, 2.3); b = min(L, a + n); mid = (a + b) / 2
                kp = np.array([np.interp(mid, s, P[:, 0]) + math.cos(np.interp(mid, s, h)) * sg * 4.68, np.interp(mid, s, P[:, 2]) - math.sin(np.interp(mid, s, h)) * sg * 4.68]); other = min(TREE[q].query(kp)[0] for q in KEYS if q != name)
                if other > 5.0 and (name in ('Ocean', 'Causeway') or rng.random() > .18):
                    q = np.array([np.interp(mid, s, P[:, k]) for k in range(3)]); hh = np.interp(mid, s, h); st = Mesh().box((-.34, -.5, -n / 2 + .03), (.34, .24 + rng.uniform(-.06, .08), n / 2 - .03), 'Marble', np.array([.93, .89, .80]) * (t + (np.array(TINT['Causeway']) - t) * (sm(L - 75, L - 8, mid) if both else 0)) * rng.uniform(.86, 1.05), .07); m.put(st, q + np.array([math.cos(hh), 0, -math.sin(hh)]) * sg * (4.68 + rng.uniform(-.04, .07)), hh + rng.uniform(-.03, .03), roll=rng.uniform(-.04, .04), pitch=-math.asin(np.clip(np.interp(mid, np.arange(len(c['slope'])) * course.STEP, c['slope']), -.6, .6)))
                a = b
        if name in ('Ocean', 'Causeway'):                            # a stone viaduct with round arches, down into the sea
            span, pier, col = 14., 3.2, np.array([.92, .90, .84]) * t; a0 = 42. if name == 'Ocean' else 6.; end = L if name == 'Ocean' else L - 40
            for k in range(int((end - a0) / span)):
                q = a0 + k * span + np.r_[0, np.linspace(pier, span, 11)]; c_ = a0 + k * span + (pier + span) / 2; rad = (span - pier) / 2; drop = np.where(q <= a0 + k * span + pier + 1e-6, 30, 1.25 + rad - np.sqrt(np.maximum(0, rad * rad - (q - c_) ** 2))); drop[-1] = drop[1] = 1.25 + rad; p = np.array([np.interp(q, s, P[:, i]) for i in range(3)]).T; hh = np.interp(q, s, h); r = np.c_[np.cos(hh), 0 * hh, -np.sin(hh)]; up = np.array([0, 1, 0]); seg = slice(1, None)
                for sg in (-1, 1):
                    o = p + r * sg * 4.55; top, low = o - up * .3, o - up * drop[:, None]; m.grid(np.stack([top[seg], low[seg]]), 'Rock', col, away=p.mean(0) - up)
                    pr = np.array([top[0], top[1], top[1] * [1, 0, 1] + [0, -9, 0], top[0] * [1, 0, 1] + [0, -9, 0]]); pr[2:] += r[:2][::-1] * sg * .5; m.add(pr, [(0, 1, 2), (0, 2, 3)], 'Rock', col * .95, away=p[:2].mean(0) * [1, 0, 1])
                lo = p - up * drop[:, None]; m.grid(np.stack([lo[seg] - r[seg] * 4.55, lo[seg] + r[seg] * 4.55]), 'Rock', col * .55, away=p.mean(0) + up * 20)
                for i, f in ((0, 1), (1, 0)): e = p[i] - up * (.3 if i == 0 else drop[1]); w = np.array([e - r[i] * 4.55, e + r[i] * 4.55, (e + r[i] * 5.05) * [1, 0, 1] + [0, -9, 0], (e - r[i] * 5.05) * [1, 0, 1] + [0, -9, 0]]); m.add(w, [(0, 1, 2), (0, 2, 3)], 'Rock', col * .7, away=p[:2].mean(0) * [1, 0, 1])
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
    m = Mesh(); m.box((-r * 1.5, 0, -r * 1.5), (r * 1.5, .28, r * 1.5), 'Marble', MARBLE, .05); m.lathe([(r * 1.42, .28), (r * 1.48, .38), (r * 1.3, .52), (r * 1.18, .60)], 'Marble', MARBLE, 24); n = 48; y = np.linspace(.6, h - .7, 8); prof = [(r * (1.08 - .18 * t), yy) for t, yy in zip(np.linspace(0, 1, 8), y)]; a = np.linspace(0, 2 * np.pi, n + 1); cut = (.5 + .5 * np.sin(a * 2 + 1) * .7 + .3 * np.sin(a * 5)) * broken
    G = np.array([[(rr * (1 - .075 * (i % 4 < 2)) * math.sin(t), yy - (cut[i] if k == 7 else 0), rr * (1 - .075 * (i % 4 < 2)) * math.cos(t)) for i, t in enumerate(a)] for k, (rr, yy) in enumerate(prof)]); m.grid(G, 'Marble', MARBLE, flip=True)
    if broken: m.add(np.vstack([G[-1], [[0, y[-1] - broken * .6, 0]]]), [(i, i + 1, n + 1) for i in range(n)], 'Marble', MARBLE * .92); return m
    t = h - .7; m.lathe([(r * .92, t), (r * 1.05, t + .06), (r * .95, t + .12), (r * 1.3, t + .34), (r * 1.36, t + .42)], 'Marble', MARBLE, 24); m.box((-r * 1.42, t + .42, -r * 1.42), (r * 1.42, h, r * 1.42), 'Marble', MARBLE, .05); return m

def leaves(m, P, N, size, cols, rng, droop=.3):
    for p, n, c in zip(P, N, cols):
        n = n / np.linalg.norm(n); u = np.cross(n, rng.normal(size=3)); u /= np.linalg.norm(u); v = np.cross(n, u); w = n * (1 - droop) + v * .6; s = size * rng.uniform(.7, 1.3); q = np.array([p - u * s * .32, p + u * s * .32, p + w * s + u * s * .05, p + w * s * .55 - u * s * .44 + n * s * .1]); m.add(q, [(0, 1, 2), (0, 2, 3)], 'Leaf', np.array([c * .8, c * .8, c * 1.12, c]), [(0, 0), (0, 0), (0, .35), (0, .2)], n)

def step_props():
    from PIL import Image
    for name, src, tris, size in (('Goddess', 'goddess', 24000, 16.), ('Colossus', 'colossus', 26000, 92.), ('Temple', 'temple', 15000, 30.), ('Olive', 'olive', 5200, 6.2), ('Boulder', 'rock', 3200, 1.), ('Coral', 'arch', 11000, 1.), ('Crystal', 'crystal', 3000, 1.), ('Dolphin', 'dolphin', 3600, 2.6)):
        scene(); bpy.ops.import_scene.gltf(filepath=os.path.join(RAW, src + '.glb')); o = next(o for o in bpy.data.objects if o.type == 'MESH'); o.data.transform(o.matrix_world); o.matrix_world.identity(); o.parent = None; bpy.context.view_layer.objects.active = o
        if len(o.data.polygons) > tris: k = o.modifiers.new('d', 'DECIMATE'); k.ratio = tris / len(o.data.polygons); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data = me
        me = o.data; n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); g = np.c_[-co[:, 1], co[:, 2], co[:, 0]]; mid = (g.min(0) + g.max(0)) / 2; g -= [mid[0], g[:, 1].min() if name != 'Dolphin' else mid[1], mid[2]]; g *= size; me.calc_loop_triangles(); T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('vertices', T); LT = np.zeros(len(T), int); me.loop_triangles.foreach_get('loops', LT); uv = np.zeros(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', uv)
        for i in bpy.data.images:
            k = {'Color': 'Color', 'NormalGL': 'Normal', 'ORM': 'ORM'}.get(i.name.split('_')[0])
            if k: i.file_format = 'JPEG'; i.filepath_raw = os.path.join(OUT, f'T_{name}_{k}.jpg'); i.save(quality=90)
        m = Mesh(); m.add(g[T], np.arange(len(T)).reshape(-1, 3), name, uv=uv.reshape(-1, 2)[LT]); export('SM_' + name, m, 180)
    rng = np.random.default_rng(12); export('SM_Column', column()); export('SM_ColumnBroken', column(4.4, .55, 1.1))
    # grass and flowers: normals point up so a meadow is lit as one soft surface
    def blades(m, n, r, h, root, tip):
        for _ in range(n): a, q = rng.uniform(0, 6.28), r * math.sqrt(rng.random()); b = rng.uniform(0, 6.28); H = h * rng.uniform(.6, 1.25); d = np.array([math.cos(b), 0, math.sin(b)]); w = np.array([-d[2], 0, d[0]]) * .022 * (1 + H); o = np.array([math.cos(a) * q, -.04, math.sin(a) * q]); l = rng.uniform(.12, .5) * H; c = root + (tip - root) * rng.uniform(0, 1); P = [o - w, o + w, o + d * l * .35 + [0, H * .6, 0] + w * .75, o + d * l * .35 + [0, H * .6, 0] - w * .75, o + d * l + [0, H, 0]]; m.add(P, [(0, 1, 2), (0, 2, 3), (3, 2, 4)], 'Leaf', [root * .62, root * .62, c, c, tip * 1.05], [(0, 0), (0, 0), (0, .5), (0, .5), (0, 1)], (0, 1, 0))
    G0, G1 = np.array([.20, .36, .09]), np.array([.62, .74, .24]); m = Mesh(); blades(m, 46, .62, .42, G0, G1); export('SM_GrassA', m); m = Mesh(); blades(m, 34, .45, .74, G0 * [1.2, 1, .9], np.array([.80, .76, .36])); export('SM_GrassB', m)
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
    m = Mesh(); a = np.linspace(-.25, math.pi + .25, 30); b = np.linspace(0, 2 * np.pi, 17); G = np.array([[((11.5 + r_ * math.cos(q)) * math.cos(t), (12.5 + r_ * math.cos(q)) * math.sin(t) - 1.5, r_ * math.sin(q) * 1.15) for q in b] for t in a for r_ in [2.1 + .9 * abs(math.cos(t)) + .5 * math.sin(t * 7)]]); d = fbm(G[..., 0] * 1.3 + G[..., 2] * .8, G[..., 1] * 1.3 - G[..., 2], 3.6, 71); d[:, -1] = d[:, 0]; c_ = np.array([[(11.5 * math.cos(t), 12.5 * math.sin(t) - 1.5, 0)] for t in a]); v = G - c_; G = c_ + v * (1 + .42 * d[..., None]); m.grid(G, 'Rock', (.52, .46, .66)); export('SM_Bridge', m, 50)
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
    export('SM_Beacon', m)

def step_things():
    """What is on the road: things in the way, things to pick up, and the fire bowls beside it."""
    rng = np.random.default_rng(21); W = 4.2
    drum = lambda L, r, col: Mesh().lathe([(r * .55, -L / 2), (r * .98, -L / 2), (r, -L / 2 + .07), (r, L / 2 - .07), (r * .98, L / 2), (r * .55, L / 2)], 'Marble', col, 40, flutes=20, depth=.09, axis='x')
    def rubble(m, n, x0, x1, r, mat='Marble', col=MARBLE):
        for _ in range(n): s = rng.uniform(*r); c = Mesh().box((-s, -s * .7, -s * .8), (s, s * .7, s * .8), mat, col * rng.uniform(.8, 1.05), s * .3); m.put(c, (rng.uniform(x0, x1), s * .5, rng.uniform(-.7, .7)), rng.uniform(0, 6), pitch=rng.uniform(-.4, .4), roll=rng.uniform(-.4, .4))
    z = np.load(os.path.join(WORK, 'mesh_SM_Crystal.npz')); gem = Mesh().add(z['pos'], z['tri'], 'Crystal', uv=z['uv'])
    crystal = lambda m, at, h, lean, tw: m.put(gem, (at[0], at[1] - h * .06, at[2]), tw, h, roll=lean)
    for skin, col in (('Cliffs', MARBLE), ('Ocean', np.array([.66, .84, .84])), ('Underworld', np.array([.46, .42, .60]))):
        paint, trim = {'Cliffs': (np.array([.74, .22, .13]), np.array([.13, .30, .52])), 'Ocean': (np.array([.07, .40, .52]), np.array([.98, .46, .32])), 'Underworld': (np.array([.30, .20, .46]), np.array([.72, .40, .96]))}[skin]
        # jump it: a fallen painted column right across the road
        m = Mesh(); x = -W
        for j, L in enumerate((2.9, 2.7, 2.8)):
            for e, c in ((-L / 2 + .22, 'Gold'), (L / 2 - .22, 'Gold')): m.put(Mesh().lathe([(.40, -.07), (.455, -.05), (.455, .05), (.40, .07)], c, GOLD, 32, axis='x'), (x + L / 2 + e, .41, 0))
            m.put(drum(L - .05, .42 + rng.uniform(-.02, .02), (paint if j != 1 else trim) * rng.uniform(.94, 1.04)), (x + L / 2, .41, rng.uniform(-.06, .06)), rng.uniform(-.03, .03), pitch=rng.uniform(0, 3)); x += L
        rubble(m, 9, -W, W, (.07, .17), col=col)
        if skin == 'Ocean': [m.put(Mesh().lathe([(.05, 0), (.07, .25), (.13, .42), (.10, .5)], 'Glow', np.array(c), 8), (rng.uniform(-W, W), .68, rng.uniform(-.25, .25)), 0, rng.uniform(.5, 1.), roll=rng.uniform(-.6, .6)) for c in ((1, .35, .30), (1, .55, .25), (.95, .3, .6)) * 3]
        if skin == 'Underworld': [crystal(m, (rng.uniform(-W, W), .3, rng.uniform(-.4, .4)), rng.uniform(.5, .8), rng.uniform(-.4, .4), rng.uniform(0, 6)) for _ in range(7)]
        export(f'SM_Low_{skin}', m)
        # slide under it: a ruined gate whose beam is at head height
        m = Mesh(); [m.put(column(2.16, .34), (s * (W + .15), 0, 0), .0, tint=col / MARBLE) for s in (-1, 1)]; m.box((-W - .7, 1.52, -.38), (-.06, 2.18, .38), 'Marble', paint * .96, .06); m.box((.02, 1.50, -.36), (W + .7, 2.17, .40), 'Marble', paint, .06); m.box((-W - .85, 2.19, -.52), (W + .85, 2.38, .52), 'Marble', col * 1.03, .06)
        for i in range(13): x = -W + .2 + i * (2 * W - .4) / 12; m.box((x - .11, 1.62, -.44), (x + .11, 2.14, -.36), 'Gold' if i % 2 == 0 else 'Marble', GOLD if i % 2 == 0 else trim, .02)
        if skin != 'Cliffs': c = {'Ocean': (.2, .95, .9), 'Underworld': (.66, .36, 1.)}[skin]; [(m.box((x - .025, 1.5 - d, -.03), (x + .025, 1.55, .03), 'Bronze', BRONZE * .7, 0), m.put(Mesh().lathe([(.02, -.14), (.11, 0), (.02, .14)], 'Glow', c, 6), (x, 1.44 - d, -.3))) for x, d in ((-3.2, .05), (-1.6, .0), (0, .07), (1.6, .0), (3.2, .05))]
        else: [leaves(m, np.array([(x + rng.uniform(-.25, .25), 2.34 - abs(rng.normal()) * .30, -.42 + rng.uniform(-.06, .03)) for _ in range(34)]), np.tile([0, .3, -1.], (34, 1)), .16, [np.array([.22, .46, .14]) * rng.uniform(.7, 1.3) for _ in range(34)], rng) for x in (-3.4, -1.2, 2.6)]
        export(f'SM_High_{skin}', m)
        # go round it: what is left of a column and a broken statue block, one lane wide
        m = Mesh()
        if skin == 'Underworld': [crystal(m, (x, 0, zz), h, l, rng.uniform(0, 6)) for x, zz, h, l in ((0, .05, 2.3, .03), (-.52, -.12, 1.35, .22), (.55, -.1, 1.45, -.2))]; rubble(m, 8, -.95, .95, (.14, .28), col=col)
        else:
            m.box((-.92, 0, -.62), (.92, .78, .62), 'Marble', paint, .08); m.box((-.97, .10, -.67), (.97, .18, .67), 'Gold', GOLD, .02); m.box((-.97, .66, -.67), (.97, .74, .67), 'Gold', GOLD, .02); m.box((-.80, .8, -.5), (.80, .98, .5), 'Marble', col * 1.04, .05)
            m.put(drum(1.05, .50, col), (-.22, 1.50, 0), 0, roll=1.5708); m.put(drum(.9, .34, trim), (.62, .34, -.84), .5); rubble(m, 8, -1., 1., (.10, .24), col=col)
            face = Mesh().lathe([(.02, .10), (.12, .09), (.14, .04), (.30, .03), (.31, .06), (.36, .05), (.38, 0)], 'Gold', GOLD, 28); [face.put(Mesh().box((-.018, 0, .14), (.018, .07, .29), 'Gold', GOLD, 0), (0, 0, 0), t) for t in np.arange(0, 6.28, .5236)]; m.put(face, (0, .42, -.62), 0, pitch=-1.5708)          # a bronze shield leaning on it
        export(f'SM_Block_{skin}', m)
    for i in range(3): s = (.34, .24, .17)[i]; m = Mesh().box((-s, -s * .8, -s * .9), (s, s * .7, s), 'Marble', MARBLE, s * .35); export(f'SM_Chunk{i}', m, 20)
    m = Mesh(); m.lathe([(.44, 0), (.44, .12), (.32, .2), (.2, .3), (.16, .95), (.24, 1.05)], 'Marble', MARBLE, 20); m.lathe([(.12, 1.02), (.3, 1.1), (.52, 1.34), (.58, 1.46), (.6, 1.52), (.54, 1.52), (.42, 1.38), (.01, 1.3)], 'Bronze', BRONZE, 28); m.lathe([(.56, 1.44), (.64, 1.47), (.65, 1.53), (.57, 1.55), (.53, 1.52)], 'Gold', GOLD, 28); m.lathe([(.36, 1.14), (.42, 1.16), (.47, 1.23), (.44, 1.24)], 'Gold', GOLD, 28); export('SM_Brazier', m)
    m = Mesh(); m.lathe([(.001, -.26), (.026, -.25), (.024, .1), (.03, .22)], 'Wood', (.34, .20, .11), 12); [m.lathe([(.031, y), (.036, y + .012), (.031, y + .025)], 'Gold', GOLD, 14) for y in (-.18, .05)]; m.lathe([(.03, .20), (.05, .235), (.046, .26), (.085, .35), (.098, .41), (.082, .415), (.05, .36), (.001, .34)], 'Gold', GOLD, 18); m.lathe([(.090, .345), (.103, .352), (.103, .366), (.092, .374)], 'Gold', GOLD * .8, 24); m.lathe([(.055, .245), (.064, .255), (.055, .268)], 'Gold', GOLD * .8, 20)
    for y in np.linspace(-.15, .02, 7): m.lathe([(.027, y - .010), (.0325, y), (.027, y + .010)], 'Wood', np.array([.50, .24, .12]) * (1 if int(round(y * 1000)) % 2 else .8), 12)                       # leather wound round the grip
    for t in np.arange(0, 6.28, .7854):                              # laurel leaves round the cup, curling out at the tip
        v = np.linspace(0, 1, 7); w = .030 * np.sin(np.pi * np.clip(v * .92 + .06, 0, 1)) ** .8; rr = .052 + .052 * v + .035 * v ** 3; yy = .25 + .19 * v - .02 * v ** 4; L = np.array([[((r_ + .004 - abs(q) * .006) * math.sin(t) + q * w_ * math.cos(t), y_, (r_ + .004 - abs(q) * .006) * math.cos(t) - q * w_ * math.sin(t)) for q in (-1, 0, 1)] for r_, y_, w_ in zip(rr, yy, w)])
        m.grid(L, 'Gold', GOLD, flip=False); m.grid(L - [0, .002, 0], 'Gold', GOLD * .6, flip=True)
    export('SM_Torch', m)
    p = np.array([(.10, .95), (-.42, -.02), (-.04, .02), (-.30, -.95), (.44, .16), (.06, .12), (.42, .95)]) * .8; t = [(0, 1, 2), (0, 2, 5), (0, 5, 6), (2, 3, 4), (2, 4, 5)]; m = Mesh(); q = np.vstack([np.c_[p, np.full(7, -.09)], np.c_[p, np.full(7, .09)]]); m.add(q, t + [(c + 7, b + 7, a + 7) for a, b, c in t], 'Glow', (.45, .90, 1.)); [m.add(np.array([q[i], q[(i + 1) % 7], q[(i + 1) % 7 + 7], q[i + 7]]), [(0, 1, 2), (0, 2, 3), (2, 1, 0), (3, 2, 0)], 'Gold', GOLD) for i in range(7)]; export('SM_Bolt', m, 20)
    m = Mesh(); m.lathe([(.16, -.5), (.2, -.46), (.07, -.36), (.16, -.2), (.34, .12), (.36, .26), (.26, .42), (.12, .5), (.12, .62), (.2, .68), (.17, .7)], 'Gold', GOLD, 26); m.lathe([(.345, .10), (.372, .16), (.372, .22), (.36, .28)], 'Glow', (.1, .9, .8), 26)
    for s in (-1, 1): a = np.linspace(-.3, 2.5, 12); b = np.linspace(0, 6.283, 7); m.grid(np.array([[(s * (.16 + (.2 + .03 * math.cos(k)) * math.sin(t)), .42 + (.2 + .03 * math.cos(k)) * math.cos(t), .03 * math.sin(k)) for k in b] for t in a]), 'Gold', GOLD, flip=s > 0)
    export('SM_Relic', m)
    # gateways that show which road is which
    for name, col, mat in (('GateOcean', np.array([.74, .93, .92]), 'Glow'), ('GateUnderworld', np.array([.42, .36, .58]), 'Glass')):
        m = Mesh(); g = (.1, .95, .88) if mat == 'Glow' else (.62, .30, 1.)
        for s in (-1, 1): m.put(column(10, .95), (s * 6.6, 0, 0), tint=col / MARBLE); m.lathe([(.9, 10), (1.2, 10.6), (.02, 12.4)], mat, g, 8, (s * 6.6, 0, 0))
        m.box((-8, 10, -1), (8, 11.2, 1), 'Marble', col, .1); m.box((-8.4, 11.2, -1.25), (8.4, 11.7, 1.25), 'Marble', col * 1.05, .1); [m.box((x - .35, 10.25, -1.1), (x + .35, 10.95, -1.), mat, g, .03) for x in np.linspace(-5.4, 5.4, 9)]
        export('SM_' + name, m)
    # the sky: half a globe; each painting covers half of it and is mirrored round the back
    m = Mesh(); a = np.linspace(-math.pi, math.pi, 97); e = np.radians(np.r_[-14, -3, np.linspace(0, 90, 26)]); R = 9000.; G = np.array([[(R * math.cos(q) * math.sin(t), R * math.sin(q), R * math.cos(q) * math.cos(t)) for t in a] for q in e]); u = np.array([[((t / math.pi + .5) if abs(t) <= math.pi / 2 + 1e-6 else (1.5 - t / math.pi if t > 0 else -t / math.pi - .5)) for t in a] for q in e]); v = np.array([[float(np.clip(math.degrees(q) / 78, .004, .996)) for t in a] for q in e]); m.grid(G, 'Sky', (1, 1, 1), np.stack([u, v], -1)); export('SM_Sky', m, 180)

def step_figures():
    for name in ('Hero', 'Hydra', 'Griffin'):
        H = dict(np.load(os.path.join(WORK, name + '.npz'))); scene(cm=True); v = B(H['pos'].astype(float)) * 100; J = B(H['joints'].astype(float)) * 100; names = [str(x) for x in H['names']]; parent = [int(p) for p in H['parent']]
        me = bpy.data.meshes.new('SK_' + name); me.from_pydata(v.tolist(), [], H['tri'].tolist()); me.uv_layers.new(name='UVMap').data.foreach_set('uv', H['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.materials.append(bpy.data.materials.new(name)); me.update()
        ob = bpy.data.objects.new('SK_' + name, me); bpy.context.scene.collection.objects.link(ob); ad = bpy.data.armatures.new('Rig'); ao = bpy.data.objects.new('Rig', ad); bpy.context.scene.collection.objects.link(ao); bpy.context.view_layer.objects.active = ao; ao.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
        for i, n in enumerate(names): b = ad.edit_bones.new(n); b.head = J[i]; b.tail = J[i] + (0, 0, 8); b.parent = ad.edit_bones[names[parent[i]]] if parent[i] >= 0 else None
        bpy.ops.object.mode_set(mode='OBJECT'); groups = [ob.vertex_groups.new(name=n) for n in names]
        for k in range(4):
            for i, (g, w) in enumerate(zip(H['bone'][:, k], H['weight'][:, k])):
                if w > .004: groups[g].add([i], float(w), 'ADD')
        ob.parent = ao; ob.modifiers.new('Rig', 'ARMATURE').object = ao; fbx('SK_' + name, [ao, ob], {'MESH', 'ARMATURE'}); note('SK_' + name, H['pos'].astype(float), len(H['tri']), [name], joints=names)

def step_textures():
    from PIL import Image
    src = os.environ.get('LASTTORCH_PAINT')                          # folder with the full-size paintings; the JPEGs made from them are kept with the project
    if src:
        for n, t in (('grass', 'Grass'), ('road', 'Road'), ('cliff', 'Cliff')): Image.open(os.path.join(src, n + '.png')).convert('RGB').save(os.path.join(OUT, f'T_{t}.jpg'), quality=90)
        for n, t in (('sky1', 'SkyGold'), ('sky2', 'SkyStorm')): Image.open(os.path.join(src, n + '.png')).convert('RGB').resize((4096, 2048), Image.LANCZOS).save(os.path.join(OUT, f'T_{t}.jpg'), quality=92)
    # bumps worked out from the paintings: dark joints are low
    for t, k in (('Road', 3.2), ('Cliff', 4.2), ('Grass', 1.2)):
        g = np.asarray(Image.open(os.path.join(OUT, f'T_{t}.jpg')).convert('L').resize((1024, 1024), Image.LANCZOS), float) / 255; blur = lambda a, n: sum(np.roll(a, (i, j), (0, 1)) for i in range(-n, n + 1) for j in range(-n, n + 1)) / (2 * n + 1) ** 2; g = .5 * blur(g, 1) + .5 * blur(g, 4); dx, dy = (np.roll(g, -1, 1) - np.roll(g, 1, 1)) * k * 4, (np.roll(g, -1, 0) - np.roll(g, 1, 0)) * k * 4; n = np.dstack([-dx, -dy, np.ones_like(g)]); n /= np.linalg.norm(n, axis=2, keepdims=True); Image.fromarray(((n * .5 + .5) * 255).astype(np.uint8)).save(os.path.join(OUT, f'T_{t}_Normal.jpg'), quality=92)
    # the sea's ripples and foam, made of waves that fit the tile exactly
    N = 1024; rng = np.random.default_rng(3); y, x = np.mgrid[0:N, 0:N] / N * 2 * np.pi; h = np.zeros((N, N))
    for _ in range(90): a = rng.normal(.6, .75); f = 2 ** rng.uniform(1.2, 5.2); i, j = round(f * math.cos(a)), round(f * math.sin(a)); h += np.sin(i * x + j * y + rng.uniform(0, 6.3)) / max(1, math.hypot(i, j)) ** .95
    h /= h.std(); dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 5, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 5; n = np.dstack([-dx, -dy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True); Image.fromarray(((n * .5 + .5) * 255).astype(np.uint8)).save(os.path.join(OUT, 'T_Sea_Normal.jpg'), quality=93)
    p = rng.random((170, 2)); P = np.concatenate([p + [i, j] for i in (-1, 0, 1) for j in (-1, 0, 1)]); q = np.c_[(x / 2 / np.pi).ravel() + .012 * np.sin(3 * y + 2 * np.sin(x)).ravel(), (y / 2 / np.pi).ravel() + .012 * np.sin(4 * x + np.sin(2 * y)).ravel()]; d = cKDTree(P).query(q, k=2)[0]; lace = 1 - np.clip((d[:, 1] - d[:, 0]) / .024, 0, 1); cloud = (.5 + .5 * np.sin(2 * x + 1.5 * np.sin(3 * y)) * np.sin(3 * y + np.sin(2 * x))).ravel(); Image.fromarray((np.clip(np.dstack([(lace ** 1.3).reshape(N, N), cloud.reshape(N, N), np.clip(h * .2 + .5, 0, 1)]), 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, 'T_Sea_Foam.jpg'), quality=92)
    v, w = np.mgrid[0:64, 0:128]; e = 90 - (v + .5) / 64 * 180; k = lambda a, b: np.clip((e - a) / (b - a), 0, 1)[..., None]; C_ = np.array([.62, .52, .44]) * (1 - k(-25, 2)) + k(-25, 2) * (np.array([1.15, .98, .84]) * (1 - k(5, 60)) + np.array([.78, .88, 1.12]) * k(5, 60)); m_ = C_.max(2); ex = np.ceil(np.log2(m_)).astype(int); rgbe = np.dstack([np.clip(C_ / 2. ** ex[..., None] * 256, 0, 255), ex + 128]).astype(np.uint8)
    with open(os.path.join(OUT, 'T_Ambient.hdr'), 'wb') as f: f.write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 64 +X 128\n' + rgbe.tobytes())
    print('textures done')

def step_scenery():
    rng = np.random.default_rng(33); rows = []; H = lambda x, z: float(land([x], [z])[0][0])
    def put(kind, x, y, z, yaw=0., s=1., pitch=0., roll=0.): rows.append((kind, x, y, z, math.degrees(yaw), math.degrees(pitch), math.degrees(roll), s))
    def beside(road, s, off): c = C[road]; i = min(len(c['pos']) - 1, int(round(s / course.STEP))); p, h = c['pos'][i], c['heading'][i]; return p[0] + math.cos(h) * off, p[1], p[2] - math.sin(h) * off, h
    def ground(x, z): h, u, d, i = (a[0] for a in land([x], [z])); g = [land([x + a], [z + b])[0][0] for a, b in ((.8, 0), (-.8, 0), (0, .8), (0, -.8))]; return h, u, d, max(abs(g[0] - g[1]), abs(g[2] - g[3])) / 1.6
    # meadow: worked out all at once
    n = 30000; s = rng.uniform(0, 430, n); off = (5.3 + 25 * rng.random(n) ** 1.7) * rng.choice([-1, 1], n); c = C['Cliffs']; i = np.clip((s / 2).astype(int), 0, len(c['pos']) - 1); x = c['pos'][i, 0] + np.cos(c['heading'][i]) * off; z = c['pos'][i, 2] - np.sin(c['heading'][i]) * off + rng.uniform(-1, 1, n); h, u, d, inl = land(x, z); g = (np.abs(land(x + .7, z)[0] - land(x - .7, z)[0]) + np.abs(land(x, z + .7)[0] - land(x, z - .7)[0])) / 1.4; dirt = fbm(x, z, 13, 51); ok = (g < .8) & (d > 5.25) & (h > 20) & (dirt < .34) & (rng.random(n) < .30 + .7 * sm(-.3, .25, -dirt)) & (u < .1)
    patch = fbm(x, z, 19, 81); kindp = noise(x, z, 34, 83); picks = np.flatnonzero(ok)[:9000]
    for k in picks:
        if patch[k] > .10 and rng.random() < .62: kind = 'Poppy' if kindp[k] > .12 else 'Iris' if kindp[k] < -.25 else 'Daisy'
        else: kind = 'GrassB' if noise(x[k], z[k], 12, 85) > .2 and rng.random() < .7 else 'GrassA'
        put(kind, x[k], h[k] - .02, z[k], rng.uniform(0, 6.28), rng.uniform(.85, 1.5))
    def grove(kind, n, lo, hi, size, sink=0., tries=40, zmax=425, left=.35):
        made = 0
        for _ in range(n * tries):
            if made >= n: break
            s_ = rng.uniform(4, 418); o = rng.uniform(lo, hi) * (-1 if rng.random() < left else 1); X, _, Z, _ = beside('Cliffs', s_, o); h, u, d, sl = ground(X, Z)
            if h < 22 or d < lo - .5 or sl > .75 or Z > zmax: continue
            put(kind, X, h - sink, Z, rng.uniform(0, 6.28), rng.uniform(*size)); made += 1
    grove('Olive', 46, 10, 75, (.8, 1.35), .15); grove('Cypress', 64, 9, 90, (.85, 1.6), .1, left=.25); grove('BushPink', 42, 7.2, 30, (.6, 1.25), .1); grove('BushGreen', 60, 7, 40, (.5, 1.2), .1); grove('Boulder', 46, 8, 46, (.7, 2.6), .25)
    for s_ in range(16, 404, 31):                                    # ruined colonnade
        for sg in (-1, 1):
            if rng.random() < .8: X, _, Z, hh = beside('Cliffs', s_ + rng.uniform(-2, 2), sg * 7.3); put('Column' if rng.random() < .6 else 'ColumnBroken', X, H(X, Z) - .05, Z, hh, rng.uniform(.9, 1.12), rng.uniform(-.03, .03), rng.uniform(-.03, .03))
    for X, Z, yaw, s_ in ((86, 205, -2.2, 1.), (64, 338, -2.5, .85), (-2, 312, 2.9, .5), (128, 440, -2.6, 1.3)): put('Temple', X, H(X, Z) - 1.2 * s_, Z, yaw, s_)
    put('Temple', 25, H(25, -38) - .9, -38, -.59, .95)
    for X, Z, k in ((3.9, -14.4, 1.), (11.6, -9.2, 1.), (8.2, -22.5, 1.05), (17.5, -16.2, 1.05)): put('Column', X, H(X, Z) - .1, Z, -.59, k)
    for X, Z in ((1.5, -19), (20, -11), (9, -31), (33, -24)): put('Cypress', X, H(X, Z) - .1, Z, X, 1.3)
    for X, Z in ((5.6, -12.2), (9.9, -9.4), (2.4, -11.5), (13.5, -13.5)): put('BushPink', X, H(X, Z) - .1, Z, X, .9)
    n = 5200; x = rng.uniform(-9, 32, n); z = rng.uniform(-34, 2, n); h = land(x, z)[0]; d = near('Cliffs', x, z)[0]; kindp = noise(x, z, 9, 84); path = np.abs((x * .83 + z * .56)) < 1.5
    for k in np.flatnonzero((d > 5.0) & (h > 20) & ~path)[:2600]: put(('Poppy' if kindp[k] > .2 else 'Daisy' if kindp[k] < -.2 else 'GrassA') if rng.random() < .5 else 'GrassB', x[k], h[k] - .02, z[k], rng.uniform(0, 6.28), rng.uniform(.85, 1.4))
    gx, gz = C['Cliffs']['pos'][-1, 0], C['Cliffs']['pos'][-1, 2] + 64; put('Goddess', gx, H(gx, gz) - .4, gz, math.pi, 1.35)
    put('Colossus', -150, 1, 520, math.pi - .35, 1.)
    for road, kind in (('Ocean', 'GateOcean'), ('Underworld', 'GateUnderworld')): X, Y, Z, hh = beside(road, 46, 0); put(kind, X, Y - .2, Z, hh)
    # cliffs, shores and islands get boulders, so that no edge is a smooth slope
    n = 26000; x = rng.uniform(-320, 260, n); z = rng.uniform(-60, 1900, n); h, u, d, inl = land(x, z); g = (np.abs(land(x + 1.5, z)[0] - land(x - 1.5, z)[0]) + np.abs(land(x, z + 1.5)[0] - land(x, z - 1.5)[0])) / 3; w = ((g > 1.1) & (h > -3) & (h < 15) & (d > 13) & (u < .05) & (d < 330)) | ((h > -4) & (h < 1.5) & (d > 11))
    for k in np.flatnonzero(w)[:420]: r_ = rng.uniform(3., 8.5) * (1 + .5 * (d[k] > 90)); put('Boulder', x[k], h[k] - .32 * r_, z[k], rng.uniform(0, 6.28), r_, rng.uniform(-.25, .25), rng.uniform(-.25, .25))
    for ix, iz, r, ih in ISLES:
        if (ix, iz) == (-150, 520): continue
        for _ in range(int(r / 2.4)): a, q = rng.uniform(0, 6.28), r * .62 * math.sqrt(rng.random()); X, Z = ix + q * math.cos(a), iz + q * math.sin(a); put(rng.choice(['Cypress', 'Olive', 'Cypress']), X, H(X, Z) - .3, Z, rng.uniform(0, 6.28), rng.uniform(1.2, 2.2))
        if r > 36: put('Temple', ix, H(ix, iz) - 1, iz, math.atan2(33 - ix, 1000 - iz), .7 + r / 110)
    # the sea road
    for s_, k in ((118, 38.), (206, 42.), (296, 39.)): X, Y, Z, hh = beside('Ocean', s_, 0); put('Coral', X, Y - 4.6, Z, hh, k)       # Tools/check_world.py knows whether the camera fits through
    for _ in range(54): s_ = rng.uniform(70, 360); o = rng.uniform(9, 46) * rng.choice([-1, 1]); X, _, Z, hh = beside('Ocean', s_, o); h = H(X, Z); put('Coral' if rng.random() < .45 else 'Boulder', X, -2.2, Z, rng.uniform(0, 6.28), rng.uniform(4, 11)) if h < -3 else None
    # the underworld: crystals along the foot of the walls, bigger ones high up, and bridges of rock overhead
    for _ in range(190): s_ = rng.uniform(40, 366); o = (7.2 + abs(rng.normal()) * 3.4) * rng.choice([-1, 1]); X, Y, Z, hh = beside('Underworld', s_, o); put('Crystal', X, min(H(X, Z), Y + 3) - .15, Z, rng.uniform(0, 6.28), rng.uniform(.8, 3.1), 0, -np.sign(o) * rng.uniform(-.1, .35))
    for _ in range(70): s_ = rng.uniform(70, 340); o = rng.uniform(15, 23) * rng.choice([-1, 1]); X, Y, Z, hh = beside('Underworld', s_, o); put('Crystal', X, H(X, Z) - .6, Z, rng.uniform(0, 6.28), rng.uniform(3, 7.5), 0, -np.sign(o) * rng.uniform(.1, .5))
    for s_, k in ((92, 1.45), (168, 1.7), (240, 1.5), (306, 1.6)): X, Y, Z, hh = beside('Underworld', s_, 0); put('Bridge', X, Y, Z, hh + rng.uniform(-.2, .2), k)
    X, Y, Z, hh = beside('Causeway', 984, 0); put('Beacon', X, Y - .05, Z, hh); ex, ez = END[0], END[2]
    for _ in range(46): a, q = rng.uniform(0, 6.28), rng.uniform(15, 44); X, Z = ex + q * math.cos(a), ez + 6 + q * math.sin(a); h, u, d, sl = ground(X, Z); put(rng.choice(['Cypress', 'Olive', 'BushPink', 'Cypress']), X, h - .2, Z, rng.uniform(0, 6.28), rng.uniform(.9, 1.7)) if h > 4 and d > 8.5 and sl < .9 else None
    for sg in (-1, 1): [put('Column', *(lambda b: (b[0], b[1] - .1, b[2], b[3]))(beside('Causeway', s_, sg * 6.9))) for s_ in (938, 952, 966)]
    # nothing may stand in a road that it was not meant for
    def clear(r):
        if r[0] in ('Bridge', 'Coral', 'GateOcean', 'GateUnderworld', 'Beacon', 'Colossus'): return True
        for k in KEYS:
            d, i = TREE[k].query((r[1], r[3]))
            if d < 5.0 + (.5 * r[7] if r[0] in ('Crystal', 'Boulder', 'BushPink', 'BushGreen') else 0) and abs(FINE[k][i, 1] - r[2]) < 6: return False
        return True
    rows = [r for r in rows if clear(r)]
    with open(os.path.join(DATA, 'Scenery.txt'), 'w') as f: f.write(''.join('%s %.2f %.2f %.2f %.1f %.1f %.1f %.3f\n' % r for r in rows))
    from collections import Counter; print(len(rows), 'pieces of scenery', dict(Counter(r[0] for r in rows)))

STEPS = {k[5:]: v for k, v in list(globals().items()) if k.startswith('step_')}
if __name__ == '__main__':
    want = sys.argv[1:] or list(STEPS)
    for w in want: STEPS[w]()
    f = os.path.join(OUT, 'manifest.json'); part = f + '.' + '_'.join(want)[:60]; json.dump(manifest, open(part, 'w'))
    import fcntl
    with open(os.path.join(WORK, 'lock'), 'w') as l: fcntl.flock(l, fcntl.LOCK_EX); old = json.load(open(f)) if os.path.exists(f) else {}; old.update(json.load(open(part))); json.dump(old, open(f, 'w'), indent=1, sort_keys=True); os.remove(part); open(os.path.join(DATA, 'World.txt'), 'w').write(''.join(n + '\n' for n in sorted(old) if n.startswith(('SM_Land_', 'SM_Road_', 'SM_Sea', 'SM_Mountains', 'SM_Sky')))); print(len(old), 'meshes in the manifest')
