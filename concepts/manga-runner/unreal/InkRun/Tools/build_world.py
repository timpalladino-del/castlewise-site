"""Blender step for the polished look: writes the street, obstacles, pickups, tram and rigged characters as FBX for Unreal.

    python3 Tools/build_world.py [name ...]          (pip install bpy)

The shapes are the ones the approved preview video was rendered from (Tools/slice_scene.py), so the engine shows the same
street. Plain surfaces share one material: their colour is a vertex colour, and their texture coordinate says how rough,
metallic and glowing they are. That keeps a building at two or three draw calls, and lets any colour change without a new model.
Out: ArtSource/World/*.fbx, *.jpg and manifest.json, which the Unreal import checks itself against.
"""
import bpy, json, math, os, random, shutil, sys, types
import numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import slice_scene as S
ART = S.A; OUT = os.path.join(S.ROOT, 'ArtSource', 'World'); os.makedirs(OUT, exist_ok=True)
TILE = 60.                                                        # one piece of street; the engine lays them end to end
manifest = {}
S.Shape.mesh = lambda s, name: s                                  # the preview's builders hand back their raw faces here

# name: colour, roughness, metal, glow. Glow multiplies the colour and is what blooms.
PAINT = {'Under': ('2b2623', .9), 'RoofTop': ('7d7a75', .9), 'Tiles': ('45484f', .55), 'Steel': ('9aa0a6', .28, 1), 'Dark': ('26282c', .5), 'Pole': ('8b8a86', .8), 'White': ('f1f1ec', .6),
         'Kerb': ('b4b0a6', .8), 'Pave': ('a39d92', .85), 'Slot': ('76736d', .85), 'Tactile': ('e0ae2c', .7), 'Yellow': ('f6b70f', .42), 'Black': ('17181b', .42), 'Rail': ('6d7278', .45, 1),
         'Leaf': ('3f7d3a', .7), 'Leaf2': ('5a9a45', .7), 'Pot': ('a4553a', .7), 'Red': ('d22b2b', .4), 'Gold': ('ffcb2e', .25, 1, .55), 'GoldIn': ('ffe07a', .3, 1, .55), 'Lamp': ('ff9a2e', .5, 0, 7.),
         'Bolt': ('22e6ff', .4, 0, 3.4), 'BoltRim': ('ff2ba6', .4, 0, 2.6), 'Soil': ('5b4532', .95), 'Soil2': ('43331f', .95), 'Pipe': ('b8642c', .4, 1), 'Cone': ('ff5a1c', .45), 'ConeBand': ('f6f6f2', .35),
         'MagRed': ('e3202c', .22, 0, .25), 'MagTip': ('dfe6ee', .18, 1, .2), 'Spark': ('6ff4ff', .4, 0, 4.), 'Wood': ('8a5a34', .8)}
PAINT.update({'Side' + n: (b['side'], .85) for n, b in S.BUILD.items()})
SHEETS = ('Facades', 'Facades2', 'FacadesCut', 'Facades2Cut', 'Road', 'Sky')
M = {k: k for k in (*PAINT, *SHEETS)}
rgb = lambda h: [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]


def scene(cm=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    try: bpy.ops.preferences.addon_enable(module='io_scene_fbx')
    except Exception: pass
    if cm: bpy.context.scene.unit_settings.scale_length = .01


def fbx(name, objects, kinds):
    for o in bpy.data.objects: o.select_set(o in objects)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + '.fbx'), use_selection=True, object_types=kinds, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y',
                             mesh_smooth_type='FACE', use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False, colors_type='LINEAR', primary_bone_axis='Y', secondary_bone_axis='X')


def note(name, P, tris, slots, **more):
    lo, hi = P.min(0) * 100, P.max(0) * 100                        # Unreal reads Blender's (x, y, z) as (x, -y, z)
    manifest[name] = {'min': [round(float(v), 1) for v in (lo[0], -hi[1], lo[2])], 'max': [round(float(v), 1) for v in (hi[0], -lo[1], hi[2])], 'tris': tris, 'slots': slots, **more}
    print(f'{name:22s}{tris:7d} tris  {slots}')


