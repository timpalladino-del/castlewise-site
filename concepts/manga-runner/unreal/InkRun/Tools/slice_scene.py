"""The polished test street, built in Blender: buildings with real depth, road, rails, wires, tram, barriers, coins, hero.
Game axes in, Blender axes out (X = ahead, Y = -right, Z = up). The street is static under one parent that slides past the hero.
"""
import bpy, bmesh, math, os, random, numpy as np
from mathutils import Vector, Matrix
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); A = os.path.join(ROOT, 'ArtSource', 'Polished') + os.sep; ROW = 10 + 24 * 7
P = lambda x, y, z: (z, -x, y)
lin = lambda h: tuple((lambda c: c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4)(int(h[i:i + 2], 16) / 255) for i in (0, 2, 4)) + (1,)
HAZE = lin('bfdcf2')
H = dict(np.load(A + 'Hero.npz'))


def rows(f): return np.fromfile(f, np.float32).reshape(-1, ROW)


def skin(row):
    q = row[10:].reshape(24, 7); v = H['pos']; out = np.zeros_like(v)
    for k in range(4):
        b = H['bone'][:, k]; w = H['weight'][:, k:k + 1]; r = v - H['joints'][b]; u = q[b, :3]; t = 2 * np.cross(u, r); out += w * (r + q[b, 3:4] * t + np.cross(u, t) + q[b, 4:7])
    return np.c_[out[:, 2], -out[:, 0], out[:, 1]].astype(np.float32)


def image(f, data=False):
    i = bpy.data.images.get(f) or bpy.data.images.load(A + f); i.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; return i


