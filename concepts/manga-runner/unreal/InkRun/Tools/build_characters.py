"""Blender step for the characters: whole generated figures in, one smooth skinned body per character out.

    python3 Tools/build_characters.py [Hero Crew Thug]

Reads gen/in/*.glb (uncut models). Paints whole parts, so colour borders are clean, fits a 25 joint skeleton, binds with
Blender's heat weights, bakes ink outline and seam lines that carry the skin's weights, and writes:
    ArtSource/Characters/SK_<Name>.fbx     skeletal mesh for Unreal
    ArtSource/Characters/<Name>.npz        the same mesh for Tools/render_preview.py
    Source/InkRun/Sim/InkRigs.inl          joint positions for the animation code
"""
import math, os, sys
import bpy
import bmesh, numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.normpath(os.path.join(HERE, '../../gen/in')); OUT = os.path.join(HERE, 'ArtSource/Characters')
SLOTS = ['InkPaper', 'InkAccent', 'Ink', 'InkTone', 'InkSkin', 'InkOutline']
PAPER, ACCENT, INK, TONE, SKIN, LINE = range(6)

# name, parent; order matters: parents first. Left is the character's own left.
BONES = [('Hips', None), ('Spine', 'Hips'), ('Chest', 'Spine'), ('Neck', 'Chest'), ('Head', 'Neck'), ('Hair', 'Head'), ('HairTip', 'Hair'), ('Hood', 'Chest'), ('Cord', 'Chest'),
         ('ArmL', 'Chest'), ('ForeL', 'ArmL'), ('HandL', 'ForeL'), ('ArmR', 'Chest'), ('ForeR', 'ArmR'), ('HandR', 'ForeR'),
         ('ThighL', 'Hips'), ('ShinL', 'ThighL'), ('FootL', 'ShinL'), ('ToeL', 'FootL'), ('ThighR', 'Hips'), ('ShinR', 'ThighR'), ('FootR', 'ShinR'), ('ToeR', 'FootR'), ('Tail', 'Head'), ('TailTip', 'Tail')]
INDEX = {n: i for i, (n, _) in enumerate(BONES)}

# Joints in the source model's own units: x to its left, y back, z up. Only the left side is listed when it mirrors.
RIGS = {
    'Hero': dict(height=2.0, outline=.0135, joints=dict(Hips=(0, .025, .395), Spine=(0, .03, .47), Chest=(0, .035, .555), Neck=(0, .03, .69), Head=(0, .025, .73), Hair=(0, .05, .86), HairTip=(0, .07, .94), Hood=(0, .06, .67), Cord=(0, -.055, .64),
        Arm=(.105, .03, .625), Fore=(.178, .028, .495), Hand=(.207, .015, .392), Thigh=(.068, .025, .375), Shin=(.083, .022, .235), Foot=(.088, .032, .095), Toe=(.125, -.085, .03), Tail=(0, .11, .8), TailTip=(0, .13, .8))),
}


def load(name):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, name + '.glb'))
    o = [o for o in bpy.data.objects if o.type == 'MESH'][0]; bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bpy.ops.wm.read_factory_settings(use_empty=True); bm.normal_update(); return bm


def parts_of(bm):
    seen, out = set(), []
    for f in bm.faces:
        if f in seen: continue
        stack, part = [f], []; seen.add(f)
        while stack:
            a = stack.pop(); part.append(a)
            for e in a.edges:
                for b in e.link_faces:
                    if b not in seen: seen.add(b); stack.append(b)
        out.append(part)
    return sorted(out, key=len, reverse=True)


def box(part):
    vs = [v.co for f in part for v in f.verts]; return Vector([min(c[i] for c in vs) for i in range(3)]), Vector([max(c[i] for c in vs) for i in range(3)])


def cut(bm, faces, at, normal):
    """Cuts clean edges through some faces and returns all the faces that replaced them."""
    faces = set(faces); geom = list(faces) + list({e for f in faces for e in f.edges}) + list({v for f in faces for v in f.verts})
    lay = bm.faces.layers.int.get('part')
    ids = {f[lay] for f in faces}; bmesh.ops.bisect_plane(bm, geom=geom, plane_co=at, plane_no=normal, dist=1e-6)
    return [f for f in bm.faces if f[lay] in ids]


