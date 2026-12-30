"""Renders the moments Tests/Preview.cpp wrote, from the same files Unreal imports, in the approved light.
These are Blender pictures of the game's real state (street, camera, figures, effects and pages), for checking without the engine.

    python3 Tools/render_preview.py <frames folder> <output folder> [names...]        W=<width> SPP=<samples> to change the size
"""
import bpy, json, math, os, sys, glob, numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); PROJECT = os.path.dirname(HERE); WORLD = os.path.join(PROJECT, 'ArtSource', 'World'); sys.path.insert(0, HERE)
bpy.ops.wm.read_factory_settings(use_empty=True)
import slice_scene as S
W = int(os.environ.get('W', 540)); H = W * 16 // 9
FRAMES, OUT = sys.argv[1], sys.argv[2]; ONLY = sys.argv[3:]
lin = lambda c: tuple(x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c[:3])
P = lambda v: Vector((v[2], -v[0], v[1]))                       # game axes -> Blender
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; c = sc.cycles; c.samples = int(os.environ.get('SPP', 14)); c.use_denoising = True; c.denoiser = 'OPENIMAGEDENOISE'; c.max_bounces = 2; c.diffuse_bounces = 1; c.glossy_bounces = 2; c.transparent_max_bounces = 96; c.caustics_reflective = c.caustics_refractive = False; c.sample_clamp_indirect = 3
sc.render.resolution_x, sc.render.resolution_y = W, H; sc.render.use_persistent_data = True; sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'; sc.view_settings.exposure = .35; sc.render.image_settings.file_format = 'PNG'


def paint():
    """The engine's M_InkPaint: colour on the corners, roughness and metal in U, glow in V."""
    m = S.material('Paint', 'ffffff'); nt = m.node_tree; N = nt.nodes.new; L = nt.links.new; b = nt.nodes['Principled BSDF']
    a = N('ShaderNodeVertexColor'); a.layer_name = 'Col'; g = N('ShaderNodeGamma'); g.inputs[1].default_value = float(os.environ.get('GAMMA', 1)); L(a.outputs[0], g.inputs[0]); L(g.outputs[0], b.inputs['Base Color']); L(g.outputs[0], b.inputs['Emission Color'])
    u = N('ShaderNodeUVMap'); s = N('ShaderNodeSeparateXYZ'); L(u.outputs[0], s.inputs[0]); k = N('ShaderNodeMath'); k.operation = 'MULTIPLY'; k.name = 'lamps'; L(s.outputs[1], k.inputs[0]); k1 = N('ShaderNodeMath'); k1.operation = 'MULTIPLY'; k1.name = 'shine'; L(s.outputs[1], k1.inputs[0]); big = N('ShaderNodeMath'); big.operation = 'GREATER_THAN'; big.inputs[1].default_value = 1; L(s.outputs[1], big.inputs[0]); mx = N('ShaderNodeMix'); L(big.outputs[0], mx.inputs[0]); L(k1.outputs[0], mx.inputs[2]); L(k.outputs[0], mx.inputs[3]); L(mx.outputs[0], b.inputs['Emission Strength'])
    q = N('ShaderNodeMath'); q.operation = 'GREATER_THAN'; q.inputs[1].default_value = 1.5; L(s.outputs[0], q.inputs[0]); L(q.outputs[0], b.inputs['Metallic'])
    d = N('ShaderNodeMath'); d.operation = 'MULTIPLY_ADD'; d.inputs[1].default_value = -2; L(q.outputs[0], d.inputs[0]); L(s.outputs[0], d.inputs[2]); L(d.outputs[0], b.inputs['Roughness']); return m


PICTURE = {}


