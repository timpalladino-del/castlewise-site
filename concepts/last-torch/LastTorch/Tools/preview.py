"""Draws frames written by Tests/Preview.cpp with Blender: the real poses, camera and placements. preview.py <out.png> <frame.txt> ... [--world]"""
import bpy, numpy as np, sys, os, math
from mathutils import Vector, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); ART = os.path.join(ROOT, 'ArtSource')
B = lambda v: np.c_[np.atleast_2d(v)[:, 2], -np.atleast_2d(v)[:, 0], np.atleast_2d(v)[:, 1]]
def rot(q, v): t = 2 * np.cross(q[:3], v); return v + q[3] * t + np.cross(q[:3], t)

def mat(name, col=(.8, .8, .8), tex=None, glow=0, rough=.75):
    m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree; p = n.nodes['Principled BSDF']; p.inputs['Base Color'].default_value = (*col, 1); p.inputs['Roughness'].default_value = rough
    if tex: i = n.nodes.new('ShaderNodeTexImage'); i.image = bpy.data.images.load(os.path.join(ART, 'World', tex)); n.links.new(i.outputs[0], p.inputs['Base Color'])
    if glow: p.inputs['Emission Color'].default_value = (*col, 1); p.inputs['Emission Strength'].default_value = glow
    return m

def mesh(name, P, T, m, uv=None):
    me = bpy.data.meshes.new(name); me.from_pydata(B(P).tolist(), [], np.asarray(T).tolist()); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.materials.append(m)
    if uv is not None: me.uv_layers.new().data.foreach_set('uv', uv.reshape(-1))
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); return o

def skin(D, a, size=None):
    J = D['joints'].astype(float); v0 = D['pos'].astype(float); v = np.zeros_like(v0)
    for k in range(4):
        b, w = D['bone'][:, k], D['weight'][:, k]
        for j in range(len(J)):
            m = (b == j) & (w > 0)
            if m.any(): v[m] += w[m, None] * (rot(a[j, :4], (v0[m] - J[j]) * (1 if size is None else size[j])) + a[j, 4:7])
    return v

