"""Rigs the heroine: loads ArtSource/Raw/hero.glb, places the joints of Sim/TorchAnim.h, binds the skin, closes her right hand
around the torch, and writes ArtSource/Work/Hero.npz, her textures and Source/LastTorch/Sim/TorchRigs.inl.

    python3 Tools/build_hero.py
Model space is Blender's: faces +X, her left is +Y, 1 unit tall. Game space: x right, y up, z ahead, metres.
"""
import bpy, numpy as np, os
from mathutils import Vector
from scipy.sparse import coo_matrix, diags
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); WORK = os.path.join(ROOT, 'ArtSource', 'Work'); WORLD = os.path.join(ROOT, 'ArtSource', 'World'); HEIGHT = 1.80
os.makedirs(WORK, exist_ok=True); os.makedirs(WORLD, exist_ok=True)
NAMES = 'Hips Spine Chest Neck Head Hair Hood Bag ClavL ArmL ForeL HandL ClavR ArmR ForeR HandR ThighL ShinL FootL ToeL ThighR ShinR FootR ToeR'.split()
PARENT = [-1, 0, 1, 2, 3, 4, 2, 2, 2, 8, 9, 10, 2, 12, 13, 14, 0, 16, 17, 18, 0, 20, 21, 22]
J = {'Hips': (0, .470, .028), 'Spine': (0, .545, .026), 'Chest': (0, .625, .018), 'Neck': (0, .742, .018), 'Head': (0, .785, .028), 'Hair': (0, .925, -.002), 'Hood': (0, .735, -.030), 'Bag': (0, .500, .080),
     'Clav': (.026, .722, .016), 'Arm': (.084, .700, .010), 'Fore': (.150, .588, .014), 'Hand': (.212, .494, .036), 'Thigh': (.052, .440, .034), 'Shin': (.060, .258, .038), 'Foot': (.072, .078, .004), 'Toe': (.078, .024, .068)}
ends = {'Head': (0, .90, .02), 'Hand': (.245, .435, .046), 'Toe': (.084, .014, .112)}
def at(n, table=J):
    if n in table: return np.array(table[n], float)
    p = np.array(table[n[:-1]], float); p[0] *= -1 if n[-1] == 'L' else 1; return p
JT = np.array([at(n) for n in NAMES])

bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, 'ArtSource', 'Raw', 'hero.glb'))
ob = next(o for o in bpy.data.objects if o.type == 'MESH'); me = ob.data; me.transform(ob.matrix_world); ob.parent = None; ob.matrix_world.identity()
n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); G = np.c_[-co[:, 1], co[:, 2] + .5, co[:, 0]]
me.calc_loop_triangles(); T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('vertices', T); T = T.reshape(-1, 3); LT = np.zeros(T.size, int); me.loop_triangles.foreach_get('loops', LT)
uv = np.zeros(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', uv); UV = uv.reshape(-1, 2)[LT].reshape(-1, 3, 2)
img = {i.name.split('_')[0]: i for i in bpy.data.images}
c = img['Color']; px = np.array(c.pixels[:], np.float32).reshape(c.size[1], c.size[0], 4)[:, :, :3]
col = np.zeros((n, 3)); cen = UV.reshape(-1, 2); xy = (np.clip(cen, 0, .9999) * [c.size[0], c.size[1]]).astype(int); col[T.reshape(-1)] = px[xy[:, 1], xy[:, 0]]

# one vertex per place, so the skin does not open along texture seams
key = np.round(G * 20000).astype(int); _, first, weld = np.unique(key, axis=0, return_index=True, return_inverse=True); weld = weld.reshape(-1); P = G[first]; C = col[first]; m = len(P); F = weld[T]
F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
e = np.r_[F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]; A = coo_matrix((np.ones(len(e) * 2), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]])), shape=(m, m)).tocsr(); A.data[:] = 1; AVG = diags(1 / np.maximum(1, np.asarray(A.sum(1)).ravel())) @ A