def dye(colour):
    """The engine's outfit colours: whatever is clearly red on him takes the new colour."""
    i = PICTURE['Hero', 'Color']; a = np.zeros(len(i.pixels), np.float32); i.pixels.foreach_get(a) if 'plain' not in PICTURE else None; a = PICTURE.setdefault('plain', a); t = np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4).reshape(-1, 4)
    if colour is not None:
        st = lambda e0, e1, x: (lambda u: u * u * (3 - 2 * u))(np.clip((x - e0) / (e1 - e0), 0, 1)); r = t[:, 0]; o = t[:, 1:3].max(1); w = (st(.30, .10, o / np.maximum(r, .001)) * st(.01, .05, r))[:, None]; j = np.array(lin(colour)); t[:, :3] = t[:, :3] * (1 - w) + (j * r[:, None] * 1.7 + o[:, None] * .6) * w
    t = np.clip(t.reshape(-1), 0, 1); b = np.where(t <= .0031308, t * 12.92, 1.055 * t ** (1 / 2.4) - .055).astype(np.float32); b[3::4] = 1; i.pixels.foreach_set(b); i.update(); i.update_tag()


def windows(m, sheet):
    """Lights the panes painted in T_*_Lit; the Windows value turns them up."""
    nt = m.node_tree; N = nt.nodes.new; L = nt.links.new; b = nt.nodes['Principled BSDF']; t = b.inputs['Base Color'].links[0].from_socket; i = bpy.data.images.load(os.path.join(WORLD, f'T_{sheet}_Lit.jpg')); i.colorspace_settings.name = 'Non-Color'; p = N('ShaderNodeTexImage'); p.image = i
    def mul(a, k): x = N('ShaderNodeVectorMath'); x.operation = 'MULTIPLY'; L(a, x.inputs[0]); L(k, x.inputs[1]) if hasattr(k, 'links') else setattr(x.inputs[1], 'default_value', k); return x.outputs[0], x
    def add(a, k): x = N('ShaderNodeVectorMath'); x.operation = 'ADD'; L(a, x.inputs[0]); L(k, x.inputs[1]) if hasattr(k, 'links') else setattr(x.inputs[1], 'default_value', k); return x.outputs[0], x
    lit = mul(mul(add(mul(t, (1.6,) * 3)[0], (.3,) * 3)[0], p.outputs[0])[0], (0, 0, 0)); own = mul(t, (.34,) * 3); lit[1].name = 'windows'; own[1].name = 'lift'; L(add(lit[0], own[0])[0], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 1


def skin(who):
    m = bpy.data.materials.new(who); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']; L = nt.links.new
    def tex(k, data): i = PICTURE[who, k] = bpy.data.images.load(os.path.join(WORLD, f'T_{who}_{k}.jpg')); i.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; t = nt.nodes.new('ShaderNodeTexImage'); t.image = i; return t.outputs[0]
    L(tex('Color', False), b.inputs['Base Color']); s = nt.nodes.new('ShaderNodeSeparateColor'); L(tex('ORM', True), s.inputs[0]); L(s.outputs[1], b.inputs['Roughness']); n = nt.nodes.new('ShaderNodeNormalMap'); L(tex('Normal', True), n.inputs['Color']); L(n.outputs[0], b.inputs['Normal']); return m


def effect(name, add):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); N = nt.nodes.new; L = nt.links.new; a = N('ShaderNodeVertexColor'); a.layer_name = 'Col'; e = N('ShaderNodeEmission'); L(a.outputs[0], e.inputs[0]); t = N('ShaderNodeBsdfTransparent'); o = N('ShaderNodeOutputMaterial')
    u = N('ShaderNodeUVMap'); s = N('ShaderNodeSeparateXYZ'); L(u.outputs[0], s.inputs[0])
    if add:
        w = N('ShaderNodeMath'); w.operation = 'PINGPONG'; w.inputs[1].default_value = .5; L(s.outputs[0], w.inputs[0]); k = N('ShaderNodeMath'); k.operation = 'MULTIPLY'; L(w.outputs[0], k.inputs[0]); L(a.outputs[1], k.inputs[1]); k2 = N('ShaderNodeMath'); k2.operation = 'MULTIPLY'; k2.inputs[1].default_value = 9.; L(k.outputs[0], k2.inputs[0]); L(k2.outputs[0], e.inputs[1]); x = N('ShaderNodeAddShader'); L(e.outputs[0], x.inputs[0]); L(t.outputs[0], x.inputs[1])
    else:
        v = N('ShaderNodeVectorMath'); v.operation = 'DISTANCE'; v.inputs[1].default_value = (.5, .5, 0); L(u.outputs[0], v.inputs[0]); r = N('ShaderNodeMapRange'); r.interpolation_type = 'SMOOTHSTEP'; r.inputs[1].default_value = .5; r.inputs[2].default_value = .05; L(v.outputs['Value'], r.inputs[0]); k = N('ShaderNodeMath'); k.operation = 'MULTIPLY'; L(r.outputs[0], k.inputs[0]); L(a.outputs[1], k.inputs[1]); x = N('ShaderNodeMixShader'); L(k.outputs[0], x.inputs[0]); L(t.outputs[0], x.inputs[1]); L(e.outputs[0], x.inputs[2])
    L(x.outputs[0], o.inputs[0]); return m


