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

def nodes(name):
    m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree; return m, n, n.nodes['Principled BSDF'], n.links.new
def image(n, f, nc=False): i = n.nodes.new('ShaderNodeTexImage'); i.image = bpy.data.images.load(os.path.join(ART, 'World', f), check_existing=True); i.image.colorspace_settings.name = 'Non-Color' if nc else 'sRGB'; return i
def mixc(n, a, b, f, mode='MIX'):
    x = n.nodes.new('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = mode
    for k, v in ((0, f), (6, a), (7, b)):
        if isinstance(v, (int, float, tuple)): x.inputs[k].default_value = v
        else: n.links.new(v, x.inputs[k])
    return x.outputs[2]
def boxmap(n, f, size): i = image(n, f); i.projection = 'BOX'; i.projection_blend = .3; g = n.nodes.new('ShaderNodeNewGeometry'); v = n.nodes.new('ShaderNodeVectorMath'); v.operation = 'SCALE'; v.inputs[3].default_value = 1 / size; n.links.new(g.outputs['Position'], v.inputs[0]); n.links.new(v.outputs[0], i.inputs[0]); return i.outputs[0]
def material(k, mood):
    k = k.replace('_Near', '')
    if k in PBR: m, n, p, l = nodes(k); l(image(n, f'T_{k}_Color.jpg').outputs[0], p.inputs['Base Color']); p.inputs['Roughness'].default_value = .8; nm = n.nodes.new('ShaderNodeNormalMap'); l(image(n, f'T_{k}_Normal.jpg', True).outputs[0], nm.inputs[1]); l(nm.outputs[0], p.inputs['Normal']); [(l(image(n, f'T_{k}_Color.jpg').outputs[0], p.inputs['Emission Color']), setattr(p.inputs['Emission Strength'], 'default_value', .9)) for _ in range(k == 'Crystal')]; return m
    m, n, p, l = nodes(k); v = n.nodes.new('ShaderNodeVertexColor'); v.layer_name = 'Col'; c = v.outputs[0]; p.inputs['Roughness'].default_value = .85
    if k == 'Land': s = n.nodes.new('ShaderNodeSeparateColor'); l(c, s.inputs[0]); r = mixc(n, boxmap(n, 'T_Cliff.jpg', 9), (.40, .34, .62, 1), s.outputs[1], 'MULTIPLY'); g = mixc(n, r, boxmap(n, 'T_Grass.jpg', 7), s.outputs[0]); l(mixc(n, g, s.outputs[2], .6, 'MULTIPLY'), p.inputs[0])
    elif k == 'Road': l(mixc(n, image(n, 'T_Road.jpg').outputs[0], c, 1., 'MULTIPLY'), p.inputs[0])
    elif k in ('Marble', 'Rock'): l(mixc(n, c, boxmap(n, 'T_Cliff.jpg', 3.5 if k == 'Marble' else 8), .5 if k == 'Marble' else 1., 'MULTIPLY'), p.inputs[0])
    elif k == 'Plaster': l(mixc(n, c, boxmap(n, 'T_Marble.jpg', 6.), .22, 'MULTIPLY'), p.inputs[0])
    elif k in ('Gold', 'Bronze'): l(c, p.inputs[0]); p.inputs['Metallic'].default_value = .9; p.inputs['Roughness'].default_value = .35
    elif k in ('Glow', 'Glass'): l(c, p.inputs[0]); l(c, p.inputs['Emission Color']); p.inputs['Emission Strength'].default_value = 2.5 if k == 'Glow' else .8
    elif k == 'Sky': e = n.nodes.new('ShaderNodeEmission'); l(mixc(n, image(n, 'T_SkyGold.jpg').outputs[0], image(n, 'T_SkyStorm.jpg').outputs[0], mood), e.inputs[0]); l(e.outputs[0], n.nodes['Material Output'].inputs[0])
    elif k == 'Sea': s = n.nodes.new('ShaderNodeSeparateColor'); l(c, s.inputs[0]); w = mixc(n, (.01, .13, .20, 1), (.03, .48, .48, 1), s.outputs[1]); f = n.nodes.new('ShaderNodeMath'); f.operation = 'MULTIPLY'; fo = image(n, 'T_Sea_Foam.jpg', True); fs = n.nodes.new('ShaderNodeSeparateColor'); l(fo.outputs[0], fs.inputs[0]); l(fs.outputs[0], f.inputs[0]); l(s.outputs[0], f.inputs[1]); l(mixc(n, w, (.9, .97, 1, 1), f.outputs[0]), p.inputs[0]); p.inputs['Roughness'].default_value = .12; nm = n.nodes.new('ShaderNodeNormalMap'); nm.inputs[0].default_value = .45; l(image(n, 'T_Sea_Normal.jpg', True).outputs[0], nm.inputs[1]); l(nm.outputs[0], p.inputs['Normal'])
    elif k == 'Window':      # lit behind her and a little way ahead, each pane in its own moment
        s = n.nodes.new('ShaderNodeSeparateColor'); l(c, s.inputs[0]); g = n.nodes.new('ShaderNodeNewGeometry'); x = n.nodes.new('ShaderNodeSeparateXYZ'); l(g.outputs['Position'], x.inputs[0]); a = n.nodes.new('ShaderNodeMath'); a.operation = 'MULTIPLY_ADD'; l(s.outputs[0], a.inputs[0]); a.inputs[1].default_value = 34; l(x.outputs[0], a.inputs[2]); b = n.nodes.new('ShaderNodeMath'); b.operation = 'LESS_THAN'; l(a.outputs[0], b.inputs[0]); b.inputs[1].default_value = HERE[0] + 62; l(mixc(n, (.02, .04, .09, 1), (1., .55, .16, 1), b.outputs[0]), p.inputs[0]); l(mixc(n, (.01, .02, .05, 1), (1., .50, .13, 1), b.outputs[0]), p.inputs['Emission Color']); p.inputs['Emission Strength'].default_value = 1.9
    elif k == 'Feather': l(c, p.inputs[0]); l(c, p.inputs['Emission Color']); p.inputs['Emission Strength'].default_value = .45
    elif k == 'Wave': l(c, p.inputs[0]); p.inputs['Roughness'].default_value = .12
    elif k in ('Border', 'Mosaic', 'Shield'): l(mixc(n, image(n, f'T_{k}.jpg').outputs[0], c, 1., 'MULTIPLY'), p.inputs[0]); p.inputs['Roughness'].default_value = .35
    elif k in ('Far', 'Falls'):
        e, t, x = (n.nodes.new('ShaderNode' + q) for q in ('Emission', 'BsdfTransparent', 'MixShader')); i = image(n, 'T_Mountains.png' if k == 'Far' else 'T_Falls.jpg'); l(mixc(n, i.outputs[0], (.62, .58, .66, 1) if k == 'Far' else (.9, .97, 1, 1), .45), e.inputs[0]); l(i.outputs[1] if k == 'Far' else i.outputs[0], x.inputs[0]); l(t.outputs[0], x.inputs[1]); l(e.outputs[0], x.inputs[2]); l(x.outputs[0], n.nodes['Material Output'].inputs[0])
    else: l(c, p.inputs[0])
    return m
PBR = ('Goddess', 'Colossus', 'Temple', 'Olive', 'Boulder', 'Coral', 'Crystal', 'Dolphin', 'Fallen', 'Mast', 'DarkColumn', 'Garland', 'Yardarm', 'Lintel', 'Lion', 'Treasure', 'Seahorse', 'Tripod', 'Thunder', 'Amphora'); MESHES = {}; HERE = [0.]
def world(eye, mood, g):
    MESHES.clear(); HERE[0] = float(g['heroat'][2]) if 'heroat' in g else 0.; mats = {}; W = os.path.join(ART, 'Work')
    def get(n):
        if n not in MESHES:
            d = np.load(os.path.join(W, f'mesh_SM_{n}.npz')); me = bpy.data.meshes.new(n); me.from_pydata(B(d['pos']).tolist(), [], d['tri'].tolist()); L = d['tri'].ravel(); me.uv_layers.new().data.foreach_set('uv', d['uv'][L].ravel()); me.color_attributes.new('Col', 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', np.c_[d['col'][L] ** 2.2 if n[:4] not in ('Land', 'Sea') else d['col'][L], np.ones(len(L))].astype(np.float32).ravel()); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.polygons.foreach_set('material_index', d['mat'].astype(np.int32))
            for k in d['slots']: k = str(k); mats.setdefault(k, None); mats[k] = mats[k] or material(k, mood); me.materials.append(mats[k])
            me.set_sharp_from_angle(angle=math.radians(45)); MESHES[n] = me
        return MESHES[n]
    def drop(n): o = bpy.data.objects.new(n, get(n)); bpy.context.scene.collection.objects.link(o); return o
    for f in sorted(os.listdir(W)):
        if f.startswith(('mesh_SM_Land', 'mesh_SM_Road', 'mesh_SM_Sea', 'mesh_SM_Mount', 'mesh_SM_Sky')):
            if f[8:12] in ('Land', 'Road'): q = np.load(os.path.join(W, f))['pos'][:, [0, 2]]; gap = np.maximum(0, np.maximum(q.min(0) - (eye[0], eye[2]), (eye[0], eye[2]) - q.max(0))); far = math.hypot(*gap)
            else: far = 0
            if far > (1100 if 'Road' in f else 2600): continue      # too far off to be seen
            o = drop(f[8:-4]); o.visible_shadow = 'Sky' not in f
            if 'Mount' in f: o.location = B(np.array([eye[0] - 30., 0., eye[2] - 850.]))[0]      # the far ranges go along with her, as in the game
            if 'Sky' in f: o.location = B(np.array([eye[0], 0., eye[2]]))[0]
    for r in open(os.path.join(ROOT, 'Content', 'LastTorch', 'Data', 'Scenery.txt')):
        k, *v = r.split(); v = list(map(float, v)); far = math.hypot(v[0] - eye[0], v[2] - eye[2])
        if far > (70 if k in ('GrassA', 'GrassB', 'Poppy', 'Daisy', 'Iris') else 900 if k not in ('Temple', 'Colossus') else 4000): continue
        o = drop(k); o.location = B(np.array(v[:3]))[0]; o.scale = (v[6],) * 3; cy, cp, cr = (Matrix.Rotation(math.radians(a), 4, x) for a, x in ((-v[3], 'Z'), (-v[4], 'Y'), (v[5], 'X'))); o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = (cy @ cp @ cr).to_quaternion()
    return drop
def fx(k, a, hide):
    d = np.array(a, np.float32).reshape(-1, 9)
    if not len(d): return
    me = bpy.data.meshes.new(k); me.from_pydata(B(d[:, :3]).tolist(), [], np.arange(len(d)).reshape(-1, 3).tolist()); me.uv_layers.new().data.foreach_set('uv', d[:, 7:].ravel()); me.color_attributes.new('Col', 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', np.c_[d[:, 3:6] ** 2.2, d[:, 6]].astype(np.float32).ravel()); m = bpy.data.materials.new(k); m.use_nodes = True; n = m.node_tree; l = n.links.new; v = n.nodes.new('ShaderNodeVertexColor'); v.layer_name = 'Col'; u = n.nodes.new('ShaderNodeUVMap'); s = n.nodes.new('ShaderNodeSeparateXYZ'); l(u.outputs[0], s.inputs[0])
    def op(o, *x):
        q = n.nodes.new('ShaderNodeMath'); q.operation = o
        for i, y in enumerate(x):
            if isinstance(y, (int, float)): q.inputs[i].default_value = y
            else: l(y, q.inputs[i])
        return q.outputs[0]
    if k == 'flame': U = op('FRACT', s.outputs[0]); Y = op('SUBTRACT', 1., s.outputs[1]); K = op('SUBTRACT', op('SUBTRACT', 1., op('DIVIDE', op('ABSOLUTE', op('SUBTRACT', op('MULTIPLY', U, 2.), 1.)), op('ADD', .02, op('MULTIPLY', .75, op('POWER', op('SUBTRACT', 1., Y), .8))))), op('MULTIPLY', Y, .5)); e = n.nodes.new('ShaderNodeEmission'); t = n.nodes.new('ShaderNodeBsdfTransparent'); x = n.nodes.new('ShaderNodeMixShader'); e.inputs[1].default_value = 1.; q = n.nodes.new('ShaderNodeValToRGB'); q.color_ramp.elements[0].color = (.9, .12, .01, 1); q.color_ramp.elements[1].color = (1, .9, .5, 1); q.color_ramp.elements[1].position = .6; l(K, q.inputs[0]); l(q.outputs[0], e.inputs[0]); l(op('GREATER_THAN', K, .01), x.inputs[0]); l(t.outputs[0], x.inputs[1]); l(e.outputs[0], x.inputs[2]); l(x.outputs[0], n.nodes['Material Output'].inputs[0]); me.materials.append(m); o = bpy.data.objects.new(k, me); bpy.context.scene.collection.objects.link(o); o.visible_shadow = o.visible_diffuse = o.visible_glossy = False; return
    cu, cv = op('SUBTRACT', s.outputs[0], .5), op('SUBTRACT', s.outputs[1], .5); r = op('MULTIPLY', op('ADD', op('MULTIPLY', cu, cu), op('MULTIPLY', cv, cv)), 4.); soft = op('POWER', op('MAXIMUM', op('SUBTRACT', 1., r), 0.), 1.6); al = op('MULTIPLY', v.outputs[1], soft); t = n.nodes.new('ShaderNodeBsdfTransparent'); e = n.nodes.new('ShaderNodeEmission'); l(v.outputs[0], e.inputs[0]); o_ = n.nodes['Material Output'].inputs[0]
    if k == 'glow': l(op('MULTIPLY', al, 2.2), e.inputs[1]); x = n.nodes.new('ShaderNodeAddShader'); l(t.outputs[0], x.inputs[0]); l(e.outputs[0], x.inputs[1]); l(x.outputs[0], o_)
    else: x = n.nodes.new('ShaderNodeMixShader'); l(al, x.inputs[0]); l(t.outputs[0], x.inputs[1]); l(e.outputs[0], x.inputs[2]); l(x.outputs[0], o_)
    me.materials.append(m); o = bpy.data.objects.new(k, me); bpy.context.scene.collection.objects.link(o); o.visible_shadow = o.visible_diffuse = o.visible_glossy = False
PICS = {}
def hud(im, f):
    """Draws a page list: V a triangle with a colour at each corner, P part of a painted picture, T a line of text."""
    from PIL import Image, ImageDraw, ImageFont
    w, h = im.size; k = w * 2 / 1080; L = np.asarray(im.convert('RGB').resize((w * 2, h * 2), Image.BILINEAR), np.float32).copy(); F = [os.path.join(ROOT, 'Content/LastTorch/Fonts', n) for n in ('CinzelDecorative-Black.ttf', 'AlegreyaSans-ExtraBold.ttf')]
    def over(x, y, rgba):      # colours 0..255, alpha 0..1, clipped to the page
        m, n = rgba.shape[:2]; x0, y0, x1, y1 = max(0, x), max(0, y), min(w * 2, x + n), min(h * 2, y + m)
        if x1 > x0 and y1 > y0: q = rgba[y0 - y:y1 - y, x0 - x:x1 - x]; a = q[..., 3:]; d = L[y0:y1, x0:x1]; d += (q[..., :3] - d) * a
    for line in open(f):
        a = line.rstrip('\n').split(' ')
        if a[0] == 'V':
            v = np.array(a[1:], np.float32).reshape(3, 6); p = v[:, :2] * k; c = v[:, 2:]; x0, y0 = np.maximum(0, np.floor(p.min(0))).astype(int); x1, y1 = np.minimum((w * 2, h * 2), np.ceil(p.max(0))).astype(int)
            e = (p[1, 0] - p[0, 0]) * (p[2, 1] - p[0, 1]) - (p[2, 0] - p[0, 0]) * (p[1, 1] - p[0, 1])
            if x1 <= x0 or y1 <= y0 or abs(e) < 1e-4 or c[:, 3].max() <= .002: continue
            X = np.arange(x0, x1, dtype=np.float32)[None] + .5; Y = np.arange(y0, y1, dtype=np.float32)[:, None] + .5; q = lambda i, j: ((p[i, 0] - X) * (p[j, 1] - Y) - (p[j, 0] - X) * (p[i, 1] - Y)) / e
            A, B = q(1, 2), q(2, 0); C = 1 - A - B; t = A[..., None] * c[0] + B[..., None] * c[1] + C[..., None] * c[2]; t[..., :3] *= 255; t[..., 3] *= (A >= 0) & (B >= 0) & (C > 0); over(x0, y0, t.clip(0, 255))
        elif a[0] == 'P':
            if a[1] not in PICS: PICS[a[1]] = Image.open(next(q for q in (os.path.join(ROOT, 'ArtSource/UI', f'UI_{a[1]}.{e}') for e in ('png', 'jpg')) if os.path.exists(q))).convert('RGBA')
            pic = PICS[a[1]]; W, H = pic.size; v = np.array(a[2:], float); x0, y0, x1, y1 = [round(q * k) for q in v[:4]]; n, m = x1 - x0, y1 - y0
            if n < 1 or m < 1: continue
            bx = (max(0, v[4] * W), max(0, v[5] * H), min(W, v[6] * W), min(H, v[7] * H)); t = np.asarray(pic.resize((n, m), Image.BILINEAR, box=bx, reducing_gap=2), np.float32) / (1, 1, 1, 255); C = v[8:].reshape(4, 4); s = np.linspace(0, 1, n)[None, :, None]; r = np.linspace(0, 1, m)[:, None, None]
            over(x0, y0, (t * ((C[0] * (1 - s) + C[1] * s) * (1 - r) + (C[3] * (1 - s) + C[2] * s) * r)).clip(0, 255).astype(np.float32))
        else:
            v = list(map(float, a[1:13])); S = ' '.join(a[13:]); font = ImageFont.truetype(F[int(v[2])], max(4, v[3] * k * .98)); st = round(v[8] * k); n = int(font.getlength(S)) + st * 2 + 24; m = int(v[3] * k * 1.7) + st * 2 + 8
            for fill, sw, al in ((v[9:12], st, v[7] ** 3), (v[4:7], 0, v[7])):
                if al > 0 and (sw or fill is not v[9:12]): t = Image.new('L', (n, m), 0); ImageDraw.Draw(t).text((n / 2, m / 2), S, font=font, fill=255, anchor='mm', stroke_width=sw); t = np.asarray(t, np.float32)[..., None] / 255 * al; over(round(v[0] * k - n / 2), round(v[1] * k - m / 2), np.concatenate([np.broadcast_to(np.array(fill, np.float32) * 255, t.shape[:2] + (3,)), t], 2).clip(0, 255))
    return Image.fromarray(L.clip(0, 255).astype(np.uint8)).resize((w, h), Image.LANCZOS)

def frame(path, out, w=540, h=960, samples=24):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; L = [l.split() for l in open(path)]; g = {l[0]: l[1:] for l in L}; f3 = lambda k: np.array(g[k][:3], float)
    for n in ('Hero', 'Griffin', 'Hydra', 'Talos'): D[n] if n in D else D.__setitem__(n, np.load(os.path.join(ART, 'Work', n + '.npz')))
    M = {n: mat(n, tex=f'T_{n}_Color.jpg') for n in ('Hero', 'Griffin', 'Hydra', 'Talos')}; stone, gold, red, blue, ember, sea = mat('stone', (.55, .5, .45)), mat('gold', (1, .6, .12), glow=3), mat('red', (.9, .1, .05), glow=1), mat('blue', (.3, .7, 1), glow=6), mat('ember', (1, .35, .05), glow=6), mat('sea', (.03, .2, .25), rough=.15)
    drop = world(f3('cam'), float(g['storm'][0]), g) if WORLD else None; ROADS = ('Cliffs', 'Ocean', 'Underworld', 'Cliffs', 'Harbour')
    r = []
    for l in L:
        k, a = l[0], l[1:]
        if k in ('hero', 'griffin'): big = None if k == 'hero' else float(a.pop(0)); q = np.array(a, float).reshape(-1, 7); n = k.title(); mesh(n, skin(D[n], q, big and [big] * len(q)), D[n]['tri'], M[n], D[n]['uv'])
        elif k == 'hydra': q = np.array(a, float).reshape(-1, 8); mesh('Hydra', skin(D['Hydra'], q, q[:, 7]), D['Hydra']['tri'], M['Hydra'], D['Hydra']['uv'])
        elif k == 'talos': q = np.array(a, float).reshape(-1, 7); o = mesh('Talos', skin(D['Talos'], q), D['Talos']['tri'], M['Talos'], D['Talos']['uv']); p_ = M['Talos'].node_tree.nodes['Principled BSDF']; p_.inputs['Metallic'].default_value = .45; p_.inputs['Roughness'].default_value = .5
        elif k in ('glow', 'dust', 'flame'): fx(k, a[1:], 0) if WORLD else None
        elif WORLD and k in ('torch', 'brazier', 'item'):
            n = {'torch': 'Torch', 'brazier': 'Brazier'}.get(k) or (('Low_', 'High_', 'Block_')[int(a[0])] + ROADS[int(a[1])] if int(a[0]) < 3 else [None, 'Bolt', 'Relic', 'Sandals', 'Trident', 'Shield'][int(a[0]) - 3]); q = np.array(a[3:] if k == 'item' else a, float)
            if n == 'Shield': y = np.array([0, 1., 0, 0]); q[:4] = [q[3] * y[0] + q[0] * y[3] + q[1] * y[2] - q[2] * y[1], q[3] * y[1] - q[0] * y[2] + q[1] * y[3] + q[2] * y[0], q[3] * y[2] + q[0] * y[1] - q[1] * y[0] + q[2] * y[3], q[3] * y[3] - q[0] * y[0] - q[1] * y[1] - q[2] * y[2]]
            if n: o = drop(n); o.scale = [{'Shield': 1.75, 'Sandals': 1.5}.get(n, 1.)] * 3; o.location = B(q[4:7])[0]; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = (q[3], -q[2], q[0], -q[1])
        elif k == 'prop': q = np.array(a[2:], float); o = drop(a[0][3:]); o.scale = [float(a[1])] * 3; o.location = B(q[4:7])[0]; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = (q[3], -q[2], q[0], -q[1])
        elif WORLD and k in ('fire', 'road'): pass
        elif k == 'torch': q = np.array(a, float); cyl(q, .045, .5, stone, .08); cyl(q, .11, .28, ember, .42)
        elif k == 'road': r.append(np.array(a, float))
        elif k == 'fire': q = np.array(a[1:], float); box(q, (4.2, .5 if a[0] == '0' else .55, .5), ember, .5 if a[0] == '0' else 1.9)
        elif k == 'item':
            t, lanes = int(a[0]), int(a[2]); q = np.array(a[3:], float); W = lanes * 1.05
            if t == 0: box(q, (W, .42, .42), stone, .42)
            elif t == 1: box(q, (W, .35, .4), stone, 1.75); box(q, (W, .2, .3), stone, 3)
            elif t == 2: box(q, (W, .95, .6), stone, .95)
            else: box(q, (.16,) * 3, [ember, blue, gold][t - 3], 0)
    R = np.array(r) if r else np.zeros((2, 7)) + [0, 0, 0, 1, 0, 0, 0]; X = np.array([rot(q[:4], np.array([1., 0, 0])) for q in R]); P = np.concatenate([R[:, 4:] - X * 4.6, R[:, 4:] + X * 4.6]); n = len(R)
    if not WORLD: mesh('road', P, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], mat('r', (.45, .42, .4))); bpy.ops.mesh.primitive_plane_add(size=3000, location=(f3('heroat')[2], 0, 0)); bpy.context.object.data.materials.append(sea)
    c = bpy.data.objects.new('c', bpy.data.cameras.new('c')); s.collection.objects.link(c); s.camera = c; eye, look = B(f3('cam'))[0], B(f3('look'))[0]; c.data.sensor_fit = 'VERTICAL'; c.data.angle = math.radians(float(g['fov'][0])); c.data.clip_end = 20000; c.matrix_world = Matrix.Translation(eye) @ Vector(look - eye).to_track_quat('-Z', 'Y').to_matrix().to_4x4() @ Matrix.Rotation(-float(g['roll'][0]), 4, 'Z')
    sc = np.array(g['suncol'], float); l = bpy.data.objects.new('s', bpy.data.lights.new('s', 'SUN')); l.data.energy = 3.4 * sc[3]; l.data.color = sc[:3]; l.data.angle = .02; s.collection.objects.link(l); l.rotation_mode = 'QUATERNION'; l.rotation_quaternion = Vector(B(f3('sun'))[0]).to_track_quat('Z', 'Y')
    w_ = bpy.data.worlds.new('w'); s.world = w_; w_.use_nodes = True; hz = np.array(g['haze'], float); w_.node_tree.nodes['Background'].inputs[0].default_value = (*((hz[:3] ** 2.2 * .5 + .22) if WORLD else (hz[:3] ** 2.2 * .6 + .15)), 1)
    s.render.engine = 'CYCLES'; s.cycles.samples = samples; s.cycles.use_denoising = False; s.cycles.max_bounces = 3; s.cycles.transparent_max_bounces = 256; s.cycles.use_fast_gi = True; s.render.resolution_x, s.render.resolution_y = w, h; s.view_settings.view_transform = 'Standard' if WORLD else 'AgX'; s.render.filepath = out; bpy.ops.render.render(write_still=True)

def cyl(q, r, d, m, up): bpy.ops.mesh.primitive_cone_add(radius1=r * .7, radius2=r, depth=d); o = bpy.context.object; place(o, q, up, m)
def box(q, half, m, up): bpy.ops.mesh.primitive_cube_add(size=2); o = bpy.context.object; o.scale = (half[2], half[0], half[1]); place(o, q, up, m)
def place(o, q, up, m): p = q[4:7] + rot(q[:4], np.array([0., up, 0])); o.location = B(p)[0]; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = (q[3], -q[2], q[0], -q[1]); o.data.materials.append(m)

D = {}; WORLD = '--world' in sys.argv
if __name__ == '__main__':
    from PIL import Image, ImageDraw
    a = [x for x in sys.argv[1:] if not x.startswith('--')]; out, files = a[0], a[1:]; ims = []
    for i, f in enumerate(files): t = f'{out}.{i}.png'; frame(f, t, 405, 720); im = Image.open(t).convert('RGB'); im = hud(im, f[:-4] + '.hud') if WORLD and '--clean' not in sys.argv else im; ImageDraw.Draw(im).text((6, 6), next(l[5:].strip() for l in open(f) if l.startswith('note')), fill=(255, 255, 255)); ims.append(im); os.remove(t)
    cols = min(5, len(ims)); rows = -(-len(ims) // cols); S = Image.new('RGB', (cols * 405, rows * 720)); [S.paste(im, (i % cols * 405, i // cols * 720)) for i, im in enumerate(ims)]; S.save(out)