def flood(seed, blocked):
    seen, stack = {seed}, [seed]
    while stack:
        f = stack.pop()
        for e in f.edges:
            if blocked(e): continue
            for g in e.link_faces:
                if g not in seen: seen.add(g); stack.append(g)
    return seen


def paint_hero(bm):
    """Returns {bone name or None: faces}: parts bound to one bone, and None for cloth that needs smooth weights."""
    lay = bm.faces.layers.int.new('part'); parts = parts_of(bm)
    for i, p in enumerate(parts):
        for f in p: f[lay] = i
    what = {}
    for i, p in enumerate(parts):
        lo, hi = box(p); side = 'L' if (lo.x + hi.x) > 0 else 'R'; mid = abs(lo.x + hi.x) < .02
        if hi.z > .98: what[i] = 'hair'
        elif lo.z < .01: what[i] = 'shoe' + side
        elif mid and hi.z > .73 and lo.z < .5: what[i] = 'hoodie'
        elif mid and lo.z < .2: what[i] = 'pants'
        elif mid and lo.z > .77: what[i] = 'goggles'
        elif mid and lo.z > .7: what[i] = 'strap'
        elif mid and lo.z > .6: what[i] = 'face'
        elif lo.z > .5: what[i] = 'cord'
        elif lo.z > .3: what[i] = 'cuff' + side
        elif lo.z > .2: what[i] = 'hand' + side
        else: what[i] = 'sock' + side
    ids = {}
    for i, w in what.items(): ids.setdefault(w, []).append(i)
    get = lambda w: [f for f in bm.faces if f[lay] in ids[w]]
    solid = dict(hair=INK, face=SKIN, strap=TONE, goggles=TONE, cord=PAPER, cuffL=PAPER, cuffR=PAPER, handL=SKIN, handR=SKIN, sockL=PAPER, sockR=PAPER, pants=INK, hoodie=ACCENT, shoeL=PAPER, shoeR=PAPER)
    for w, m in solid.items():
        for f in get(w): f.material_index = m
    for s in 'LR':
        for f in cut(bm, get('shoe' + s), Vector((0, 0, .0335)), Vector((0, 0, 1))):
            if f.calc_center_median().z < .0335: f.material_index = INK
        sh = cut(bm, get('shoe' + s), Vector((0, 0, .103)), Vector((0, 0, 1)))
        for f in sh:
            if f.calc_center_median().z > .103: f.material_index = ACCENT
    for y in (.012, .046): cut(bm, get('pants'), Vector((0, y, 0)), Vector((0, 1, 0)))
    cut(bm, get('pants'), Vector((0, 0, .2)), Vector((0, 0, 1)))
    for f in get('pants'):
        c = f.calc_center_median()
        if .012 < c.y < .046 and abs(c.x) > .1 and f.normal.x * c.x > 0 and c.z > .2: f.material_index = PAPER
    # lenses: the dished faces inside each goggle rim
    for f in get('goggles'):
        c = f.calc_center_median(); cx = .052 if c.x > 0 else -.052
        if (c.x - cx) ** 2 / .024 ** 2 + (c.z - .8275) ** 2 / .0185 ** 2 < 1 and f.normal.y < .3 and c.y < -.05: f.material_index = ACCENT
    # hem band, then the hood: everything on the far side of the crease where it is sewn on
    for f in cut(bm, get('hoodie'), Vector((0, 0, .4225)), Vector((0, 0, 1))):
        c = f.calc_center_median()
        if c.z < .4225 and abs(c.x) < .125: f.material_index = PAPER
    cut(bm, get('hoodie'), Vector((0, 0, .655)), Vector((0, 0, 1))); cut(bm, get('hoodie'), Vector((0, .06, .655)), Vector((0, 2.3, 1)).normalized())
    for f in get('hoodie'):
        c = f.calc_center_median(); line = .655 if c.y < .06 else .655 - (c.y - .06) * 2.3                 # the seam drops down the back behind the shoulders
        if c.z > line and (abs(c.x) < .125 or c.z > .668 or c.y > .05) and c.z > .54: f.material_index = PAPER
    bones = {}
    lib = dict(hair='Hair*', face='Head', strap='Head', goggles='Head', cord='Cord', cuffL='ForeL', cuffR='ForeR', handL='HandL', handR='HandR', sockL='FootL', sockR='FootR', shoeL='Foot*L', shoeR='Foot*R')
    for w in ids: bones[w] = (lib.get(w), ids[w])
    return lay, bones