M = {'Paint': paint(), 'Road': S.material('Road', tex='Road.jpg', rough=.78), 'Glow': effect('Glow', True), 'Dust': effect('Dust', False)}
for f in ('Facades', 'Facades2'): M[f] = S.material(f, tex=f + '.jpg', rough=.62, lift=.34); M[f + 'Cut'] = S.material(f + 'Cut', tex=f + '.jpg', rough=.7, alpha=f + '_Cut.png', lift=.34)
for f in ('Facades', 'Facades2', 'FacadesCut', 'Facades2Cut'): windows(M[f], f.replace('Cut', ''))
for w in ('Hero', 'Crew', 'Tram'): M[w] = skin(w)
MESH = {}
for f in sorted(glob.glob(os.path.join(WORLD, 'SM_*.fbx'))):
    n = os.path.basename(f)[3:-4]; before = set(bpy.data.objects)
    if n == 'Sky': continue
    bpy.ops.import_scene.fbx(filepath=f); new = set(bpy.data.objects) - before; o = next(x for x in new if x.type == 'MESH'); me = o.data; me.transform(o.matrix_world); MESH[n] = me
    for i, m in enumerate(me.materials): me.materials[i] = M[m.name.split('.')[0]]
    for x in new: bpy.data.objects.remove(x)
