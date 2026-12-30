"""Rigs a polished character: loads ArtSource/Polished/<name>.glb, places the joints of Sim/InkAnim.h, binds the skin and
writes <name>.npz (mesh, weights), the 2K textures and Source/InkRun/Sim/InkRigs.inl (the joints the game animates).

    python3 Tools/build_hero.py [Hero|Crew]
Model space is Blender's: faces +X, its left is +Y, 1 unit tall. Game space: x right, y up, z ahead, metres.
"""
import bpy, bmesh, numpy as np, os, sys
from mathutils import Vector
from scipy.sparse import coo_matrix, diags
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); ART = os.path.join(ROOT, 'ArtSource', 'Polished'); WHO = sys.argv[1] if len(sys.argv) > 1 else 'Hero'; HEIGHT = {'Hero': 1.85, 'Crew': 1.90}[WHO]
NAMES = 'Hips Spine Chest Neck Head Hair Hood Bag ClavL ArmL ForeL HandL ClavR ArmR ForeR HandR ThighL ShinL FootL ToeL ThighR ShinR FootR ToeR'.split()
PARENT = [-1, 0, 1, 2, 3, 4, 2, 2, 2, 8, 9, 10, 2, 12, 13, 14, 0, 16, 17, 18, 0, 20, 21, 22]
J = {'Hips': (0, .515, 0), 'Spine': (0, .580, .004), 'Chest': (0, .665, .004), 'Neck': (0, .828, -.008), 'Head': (0, .868, -.002), 'Hair': (0, .935, -.008), 'Hood': (0, .825, -.040), 'Bag': (-.055, .690, -.072),
     'Clav': (.028, .805, -.006), 'Arm': (.112, .792, -.014), 'Fore': (.170, .672, -.016), 'Hand': (.224, .556, .008), 'Thigh': (.056, .488, -.002), 'Shin': (.076, .288, .004), 'Foot': (.086, .088, -.024), 'Toe': (.094, .024, .058)}
ends = {'Head': (0, .93, 0), 'Hand': (.245, .47, .03), 'Toe': (.100, .016, .108)}
if WHO == 'Crew':
    J = {'Hips': (0, .505, -.008), 'Spine': (0, .580, -.010), 'Chest': (0, .670, -.014), 'Neck': (0, .832, -.006), 'Head': (0, .872, .002), 'Hair': (0, .925, -.012), 'Hood': (0, .830, -.045), 'Bag': (0, .690, -.080),
         'Clav': (.028, .800, -.010), 'Arm': (.104, .770, -.020), 'Fore': (.186, .648, -.012), 'Hand': (.248, .545, .014), 'Thigh': (.060, .478, -.008), 'Shin': (.082, .285, -.010), 'Foot': (.100, .085, -.028), 'Toe': (.112, .024, .052)}
    ends = {'Head': (0, .93, 0), 'Hand': (.285, .465, .026), 'Toe': (.120, .016, .092)}
def at(n, table=J):
    if n in table: return np.array(table[n], float)
    p = np.array(table[n[:-1]], float); p[0] *= -1 if n[-1] == 'L' else 1; return p
JT = np.array([at(n) for n in NAMES])

bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=os.path.join(ART, WHO + '.glb'))
ob = next(o for o in bpy.data.objects if o.type == 'MESH'); me = ob.data; me.transform(ob.matrix_world); ob.parent = None; ob.matrix_world.identity()
n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); G = np.c_[-co[:, 1], co[:, 2] + .5, co[:, 0]]
me.calc_loop_triangles(); T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('vertices', T); T = T.reshape(-1, 3); LT = np.zeros(T.size, int); me.loop_triangles.foreach_get('loops', LT)
uv = np.zeros(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', uv); UV = uv.reshape(-1, 2)[LT].reshape(-1, 3, 2)
img = {i.name.split('_')[0]: i for i in bpy.data.images}; os.makedirs(ART, exist_ok=True)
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
# the head is one solid piece, and so is each shoe up to the ankle and each hand
solid = smooth(.868, .892, y) * (np.abs(x) < .09); W = W * (1 - solid[:, None]); W[:, I('Head')] += solid
for s, sg in (('L', -1), ('R', 1)):
    k = smooth(.105, .080, y) * (x * sg > 0); keep = W[:, [I('Foot' + s), I('Toe' + s)]].copy(); bend = smooth(.040, .072, z); W *= (1 - k[:, None]); W[:, I('Foot' + s)] += k * (1 - bend); W[:, I('Toe' + s)] += k * bend
for _ in range(4): W = .5 * W + .5 * (AVG @ W)
dark = C.max(1) < .33; sat = C.max(1) - C.min(1); white = (C.min(1) > .5) & (sat < .16)
def spread(mask, rounds):
    v = mask.astype(float)
    for _ in range(rounds): v = .4 * v + .6 * (AVG @ v)
    return v
hair = spread(dark & (y > .90) & (z < .055), 5) * smooth(.930, .985, y + np.maximum(0, -z - .02) * .9) * .85
hood = spread(white & (y > .765) & (z < -.012), 5) * smooth(-.028, -.075, z)
bag = spread((y > .58) & (y < .705) & (z < -.058) & (x < -.012) & (x > -.135) & (sat < .2), 5) * smooth(-.056, -.070, z)
if WHO == 'Crew':       # spiky hair above the bandana, and the bandana's two tails; no hood or bag, the jacket is part of the body
    tails = spread((z < -.062) & (y > .845) & (y < .925) & (C[:, 2] > C[:, 1] * 1.35), 4) * smooth(-.058, -.080, z); hair = np.maximum(spread(dark & (y > .93), 5) * smooth(.940, .995, y) * .8, tails); hood = bag = np.zeros(m)
for nme, v in (('Hair', hair), ('Hood', hood), ('Bag', bag)): v = np.clip(v, 0, 1); W *= (1 - v[:, None]); W[:, I(nme)] += v; print(nme, int((v > .5).sum()))
top = np.argsort(-W, 1)[:, :4]; w4 = np.take_along_axis(W, top, 1); w4 /= w4.sum(1, keepdims=True)
np.savez_compressed(os.path.join(ART, WHO + '.npz'), pos=(G * HEIGHT).astype(np.float32), tri=T.astype(np.int32), uv=UV.astype(np.float32), bone=top[weld].astype(np.uint8), weight=w4[weld].astype(np.float32), joints=(JT * HEIGHT).astype(np.float32), names=NAMES)
for key_, out in (('Color', f'T_{WHO}_Color'), ('NormalGL', f'T_{WHO}_Normal'), ('ORM', f'T_{WHO}_ORM')):
    i = img[key_]; i.scale(2048, 2048); i.file_format = 'JPEG'; i.filepath_raw = os.path.join(ART, out + '.jpg'); i.save(quality=92)
with open(os.path.join(ROOT, 'Source', 'InkRun', 'Sim', 'InkRigs.inl'), 'w') as f:
    f.write('// Written by Tools/build_hero.py. Joint positions in metres, in the order of InkAnim.h.\n')
    for who in ('Hero', 'Crew'):
        q = os.path.join(ART, who + '.npz')
        if os.path.exists(q): f.write('inline Rig %sRig()\n{\n\treturn { { {\n' % who + ''.join('\t\tVec3(%.4ff, %.4ff, %.4ff),  // %s\n' % (*p, nme) for p, nme in zip(np.load(q)['joints'], NAMES)) + '\t} } };\n}\n')
print('ok', len(G), len(T))
