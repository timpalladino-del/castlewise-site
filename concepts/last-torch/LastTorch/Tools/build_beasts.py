"""Rigs the Hydra's neck and head and the baby griffin from ArtSource/Raw into ArtSource/Work/*.npz, with their textures, and writes
Source/LastTorch/Sim/TorchBeasts.inl.

    python3 Tools/build_beasts.py
Game space: x right, y up, z ahead, metres; both creatures face +z.
"""
import bpy, numpy as np, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); WORK = os.path.join(ROOT, 'ArtSource', 'Work'); WORLD = os.path.join(ROOT, 'ArtSource', 'World')
os.makedirs(WORK, exist_ok=True); os.makedirs(WORLD, exist_ok=True)
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))

def load(name):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, 'ArtSource', 'Raw', name + '.glb'))
    ob = next(o for o in bpy.data.objects if o.type == 'MESH'); me = ob.data; me.transform(ob.matrix_world); n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3)
    me.calc_loop_triangles(); T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get('vertices', T); LT = np.zeros(len(T), int); me.loop_triangles.foreach_get('loops', LT)
    uv = np.zeros(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', uv); return co, T.reshape(-1, 3), uv.reshape(-1, 2)[LT].reshape(-1, 3, 2)

def save(name, tex, P, T, UV, W, joints, names, parent, size):
    top = np.argsort(-W, 1)[:, :4]; w = np.take_along_axis(W, top, 1); w /= w.sum(1, keepdims=True)
    np.savez_compressed(os.path.join(WORK, name + '.npz'), pos=P.astype(np.float32), tri=T.astype(np.int32), uv=UV.astype(np.float32), bone=top.astype(np.uint8), weight=w.astype(np.float32), joints=np.array(joints, np.float32), names=names, parent=parent)
    img = {i.name.split('_')[0]: i for i in bpy.data.images}
    for k in ('Color', 'NormalGL', 'ORM'):
        i = img[k]; z = size if k != 'ORM' else 1024; i.scale(z, z); i.file_format = 'JPEG'; i.filepath_raw = os.path.join(WORLD, f'T_{name}_{k.replace("GL", "")}.jpg'); i.save(quality=90)
    print(name, len(P), 'vertices', len(T), 'triangles', len(names), 'bones')

# ---- Hydra: twelve neck bones along the middle of the neck, then head and jaw. She faces -Y in the file.
SIZE, NECK = 12., 12
co, T, UV = load('hydra'); P = np.c_[-co[:, 0], co[:, 2] + .5, -co[:, 1]]
px = lambda u, v: np.array([0., (392 - v) / 365, -(u - 210) / 365])
mid = np.array([px(*p) for p in ((212, 392), (219, 340), (230, 300), (243, 260), (254, 220), (259, 180), (257, 145), (243, 115), (214, 94))])
L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(mid, axis=0), axis=1))]; fine = np.linspace(0, L[-1], 400); curve = np.c_[[np.interp(fine, L, mid[:, k]) for k in range(3)]].T
for _ in range(60): curve[1:-1] = (curve[:-2] + 2 * curve[1:-1] + curve[2:]) / 4
at = np.linspace(0, 1, NECK + 1); J = np.array([curve[int(round(a * 399))] for a in at]); jaw = px(192, 124); joints = np.vstack([J, jaw]); names = [f'Neck{i}' for i in range(NECK)] + ['Head', 'Jaw']; parent = list(range(-1, NECK)) + [NECK]
d = ((P[:, None, 1:] - curve[None, :, 1:]) ** 2).sum(2); u = d.argmin(1) / 399. * NECK; W = np.zeros((len(P), NECK + 2)); i = np.clip(np.floor(u - .0).astype(int), 0, NECK - 1); f = u - i; f = f * f * (3 - 2 * f)
W[np.arange(len(P)), i] += 1 - f; W[np.arange(len(P)), i + 1] += f
y, z = P[:, 1], P[:, 2]; hd = J[-1]; head = np.maximum(smooth(-.03, .03, z - hd[2] + .35 * (y - hd[1])) * (y > .58), ((z > -.02) & (y > .60)).astype(float)); W *= 1 - head[:, None]; W[:, NECK] += head
a_, b_ = px(196, 126)[1:], px(115, 149)[1:]; line = a_[0] + (z - a_[1]) * (b_[0] - a_[0]) / (b_[1] - a_[1]); jw = smooth(.004, -.010, y - line) * smooth(.005, .045, z) * (y > .58); W *= 1 - jw[:, None]; W[:, NECK + 1] += jw
save('Hydra', 'hydra', P * SIZE, T, UV, W, joints * SIZE, names, parent, 2048)
length = L[-1] * SIZE

# ---- griffin: body, and wings in two parts each. He faces +X in the file.
G = 1.05; co, T, UV = load('griffin'); P = np.c_[-co[:, 1], co[:, 2], co[:, 0]]; x, y, z = P.T; W = np.zeros((len(P), 5)); gn = ['Body', 'WingL', 'TipL', 'WingR', 'TipR']; gj = [(0, -.02, 0)] + [(s * a, b, .03) for s in (-1, 1) for a, b in ((.115, -.01), (.285, .13))]
wing = smooth(.115, .175, np.abs(x)) * ((z < .115) | (np.abs(x) > .20)) * (y > -.12) * (z > -.10); tip = wing * smooth(.20, .34, np.abs(x)); W[:, 0] = 1 - wing
for k, s in ((1, -1), (3, 1)): m = x * s > 0; W[m, k] = (wing - tip)[m]; W[m, k + 1] = tip[m]
gj = np.array(gj)[[0, 1, 2, 3, 4]]; save('Griffin', 'griffin', P * G, T, UV, W, gj * G, gn, [-1, 0, 1, 0, 3], 1024)

row = lambda a: ''.join('\tVec3(%.4ff, %.4ff, %.4ff),\n' % tuple(p) for p in a)
with open(os.path.join(ROOT, 'Source', 'LastTorch', 'Sim', 'TorchBeasts.inl'), 'w') as f:
    f.write('// Written by Tools/build_beasts.py: resting joints in metres.\n')
    f.write(f'static const std::array<Vec3, HydraJoints> HydraRest = {{ {{\n{row(joints * SIZE)}}} }};\nconstexpr float HydraNeckLength = {length:.3f}f;\nstatic const std::array<Vec3, GriffinJoints> GriffinRest = {{ {{\n{row(gj * G)}}} }};\n')