def export(name, s, smooth=40):
    """A Shape: textured faces keep their sheet, everything else becomes vertex-coloured paint."""
    scene(); sheet = [m if m in SHEETS else 'Paint' for m in (s.mats[i] for i in s.m)]; slots = sorted(set(sheet)); me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(p) for p in s.v], [], s.f); uv = np.array(s.uv, np.float32); col = np.ones((len(uv), 4), np.float32); k = 0
    for f, mi in zip(s.f, s.m):
        m = s.mats[mi]; n = len(f)
        if m in PAINT: c, r, metal, glow = (*PAINT[m], 0, 0)[:4]; col[k:k + n, :3] = rgb(c); uv[k:k + n] = (r + 2 * metal, glow)
        k += n
    me.uv_layers.new(name='UVMap').data.foreach_set('uv', uv.reshape(-1)); me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', col.reshape(-1))
    for t in slots: me.materials.append(bpy.data.materials.new(t))
    me.polygons.foreach_set('material_index', [slots.index(t) for t in sheet]); me.update(); me.validate()
    import bmesh
    b = bmesh.new(); b.from_mesh(me); bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-4); bmesh.ops.recalc_face_normals(b, faces=b.faces[:])
    for f in b.faces: f.smooth = True
    for e in b.edges:
        if len(e.link_faces) != 2 or e.calc_face_angle(9) > math.radians(smooth): e.smooth = False
    b.to_mesh(me); b.free(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    fbx(name, [o], {'MESH'}); note(name, np.array([p[:] for p in s.v]), sum(len(f) - 2 for f in s.f), slots)


# ---------------------------------------------------------------- the street
def ground():
    s = S.Shape(); T, w = TILE, 4.7
    q = lambda x0, x1, z0, z1, mat, y=.006: s.face([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], mat)
    for i in range(8): z = i * 7.5; s.face([(-w, 0, z), (w, 0, z), (w, 0, z + 7.5), (-w, 0, z + 7.5)], 'Road', [(0, i), (1.34, i), (1.34, i + 1), (0, i + 1)])
    export('SM_Road', s)
    s = S.Shape(); c = 30.
    for i in range(12):
        z = i * 5
        if c - 3 < z < c + 5: continue
        q(-1.08, -.92, z, z + 2.3, 'White'); q(.92, 1.08, z, z + 2.3, 'White')
    for x in (-3.55, 3.55): q(x - .06, x + .06, 0, T, 'White')
    for k in range(11): q(-4.3 + k * .8, -3.88 + k * .8, c, c + 3.2, 'White', .007)
    q(-4.4, 4.4, c - 1.6, c - 1.3, 'White', .007)
    for x in (1.42, 2.58): q(x - .13, x + .13, 0, T, 'Slot', .009); q(x - .045, x + .02, 0, T, 'Steel', .013); q(x + .02, x + .055, 0, T, 'Black', .012)
    for i, z in enumerate((8, 35.5, 52)):
        x = (-2.2, .3, -.4)[i]
        for r, y, m in ((.36, .008, 'Rail'), (.29, .010, 'Slot')): s.face([(x + r * math.cos(k * math.pi / 10), y, z + r * math.sin(k * math.pi / 10)) for k in range(20)], m)
    export('SM_RoadPaint', s)                                      # painted lines are clipped by holes in the road, like the road itself
    s = S.Shape()
    for sg in (-1, 1):
        x0, x1 = sorted((sg * w, sg * (w + .22))); s.box((x0, 0, 0), (x1, .16, T), 'Kerb'); x0, x1 = sorted((sg * (w + .22), sg * 7.7)); s.face([(x0, .15, 0), (x1, .15, 0), (x1, .15, T), (x0, .15, T)], 'Pave')
        for i in range(50): q(x0, x1, i * 1.2, i * 1.2 + .025, 'Slot', .153)
        for x in (5.9, 6.5, 7.1): q(sg * x - .012, sg * x + .012, 0, T, 'Slot', .153)
        for i in range(140): z = i * T / 140; q(sg * 5.32 - .19, sg * 5.32 + .19, z, z + .385, 'Tactile', .158)
    export('SM_Pavement', s)


def furniture(name, seed):
    rng = random.Random(seed); s = S.Shape(); span = 20.; wires = []
    for i in range(3):
        z = 1 + i * span
        for sg in (-1, 1):
            x = sg * 5.02; h = 8.6; zz = z + (0 if sg < 0 else 9.); s.tube([(x, .1, zz), (x, h, zz)], .13, 'Pole', 10); s.box((x - .85, h - .75, zz - .05), (x + .85, h - .62, zz + .05), 'Rail'); s.box((x - .7, h - 1.45, zz - .05), (x + .7, h - 1.34, zz + .05), 'Rail')
            if (i + seed) % 2: s.tube([(x + .32 * sg, h - 2.6, zz), (x + .32 * sg, h - 1.75, zz)], .24, 'Slot', 12); s.face([(x + .32 * sg + .24 * math.cos(k * math.pi / 6), h - 1.75, zz + .24 * math.sin(k * math.pi / 6)) for k in range(12)], 'Slot')
            s.tube([(x, 5.6, zz), (x - sg * 1.3, 6.0, zz)], .045, 'Rail'); a, b = sorted((x - sg * 1.75, x - sg * 1.15)); s.box((a, 5.93, zz - .12), (b, 6.03, zz + .12), 'White')
            for dx, dy in ((-.75, -.6), (-.1, -.6), (.75, -.6), (.6, -1.33), (-.6, -1.33)): wires.append(((x + dx, h + dy, zz), (x + dx, h + dy, zz + span), .55))
            if i == 1: wires.append(((x, h - .7, zz), (-x, h - .5, zz + 9), .7))
        s.tube([(-5.02, 7.0, z), (5.02, 7.0, z + 9)], .018, 'Black', 4); wires.append(((2., 5.3, z), (2., 5.3, z + span), .06))
    for a, b, sag in wires: s.tube([tuple(a[k] + (b[k] - a[k]) * t - (4 * sag * t * (1 - t) if k == 1 else 0) for k in range(3)) for t in np.linspace(0, 1, 8)], .016, 'Black', 3)
    for sg in (-1, 1):
        z = rng.uniform(0, 2)
        while z + 5.6 < TILE:
            x = sg * 4.98; L = 5.6
            if rng.random() < .62:
                for k in range(4): s.tube([(x, .15, z + k * L / 3), (x, 1.0, z + k * L / 3)], .035, 'White')
                for y in (1.0, .62): s.tube([(x, y, z), (x, y, z + L)], .035, 'White')
            else:
                for k in range(2):
                    c = Vector((sg * 5.75, .15, z + 1 + k * 2.6)); s.box((c.x - .28, .15, c.z - .45), (c.x + .28, .55, c.z + .45), 'Pot')
                    for _ in range(46):
                        a = rng.random() * 6.28; r = rng.random() * .34; y = .5 + rng.random() * .75; p = Vector((c.x + r * math.cos(a), y, c.z + r * 1.4 * math.sin(a))); d = Vector((rng.uniform(-1, 1), rng.uniform(.1, 1), rng.uniform(-1, 1))).normalized() * .22; e = d.cross(Vector((rng.uniform(-1, 1), .3, 1))).normalized() * .07; s.face([p, p + d * .5 + e, p + d, p + d * .5 - e], 'Leaf' if rng.random() < .5 else 'Leaf2')
            z += L + rng.uniform(.5, 3.4)
    export(name, s)


def buildings():
    out = {}
    for n in S.BUILD: s, w = S.building(n, M); export('SM_B_' + n, s); manifest['SM_B_' + n]['width'] = round(w, 3)


def sky():
    s = S.Shape(); W, h = 260., 146.; s.face([(-W, 0, 0), (W, 0, 0), (W, h * 2.6, 0), (-W, h * 2.6, 0)], 'Sky', [(-.5, 0), (1.5, 0), (1.5, 2.6), (-.5, 2.6)]); export('SM_Sky', s)


# ---------------------------------------------------------------- things in the lanes
def obstacles():
    me = types.SimpleNamespace(M=M); export('SM_Barrier', S.Street.barrier(me)); export('SM_Gate', S.Street.gate(me))
    s = S.Shape(); W, D, z0, z1 = .92, 1.5, -.25, 2.65              # roadworks: an open trench, to be jumped
    for x, q in ((-W, 1), (W, 0)):
        s.face([(x, -.28, z0), (x, -.28, z1), (x, 0, z1), (x, 0, z0)], 'Slot'); s.face([(x, -D, z0), (x, -D, z1), (x, -.28, z1), (x, -.28, z0)], 'Soil')
    for z in (z0, z1): s.face([(-W, -.28, z), (W, -.28, z), (W, 0, z), (-W, 0, z)], 'Slot'); s.face([(-W, -D, z), (W, -D, z), (W, -.28, z), (-W, -.28, z)], 'Soil')
    s.face([(-W, -D, z0), (W, -D, z0), (W, -D, z1), (-W, -D, z1)], 'Soil2')
    s.tube([(-W, -.85, 1.0), (W, -.85, 1.0)], .14, 'Pipe', 10); s.tube([(-W, -1.1, 1.75), (W, -1.05, 1.75)], .09, 'Steel', 10); s.tube([(-.4, -1.25, z0), (-.4, -1.25, z1)], .11, 'Pipe', 10)
    for a, b in (((-W - .10, .0, z0 - .10), (W + .10, .035, z0)), ((-W - .10, .0, z1), (W + .10, .035, z1 + .10)), ((-W - .10, 0, z0), (-W, .035, z1)), ((W, 0, z0), (W + .10, .035, z1))): s.box(a, b, 'Yellow')
    for x in (-.86, .86):                                           # a cone at each near corner says where the edge is
        z = z0 - .34; s.box((x - .17, .0, z - .17), (x + .17, .04, z + .17), 'Black'); prof = ((.13, .04), (.095, .22), (.06, .40), (.022, .60)); ring = lambda r, y: [(x + r * math.cos(k * math.pi / 7), y, z + r * math.sin(k * math.pi / 7)) for k in range(14)]
        for i, ((r0, y0), (r1, y1)) in enumerate(zip(prof, prof[1:])):
            a, b = ring(r0, y0), ring(r1, y1)
            for k in range(14): s.face([a[k], a[(k + 1) % 14], b[(k + 1) % 14], b[k]], 'ConeBand' if i == 1 else 'Cone')
        s.face(ring(.022, .60), 'Cone')
    export('SM_Trench', s)


def pickups():
    s = S.Shape(); r, r2, d, n = .36, .27, .055, 28; ring = lambda q, z: [(q * math.cos(2 * math.pi * k / n), q * math.sin(2 * math.pi * k / n), z) for k in range(n)]
    for sg in (-1, 1):
        o, o1, i1, i0 = ring(r, sg * d * .6), ring(r * .95, sg * d), ring(r2, sg * d), ring(r2 * .96, sg * d * .45)
        for a, b in ((o, o1), (o1, i1), (i1, i0)):
            for k in range(n): s.face([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]], 'Gold')
        s.face(i0, 'GoldIn'); s.face([(x, y, sg * d * .95) for x, y in ((.03, .17), (-.11, -.02), (-.01, -.02), (-.04, -.17), (.11, .03), (.01, .03))], 'Gold')
    a, b = ring(r, -d * .6), ring(r, d * .6)
    for k in range(n): s.face([a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]], 'Gold')
    export('SM_Coin', s)
    s = S.Shape(); pts = [(.10, .52), (-.32, -.08), (-.04, -.08), (-.12, -.52), (.32, .12), (.05, .12)]
    for k, dd, mt in ((1.22, .05, 'BoltRim'), (1., .10, 'Bolt')):
        for sg in (-1, 1): s.face([(x * k, y * k, sg * dd) for x, y in pts], mt)
        for p, q in zip(pts, pts[1:] + pts[:1]): s.face([(p[0] * k, p[1] * k, -dd), (q[0] * k, q[1] * k, -dd), (q[0] * k, q[1] * k, dd), (p[0] * k, p[1] * k, dd)], mt)
    export('SM_Bolt', s)
    s = S.Shape(); path = [(-.30, .42), (-.30, .24)] + [(-.30 * math.cos(t), -.02 - .30 * math.sin(t)) for t in np.linspace(0, math.pi, 15)] + [(.30, .24), (.30, .42)]; m = len(path); sec = [(.13 * math.cos(t), .10 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 16, endpoint=False)]; rings = []
    for i, p in enumerate(path):                                    # a fat round horseshoe with bright steel tips
        a, b = path[max(0, i - 1)], path[min(m - 1, i + 1)]; t = np.array((b[0] - a[0], b[1] - a[1])); t /= np.linalg.norm(t); nx, ny = -t[1], t[0]; rings.append([(p[0] + nx * u, p[1] + ny * u, v) for u, v in sec])
    for i in range(m - 1):
        for k in range(16): s.face([rings[i][k], rings[i][(k + 1) % 16], rings[i + 1][(k + 1) % 16], rings[i + 1][k]], 'MagTip' if i in (0, m - 2) else 'MagRed')
    s.face(rings[0], 'MagTip'); s.face(rings[-1], 'MagTip')
    for x in (-.30, .30):                                           # little lightning ticks off each tip
        for dx in (-.10, .02, .14):
            z = (x + dx) if x > 0 else (x - dx); s.face([(z - .018, .50, 0), (z + .018, .50, 0), (z + .010 + dx * .3, .63, 0), (z - .010 + dx * .3, .63, 0)], 'Spark')
    export('SM_Magnet', s, smooth=60)


