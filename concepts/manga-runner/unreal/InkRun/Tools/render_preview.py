"""Renders the moments Tests/Preview.cpp wrote, from the same FBX files Unreal imports, with the same ink shading.
These are Blender pictures of the game's real state, for checking art and layout without the engine.

    python3 Tools/render_preview.py <frames folder> <output folder> [names...]
"""
import bpy, json, math, os, sys, glob
from mathutils import Matrix, Vector, Quaternion
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__)); PROJECT = os.path.dirname(HERE)
W, H = 540, 960
FRAMES, OUT = sys.argv[1], sys.argv[2]; ONLY = sys.argv[3:]
P = lambda v: Vector((v[2], -v[0], v[1]))                       # game axes -> Blender
lin = lambda c: tuple(x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c[:3])
SWAP = Matrix(((0, 0, 1), (-1, 0, 0), (0, 1, 0)))               # rows: Blender x, y, z from game x, y, z
LIGHT = SWAP @ Vector((.369, .766, -.527))


def rot(pitch, yaw, roll):
    """z, then x, then y, in the game's left-handed axes: a positive turn takes y to z, z to x, x to y."""
    cx, sx, cy, sy, cz, sz = (f(math.radians(a)) for a in (pitch, yaw, roll) for f in (math.cos, math.sin))
    X = Matrix(((1, 0, 0), (0, cx, -sx), (0, sx, cx))); Y = Matrix(((cy, 0, sy), (0, 1, 0), (-sy, 0, cy))); Z = Matrix(((cz, -sz, 0), (sz, cz, 0), (0, 0, 1)))
    return Y @ X @ Z


def place(pos, r=None, s=(1, 1, 1)):
    """A game-axes transform as a Blender matrix."""
    m = SWAP @ ((r or Matrix.Identity(3)) @ Matrix.Diagonal(s)) @ SWAP.transposed()
    return Matrix.Translation(P(pos)) @ m.to_4x4()


bpy.ops.wm.read_factory_settings(use_empty=True)
try: bpy.ops.preferences.addon_enable(module='io_scene_fbx')
except Exception: pass
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 12; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 0; sc.cycles.pixel_filter_type = 'BOX'
sc.render.resolution_x, sc.render.resolution_y = W, H; sc.view_settings.view_transform = 'Standard'; sc.render.image_settings.file_format = 'PNG'; sc.render.use_persistent_data = True


def ink(name, colour, dots=True):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); N = nt.nodes.new; L = nt.links.new
    m.use_backface_culling = True
    em = N('ShaderNodeEmission'); base = N('ShaderNodeRGB'); base.name = 'base'; base.outputs[0].default_value = (*lin(colour), 1)
    if dots:
        geo = N('ShaderNodeNewGeometry'); dot = N('ShaderNodeVectorMath'); dot.operation = 'DOT_PRODUCT'; dot.inputs[1].default_value = LIGHT; L(geo.outputs['Normal'], dot.inputs[0])
        sh = N('ShaderNodeMath'); sh.operation = 'LESS_THAN'; sh.inputs[1].default_value = -.1; L(dot.outputs['Value'], sh.inputs[0])            # half-lambert below 0.45
        tc = N('ShaderNodeTexCoord'); sep = N('ShaderNodeSeparateXYZ'); L(tc.outputs['Window'], sep.inputs[0]); cell = 7 * H / 1920; sq = []
        for ax, px in (('X', W), ('Y', H)):
            mul = N('ShaderNodeMath'); mul.operation = 'MULTIPLY'; mul.inputs[1].default_value = px / cell / 1.15; L(sep.outputs[ax], mul.inputs[0])
            fr = N('ShaderNodeMath'); fr.operation = 'FRACT'; L(mul.outputs[0], fr.inputs[0]); su = N('ShaderNodeMath'); su.operation = 'SUBTRACT'; su.inputs[1].default_value = .5; L(fr.outputs[0], su.inputs[0])
            pw = N('ShaderNodeMath'); pw.operation = 'MULTIPLY'; L(su.outputs[0], pw.inputs[0]); L(su.outputs[0], pw.inputs[1]); sq.append(pw)
        add = N('ShaderNodeMath'); add.operation = 'ADD'; L(sq[0].outputs[0], add.inputs[0]); L(sq[1].outputs[0], add.inputs[1])
        d = N('ShaderNodeMath'); d.operation = 'LESS_THAN'; d.inputs[1].default_value = .33 ** 2; L(add.outputs[0], d.inputs[0])
        both = N('ShaderNodeMath'); both.operation = 'MULTIPLY'; L(sh.outputs[0], both.inputs[0]); L(d.outputs[0], both.inputs[1])
        mix = N('ShaderNodeMix'); mix.data_type = 'RGBA'; L(both.outputs[0], mix.inputs['Factor']); L(base.outputs[0], mix.inputs[6]); mix.inputs[7].default_value = (*lin((.07, .07, .07)), 1); L(mix.outputs[2], em.inputs['Color'])
    else: L(base.outputs[0], em.inputs['Color'])
    # one-sided, like the engine: back faces are see-through
    tr = N('ShaderNodeBsdfTransparent'); geo2 = N('ShaderNodeNewGeometry'); ms = N('ShaderNodeMixShader'); L(geo2.outputs['Backfacing'], ms.inputs[0]); L(em.outputs[0], ms.inputs[1]); L(tr.outputs[0], ms.inputs[2])
    out = N('ShaderNodeOutputMaterial'); L(ms.outputs[0], out.inputs['Surface']); return m