PAINT = dict(Hero=paint_hero)


def face_hero(bm, lay, bones):
    """Eyes, brows, nose and smirk from the reference drawing, laid on the face. Positions are the drawing's pixels from the middle of the chin."""
    from mathutils.bvhtree import BVHTree
    ids = bones['face'][1]; skin = [f for f in bm.faces if f[lay] in ids]; tree = BVHTree.FromPolygons([v.co for f in skin for v in f.verts], [tuple(range(i * 3, i * 3 + 3)) for i in range(len(skin))]) if all(len(f.verts) == 3 for f in skin) else None
    px = 5.25e-4; out = []
    def on(x, y, lift):
        hit = tree.ray_cast(Vector((x * px, -1, .642 + y * px)), Vector((0, 1, 0))); return None if hit[0] is None else (hit[0] + hit[1] * lift * (1 if hit[1].y < 0 else -1), hit[1] if hit[1].y < 0 else -hit[1])
    def patch(rows, mat, lift):
        for r, q in zip(rows, rows[1:]):
            for i in range(len(r) - 1):
                c = [on(*p, lift) for p in (r[i], r[i + 1], q[i + 1], q[i])]
                if all(c): out.append(([k[0] for k in c], c[0][1], mat))
    def ellipse(cx, cy, rx, ry, mat, lift, rings=3, n=20): patch([[(cx + rx * r / rings * math.cos(t * 2 * math.pi / n), cy + ry * r / rings * math.sin(t * 2 * math.pi / n)) for t in range(n + 1)] for r in range(rings + 1)], mat, lift)
    def stroke(pts, w0, w1, w2, mat=INK, lift=.0012, n=14):
        P = [Vector(p) for p in pts]; a, c, b = P[0], P[1], P[2]; L, R = [], []
        for i in range(n + 1):
            t = i / n; p = a * (1 - t) ** 2 + c * 2 * t * (1 - t) + b * t * t; d = ((c - a) * (1 - t) + (b - c) * t).normalized(); w = (w0 * (1 - t) ** 2 + w1 * 2 * t * (1 - t) * 1.5 + w2 * t * t) / 2; q = Vector((-d.y, d.x)) * w; L.append(tuple(p + q)); R.append(tuple(p - q))
        patch([L, R], mat, lift)
    for s in (1, -1):
        ellipse(66 * s, 152, 29, 33, PAPER, .0008); ellipse(62 * s, 152, 17, 31, INK, .0013); ellipse(62 * s + 5, 166, 6, 8, PAPER, .0018)
        stroke([(28 * s, 178), (75 * s, 202), (118 * s, 172)], 5, 11, 5); stroke([(52 * s, 116), (85 * s, 108), (112 * s, 124)], 2, 4, 2); stroke([(26 * s, 196), (70 * s, 222), (126 * s, 232)], 14, 15, 3)
    stroke([(-2, 112), (-16, 100), (-4, 88)], 2, 6, 3); stroke([(-44, 58), (30, 50), (66, 86)], 3, 8, 6); stroke([(58, 90), (66, 88), (72, 80)], 4, 6, 3)
    return out


FACE = dict(Hero=face_hero)


def joints_of(name):
    J = {}
    for k, p in RIGS[name]['joints'].items():
        if k in INDEX: J[k] = Vector(p)
        else: J[k + 'L'] = Vector(p); J[k + 'R'] = Vector((-p[0], p[1], p[2]))
    return J


TIPS = dict(HairTip=(0, .05, .06), TailTip=(0, .08, 0), HandL=(.02, -.01, -.09), HandR=(-.02, -.01, -.09), ToeL=(.02, -.06, 0), ToeR=(-.02, -.06, 0), Hood=(0, .06, -.08), Cord=(0, -.005, -.09), Hair=None, Head=(0, 0, .1))


def armature(J, only=None):
    a = bpy.data.armatures.new('Rig'); o = bpy.data.objects.new('Rig', a); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
    child = dict(Hips='Spine', Spine='Chest', Chest='Neck', Neck='Head', Hair='HairTip', Tail='TailTip')
    for s in 'LR': child.update({'Arm' + s: 'Fore' + s, 'Fore' + s: 'Hand' + s, 'Thigh' + s: 'Shin' + s, 'Shin' + s: 'Foot' + s, 'Foot' + s: 'Toe' + s})
    for n, p in BONES:
        b = a.edit_bones.new(n); b.head = J[n]; b.tail = J[child[n]] if n in child else J[n] + Vector(TIPS.get(n) or (0, 0, .05)); b.use_deform = only is None or n in only
        if p: b.parent = a.edit_bones[p]
    bpy.ops.object.mode_set(mode='OBJECT'); return o