def tram():
    scene(); bpy.ops.import_scene.gltf(filepath=ART + 'Tram.glb'); o = next(o for o in bpy.data.objects if o.type == 'MESH'); me = o.data.copy(); me.transform(o.matrix_world); textures('Tram')
    for x in list(bpy.data.objects): bpy.data.objects.remove(x)
    co = np.zeros(len(me.vertices) * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); lo, hi = co.min(0), co.max(0); k = 2.12 / (hi[1] - lo[1]); co = (co - ((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2])) * k
    co[:, :2] *= -1; co[:, 0] -= co[:, 0].min(); me.vertices.foreach_set('co', co.reshape(-1)); me.materials.clear(); me.materials.append(bpy.data.materials.new('Tram')); me.update(); t = bpy.data.objects.new('SM_Tram', me); bpy.context.scene.collection.objects.link(t)      # its nose is at the item's origin, facing the hero
    fbx('SM_Tram', [t], {'MESH'}); me.calc_loop_triangles(); note('SM_Tram', co, len(me.loop_triangles), ['Tram'])


def textures(name):
    for i in bpy.data.images:
        k = {'Color': 'Color', 'NormalGL': 'Normal', 'ORM': 'ORM'}.get(i.name.split('_')[0])
        if k: i.scale(1024, 1024); i.file_format = 'JPEG'; i.filepath_raw = os.path.join(OUT, f'T_{name}_{k}.jpg'); i.save(quality=92)