sc.cycles.transparent_max_bounces = 64
MESH = {}
for f in sorted(glob.glob(os.path.join(PROJECT, 'ArtSource', 'Meshes', '*.fbx'))):
    before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f)
    o = next(x for x in set(bpy.data.objects) - before if x.type == 'MESH'); o.data.transform(o.matrix_world); MESH[os.path.basename(f)[3:-4]] = o.data
    for x in set(bpy.data.objects) - before: bpy.data.objects.remove(x)
MATS = {'InkPaper': ink('M_Paper', (1, 1, 1)), 'InkAccent': ink('M_Accent', (.878, .125, .165)), 'Ink': ink('M_Ink', (.07, .07, .07), False), 'InkTone': ink('M_Tone', (.75, .75, .75)), 'InkSkin': ink('M_Skin', (1, .95, .9)),
        'InkShade': ink('M_Shade', (.75, .75, .75), False), 'InkOutline': ink('M_Outline', (.07, .07, .07), False), 'Sky': ink('M_Sky', (1, 1, 1), False), 'AccentFlat': ink('M_AccentFlat', (.878, .125, .165), False)}
for n, me in MESH.items():
    for i, m in enumerate(me.materials): me.materials[i] = MATS[m.name.split('.')[0]]
J = {}
for line in open(os.path.join(PROJECT, 'Source', 'InkRun', 'Game', 'InkArt.inl')):
    if 'Joints' in line and '=' in line:
        nums = [float(x) for x in line.split('=')[1].replace('f', '').translate(str.maketrans('{};', '   ')).split(',')]
        J[line.split('Joints ')[1].split('Joints')[0]] = dict(zip(('Body', 'Head', 'ArmL', 'ArmR', 'LegL', 'LegR'), [nums[i:i + 3] for i in range(0, 18, 3)]))
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.sensor_fit = 'VERTICAL'; cam.data.clip_end = 600
live = []


def put(name, m, mats=None):
    me = MESH[name]
    if mats: me = me.copy(); [me.materials.__setitem__(i, mats) for i in range(len(me.materials))]
    o = bpy.data.objects.new(name, me); o.matrix_world = m; sc.collection.objects.link(o); live.append(o)


def figure(name, p, outfit=None):
    if not p['visible']: return
    root = place(p['pos'], rot(*p['rot']), p['scale']); aL, aR, lL, lR = p['swing']; rL, rR = p['armroll']
    r = {'Body': rot(0, 0, 0), 'Head': rot(0, 0, 0), 'ArmL': rot(aL, 0, rL), 'ArmR': rot(aR, 0, rR), 'LegL': rot(lL, 0, 0), 'LegR': rot(lR, 0, 0)}
    for part, j in J[name].items():
        at = [j[0], j[1] + (p['bob'] if part in ('Body', 'Head') else 0), j[2]]; m = root @ place(at, r[part]); put(f'{name}_{part}', m)
        if outfit and outfit != 'default' and part in ('Body', 'Head'): put(f'Outfit_{outfit.capitalize()}_{part}', m)