def heat(names):
    """Blender's bone heat on the welded skin."""
    mesh = bpy.data.meshes.new('w'); mesh.from_pydata([(p[2], -p[0], p[1]) for p in P * 10], [], F.tolist()); o = bpy.data.objects.new('w', mesh); bpy.context.scene.collection.objects.link(o)
    ad = bpy.data.armatures.new('a'); ao = bpy.data.objects.new('a', ad); bpy.context.scene.collection.objects.link(ao); bpy.context.view_layer.objects.active = ao; bpy.ops.object.mode_set(mode='EDIT'); B = lambda p: Vector((p[2], -p[0], p[1])) * 10
    kid = {'Hips': 'Spine', 'Spine': 'Chest', 'Chest': 'Neck', 'Neck': 'Head', 'Clav': 'Arm', 'Arm': 'Fore', 'Fore': 'Hand', 'Thigh': 'Shin', 'Shin': 'Foot', 'Foot': 'Toe'}
    for nme in names:
        b = ad.edit_bones.new(nme); side = nme[-1] if nme[-1] in 'LR' and nme[:-1] in J else ''; stem = nme[:-1] if side else nme; b.head = B(at(nme)); b.tail = B(at(stem + side, ends) if stem in ends else at(kid[stem] + side))
    bpy.ops.object.mode_set(mode='OBJECT'); bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); ao.select_set(True); bpy.context.view_layer.objects.active = ao; bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    W = np.zeros((m, len(NAMES))); g = {v.index: NAMES.index(v.name) for v in o.vertex_groups}
    for v in mesh.vertices:
        for x in v.groups: W[v.index, g[x.group]] = x.weight
    return W

W = heat([x for x in NAMES if x not in ('Hair', 'Hood', 'Bag')]); lost = W.sum(1) < 1e-4; print('vertices', m, 'without heat', int(lost.sum()))
def seg(a, b): d = b - a; t = np.clip(((P - a) @ d) / (d @ d), 0, 1); return np.linalg.norm(P - a - t[:, None] * d, axis=1)
if lost.any():      # nearest bone for anything the heat could not reach, then smoothed below
    kids = {i: [k for k, p in enumerate(PARENT) if p == i] for i in range(24)}; D = np.full((m, 24), 9.)
    for i, nme in enumerate(NAMES):
        if nme in ('Hair', 'Hood', 'Bag'): continue
        ks = [k for k in kids[i] if NAMES[k] not in ('Hair', 'Hood', 'Bag')]; side = nme[-1] if nme[-1] in 'LR' and nme[:-1] in J else ''; stem = nme[:-1] if side else nme
        D[:, i] = min((seg(JT[i], JT[k]) for k in ks), key=lambda q: q.mean()) if ks else seg(JT[i], at(stem + side, ends))
    k = D[lost]; w = 1 / np.maximum(k, 1e-3) ** 6; W[lost] = w / w.sum(1, keepdims=True)
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
x, y, z = P.T; I = NAMES.index
W /= np.maximum(W.sum(1, keepdims=True), 1e-9)
def spread(mask, rounds):
    v = mask.astype(float)
    for _ in range(rounds): v = .4 * v + .6 * (AVG @ v)
    return v
# the head is one solid piece with its curls, and so is each sandal with its wings
dark = (C.max(1) < .30) & (np.abs(x) < .13); solid = np.maximum(smooth(.782, .802, y), spread(dark & (y > .745), 2)) * (np.abs(x) < .15); W = W * (1 - solid[:, None]); W[:, I('Head')] += solid
for s, sg in (('L', -1), ('R', 1)):
    k = np.maximum(smooth(.085, .060, y), ((np.hypot(x * sg - .072, z - .008) > .030) & (y < .125)).astype(float)) * (x * sg > 0); bend = smooth(.045, .078, z) * smooth(.06, .045, y); W *= (1 - k[:, None]); W[:, I('Foot' + s)] += k * (1 - bend); W[:, I('Toe' + s)] += k * bend