BODY = {}
for who in ('Hero', 'Crew'):
    h = dict(np.load(os.path.join(PROJECT, 'ArtSource', 'Polished', who + '.npz'))); me = bpy.data.meshes.new(who); me.from_pydata(np.zeros_like(h['pos']).tolist(), [], h['tri'].tolist()); me.uv_layers.new().data.foreach_set('uv', h['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.materials.append(M[who]); BODY[who] = (h, me)
T = type('Lights', (), {'sc': sc, 'put': S.Street.put, 'world': None}); lights = T(); S.Street.sky(lights)
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.sensor_fit = 'VERTICAL'; cam.data.clip_end = 900
live = []


def put(name, at, spin=0., tilt=0., scale=1.):
    o = bpy.data.objects.new(name, MESH[name]); o.location = P(at); o.rotation_euler = (0, math.radians(tilt), -math.radians(spin)); o.scale = (scale,) * 3; sc.collection.objects.link(o); live.append(o)


def figure(who, f):
    if not f['visible']: return
    h, me = BODY[who]; q = np.array(f['joints']); v = h['pos']; out = np.zeros_like(v)
    for k in range(4):
        b = h['bone'][:, k]; w = h['weight'][:, k:k + 1]; r = v - h['joints'][b]; u = q[b, :3]; t = 2 * np.cross(u, r); out += w * (r + q[b, 3:4] * t + np.cross(u, t) + q[b, 4:7])
    me.vertices.foreach_set('co', np.c_[out[:, 2], -out[:, 0], out[:, 1]].astype(np.float32).reshape(-1)); me.update(); o = bpy.data.objects.new(who, me); sc.collection.objects.link(o); live.append(o)


def triangles(name, data):
    if not data: return
    a = np.array(data, np.float32).reshape(-1, 9); n = len(a); me = bpy.data.meshes.new(name); me.from_pydata(np.c_[a[:, 2], -a[:, 0], a[:, 1]].tolist(), [], np.arange(n).reshape(-1, 3).tolist()); me.uv_layers.new().data.foreach_set('uv', a[:, 7:9].reshape(-1))
    col = a[:, 3:7].copy(); col[:, :3] **= 2.2; me.color_attributes.new('Col', 'FLOAT_COLOR', 'CORNER').data.foreach_set('color', col.reshape(-1)); me.materials.append(M[name]); o = bpy.data.objects.new(name, me); o.visible_shadow = o.visible_diffuse = o.visible_glossy = False; sc.collection.objects.link(o); live.append(o)


FONTS = [os.path.join(PROJECT, 'Content', 'InkRun', 'Fonts', f) for f in ('Bangers-Regular.ttf', 'PatrickHand-Regular.ttf')]
SS = 2


def page(img, draw):
    """Composites the draw list, supersampled. Triangles are grouped by colour so flat fills have no seams."""
    k = W * SS / 1080; img = img.resize((W * SS, H * SS), Image.LANCZOS).convert('RGB'); c8 = lambda c: tuple(int(round(max(0, min(1, x)) * 255)) for x in c)
    for d in draw:
        if 'v' in d:
            v = d['v']; tris = [[v[i + 6 * n:i + 6 * n + 6] for n in range(3)] for i in range(0, len(v), 18)]; i = 0
            while i < len(tris):
                col = tris[i][0][2:]; flat = all(t[2:] == col for t in tris[i]); j = i + 1
                if flat:
                    while j < len(tris) and all(t[2:] == col for t in tris[j]): j += 1
                    if col[3] > .999:
                        dr = ImageDraw.Draw(img)
                        for t in tris[i:j]: dr.polygon([(t[n][0] * k, t[n][1] * k) for n in range(3)], fill=c8(col[:3]))
                    elif col[3] > .003:
                        mk = Image.new('L', img.size, 0); dr = ImageDraw.Draw(mk)
                        for t in tris[i:j]: dr.polygon([(t[n][0] * k, t[n][1] * k) for n in range(3)], fill=int(col[3] * 255))
                        img.paste(Image.new('RGB', img.size, c8(col[:3])), (0, 0), mk)
                else:                                          # gradient triangles of one colour share a mask, so their seams do not show
                    rgb = c8(tris[i][0][2:5]); mk = Image.new('L', img.size, 0); dr = ImageDraw.Draw(mk); j = i
                    while j < len(tris) and c8(tris[j][0][2:5]) == rgb:
                        t = tris[j]; dr.polygon([(t[n][0] * k, t[n][1] * k) for n in range(3)], fill=int(sum(p[5] for p in t) / 3 * 255)); j += 1
                    img.paste(Image.new('RGB', img.size, rgb), (0, 0), mk)
                i = max(j, i + 1)
        else:
            f = ImageFont.truetype(FONTS[d['f']], max(4, d['s'] * k)); o = int(round(d['o'] * k)); wd = f.getlength(d['t']); asc, desc = f.getmetrics(); pad = o + 6; tile = Image.new('RGBA', (int(wd) + pad * 2 + 8, asc + desc + pad * 2), (0, 0, 0, 0))
            ImageDraw.Draw(tile).text((pad, pad), d['t'], font=f, fill=c8(d['c']), stroke_width=o, stroke_fill=(16, 20, 52, int(d['c'][3] * 255)))
            if d['d']: tile = tile.rotate(-d['d'], expand=True, resample=Image.BICUBIC)
            img.paste(tile, (int(d['x'] * k - tile.width / 2), int(d['y'] * k - tile.height / 2)), tile)
    return img.resize((W, H), Image.LANCZOS)


def light(m):
    """Sun, sky light, haze and lamps of the moment."""
    s = bpy.data.objects['Sun']; s.data.energy = m['power']; s.data.color = lin(m['sun']); s.rotation_euler = P(m['to']).to_track_quat('-Z', 'Y').to_euler(); bg = sc.world.node_tree.nodes['Background']; bg.inputs[0].default_value = (*lin(m['ambient']), 1); bg.inputs[1].default_value = m['fill']
    for x in M.values():
        for n in x.node_tree.nodes:
            if n.type == 'EMISSION' and x.name.split('.')[0] not in ('Glow', 'Dust'): n.inputs[0].default_value = (*lin(m['haze']), 1)
            if n.name == 'lamps': n.inputs[1].default_value = m['lamps']
            if n.name == 'shine': n.inputs[1].default_value = min(1, max(.42, m['power'] / 4.6))
            if n.name == 'lift': n.inputs[1].default_value = (m['lift'],) * 3
            if n.name == 'windows': n.inputs[1].default_value = tuple(c * 3.2 * m['windows'] for c in (1., .42, .10))
    nt = bpy.data.materials['Sky'].node_tree; e = next(n for n in nt.nodes if n.type == 'EMISSION'); x = nt.nodes.get('tint')
    if not x: x = nt.nodes.new('ShaderNodeVectorMath'); x.name = 'tint'; x.operation = 'MULTIPLY'; nt.links.new(next(n for n in nt.nodes if n.type == 'TEX_IMAGE').outputs[0], x.inputs[0]); nt.links.new(x.outputs[0], e.inputs[0])
    x.inputs[1].default_value = lin(m['sky'])


os.makedirs(OUT, exist_ok=True); worn = None
for fr in sorted(glob.glob(os.path.join(FRAMES, '*.json'))):
    name = os.path.basename(fr)[:-5]
    if ONLY and name not in ONLY: continue
    d = json.load(open(fr))
    for o in live: bpy.data.objects.remove(o)
    live.clear()
    light(d['mood'])
    if d['dye'] != worn: worn = d['dye']; dye(worn)
    c = d['camera']; p = P(c['pos']); q = (P(c['look']) - p).to_track_quat('-Z', 'Y').to_matrix().to_4x4() @ Matrix.Rotation(math.radians(-c['roll']), 4, 'Z'); cam.matrix_world = Matrix.Translation(p) @ q; cam.data.angle = math.radians(c['fov'])
    for s in d['street']:
        if s['tile']: [put(n, (0, 0, s['z'])) for n in ('Road', 'RoadPaint', 'Pavement', 'Furniture' + 'ABC'[s['which']])]
        else: put('B_' + s['name'], (s['side'] * 7.55, .15, s['z']), 90 * s['side'])
    for i in d['items']:
        k = i['kind']; x, y, z = i['pos']; coin = k in ('Coin', 'Magnet', 'Dash')
        put({'Wall': 'Tram', 'Sign': 'Gate', 'Gap': 'Trench', 'Dash': 'Bolt'}.get(k, k), (x, y + (.95 if k == 'Coin' else .65 if coin else 0), z), i['spin'] if coin else 0, -i['tumble'], i['scale'])
    figure('Hero', d['hero']); figure('Crew', d['crew']); triangles('Glow', d['glow']); triangles('Dust', d['dust'])
    sc.render.filepath = os.path.join(OUT, name + '.3d.png'); bpy.ops.render.render(write_still=True)
    page(Image.open(sc.render.filepath), d['draw']).save(os.path.join(OUT, name + '.png')); print('rendered', name, flush=True)