def heat_weights(bm, faces, J, only):
    """Blender's bone heat on some of the faces. Returns {vertex: {bone: weight}}."""
    verts = list({v for f in faces for v in f.verts}); at = {v: i for i, v in enumerate(verts)}
    me = bpy.data.meshes.new('t'); me.from_pydata([v.co * 10 for v in verts], [], [[at[v] for v in f.verts] for f in faces]); o = bpy.data.objects.new('t', me); bpy.context.scene.collection.objects.link(o)
    rig = armature({k: v * 10 for k, v in J.items()}, only)
    for x in bpy.data.objects: x.select_set(x in (o, rig))
    bpy.context.view_layer.objects.active = rig; bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    names = {g.index: g.name for g in o.vertex_groups}; out = {}
    for v, mv in zip(verts, me.vertices): out[v] = {names[g.group]: g.weight for g in mv.groups if g.weight > 1e-4}
    bpy.data.objects.remove(o); bpy.data.objects.remove(rig)
    missing = [v for v in verts if not out[v]]
    if missing: print(f'  heat left {len(missing)} of {len(verts)} vertices without weights; filled from the nearest')
    done = [v for v in verts if out[v]]
    if not done: raise RuntimeError('bone heat failed')
    pts = np.array([v.co for v in done])
    for v in missing: out[v] = dict(out[done[int(np.argmin(((pts - np.array(v.co)) ** 2).sum(1)))]])
    return out


def relax(weights, rounds):
    """Averages weights between neighbours so cloth bends in curves rather than at a line."""
    for _ in range(rounds):
        new = {}
        for v, w in weights.items():
            acc = {k: x * 2. for k, x in w.items()}; n = 2.
            for e in v.link_edges:
                u = e.other_vert(v)
                if u in weights:
                    n += 1
                    for k, x in weights[u].items(): acc[k] = acc.get(k, 0) + x
            new[v] = {k: x / n for k, x in acc.items()}
        weights = new
    return weights


def smooth(a, b, x): t = min(1., max(0., (x - a) / (b - a))); return t * t * (3 - 2 * t)


def bind(bm, name, lay, bones, J):
    W = {}
    limbs = [b for b, _ in BONES if b not in ('Hair', 'HairTip', 'Tail', 'TailTip', 'Cord', 'Head')]
    for w, (bone, ids) in bones.items():
        faces = [f for f in bm.faces if f[lay] in ids]; verts = {v for f in faces for v in f.verts}
        if w == 'hoodie':
            h = heat_weights(bm, faces, J, ['Spine', 'Chest', 'Neck', 'Hood', 'ArmL', 'ForeL', 'ArmR', 'ForeR', 'Hips']); h = relax(h, 3)
            for v in verts:                                  # the collar follows the chest and the hanging hood swings
                if v.co.z > .56 and v.co.y > .06 and abs(v.co.x) < .14:
                    k = smooth(.075, .15, v.co.y) * smooth(.72, .6, v.co.z) if v.co.y > .075 else 0.
                    h[v] = {**{b: x * (1 - k) for b, x in h[v].items()}, 'Hood': h[v].get('Hood', 0) * (1 - k) + k}
            W.update(h)
        elif w == 'pants': W.update(relax(heat_weights(bm, faces, J, ['Hips', 'ThighL', 'ShinL', 'ThighR', 'ShinR']), 2))
        elif bone == 'Hair*':
            for v in verts: a = smooth(.84, .93, v.co.z + max(0, v.co.y - .06) * .5); b = smooth(.92, 1., v.co.z + max(0, v.co.y - .06) * .5); W[v] = {'Head': 1 - a, 'Hair': a * (1 - b), 'HairTip': a * b}
        elif bone and bone.startswith('Foot*'):
            s = bone[-1]
            for v in verts: k = smooth(-.055, -.095, v.co.y); W[v] = {'Foot' + s: 1 - k, 'Toe' + s: k}
        elif w == 'cord':
            for v in verts: k = smooth(.635, .6, v.co.z); W[v] = {'Chest': 1 - k, 'Cord': k}
        elif w.startswith('sock'):
            for v in verts: k = smooth(.09, .13, v.co.z); W[v] = {'Foot' + w[-1]: 1 - k, 'Shin' + w[-1]: k}
        else:
            for v in verts: W[v] = {bone: 1.}
    return W