# ---------------------------------------------------------------- characters: one mesh, one skeleton with the joints of Sim/InkAnim.h
def body(name, npz):
    H = dict(np.load(ART + npz + '.npz')); scene(cm=True); B = lambda v: np.c_[v[:, 2], -v[:, 0], v[:, 1]] * 100; v = B(H['pos'].astype(float)); J = B(H['joints'].astype(float)); names = [str(x) for x in H['names']]
    parent = [int(p) for p in H['parent']] if 'parent' in H else [-1, 0, 1, 2, 3, 4, 2, 2, 2, 8, 9, 10, 2, 12, 13, 14, 0, 16, 17, 18, 0, 20, 21, 22]
    me = bpy.data.meshes.new('SK_' + name); me.from_pydata(v.tolist(), [], H['tri'].tolist()); me.uv_layers.new(name='UVMap').data.foreach_set('uv', H['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.materials.append(bpy.data.materials.new(name)); me.update()
    ob = bpy.data.objects.new('SK_' + name, me); bpy.context.scene.collection.objects.link(ob); ad = bpy.data.armatures.new('Rig'); ao = bpy.data.objects.new('Rig', ad); bpy.context.scene.collection.objects.link(ao); bpy.context.view_layer.objects.active = ao; ao.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
    for i, n in enumerate(names): b = ad.edit_bones.new(n); b.head = J[i]; b.tail = J[i] + (0, 0, 8); b.parent = ad.edit_bones[names[parent[i]]] if parent[i] >= 0 else None
    bpy.ops.object.mode_set(mode='OBJECT'); groups = [ob.vertex_groups.new(name=n) for n in names]
    for k in range(4):
        for i, (g, w) in enumerate(zip(H['bone'][:, k], H['weight'][:, k])):
            if w > .004: groups[g].add([i], float(w), 'ADD')
    ob.parent = ao; ob.modifiers.new('Rig', 'ARMATURE').object = ao; fbx('SK_' + name, [ao, ob], {'MESH', 'ARMATURE'}); note('SK_' + name, v / 100, len(H['tri']), [name], joints=names)
    for t in ('Color', 'Normal', 'ORM'): shutil.copy(ART + f'T_{npz}_{t}.jpg', os.path.join(OUT, f'T_{name}_{t}.jpg'))


def sheets():
    from PIL import Image
    for f in ('Facades', 'Facades2'):                               # sheets are cut to a power of two so phones can compress and mip them
        im = Image.open(ART + f + '.jpg').convert('RGB').resize((4096, 2048), Image.LANCZOS); im.save(os.path.join(OUT, f'T_{f}.jpg'), quality=90)
        Image.open(ART + f + '_Cut.png').convert('L').resize((2048, 1024), Image.LANCZOS).save(os.path.join(OUT, f'T_{f}_Cut.png'))
    shutil.copy(ART + 'Road.jpg', os.path.join(OUT, 'T_Road.jpg')); Image.open(ART + 'Sky.jpg').convert('RGB').resize((2048, 1024), Image.LANCZOS).save(os.path.join(OUT, 'T_Sky.jpg'), quality=94)


STEPS = {'sheets': sheets, 'ground': ground, 'furniture': lambda: [furniture('SM_Furniture' + 'ABC'[i], 7 + i) for i in range(3)], 'buildings': buildings, 'sky': sky, 'obstacles': obstacles, 'pickups': pickups, 'tram': tram, 'hero': lambda: body('Hero', 'Hero'), 'crew': lambda: body('Crew', 'Crew')}
if __name__ == '__main__':
    f = os.path.join(OUT, 'manifest.json'); want = sys.argv[1:] or list(STEPS)
    if sys.argv[1:] and os.path.exists(f): manifest.update(json.load(open(f)))
    for w in want: STEPS[w]()
    json.dump(manifest, open(f, 'w'), indent=1, sort_keys=True); print(len(manifest), 'meshes')