def frame(path, out, w=540, h=960, samples=24):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; L = [l.split() for l in open(path)]; g = {l[0]: l[1:] for l in L}; f3 = lambda k: np.array(g[k][:3], float)
    for n in ('Hero', 'Griffin', 'Hydra'): D[n] if n in D else D.__setitem__(n, np.load(os.path.join(ART, 'Work', n + '.npz')))
    M = {n: mat(n, tex=f'T_{n}_Color.jpg') for n in ('Hero', 'Griffin', 'Hydra')}; stone, gold, red, blue, ember, sea = mat('stone', (.55, .5, .45)), mat('gold', (1, .6, .12), glow=3), mat('red', (.9, .1, .05), glow=1), mat('blue', (.3, .7, 1), glow=6), mat('ember', (1, .35, .05), glow=6), mat('sea', (.03, .2, .25), rough=.15)
    r = []
    for l in L:
        k, a = l[0], l[1:]
        if k in ('hero', 'griffin'): q = np.array(a, float).reshape(-1, 7); n = k.title(); mesh(n, skin(D[n], q), D[n]['tri'], M[n], D[n]['uv'])
        elif k == 'hydra': q = np.array(a, float).reshape(-1, 8); mesh('Hydra', skin(D['Hydra'], q, q[:, 7]), D['Hydra']['tri'], M['Hydra'], D['Hydra']['uv'])
        elif k == 'torch': q = np.array(a, float); cyl(q, .045, .5, stone, .08); cyl(q, .11, .28, ember, .42)
        elif k == 'road': r.append(np.array(a, float))
        elif k == 'fire': q = np.array(a[1:], float); box(q, (4.2, .5 if a[0] == '0' else .55, .5), ember, .5 if a[0] == '0' else 1.9)
        elif k == 'item':
            t, lanes = int(a[0]), int(a[2]); q = np.array(a[3:], float); W = lanes * 1.05
            if t == 0: box(q, (W, .42, .42), stone, .42)
            elif t == 1: box(q, (W, .35, .4), stone, 1.75); box(q, (W, .2, .3), stone, 3)
            elif t == 2: box(q, (W, .95, .6), stone, .95)
            else: box(q, (.16,) * 3, [ember, blue, gold][t - 3], 0)
    R = np.array(r); X = np.array([rot(q[:4], np.array([1., 0, 0])) for q in R]); P = np.concatenate([R[:, 4:] - X * 4.6, R[:, 4:] + X * 4.6]); n = len(R)
    if not WORLD: mesh('road', P, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], mat('r', (.45, .42, .4))); bpy.ops.mesh.primitive_plane_add(size=3000, location=(f3('heroat')[2], 0, 0)); bpy.context.object.data.materials.append(sea)
    c = bpy.data.objects.new('c', bpy.data.cameras.new('c')); s.collection.objects.link(c); s.camera = c; eye, look = B(f3('cam'))[0], B(f3('look'))[0]; c.data.sensor_fit = 'VERTICAL'; c.data.angle = math.radians(float(g['fov'][0])); c.data.clip_end = 5000; c.matrix_world = Matrix.Translation(eye) @ Vector(look - eye).to_track_quat('-Z', 'Y').to_matrix().to_4x4() @ Matrix.Rotation(-float(g['roll'][0]), 4, 'Z')
    sc = np.array(g['suncol'], float); l = bpy.data.objects.new('s', bpy.data.lights.new('s', 'SUN')); l.data.energy = 3.4 * sc[3]; l.data.color = sc[:3]; l.data.angle = .02; s.collection.objects.link(l); l.rotation_mode = 'QUATERNION'; l.rotation_quaternion = Vector(B(f3('sun'))[0]).to_track_quat('Z', 'Y')
    w_ = bpy.data.worlds.new('w'); s.world = w_; w_.use_nodes = True; hz = np.array(g['haze'], float); w_.node_tree.nodes['Background'].inputs[0].default_value = (*(hz[:3] ** 2.2 * .6 + .15), 1)
    s.render.engine = 'CYCLES'; s.cycles.samples = samples; s.cycles.use_denoising = False; s.cycles.max_bounces = 3; s.render.resolution_x, s.render.resolution_y = w, h; s.view_settings.view_transform = 'AgX'; s.render.filepath = out; bpy.ops.render.render(write_still=True)

def cyl(q, r, d, m, up): bpy.ops.mesh.primitive_cone_add(radius1=r * .7, radius2=r, depth=d); o = bpy.context.object; place(o, q, up, m)
def box(q, half, m, up): bpy.ops.mesh.primitive_cube_add(size=2); o = bpy.context.object; o.scale = (half[2], half[0], half[1]); place(o, q, up, m)
def place(o, q, up, m): p = q[4:7] + rot(q[:4], np.array([0., up, 0])); o.location = B(p)[0]; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = (q[3], q[2], -q[0], q[1]); o.data.materials.append(m)

D = {}; WORLD = '--world' in sys.argv
if __name__ == '__main__':
    from PIL import Image, ImageDraw
    a = [x for x in sys.argv[1:] if not x.startswith('--')]; out, files = a[0], a[1:]; ims = []
    for i, f in enumerate(files): t = f'{out}.{i}.png'; frame(f, t, 405, 720); im = Image.open(t).convert('RGB'); ImageDraw.Draw(im).text((6, 6), next(l[5:].strip() for l in open(f) if l.startswith('note')), fill=(255, 255, 255)); ims.append(im); os.remove(t)
    cols = min(5, len(ims)); rows = -(-len(ims) // cols); S = Image.new('RGB', (cols * 405, rows * 720)); [S.paste(im, (i % cols * 405, i // cols * 720)) for i, im in enumerate(ims)]; S.save(out)