def seams(bm, W, width):
    """An ink ribbon along every border between two colours of one part."""
    quads = []
    for e in bm.edges:
        if len(e.link_faces) != 2 or e.link_faces[0].material_index == e.link_faces[1].material_index: continue
        pair = {f.material_index for f in e.link_faces}
        if pair == {INK, PAPER} : continue                         # black against white is its own line
        quads.append(e)
    rows = []
    for e in quads:
        a, b = e.verts; d = (b.co - a.co).normalized(); n = (a.normal + b.normal).normalized(); s = n.cross(d).normalized() * width / 2; up = n * width * .35
        rows.append(([a.co - s + up - d * width * .2, b.co - s + up + d * width * .2, b.co + s + up + d * width * .2, a.co + s + up - d * width * .2], [W[a], W[b], W[b], W[a]], n))
    return rows


def build(name):
    spec = RIGS[name]; bm = load(name); lay, bones = PAINT[name](bm); bmesh.ops.triangulate(bm, faces=bm.faces); bm.normal_update()
    J = joints_of(name); W = bind(bm, name, lay, bones, J); k = spec['height']; line = spec['outline'] / k
    P, N, T, M, B = [], [], [], [], []
    at = {}
    for v in bm.verts:
        if not v.link_faces: continue
        at[v] = len(P); P.append(v.co.copy()); N.append(v.normal.copy()); B.append(W[v])
    for f in bm.faces: T.append([at[v] for v in f.verts]); M.append(f.material_index)
    n0 = len(P)
    for co, ws, n in seams(bm, W, line * 1.1):
        i = len(P); P += co; N += [n] * 4; B += ws; T += [[i, i + 1, i + 2], [i, i + 2, i + 3]]; M += [INK] * 2
        a, b, c = (P[j] for j in T[-1]);
        if (b - a).cross(c - a).dot(n) < 0: T[-1] = T[-1][::-1]; T[-2] = T[-2][::-1]
    # the outline: the skin again, grown along its normals and turned inside out
    for co, n, m in (FACE[name](bm, lay, bones) if name in FACE else []):
        i = len(P); P += co; N += [n] * 4; B += [{'Head': 1.}] * 4
        for t in ([i, i + 1, i + 2], [i, i + 2, i + 3]):
            a, b, c = (P[j] for j in t); x = (b - a).cross(c - a)
            if x.length > 1e-12: T.append(t if x.dot(n) > 0 else t[::-1]); M.append(m)
    base = len(P); src = [f for f in bm.faces]; back = {}
    for v in at: back[v] = len(P); P.append(v.co + v.normal * line); N.append(-v.normal); B.append(W[v])
    for f in src: T.append([back[v] for v in f.verts][::-1]); M.append(LINE)
    # to game axes in metres: x right, y up, z ahead. The figure faces ahead, so its left is -x. This mirrors, so faces turn round.
    game = lambda c: (-c[0], c[2], -c[1])
    P = np.array([game(c * k) for c in P], np.float32); N = np.array([game(c) for c in N], np.float32); T = np.array(T, np.int32)[:, ::-1]; M = np.array(M, np.int8)
    ix = np.zeros((len(P), 4), np.int32); wt = np.zeros((len(P), 4), np.float32)
    for i, w in enumerate(B):
        top = sorted(w.items(), key=lambda t: -t[1])[:4]; s = sum(x for _, x in top)
        for j, (b, x) in enumerate(top): ix[i, j] = INDEX[b]; wt[i, j] = x / s
    joints = np.array([game(J[b] * k) for b, _ in BONES], np.float32)
    os.makedirs(OUT, exist_ok=True); np.savez_compressed(os.path.join(OUT, name + '.npz'), pos=P, normal=N, tri=T, mat=M, bone=ix, weight=wt, joints=joints)
    print(f'{name}: {len(P)} vertices, {len(T)} triangles, {base - n0} seam vertices, joints on {len(BONES)} bones')
    return joints


if __name__ == '__main__':
    for n in sys.argv[1:] or list(RIGS): build(n)
