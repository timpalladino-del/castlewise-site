"""Rigs the Shadow, the boss: loads ArtSource/Polished/Shadow.glb, drops loose scraps, places the joints, binds the skin and writes
Shadow.npz (mesh, weights, crack mask) and its 2K textures.      python3 Tools/build_shadow.py
Out: the monster faces the hero (-z), x right, y up, one unit tall. Its left hand is on the hero's right.
"""
import bpy, numpy as np, os
from mathutils import Vector
from scipy.sparse import coo_matrix, diags; from scipy.sparse.csgraph import connected_components
ART = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'ArtSource', 'Polished')
J = [('Hips', None, (0, .40, -.07)), ('Spine', 'Hips', (0, .50, -.09)), ('Chest', 'Spine', (0, .62, -.12)), ('Neck', 'Chest', (0, .77, -.23)), ('Head', 'Neck', (0, .795, -.31)), ('Jaw', 'Head', (0, .745, -.335))]
for s, q in (('L', 1), ('R', -1)): J += [('Clav' + s, 'Chest', (.07 * q, .745, -.13)), ('Arm' + s, 'Clav' + s, (.215 * q, .745, -.115)), ('Fore' + s, 'Arm' + s, (.300 * q, .605, -.105)), ('Hand' + s, 'Fore' + s, (.360 * q, .395, -.175))]
for s, q in (('L', 1), ('R', -1)): J += [('Thigh' + s, 'Hips', (.125 * q, .385, -.065)), ('Shin' + s, 'Thigh' + s, (.170 * q, .235, -.105)), ('Foot' + s, 'Shin' + s, (.165 * q, .085, -.065))]
J += [('Tail1', 'Hips', (0, .365, .03)), ('Tail2', 'Tail1', (.005, .265, .20)), ('Tail3', 'Tail2', (.05, .175, .37))]
NAMES = [j[0] for j in J]; I = NAMES.index; PARENT = [-1 if p is None else I(p) for _, p, _ in J]; JT = np.array([p for *_, p in J], float)
END = {'Head': (0, .72, -.49), 'HandL': (.35, .20, -.24), 'HandR': (-.35, .20, -.24), 'FootL': (.22, .02, -.22), 'FootR': (-.22, .02, -.22), 'Tail3': (.36, .11, .46)}
NEXT = {'Hips': 'Spine', 'Spine': 'Chest', 'Chest': 'Neck', 'Neck': 'Head', 'Tail1': 'Tail2', 'Tail2': 'Tail3', **{a + s: b + s for s in 'LR' for a, b in (('Clav', 'Arm'), ('Arm', 'Fore'), ('Fore', 'Hand'), ('Thigh', 'Shin'), ('Shin', 'Foot'))}}

bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=os.path.join(ART, 'Shadow.glb'))
ob = next(o for o in bpy.data.objects if o.type == 'MESH'); me = ob.data; me.transform(ob.matrix_world); n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); G = np.c_[co[:, 1], co[:, 2] + .5, -co[:, 0]]
me.calc_loop_triangles(); T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('vertices', T); T = T.reshape(-1, 3); LT = np.zeros(T.size, int); me.loop_triangles.foreach_get('loops', LT); uv = np.zeros(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', uv); UV = uv.reshape(-1, 2)[LT].reshape(-1, 3, 2)
_, first, weld = np.unique(np.round(G * 20000).astype(int), axis=0, return_index=True, return_inverse=True); weld = weld.reshape(-1); F = weld[T]; m = len(first)
edges = lambda F: np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]
e = edges(F); _, lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(m, m)), False); big = np.bincount(lab).argmax(); keep = lab[F[:, 0]] == big; print('dropped', int((~keep).sum()), 'loose faces'); T, UV = T[keep], UV[keep]
used, T2 = np.unique(T, return_inverse=True); G = G[used]; T = T2.reshape(-1, 3); _, first, weld = np.unique(np.round(G * 20000).astype(int), axis=0, return_index=True, return_inverse=True); weld = weld.reshape(-1); P = G[first]; m = len(P); F = weld[T]; F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
e = edges(F); A = coo_matrix((np.ones(len(e) * 2), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]])), shape=(m, m)).tocsr(); A.data[:] = 1; AVG = diags(1 / np.maximum(1, np.asarray(A.sum(1)).ravel())) @ A