FONTS = [os.path.join(PROJECT, 'Content', 'InkRun', 'Fonts', f) for f in ('Bangers-Regular.ttf', 'PatrickHand-Regular.ttf')]
SS = 2


def page(img, draw):
    """Composites the draw list, supersampled. Triangles are grouped by colour so flat fills have no seams."""
    k = W * SS / 1080; img = img.resize((W * SS, H * SS), Image.NEAREST).convert('RGB'); c8 = lambda c: tuple(int(round(max(0, min(1, x)) * 255)) for x in c)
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
            ImageDraw.Draw(tile).text((pad, pad), d['t'], font=f, fill=c8(d['c']), stroke_width=o, stroke_fill=(18, 18, 18, int(d['c'][3] * 255)))
            if d['d']: tile = tile.rotate(-d['d'], expand=True, resample=Image.BICUBIC)
            img.paste(tile, (int(d['x'] * k - tile.width / 2), int(d['y'] * k - tile.height / 2)), tile)
    return img.resize((W, H), Image.LANCZOS)


os.makedirs(OUT, exist_ok=True)
for fr in sorted(glob.glob(os.path.join(FRAMES, '*.json'))):
    name = os.path.basename(fr)[:-5]
    if ONLY and name not in ONLY: continue
    d = json.load(open(fr))
    for o in live: bpy.data.objects.remove(o)
    live.clear()
    for m, c in (('InkAccent', d['accent']), ('AccentFlat', d['accent']), ('Sky', d['sky'])): MATS[m].node_tree.nodes['base'].outputs[0].default_value = (*lin(c), 1)
    c = d['camera']; r = rot(c['pitch'], 0, c['roll']); f = SWAP @ (r @ Vector((0, 0, 1))); u = SWAP @ (r @ Vector((0, 1, 0))); right = f.cross(u)
    cam.matrix_world = Matrix.Translation(P(c['pos'])) @ Matrix((right, u, -f)).transposed().to_4x4(); cam.data.angle_y = math.radians(c['fov'])
    put('Backdrop', place((0, 0, 420), None, (1600, 1000, 1)), MATS['Sky']); put('Skyline', place((0, 0, 0))); 
    if d['moon']: put('Disc', place((14, 52, 230), None, (30, 30, 1)), MATS['AccentFlat']); put('Disc', place((6, 56, 229), None, (28, 28, 1)), MATS['Sky'])
    else: put('Disc', place((18, 20, 230), None, (44, 44, 1)), MATS['AccentFlat'])
    for i in d['items']:
        k = i['kind']; x, y, z = i['pos']
        if k == 'TrackPiece':
            put('Track', place((0, 0, z))); b = ('BuildingCity', 'Containers', 'BuildingAlley')[i['area']]
            for s in (0, 1): put(b, place(((s * 2 - 1) * 4.1, 0, z + i['side'][s]), None, (s * 2 - 1, 1, 1)))
        else: put({'Wall': 'Train'}.get(k, k), place((x, y, z), rot(0, i['spin'], 0), (i['scale'],) * 3))
    h = d['hero']; figure('Hero', h, d['outfit']); s = d['heroShadow']
    if h['visible']: put('Shadow', place((h['pos'][0], .02, 0), None, (s * 1.15, 1, s * .92)))
    figure('Crew', d['crew'])
    if d['crew']['visible']: put('Shadow', place((d['crew']['pos'][0], .015, d['crew']['pos'][2]), None, (.95, 1, .75)))
    for g in d['gang']: figure('Thug', g)
    if d['kaiju']['visible']: put('KaijuShadow', place(d['kaiju']['pos'], None, (d['kaiju']['scale'],) * 3))
    sc.render.filepath = os.path.join(OUT, name + '.3d.png'); bpy.ops.render.render(write_still=True)
    page(Image.open(sc.render.filepath), d['draw']).save(os.path.join(OUT, name + '.png')); os.remove(sc.render.filepath); print('rendered', name, flush=True)