def material(name, colour=None, tex=None, rough=.7, metal=0., glow=None, power=1., haze=True, alpha=None, lift=0.):
    """Lit surface that fades into the sky colour with distance."""
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; N = nt.nodes.new; L = nt.links.new; b = nt.nodes['Principled BSDF']; out = nt.nodes['Material Output']
    b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if tex: t = N('ShaderNodeTexImage'); t.image = image(tex); L(t.outputs[0], b.inputs['Base Color']); L(t.outputs[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = lift
    else: b.inputs['Base Color'].default_value = lin(colour)
    if glow: b.inputs['Emission Color'].default_value = lin(glow); b.inputs['Emission Strength'].default_value = power
    s = b.outputs[0]
    if alpha: t2 = N('ShaderNodeTexImage'); t2.image = image(alpha, True); tr = N('ShaderNodeBsdfTransparent'); mx = N('ShaderNodeMixShader'); L(t2.outputs[0], mx.inputs[0]); L(tr.outputs[0], mx.inputs[1]); L(s, mx.inputs[2]); s = mx.outputs[0]
    if haze:
        lp = N('ShaderNodeLightPath'); r = N('ShaderNodeMapRange'); r.inputs[1].default_value = 22; r.inputs[2].default_value = 210; r.inputs[4].default_value = .80; L(lp.outputs['Ray Length'], r.inputs[0])
        g = N('ShaderNodeMath'); g.operation = 'MULTIPLY'; L(r.outputs[0], g.inputs[0]); L(lp.outputs['Is Camera Ray'], g.inputs[1]); e = N('ShaderNodeEmission'); e.inputs[0].default_value = HAZE; mx = N('ShaderNodeMixShader'); L(g.outputs[0], mx.inputs[0]); L(s, mx.inputs[1]); L(e.outputs[0], mx.inputs[2]); s = mx.outputs[0]
    L(s, out.inputs['Surface']); return m


class Shape:
    """Collects faces with texture coordinates and materials, in game axes."""
    def __init__(s): s.v, s.f, s.uv, s.m, s.mats = [], [], [], [], []
    def face(s, pts, mat, uv=None):
        if mat not in s.mats: s.mats.append(mat)
        i = len(s.v); s.v += [P(*p) for p in pts]; s.f.append(tuple(range(i, i + len(pts)))); s.uv += uv or [(0, 0)] * len(pts); s.m.append(s.mats.index(mat))
    def box(s, lo, hi, mat):
        x, y, z = zip(lo, hi); c = lambda a, b, d: (x[a], y[b], z[d])
        for q in (((0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)), ((1, 0, 1), (0, 0, 1), (0, 1, 1), (1, 1, 1)), ((0, 0, 1), (0, 0, 0), (0, 1, 0), (0, 1, 1)), ((1, 0, 0), (1, 0, 1), (1, 1, 1), (1, 1, 0)), ((0, 1, 0), (1, 1, 0), (1, 1, 1), (0, 1, 1)), ((0, 0, 1), (1, 0, 1), (1, 0, 0), (0, 0, 0))): s.face([c(*k) for k in q], mat)
    def tube(s, pts, r, mat, n=6):
        pts = [Vector(p) for p in pts]
        for a, b in zip(pts, pts[1:]):
            d = (b - a).normalized(); u = d.cross(Vector((0, 1, 0)) if abs(d.y) < .9 else Vector((1, 0, 0))).normalized(); w = d.cross(u); ring = [u * math.cos(2 * math.pi * k / n) * r + w * math.sin(2 * math.pi * k / n) * r for k in range(n)]
            for k in range(n): s.face([a + ring[k], a + ring[(k + 1) % n], b + ring[(k + 1) % n], b + ring[k]], mat)
    def mesh(s, name):
        me = bpy.data.meshes.new(name); me.from_pydata([tuple(p) for p in s.v], [], s.f); me.uv_layers.new().data.foreach_set('uv', np.array(s.uv, np.float32).reshape(-1))
        for m in s.mats: me.materials.append(m)
        me.polygons.foreach_set('material_index', s.m); me.update(); return me


# ---------------------------------------------------------------- buildings: measured on a 1920 x 1080 grid of each sheet, 76 px = 1 m
PX, GROUND = 76., 1045
SLAB, AWN, ROOF = 'slab', 'awning', 'roof'
BUILD = {
    'Timber': dict(sheet='Facades', x=(62, 478), top=285, side='6b4a34', gable=(20, 512, 285, 140), parts=[(SLAB, 130, 433, 405, 487, .45), (SLAB, 130, 690, 405, 742, .45), (ROOF, 48, 512, 490, 553, .55), (ROOF, 38, 775, 488, 830, .75), (SLAB, 95, 880, 128, 940, .35)]),
    'Cream': dict(sheet='Facades', x=(513, 945), top=118, side='cdbf9b', parts=[(SLAB, 513, 118, 945, 182, .95), (SLAB, 513, 286, 945, 382, .95), (SLAB, 513, 498, 945, 594, .95), (SLAB, 513, 710, 945, 806, .95), (AWN, 545, 810, 908, 868, 1.3), (SLAB, 686, 962, 732, 1032, .8), (SLAB, 516, 925, 556, 1045, .5)]),
    'Brick': dict(sheet='Facades', x=(965, 1425), top=172, side='8c4a35', parts=[(SLAB, 965, 172, 1425, 200, .35), (SLAB, 965, 230, 1425, 246, .22), (SLAB, 1250, 100, 1400, 172, -.6), (SLAB, 1028, 139, 1094, 173, -.4), (SLAB, 1238, 342, 1276, 480, .22), (SLAB, 1238, 560, 1276, 695, .22), (SLAB, 965, 762, 1425, 780, .25), (AWN, 990, 782, 1405, 852, 1.35), (SLAB, 1026, 995, 1110, 1045, .5), (SLAB, 1282, 995, 1374, 1045, .5)]),
    'Concrete': dict(sheet='Facades', x=(1437, 1872), top=287, side='8d8a83', cut=[(1437, 150, 1872, 287)], parts=[(SLAB, 1492, 467, 1558, 515, .4), (SLAB, 1492, 725, 1558, 772, .4), (SLAB, 1684, 433, 1826, 484, .45), (SLAB, 1684, 670, 1826, 720, .45), (SLAB, 1490, 818, 1666, 848, .3), (SLAB, 1676, 895, 1764, 1045, .85), (SLAB, 1767, 895, 1848, 1045, .85)]),
    'Blue': dict(sheet='Facades2', x=(52, 482), top=175, side='9fb1ba', parts=[(SLAB, 52, 175, 482, 236, .95), (SLAB, 52, 324, 482, 428, .95), (SLAB, 52, 520, 482, 620, .95), (SLAB, 52, 716, 482, 805, .95), (AWN, 50, 806, 458, 862, 1.35), (SLAB, 108, 965, 202, 1043, .7), (SLAB, 342, 935, 418, 1043, .5), (SLAB, 422, 995, 481, 1045, .45)]),
    'Ramen': dict(sheet='Facades2', x=(540, 938), top=572, side='5f4433', tile=(515, 963, 572, 445), parts=[(ROOF, 510, 778, 962, 830, .8), (SLAB, 602, 702, 872, 750, .5), (SLAB, 570, 885, 601, 941, .5), (SLAB, 777, 885, 808, 941, .5), (SLAB, 545, 738, 606, 796, .4)]),
    'White': dict(sheet='Facades2', x=(990, 1395), top=215, side='c9c9c6', cut=[(990, 92, 1395, 215)], parts=[(SLAB, 990, 215, 1395, 232, .2), (AWN, 1026, 805, 1374, 842, 1.1), (SLAB, 1002, 985, 1192, 1047, .8), (SLAB, 1238, 985, 1398, 1047, .7)]),
    'Ochre': dict(sheet='Facades2', x=(1440, 1862), top=187, side='c08a3e', parts=[(SLAB, 1440, 187, 1862, 209, .3), (SLAB, 1440, 126, 1572, 187, -.8), (SLAB, 1480, 530, 1588, 610, 1.0), (SLAB, 1735, 702, 1824, 780, 1.0), (ROOF, 1440, 785, 1862, 824, .85), (SLAB, 1836, 380, 1862, 758, .8), (SLAB, 1492, 980, 1525, 1046, .9)]),
}


def masks():
    for f in ('Facades', 'Facades2'):
        a = np.asarray(Image.open(A + f + '.jpg').convert('RGB').resize((1920, 1080), Image.LANCZOS)).astype(int); sky = (a[:, :, 2] > a[:, :, 0] + 14) & (a.sum(2) > 520); Image.fromarray(np.where(sky, 0, 255).astype('uint8')).save(A + f + '_Cut.png')


def building(name, M):
    b = BUILD[name]; s = Shape(); m = M[b['sheet']]; cut = M[b['sheet'] + 'Cut']; side = M['Side' + name]; dark = M['Under']; x0, x1 = b['x']; mid = (x0 + x1) / 2; top = b['top']; deep = 9.
    X = lambda px: (px - mid) / PX; Y = lambda py: (GROUND - py) / PX; U = lambda px, py: (px / 1920, 1 - py / 1080)
    def front(a, t, c, e, d, mt=m, dt=None):                      # rectangle a..c by t..e standing d metres out (top edge dt out)
        dt = d if dt is None else dt; s.face([(X(a), Y(e), -d), (X(c), Y(e), -d), (X(c), Y(t), -dt), (X(a), Y(t), -dt)], mt, [U(a, e), U(c, e), U(c, t), U(a, t)])
    wall_top = max(top, b['gable'][2]) if 'gable' in b else top
    front(x0, wall_top, x1, GROUND, 0)
    h = Y(wall_top)
    for x, q in ((X(x0), 1), (X(x1), 0)): s.face([(x, 0, 0), (x, 0, deep), (x, h, deep), (x, h, 0)], side)
    s.face([(X(x0), h, 0), (X(x1), h, 0), (X(x1), h, deep), (X(x0), h, deep)], M['RoofTop'])
    for r in b.get('cut', []): front(*r, 0, cut)
    if 'gable' in b:                                              # tiled gable roof with its painted front
        a, c, e, t = b['gable']; ax = (a + c) / 2 + 2; f = -.7; s.face([(X(a), Y(e), f), (X(c), Y(e), f), (X(ax), Y(t), f)], m, [U(a, e), U(c, e), U(ax, t)])
        for q in (a, c): s.face([(X(q), Y(e), f), (X(q), Y(e), deep), (X(ax), Y(t), deep), (X(ax), Y(t), f)], M['Tiles'], [(0, 0), (8, 0), (8, 3), (0, 3)])
        s.face([(X(a), Y(e), f), (X(c), Y(e), f), (X(c), Y(e), 0), (X(a), Y(e), 0)], dark)
    if 'tile' in b:
        a, c, e, t = b['tile']; s.face([(X(a), Y(e), -.8), (X(c), Y(e), -.8), (X(c), Y(t), 3.4), (X(a), Y(t), 3.4)], m, [U(a, e), U(c, e), U(c, t), U(a, t)]); s.face([(X(a), Y(e), -.8), (X(c), Y(e), -.8), (X(c), Y(e), 0), (X(a), Y(e), 0)], dark)
        s.face([(X(a), Y(t), 3.4), (X(c), Y(t), 3.4), (X(c), Y(e), 7.6), (X(a), Y(e), 7.6)], M['Tiles'], [(0, 0), (6, 0), (6, 3), (0, 3)])
        for q in (a, c): s.face([(X(q), Y(e), -.8), (X(q), Y(t), 3.4), (X(q), Y(e), 7.6)], side)
    for kind, a, t, c, e, d in b['parts']:
        if kind == SLAB:
            back = max(0, -d) + (1.6 if d < 0 else 0); w = min(6, (c - a) * .2); dd = d
            front(a, t, c, e, dd)
            for q, i in ((a, w), (c, -w)): s.face([(X(q), Y(e), -dd), (X(q), Y(e), back), (X(q), Y(t), back), (X(q), Y(t), -dd)], m, [U(q, e), U(q + i, e), U(q + i, t), U(q, t)])
            s.face([(X(a), Y(t), -dd), (X(c), Y(t), -dd), (X(c), Y(t), back), (X(a), Y(t), back)], m, [U(a, t + 2), U(c, t + 2), U(c, t + 5), U(a, t + 5)]); s.face([(X(a), Y(e), -dd), (X(c), Y(e), -dd), (X(c), Y(e), back), (X(a), Y(e), back)], dark)
        else:
            front(a, t, c, e, d, m, .02 if kind == AWN else .05); s.face([(X(a), Y(e) + .01, -d), (X(c), Y(e) + .01, -d), (X(c), Y(t) - .06, 0), (X(a), Y(t) - .06, 0)], dark)
            for q, i in ((a, 8), (c, -8)): s.face([(X(q), Y(e), -d), (X(q), Y(e), 0), (X(q), Y(t), 0)], m, [U(q, e), U(q + i, e), U(q + i, t)])
    return s.mesh('B_' + name), (x1 - x0) / PX


class Street:
    wide = None                                                   # (from, wall, bigger): past this distance the street opens into a boulevard
    def narrow(self, z): return self.wide is None or z < self.wide[0]
    def __init__(self, R, fps, quick=False):
        self.R = R; self.fps = fps; sc = self.sc = bpy.context.scene; rng = self.rng = random.Random(7); self.t = R[:, 0]; self.dist = R[:, 1]; self.lane = R[:, 4]; self.high = R[:, 5]
        if not os.path.exists(A + 'Facades2_Cut.png'): masks()
        M = self.M = {}
        for f in ('Facades', 'Facades2'): M[f] = material(f, tex=f + '.jpg', rough=.62, lift=.34); M[f + 'Cut'] = material(f + 'Cut', tex=f + '.jpg', rough=.7, alpha=f + '_Cut.png', lift=.34)
        for n, b in BUILD.items(): M['Side' + n] = material('Side' + n, b['side'], rough=.85)
        for n, c, r, me in (('Under', '2b2623', .9, 0), ('RoofTop', '7d7a75', .9, 0), ('Tiles', '45484f', .55, 0), ('Steel', '9aa0a6', .28, 1), ('Dark', '26282c', .5, 0), ('Pole', '8b8a86', .8, 0), ('White', 'f1f1ec', .6, 0), ('Kerb', 'b4b0a6', .8, 0), ('Pave', 'a39d92', .85, 0), ('Slot', '76736d', .85, 0), ('Tactile', 'e0ae2c', .7, 0), ('Yellow', 'f6b70f', .42, 0), ('Black', '17181b', .42, 0), ('Rail', '6d7278', .45, .6), ('Leaf', '3f7d3a', .7, 0), ('Leaf2', '5a9a45', .7, 0), ('Pot', 'a4553a', .7, 0), ('Red', 'd22b2b', .4, 0)): M[n] = material(n, c, rough=r, metal=me)
        M['Gold'] = material('Gold', 'ffcb2e', rough=.22, metal=.6, glow='ffb400', power=.42); M['GoldIn'] = material('GoldIn', 'ffe07a', rough=.3, metal=.5, glow='ffc020', power=.42); M['Lamp'] = material('Lamp', 'ffb060', glow='ff8a1e', power=7.); M['Bolt'] = material('Bolt', '6ff4ff', glow='22e6ff', power=3.2); M['BoltRim'] = material('BoltRim', 'ff3fb4', glow='ff2ba6', power=2.4)
        self.road(); self.world = bpy.data.objects.new('World', None); sc.collection.objects.link(self.world); self.total = float(self.dist[-1]) + 175
        self.lay(); self.buildings(); self.furniture(); self.obstacles(); self.coins(); self.hero(); self.sky(); self.camera_rig()

    def put(self, me, x=0, y=0, z=0, yaw=0, scale=1, parent=True, name=None):
        o = bpy.data.objects.new(name or me.name, me); o.location = P(x, y, z); o.rotation_euler = (0, 0, -yaw); o.scale = scale if hasattr(scale, '__len__') else (scale,) * 3; self.sc.collection.objects.link(o)
        if parent: o.parent = self.world
        return o

    def road(self):
        m = material('Road', tex='Road.jpg', rough=.78); self.M['Road'] = m

    def lay(self):
        M, T = self.M, self.total; s = Shape(); a = -14.; w = 4.7
        n = int((T - a) / 7) + 1
        for i in range(n): z = a + i * 7; s.face([(-w, 0, z), (w, 0, z), (w, 0, z + 7), (-w, 0, z + 7)], M['Road'], [(0, i), (1.34, i), (1.34, i + 1), (0, i + 1)])
        q = lambda x0, x1, z0, z1, mat, y=.006: s.face([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], mat)
        cross = [30 + 58 * i for i in range(int(T / 58) + 1)]
        for i in range(int((T - a) / 5)):
            z = a + i * 5
            if any(c - 3 < z < c + 5 for c in cross): continue
            q(-1.08, -.92, z, z + 2.3, M['White']); q(.92, 1.08, z, z + 2.3, M['White'])
        for x in (-3.55, 3.55): q(x - .06, x + .06, a, T, M['White'])
        for c in cross:
            for k in range(11): q(-4.3 + k * .8, -3.88 + k * .8, c, c + 3.2, M['White'], .007)
            q(-4.4, 4.4, c - 1.6, c - 1.3, M['White'], .007)
        for x in (1.42, 2.58):                                     # tram rails set in the road
            q(x - .13, x + .13, a, T, M['Slot'], .009); q(x - .045, x + .02, a, T, M['Steel'], .013); q(x + .02, x + .055, a, T, M['Black'], .012)
        for sg in (-1, 1):
            x0, x1 = sorted((sg * w, sg * (w + .22))); s.box((x0, 0, a), (x1, .16, T), M['Kerb']); x0, x1 = sorted((sg * (w + .22), sg * 7.6)); s.face([(x0, .15, a), (x1, .15, a), (x1, .15, T), (x0, .15, T)], M['Pave'])
            if self.wide: x2, x3 = sorted((sg * 7.6, sg * (self.wide[1] + .1))); s.face([(x2, .15, self.wide[0]), (x3, .15, self.wide[0]), (x3, .15, T), (x2, .15, T)], M['Pave'])
            for i in range(int((T - a) / 1.2)): z = a + i * 1.2; q(x0 if self.narrow(z) else min(x0, x2), x1 if self.narrow(z) else max(x1, x3), z, z + .025, M['Slot'], .153)
            for x in (5.9, 6.5, 7.1): q(sg * x - .012, sg * x + .012, a, T, M['Slot'], .153)
            for i in range(int((T - a) / .42)): z = a + i * .42; q(sg * 5.32 - .19, sg * 5.32 + .19, z, z + .38, M['Tactile'], .158)
        for i, z in enumerate(range(8, int(T), 27)):               # manholes
            x = (-2.2, .3, -.4)[i % 3]; r = .36; s.face([(x + r * math.cos(k * math.pi / 10), .008, z + r * math.sin(k * math.pi / 10)) for k in range(20)], M['Rail']); s.face([(x + .29 * math.cos(k * math.pi / 10), .010, z + .29 * math.sin(k * math.pi / 10)) for k in range(20)], M['Slot'])
        self.put(s.mesh('Ground'))

    def buildings(self):
        B = {n: building(n, self.M) for n in BUILD}; names = list(B)
        for sg, first in ((-1, ['Timber', 'Blue', 'Brick', 'Ramen', 'White', 'Cream', 'Ochre', 'Concrete']), (1, ['Ochre', 'Ramen', 'Concrete', 'White', 'Timber', 'Brick', 'Cream', 'Blue'])):
            z = -14.; i = 0; order = list(first)
            while z < self.total + 60:
                n = order[i % 8]; me, w = B[n]; i += 1
                if i % 8 == 0: last = order[-1]; self.rng.shuffle(order); order = order if order[0] != last else order[::-1]
                k = 1. if self.narrow(z) else self.wide[2]; w *= k; o = self.put(me, sg * (7.55 if k == 1 else self.wide[1]), .15, z + w / 2, scale=k); o.rotation_euler = (0, 0, math.pi / 2 if sg > 0 else -math.pi / 2); o.rotation_euler = (0, 0, {1: -math.pi / 2, -1: math.pi / 2}[sg]); z += w + self.rng.choice((.12, .12, .5))

    def furniture(self):
        M = self.M; s = Shape(); span = 21.; count = int(self.total / span) + 3; wires = []
        for i in range(count):
            z = -10 + i * span
            if not self.narrow(z + 21): break
            for sg in (-1, 1):
                x = sg * 5.02; h = 8.6; zz = z + (0 if sg < 0 else 9.); s.tube([(x, .1, zz), (x, h, zz)], .13, M['Pole'], 10); s.box((x - .85, h - .75, zz - .05), (x + .85, h - .62, zz + .05), M['Rail']); s.box((x - .7, h - 1.45, zz - .05), (x + .7, h - 1.34, zz + .05), M['Rail'])
                if i % 2: s.tube([(x + .32 * sg, h - 2.6, zz), (x + .32 * sg, h - 1.75, zz)], .24, M['Slot'], 12)
                s.tube([(x, 5.6, zz), (x - sg * 1.3, 6.0, zz)], .045, M['Rail']); s.box((x - sg * 1.75 if sg > 0 else x + 1.15, 5.93, zz - .12), (x - sg * 1.15 if sg > 0 else x + 1.75, 6.03, zz + .12), M['White'])
                for dx, dy in ((-.75, -.6), (-.1, -.6), (.75, -.6), (.6, -1.33), (-.6, -1.33)): wires.append(((x + dx, h + dy, zz), (x + dx, h + dy, zz + span), .55))
                if i % 3 == 1: wires.append(((x, h - .7, zz), (-x, h - .5, zz + 9), .7))
            s.tube([(-5.02, 7.0, z), (5.02, 7.0, z + 9)], .018, M['Black'], 4)
            wires.append(((2., 5.3, z), (2., 5.3, z + span), .06))
        for a, b, sag in wires:
            pts = [tuple(a[k] + (b[k] - a[k]) * t - (4 * sag * t * (1 - t) if k == 1 else 0) for k in range(3)) for t in np.linspace(0, 1, 9)]; s.tube(pts, .016, M['Black'], 4)
        for sg in (-1, 1):                                         # guard rails and planters
            z = -12.
            while z < self.total and self.narrow(z + 6):
                x = sg * 4.98; L = 5.6
                if self.rng.random() < .62:
                    for k in range(4): s.tube([(x, .15, z + k * L / 3), (x, 1.0, z + k * L / 3)], .035, M['White'])
                    for y in (1.0, .62): s.tube([(x, y, z), (x, y, z + L)], .035, M['White'])
                else:
                    for k in range(2):
                        c = Vector((sg * 5.75, .15, z + 1 + k * 2.6)); s.box((c.x - .28, .15, c.z - .45), (c.x + .28, .55, c.z + .45), M['Pot'])
                        for _ in range(46):
                            a = self.rng.random() * 6.28; r = self.rng.random() * .34; y = .5 + self.rng.random() * .75; p = Vector((c.x + r * math.cos(a), y, c.z + r * 1.4 * math.sin(a))); d = Vector((self.rng.uniform(-1, 1), self.rng.uniform(.1, 1), self.rng.uniform(-1, 1))).normalized() * .22; e = d.cross(Vector((self.rng.uniform(-1, 1), .3, 1))).normalized() * .07; s.face([p, p + d * .5 + e, p + d, p + d * .5 - e], M['Leaf'] if self.rng.random() < .5 else M['Leaf2'])
                z += L + self.rng.uniform(.5, 3.4)
        self.put(s.mesh('Furniture'))

    def at(self, time): return float(np.interp(time, self.t, self.dist))

    def barrier(self):
        s = Shape(); M = self.M; s.box((-.86, .52, -.05), (.86, .98, .05), M['Yellow'])
        for i in range(6):
            x = -.98 + i * .34; pts = [(x, .52), (x + .17, .52), (x + .37, .98), (x + .20, .98)]; pts = [(max(-.86, min(.86, a)), b) for a, b in pts]; s.face([(a, b, -.054) for a, b in pts], M['Black'])
        for x in (-.72, .72): s.box((x - .04, 0, -.32), (x + .04, .07, .32), M['Rail']); s.box((x - .04, 0, -.04), (x + .04, .98, .04), M['Rail']); s.tube([(x, .98, 0), (x, 1.04, 0)], .05, M['Black'], 8); s.tube([(x, 1.04, 0), (x, 1.20, 0)], .075, M['Lamp'], 12); s.face([(x + .075 * math.cos(k * math.pi / 6), 1.2, .075 * math.sin(k * math.pi / 6)) for k in range(12)], M['Lamp'])
        s.box((-.8, .24, -.03), (.8, .33, .03), M['Yellow']); return s.mesh('Barrier')

    def gate(self):
        s = Shape(); M = self.M
        for x in (-1.0, 1.0): s.box((x - .07, 0, -.07), (x + .07, 2.55, .07), M['Yellow']); s.box((x - .2, 0, -.25), (x + .2, .1, .25), M['Rail'])
        s.box((-1.0, 1.42, -.06), (1.0, 1.86, .06), M['Yellow'])
        for i in range(8):
            x = -1.1 + i * .3; pts = [(max(-1., min(1., a)), b) for a, b in ((x, 1.42), (x + .15, 1.42), (x + .33, 1.86), (x + .18, 1.86))]; s.face([(a, b, -.064) for a, b in pts], M['Black'])
        s.box((-1.0, 1.98, -.04), (1.0, 2.5, .04), M['White']); s.box((-.93, 2.04, -.05), (.93, 2.44, -.03), M['Red']); s.face([(-.22, 2.34, -.055), (.22, 2.34, -.055), (0, 2.12, -.055)], M['White']); return s.mesh('Gate')

    def obstacles(self):
        b = self.barrier(); g = self.gate(); lamp = lambda t, x: self.put(b, x, 0, self.at(t))
        lanes = self.lanes = self.t[-1] < 9                        # the short run that is all lane changes
        for t, x in ((1.32, 0), (2.32, -2), (3.22, 0), (5.60, -2), (6.50, 0)) if lanes else ((1.98, 0), (3.23, -2), (4.52, -2), (8.93, 2), (8.15, 0)): lamp(t, x)
        far = self.at(11.99)
        if not lanes and not os.environ.get('NO_GATE'): self.put(g, 0, 0, self.at(5.38))      # rendered both ways, so it can fade as it passes the camera
        for d, x in ((26, 0), (52, -2), (78, 0), (104, -2)): self.put(b, x, 0, far + d)
        before = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=A + 'Tram.glb'); new = set(bpy.data.objects) - before; src = next(o for o in new if o.type == 'MESH'); me = src.data; me.transform(src.matrix_world)
        for o in new: bpy.data.objects.remove(o)
        co = np.zeros(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); lo, hi = co.min(0), co.max(0); k = 2.12 / (hi[1] - lo[1]); self.tram_mesh = me; self.tram_scale = k
        for v in me.vertices: v.co = (v.co - Vector(((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]))) * k
        self.trams = []; self.tram_len = (hi[0] - lo[0]) * k
        for t, v in ((4.42, 7.), (7.42, 8.), (10.4, 6.)) if lanes else ((2.45, 7.), (10.75, 8.), (13.6, 6.)):          # passes the hero at t, driving towards him
            here = np.interp(t, self.t, self.dist) if t <= self.t[-1] else self.dist[-1] + (t - self.t[-1]) * 13; self.trams.append((self.put(me, 2, .04, 0, name='Tram'), here, t, v))

    def coins(self):
        def disc(r, r2, d, M):
            s = Shape(); n = 28; ring = lambda q, z: [(q * math.cos(2 * math.pi * k / n), q * math.sin(2 * math.pi * k / n), z) for k in range(n)]
            for sg in (-1, 1):
                o, o1, i1, i0 = ring(r, sg * d * .6), ring(r * .95, sg * d), ring(r2, sg * d), ring(r2 * .96, sg * d * .45)
                for a, b in ((o, o1), (o1, i1), (i1, i0)):
                    for k in range(n): s.face([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]], M['Gold'])
                s.face(i0, M['GoldIn']); bolt = [(.03, .17), (-.11, -.02), (-.01, -.02), (-.04, -.17), (.11, .03), (.01, .03)]; s.face([(x, y, sg * d * .95) for x, y in bolt], M['Gold'])
            a, b = ring(r, -d * .6), ring(r, d * .6)
            for k in range(n): s.face([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]], M['Gold'])
            return s.mesh('Coin')
        me = disc(.36, .27, .055, self.M); times = [float(np.interp(d, self.dist, self.t)) for a, b in (((.2, .9), (1.3, 1.9), (2.25, 2.8), (3.15, 3.75), (4.4, 4.65), (4.85, 5.2), (5.55, 6.1), (6.45, 6.9), (7.25, 7.65)) if self.lanes else ((.35, 1.5), (1.95, 3.62), (4.4, 4.95), (5.95, 6.45), (6.75, 7.6), (7.95, 9.45), (10.2, 11.95))) for d in np.arange(self.at(a), self.at(b), 2.1)]; self.coin = []
        for t in times: x = round(float(np.interp(t + .12, self.t, self.lane)) / 2) * 2; y = 1.0 + float(np.interp(t, self.t, self.high)); self.coin.append((self.put(me, x, y, self.at(t)), t, x, y))
        far = self.at(11.99)
        for k in range(14): self.coin.append((self.put(me, 0 if k > 6 else -2, 1., far + 4 + k * 2.2 + (12 if k > 6 else 0)), 99, 0, 1.))
        s = Shape(); pts = [(.10, .52), (-.32, -.08), (-.04, -.08), (-.12, -.52), (.32, .12), (.05, .12)]
        for k, d, mt in ((1.22, .05, 'BoltRim'), (1., .10, 'Bolt')):
            for sg in (-1, 1): s.face([(x * k, y * k, sg * d) for x, y in pts], self.M[mt])
            for a, b in zip(pts, pts[1:] + pts[:1]): s.face([(a[0] * k, a[1] * k, -d), (b[0] * k, b[1] * k, -d), (b[0] * k, b[1] * k, d), (a[0] * k, a[1] * k, d)], self.M[mt])
        self.bolt = (self.put(s.mesh('BoltPickup'), -2 if self.lanes else 0, 1.25, self.at(4.7 if self.lanes else 6.5)), 4.7 if self.lanes else 6.5)

    def hero(self):
        m = bpy.data.materials.new('Hero'); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']; L = nt.links.new
        def tex(f, d): t = nt.nodes.new('ShaderNodeTexImage'); t.image = image(f, d); return t.outputs[0]
        L(tex('T_Hero_Color.jpg', False), b.inputs['Base Color']); s = nt.nodes.new('ShaderNodeSeparateColor'); L(tex('T_Hero_ORM.jpg', True), s.inputs[0]); L(s.outputs[1], b.inputs['Roughness']); n = nt.nodes.new('ShaderNodeNormalMap'); L(tex('T_Hero_Normal.jpg', True), n.inputs['Color']); L(n.outputs[0], b.inputs['Normal'])
        me = bpy.data.meshes.new('Hero'); me.from_pydata(skin(self.R[0]).tolist(), [], H['tri'].tolist()); me.uv_layers.new().data.foreach_set('uv', H['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.materials.append(m); me.update(); self.hero_mesh = me; self.hero_ob = self.put(me, parent=False)

    def sky(self):
        sc = self.sc; w = bpy.data.worlds.new('W'); sc.world = w; w.use_nodes = True; bg = w.node_tree.nodes['Background']; bg.inputs[0].default_value = lin('b4d4f4'); bg.inputs[1].default_value = 1.35
        s = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN')); s.data.energy = 4.6; s.data.color = (1, .95, .86); s.data.angle = .02; d = Vector(P(.34, -1.05, .52)); s.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler(); sc.collection.objects.link(s)
        m = bpy.data.materials.new('Sky'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); t = nt.nodes.new('ShaderNodeTexImage'); t.image = image('Sky.jpg'); e = nt.nodes.new('ShaderNodeEmission'); o = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(t.outputs[0], e.inputs[0]); nt.links.new(e.outputs[0], o.inputs[0])
        g = Shape(); W, h, z = 260., 146., 240.; t.extension = 'EXTEND'; g.face([(-W, 0, z), (W, 0, z), (W, h * 2.6, z), (-W, h * 2.6, z)], m, [(-.5, 0), (1.5, 0), (1.5, 2.6), (-.5, 2.6)])
        o = self.put(g.mesh('Sky'), 0, -6, 0, parent=False); o.visible_shadow = o.visible_diffuse = o.visible_glossy = False; self.sky_ob = o

    def camera_rig(self):
        c = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam')); self.sc.collection.objects.link(c); self.sc.camera = c; c.data.sensor_fit = 'VERTICAL'; c.data.clip_end = 900; c.data.clip_start = .1; self.cam = c; n = len(self.R); dt = 1 / self.fps
        x = y = 0.; f = 60.; roll = 0.; self.shots = []                 # springs: the camera arrives a little after the hero
        for i in range(n):
            r = self.R[i]; dash = r[3]
            for _ in range(4): h = dt / 4; x += (r[4] * .78 - x) * (1 - math.exp(-7 * h)); y += (r[5] * .42 - y) * (1 - math.exp(-9 * h)); f += (60 + 17 * dash - f) * (1 - math.exp(-5 * h)); roll += ((r[4] * .78 - x) * 1.6 - roll) * (1 - math.exp(-8 * h))
            shake = .012 * dash * math.sin(i * 2.9) + .010 * math.sin(4 * math.pi * r[7]); self.shots.append(((x, 2.95 + y - .45 * dash + shake, -4.7 + .95 * dash), (x * .92, 1.55 + y * .8 + .1 * dash, 4.2), f, roll))

    def view(self, i):
        (x, y, z), (a, b, c), f, roll = self.shots[i]; p = Vector(P(x, y, z)); d = Vector(P(a, b, c)) - p; q = d.to_track_quat('-Z', 'Y').to_matrix().to_4x4() @ Matrix.Rotation(math.radians(-roll), 4, 'Z'); return Matrix.Translation(p) @ q, f

    def pose(self, i):
        """Sets everything for frame i. The street moves and is blurred; the hero stays sharp."""
        sc = self.sc; r = self.R[i]; T, D = float(r[0]), float(r[1]); v = float(r[2]); f = 10
        def move(o, z0, z1):
            for fr, z in ((f - 1, z0), (f + 1, z1)): o.location[0] = z; o.keyframe_insert('location', index=0, frame=fr)
        for o in [self.world] + [t[0] for t in self.trams]: o.animation_data_clear()
        step = v / self.fps; move(self.world, -(D - step), -(D + step))
        for o, here, t, tv in self.trams: o.rotation_euler = (0, 0, math.pi * self.tram_flip); z = here + (t - T) * tv + self.tram_len / 2; move(o, z + tv / self.fps, z - tv / self.fps)
        for o in [self.world] + [t[0] for t in self.trams]:
            act = o.animation_data.action
            for fc in (act.fcurves if hasattr(act, 'fcurves') else act.layers[0].strips[0].channelbags[0].fcurves):
                for k in fc.keyframe_points: k.interpolation = 'LINEAR'
        for k, (o, t, x, y) in enumerate(self.coin): o.hide_render = bool(T >= t - .02); o.rotation_euler = (0, 0, T * 3.6 + k * .35)
        o, t = self.bolt; o.hide_render = bool(T >= t); o.location[2] = 1.25 + .08 * math.sin(T * 5); o.rotation_euler = (0, 0, T * 2.6)
        self.hero_mesh.vertices.foreach_set('co', skin(r).reshape(-1)); self.hero_mesh.update(); m, fov = self.view(i); self.cam.matrix_world = m; self.cam.data.angle = math.radians(fov); sc.frame_set(f)
    tram_flip = 0