for _ in range(3): W = .5 * W + .5 * (AVG @ W)
# the tunic's skirt hangs from the hips and gives way to each thigh, more the lower it is
leather = (C[:, 0] > C[:, 2] * 1.25) & (C.max(1) < .62); skirt = spread((y < .535) & (y > .345) & ((C[:, 2] > C[:, 0] * 1.05) | (np.hypot(x / .085, (z - .03) / .062) > 1.0)), 2); skirt[(np.abs(x) > .125) | (y < .345)] = 0
swing = smooth(.50, .36, y) * .80; right = smooth(-.045, .045, x); SK = np.zeros_like(W); SK[:, I('Hips')] = 1 - swing; SK[:, I('ThighR')] = swing * right; SK[:, I('ThighL')] = swing * (1 - right); W = W * (1 - skirt[:, None]) + SK * skirt[:, None]
# the bronze shoulder guard is a hard shell: it rides on collarbone and upper arm together, without bending
guard = spread((x < -.048) & (y > .628) & (y < .775) & ((C.max(1) < .60) | (seg(at('ArmL'), at('ForeL')) > .038)) & (np.abs(z - .01) < .075), 3); guard[x > -.03] = 0; GU = np.zeros_like(W); GU[:, I('ClavL')] = .45; GU[:, I('ArmL')] = .55; W = W * (1 - guard[:, None]) + GU * guard[:, None]
# hands move as one piece
for s, sg in (('L', -1), ('R', 1)):
    a_, b_ = at('Hand' + s), at('Hand' + s, ends); u = (P - a_) @ (b_ - a_) / np.linalg.norm(b_ - a_) ** 2; k = smooth(-.05, .25, u) * (x * sg > .17) * (y < .53); W *= (1 - k[:, None]); W[:, I('Hand' + s)] += k
hair = smooth(.915, .965, y - .75 * (z + .02)) * (y > .80) * .9
for nme, v in (('Hair', hair),): v = np.clip(v, 0, 1); W *= (1 - v[:, None]); W[:, I(nme)] += v; print(nme, int((v > .5).sum()), 'guard', int((guard > .5).sum()), 'skirt', int((skirt > .5).sum()))
W /= np.maximum(W.sum(1, keepdims=True), 1e-9)

# close the right hand: everything past the knuckles wraps round the handle, which lies across the palm along z
H0, H1 = at('HandR'), at('HandR', ends); along = (H1 - H0) / np.linalg.norm(H1 - H0); palm = np.array([-along[1], along[0], 0.]); palm *= np.sign(-palm[0]); ax = np.cross(along, palm); R_ = .0125; u0 = .026
hand = (G[:, 0] > .17) & (G[:, 1] < .53); q = G[hand] - H0; u, v_, w_ = q @ along, q @ palm, q @ ax; ang = np.clip((u - u0) / (R_ + .006), 0, 3.9); over = np.maximum(0, u - u0 - ang * (R_ + .006)); r = R_ + .004 - v_ * (ang > 0)
thumb = smooth(.0, .012, w_ - .028)      # the thumb stays outside the fist
bu = np.where(u > u0, u0 + np.sin(ang) * r + np.cos(ang) * over, u); bv = np.where(u > u0, (R_ + .004) - np.cos(ang) * r + np.sin(ang) * over, v_); mix = (1 - .6 * thumb)
G[hand] = H0 + np.outer(u + (bu - u) * mix, along) + np.outer(v_ + (bv - v_) * mix, palm) + np.outer(w_, ax)
GRIP = H0 + along * u0 + palm * (R_ + .004)
top = np.argsort(-W, 1)[:, :4]; w4 = np.take_along_axis(W, top, 1); w4 /= w4.sum(1, keepdims=True)
np.savez_compressed(os.path.join(WORK, 'Hero.npz'), pos=(G * HEIGHT).astype(np.float32), tri=T.astype(np.int32), uv=UV.astype(np.float32), bone=top[weld].astype(np.uint8), weight=w4[weld].astype(np.float32), joints=(JT * HEIGHT).astype(np.float32), names=NAMES, parent=PARENT)
for key_, size in (('Color', 2048), ('NormalGL', 2048), ('ORM', 1024)):
    i = img[key_]; i.scale(size, size); i.file_format = 'JPEG'; i.filepath_raw = os.path.join(WORLD, f'T_Hero_{key_.replace("GL", "")}.jpg'); i.save(quality=90)
with open(os.path.join(ROOT, 'Source', 'LastTorch', 'Sim', 'TorchRigs.inl'), 'w') as f:
    f.write('// Written by Tools/build_hero.py. Joint positions in metres, in the order of TorchAnim.h, and where the torch sits in her hand.\ninline Rig HeroRig()\n{\n\treturn { { {\n' + ''.join('\t\tVec3(%.4ff, %.4ff, %.4ff),  // %s\n' % (*p, nme) for p, nme in zip(JT * HEIGHT, NAMES)) + '\t} } };\n}\n')
    f.write('static const Vec3 HeroGrip(%.4ff, %.4ff, %.4ff), HeroGripAxis(%.4ff, %.4ff, %.4ff);\n' % (*(GRIP * HEIGHT), *(ax * np.sign(ax[2]))))
print('ok', len(G), len(T))