def undrip(P, F, A):
    """Melts the sculpted drips back into the armour: finds thin strands whose tip hangs below where they grow, and stretches the skin flat across the root."""
    from mathutils.bvhtree import BVHTree; from scipy.sparse.linalg import spsolve; from scipy.sparse import identity
    n = np.zeros_like(P); f = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    for k in range(3): np.add.at(n, F[:, k], f)
    n /= np.maximum(1e-12, np.linalg.norm(n, axis=1, keepdims=True)); tree = BVHTree.FromPolygons(P.tolist(), F.tolist()); up = np.argmax(P[:, 1]); n *= 1 if n[up, 1] > 0 else -1       # outwards
    thick = np.full(len(P), 9.); place = (P[:, 1] > .14) & (P[:, 1] < .74) & (P[:, 2] < .12) & ~((P[:, 2] < -.27) & (np.abs(P[:, 0]) < .14) & (P[:, 1] > .60)) & ~((np.abs(P[:, 0]) > .25) & (P[:, 1] < .42)) & ~(P[:, 1] < .15)
    for i in np.where(place & (np.abs(n[:, 1]) < .75))[0]:
        hit = tree.ray_cast(Vector(P[i] - n[i] * 1e-4), Vector(-n[i])); thick[i] = hit[3] if hit[0] is not None else 9.
    thin = thick < .017; out = np.zeros(len(P), bool); found = 0; ids = np.where(thin)[0]; c, lab = connected_components(A[ids][:, ids], False)
    for q in range(c):
        me_ = ids[lab == q]
        if len(me_) < 8: continue
        ring = np.setdiff1d(A[me_].indices, me_)
        if not len(ring): continue
        root = P[ring[P[ring, 1] > np.percentile(P[ring, 1], 50)]].mean(0); d = P[me_] - root; k = np.argmin(d[:, 1]); drop = -d[k, 1]
        if drop > .012 and drop > .62 * np.linalg.norm(d[k]): out[me_] = True; found += 1
    for _ in range(3): out |= np.asarray(A[:, out].sum(1)).ravel() > 0        # and the tip and the root
    ids = np.where(out)[0]; L = diags(np.asarray(A.sum(1)).ravel()) - A; Q = P.copy(); keep = ~out; Q[ids] = np.stack([spsolve(L[ids][:, ids].tocsc(), -(L[ids][:, np.where(keep)[0]] @ P[keep, k])) for k in range(3)], 1)
    print('melted', found, 'drips,', len(ids), 'points; most moved', np.linalg.norm(Q - P, axis=1).max().round(3)); return Q
P = undrip(P, F, A); G = P[weld]

# weights: distance to each bone, sharpened, kept on its own limb, then smoothed over the skin
def seg(a, b): d = b - a; t = np.clip(((P - a) @ d) / (d @ d), 0, 1); return np.linalg.norm(P - a - t[:, None] * d, axis=1)
x, y, z = P.T; D = np.full((m, len(J)), 9.)
for i, nme in enumerate(NAMES):
    if nme != 'Jaw': D[:, i] = seg(JT[i], np.array(END[nme]) if nme in END else JT[I(NEXT[nme])])
D[:, [I(k) for k in ('Hips', 'Spine', 'Chest')]] *= .62                                    # the trunk is thick
for s, q in (('L', 1), ('R', -1)):
    D[x * q < 0.0][:, [I(k + s) for k in ('Clav', 'Arm', 'Fore', 'Hand', 'Thigh', 'Shin', 'Foot')]] = 9
    arm = [I(k + s) for k in ('Fore', 'Hand')]; leg = [I(k + s) for k in ('Thigh', 'Shin', 'Foot')]; other = [I(k + ('R' if s == 'L' else 'L')) for k in ('Clav', 'Arm', 'Fore', 'Hand', 'Thigh', 'Shin', 'Foot')]
    side = x * q > .02; D[np.ix_(side, other)] = 9; is_arm = (x * q > .262 - .10 * np.clip((y - .55) / .12, 0, 1)) & (y > .15) & (z < .05) & (y < .72); D[np.ix_(is_arm, leg)] = 9; D[np.ix_(is_arm, [I(k) for k in ('Hips', 'Spine', 'Chest', 'Tail1', 'Tail2', 'Tail3')])] = 9
    D[np.ix_(side & ~is_arm & (y < .60), arm + [I('Arm' + s)])] = 9
W = 1 / np.maximum(D, .004) ** 7; W /= W.sum(1, keepdims=True)
smooth = lambda a, b, v: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1))
solid = smooth(-.255, -.30, z) * smooth(.66, .70, y) * smooth(.15, .11, np.abs(x)); W *= (1 - solid[:, None]); W[:, I('Head')] += solid
for s, q in (('L', 1), ('R', -1)): k = smooth(.42, .37, y) * (x * q > .26) * (z < .02) * (y > .15); W *= (1 - k[:, None]); W[:, I('Hand' + s)] += k
for _ in range(7): W = .45 * W + .55 * (AVG @ W)
jaw = smooth(.728, .716, y - (z + .33) * .12) * smooth(-.325, -.36, z) * smooth(.10, .07, np.abs(x))
for _ in range(2): jaw = .5 * jaw + .5 * (AVG @ jaw)
k = W[:, I('Head')] * jaw; W[:, I('Head')] -= k; W[:, I('Jaw')] += k
top = np.argsort(-W, 1)[:, :4]; w4 = np.take_along_axis(W, top, 1); w4 /= w4.sum(1, keepdims=True); print('verts', len(G), 'tris', len(T), {nme: int((W[:, i] > .5).sum()) for i, nme in enumerate(NAMES)})
np.savez_compressed(os.path.join(ART, 'Shadow.npz'), pos=G.astype(np.float32), tri=T.astype(np.int32), uv=UV.astype(np.float32), bone=top[weld].astype(np.uint8), weight=w4[weld].astype(np.float32), joints=JT.astype(np.float32), parent=np.array(PARENT), names=NAMES)
for i in bpy.data.images:
    k = i.name.split('_')[0]
    if k in ('Color', 'NormalGL', 'ORM'): i.scale(2048, 2048); i.file_format = 'JPEG'; i.filepath_raw = os.path.join(ART, 'T_Shadow_' + k.replace('GL', '') + '.jpg'); i.save(quality=92)
