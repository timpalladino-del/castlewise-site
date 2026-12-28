"""Blender step: turns the game's models into Unreal-ready FBX files with the ink drawn into the geometry.

    python3 Tools/build_art.py            (pip install bpy)
    blender -b -P Tools/build_art.py      (a normal Blender install)

For every model it
  - straightens props that were generated at the three-quarter angle of their reference drawing,
  - cleans up speckled paint by giving each separate piece of a prop one ink role,
  - adds ink lines along hard edges and an inverted-hull outline, so the engine needs no outline pass,
  - splits figures at their joints, with each part's origin on the joint,
  - writes ArtSource/Meshes/SM_*.fbx, ArtSource/manifest.json (bounds the Unreal import checks itself against)
    and Source/InkRun/Game/InkArt.inl (joint positions for the C++).

Axes: the game core works in metres with x right, y up, z ahead. Unreal wants X ahead, Y right, Z up in centimetres.
Unreal's FBX importer negates Blender's Y, so a point goes into Blender as (z, -x, y).
"""
import bpy, bmesh, json, math, os, random, sys
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
MODELS = os.path.normpath(os.path.join(PROJECT, '..', '..', 'unity', 'Assets', 'InkRun', 'Models'))
OUT = os.path.join(PROJECT, 'ArtSource', 'Meshes')
SLOTS = ['InkPaper', 'InkAccent', 'Ink', 'InkTone', 'InkSkin', 'InkShade', 'InkOutline']   # InkShade: flat contact shadow
COL = {'InkPaper': (1, 1, 1), 'InkAccent': (.878, .125, .165), 'Ink': (.07, .07, .07), 'InkTone': (.75, .75, .75), 'InkSkin': (1, .95, .9), 'InkShade': (.75, .75, .75), 'InkOutline': (.07, .07, .07)}
PAPER, ACCENT, INK, TONE, SKIN, SHADE, OUTLINE = range(7)
manifest, joints = {}, {}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    try: bpy.ops.preferences.addon_enable(module='io_scene_fbx')
    except Exception: pass


def material(n):
    m = bpy.data.materials.get(n) or bpy.data.materials.new(n)
    m.diffuse_color = (*COL[n], 1)
    return m


# ---- geometry, always in game axes (x right, y up, z ahead) until export ----

def load(name):
    """GLB parts as {part: bmesh in game axes, relative to its joint}, {part: joint}."""
    reset()
    bpy.ops.import_scene.gltf(filepath=os.path.join(MODELS, name + '.glb'))
    parts, pivots = {}, {}
    for o in [o for o in bpy.data.objects if o.type == 'MESH']:
        roles = [m.name.split('.')[0] if m else 'InkPaper' for m in o.data.materials]
        bm = bmesh.new(); bm.from_mesh(o.data)
        for f in bm.faces: f.material_index = SLOTS.index(roles[f.material_index]) if roles else PAPER
        loc = o.matrix_world.translation.copy()
        bm.transform(Matrix.Translation(-loc) @ o.matrix_world)
        swap(bm)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
        part = o.name.split('.')[0]
        parts[part] = bm; pivots[part] = Vector((loc.x, loc.z, -loc.y))
    return parts, pivots


def swap(bm):
    """Blender's axes -> game axes. A plain rotation of the numbers, so faces keep their winding."""
    for v in bm.verts: v.co = Vector((v.co.x, v.co.z, -v.co.y))


def yaw_offset(bm):
    """How far a prop is turned away from square, from the directions its vertical faces point, weighted by area."""
    c = s = 0.
    for f in bm.faces:
        n = f.normal
        if abs(n.y) > .35: continue
        a = math.atan2(n.z, n.x) * 4; w = f.calc_area(); c += math.cos(a) * w; s += math.sin(a) * w
    return math.degrees(math.atan2(s, c)) / 4


def turn(bm, deg): bm.transform(Matrix.Rotation(math.radians(deg), 4, 'Y'))


def bounds(bm):
    lo = Vector((min(v.co[i] for v in bm.verts) for i in range(3))); hi = Vector((max(v.co[i] for v in bm.verts) for i in range(3)))
    return lo, hi


def islands(bm):
    bm.faces.ensure_lookup_table(); seen = set(); out = []
    for f in bm.faces:
        if f.index in seen: continue
        stack = [f]; seen.add(f.index); mem = []
        while stack:
            g = stack.pop(); mem.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h.index not in seen: seen.add(h.index); stack.append(h)
        out.append(mem)
    return out


def unspeckle(bm, limit):
    """Pieces with up to `limit` faces take the one ink role that covers most of their area."""
    for mem in islands(bm):
        if len(mem) > limit: continue
        area = {}
        for f in mem: area[f.material_index] = area.get(f.material_index, 0) + f.calc_area()
        best = max(area, key=area.get)
        for f in mem: f.material_index = best


def smooth_paint(bm, passes):
    """Neighbour majority by shared edge length: removes stray single triangles inside a colour region."""
    for _ in range(passes):
        nxt = {}
        for f in bm.faces:
            t = {f.material_index: f.calc_perimeter() * .45}
            for e in f.edges:
                for g in e.link_faces:
                    if g is not f: t[g.material_index] = t.get(g.material_index, 0) + e.calc_length()
            nxt[f] = max(t, key=t.get)
        for f, m in nxt.items(): f.material_index = m


def box(bm, lo, hi, mat):
    v = [bm.verts.new((x, y, z)) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]
    for q in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
        bm.faces.new([v[i] for i in q[::-1]]).material_index = mat


def disc(bm, r, y, mat, n=48, sx=1., sz=1., at=(0, 0)):
    c = bm.verts.new((at[0], y, at[1])); ring = [bm.verts.new((at[0] + math.sin(2 * math.pi * i / n) * r * sx, y, at[1] + math.cos(2 * math.pi * i / n) * r * sz)) for i in range(n)]
    for i in range(n): bm.faces.new((c, ring[i], ring[(i + 1) % n])).material_index = mat


def ink_lines(bm, width, angle=48, shortest=.08):
    """A thin black prism along every hard edge: the pen lines inside a silhouette."""
    if width <= 0: return
    todo = []
    for e in bm.edges:
        if len(e.link_faces) == 1: n = e.link_faces[0].normal.copy()
        elif len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(angle): n = e.link_faces[0].normal + e.link_faces[1].normal
        else: continue
        if e.calc_length() < shortest or n.length < 1e-4: continue
        if all(f.material_index in (INK, SHADE) for f in e.link_faces): continue                      # black on black
        todo.append((e.verts[0].co.copy(), e.verts[1].co.copy(), n.normalized()))
    for a, b, n in todo:
        d = (b - a).normalized(); s = d.cross(n).normalized() * width * .5; up = n * width * .45; dn = n * width * -.25
        A = [bm.verts.new(p + o) for p in (a - d * width * .25, b + d * width * .25) for o in (s + dn, up, -s + dn)]
        for q in ((3, 4, 1, 0), (4, 5, 2, 1)): bm.faces.new([A[i] for i in q]).material_index = OUTLINE


def hull(bm, width):
    """Inverted hull: the mesh pushed out along its normals and turned inside out, so only its rim shows."""
    if width <= 0: return
    src = [f for f in bm.faces if f.material_index not in (SHADE, OUTLINE)]
    acc = {}
    for f in src:
        for l in f.loops: acc[l.vert] = acc.get(l.vert, Vector()) + f.normal * l.calc_angle()
    new = {v: bm.verts.new(v.co + n.normalized() * width) for v, n in acc.items() if n.length > 1e-6}
    for f in src:
        vs = [new.get(v) for v in f.verts]
        if None in vs: continue
        try: bm.faces.new(vs[::-1]).material_index = OUTLINE
        except ValueError: pass


# ---- export ----

def export(name, bm, outline=.018, lines=0., angle=48, shortest=.08, smooth=50):
    bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.normal_update()
    if lines: ink_lines(bm, lines, angle, shortest)
    bm.normal_update(); hull(bm, outline); bm.normal_update()
    lo, hi = bounds(bm)
    for v in bm.verts: v.co = Vector((v.co.z, -v.co.x, v.co.y))        # game axes -> Blender axes that Unreal reads as X ahead, Y right, Z up
    bmesh.ops.reverse_faces(bm, faces=bm.faces[:]); bm.normal_update()  # that step is a mirror, so the faces turn round with it
    for f in bm.faces: f.smooth = True
    for e in bm.edges:
        if len(e.link_faces) != 2 or e.calc_face_angle(0) > math.radians(smooth): e.smooth = False
    # only the slots this mesh uses, in a fixed order (clearing a mesh's materials resets its indices, so they are set last)
    used = sorted({f.material_index for f in bm.faces}); idx = [used.index(f.material_index) for f in bm.faces]
    me = bpy.data.meshes.new(name); bm.to_mesh(me); tris = len(bm.faces); bm.free()
    me.materials.clear()
    for s in used: me.materials.append(material(SLOTS[s]))
    me.polygons.foreach_set('material_index', idx)
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    for o in bpy.data.objects: o.select_set(o is ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + '.fbx'), use_selection=True, object_types={'MESH'}, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
                             axis_forward='-Z', axis_up='Y', mesh_smooth_type='FACE', use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False)
    bpy.data.objects.remove(ob)
    cm = lambda v: [round(v.z * 100, 1), round(v.x * 100, 1), round(v.y * 100, 1)]
    manifest[name] = {'min': cm(lo), 'max': cm(hi), 'tris': tris, 'slots': [SLOTS[s] for s in used]}
    print(f'{name:24s}{tris:7d} tris  {cm(lo)} .. {cm(hi)}')


def figure(src, name, outline, lines=0.):
    parts, piv = load(src)
    # Generated figures were centred on their bounding box, which hair and bandana tails skew. Put each limb's joint in
    # the middle of the limb where it meets the body, then stand the whole figure over the middle of its hips.
    for p in ('ArmL', 'ArmR', 'LegL', 'LegR'):
        top = [v.co for v in parts[p].verts if v.co.y > (-.16 if p[0] == 'A' else -.1)]
        dz = (min(c.z for c in top) + max(c.z for c in top)) / 2; dx = (min(c.x for c in top) + max(c.x for c in top)) / 2 if p[0] == 'L' else 0.
        parts[p].transform(Matrix.Translation((-dx, 0, -dz))); piv[p] += Vector((dx, 0, dz))
    mid = (piv['LegL'].z + piv['LegR'].z) / 2
    neck = [v.co for v in parts['Head'].verts if v.co.y < .06]; nz = (min(c.z for c in neck) + max(c.z for c in neck)) / 2
    parts['Head'].transform(Matrix.Translation((0, 0, -nz))); piv['Head'].z += nz
    for p in piv: piv[p].z -= mid
    for p in ('Body', 'Head', 'ArmL', 'ArmR', 'LegL', 'LegR'):
        bm = parts[p]; bm.normal_update()
        unspeckle(bm, 60); smooth_paint(bm, 3)
        export(f'SM_{name}_{p}', bm, outline=outline, lines=lines)
    joints[name] = {p: [round(c, 4) for c in piv[p]] for p in piv}
    if name == 'Hero': joints['_heroHead'] = piv['Head'].copy(); joints['_heroBody'] = piv['Body'].copy()
    print(f'  {name}: moved {-mid * 100:+.1f} cm to stand over its hips')


def prop(src, square=True, yaw=0, limit=400, passes=2):
    parts, _ = load(src); bm = next(iter(parts.values())); bm.normal_update()
    if square:
        off = yaw_offset(bm); turn(bm, off); print(f'  {src}: turned {off:+.1f} degrees to stand square')
    if yaw: turn(bm, yaw)
    bm.normal_update(); unspeckle(bm, limit); smooth_paint(bm, passes)
    return bm


def seat(bm, height=None, width=None, x='centre', z='centre'):
    """Scale to a height or width and put the origin on the ground, at the centre or at the low side of x / z."""
    lo, hi = bounds(bm); s = height / (hi.y - lo.y) if height else width / (hi.x - lo.x) if width else 1.
    at = Vector(((lo.x + hi.x) / 2 if x == 'centre' else lo.x, lo.y, (lo.z + hi.z) / 2 if z == 'centre' else lo.z))
    bm.transform(Matrix.Scale(s, 4) @ Matrix.Translation(-at)); return bm


def contact_shadow(bm, sx, sz, z=0.): disc(bm, .5, .012, SHADE, 28, sx, sz, (0, z))


def coin():
    """Two clean pieces: the disc gets a red face inside a white rim, the raised yen sign stays white."""
    bm = prop('Coin', square=False, limit=0, passes=0)
    big, glyph = sorted(islands(bm), key=len, reverse=True)[:2]
    # the disc's axis is the direction its area faces most
    best, axis = -1, None
    for i in range(180):
        d = Vector((math.cos(math.radians(i)), 0, math.sin(math.radians(i)))); a = sum(f.calc_area() for f in big if abs(f.normal.dot(d)) > .95)
        if a > best: best, axis = a, d
    turn(bm, math.degrees(math.atan2(axis.z, axis.x)) - 90)            # face along z, so an unspun coin shows its face
    lo, hi = bounds(bm); c = (lo + hi) / 2; R = (hi.y - lo.y) / 2; bm.normal_update()
    for f in big:
        m = f.calc_center_median() - c; r = math.hypot(m.x, m.y)
        f.material_index = ACCENT if abs(f.normal.z) > .6 and r < R * .78 else PAPER
    for f in glyph: f.material_index = PAPER
    # raise the coin so it turns at hip height, around its own middle
    seat(bm, height=.74); lo, hi = bounds(bm); bm.transform(Matrix.Translation((0, .23, 0)))
    export('SM_Coin', bm, outline=.02, lines=.014, angle=40, shortest=.02)


def stripes(bm, board, pitch=.3):
    """Cuts a plank along diagonals and paints every other band black."""
    lo = Vector((min(v.co[i] for f in board for v in f.verts) for i in range(3))); hi = Vector((max(v.co[i] for f in board for v in f.verts) for i in range(3)))
    n = Vector((1, -.6, 0)).normalized(); key = lambda c: (c - lo).dot(n); a, b = sorted((key(Vector((lo.x, hi.y, 0))), key(Vector((hi.x, lo.y, 0))))); faces = set(board)
    for i in range(int(a / pitch) - 1, int(b / pitch) + 2):
        geom = list(faces) + list({e for f in faces for e in f.edges}) + list({v for f in faces for v in f.verts})
        r = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=lo + n * i * pitch, plane_no=n); faces |= {g for g in r['geom'] if isinstance(g, bmesh.types.BMFace)}
    for f in faces: f.material_index = INK if math.floor(key(f.calc_center_median()) / pitch) % 2 else PAPER


def centre(mem): c = Vector(); [c.__iadd__(f.calc_center_median()) for f in mem]; return c / len(mem)


def extent(mem):
    vs = [v.co for f in mem for v in f.verts]; return [max(c[i] for c in vs) - min(c[i] for c in vs) for i in range(3)]


def barrier():
    bm = seat(prop('Barrier', limit=0, passes=0), width=1.62); parts = sorted(islands(bm), key=lambda m: -extent(m)[0] * extent(m)[1]); lo, hi = bounds(bm)
    planks = [m for m in parts if extent(m)[0] > .7 * extent(parts[0])[0] and .15 < extent(m)[1] < .8]       # a front and a back one
    for m in parts:
        for f in m: f.material_index = ACCENT if centre(m).y > hi.y * .8 else INK                    # lamp on top, black legs
    for m in planks: stripes(bm, m)
    contact_shadow(bm, 1.9, .9); export('SM_Barrier', bm, outline=.02, lines=.02)


def sign():
    """White board, black posts, and a bold chevron laid over the front face."""
    bm = seat(prop('Sign', limit=0, passes=0), height=2.35); parts = sorted(islands(bm), key=len, reverse=True)
    for m in parts:
        e = extent(m); post = e[1] > .9 and e[0] < .3 or e[0] < .12 or e[1] < .15
        for f in m: f.material_index = INK if post else PAPER
    c = centre(parts[0]); w, h, t = .52, .30, .17; front = min(v.co.z for v in bm.verts if abs(v.co.x - c.x) < .6 and abs(v.co.y - c.y) < .4)    # clear of the old relief
    pts = [(-w, h), (-w + t * 1.25, h), (0, -h + t * 1.45), (w - t * 1.25, h), (w, h), (0, -h - .06)]
    vs = [bm.verts.new((c.x + x, c.y + y, front - .025)) for x, y in pts]
    for q in ((0, 1, 2, 5), (5, 2, 3, 4)):
        f = bm.faces.new([vs[i] for i in q]); f.normal_update(); f.material_index = ACCENT
        if f.normal.z > 0: f.normal_flip()
    export('SM_Sign', bm, outline=.02, lines=.02)


def track():
    """One 10 m stretch of rooftop as a single mesh: slab, ink edges, paving seams, lane dashes."""
    bm = bmesh.new(); box(bm, (-3.3, -.2, 0), (3.3, 0, 10), PAPER)
    for x in (-3.3, 3.3): box(bm, (x - .06, -.105, 0), (x + .06, .145, 10), INK)
    for i in range(5): box(bm, (-3.24, .001, i * 2 - .015), (3.24, .006, i * 2 + .015), SHADE)
    for i in range(10):
        for x in (-1, 1): box(bm, (x - .025, .001, i), (x + .025, .01, i + .5), SHADE)
    # a far lower street either side, so gaps between buildings show paper, not sky
    box(bm, (-14, -.6, 0), (-3.36, -.5, 10), PAPER); box(bm, (3.36, -.6, 0), (14, -.5, 10), PAPER)
    export('SM_Track', bm, outline=0)


def skyline():
    """Two rows of towers on the horizon with water tanks, aerials and lit windows. Never scrolls."""
    rng = random.Random(7); bm = bmesh.new()
    for row in range(2):
        x = -160.
        while x < 160:
            w = 6 + rng.random() * 10; h = 4 + rng.random() * (22 if row == 0 else 14); z = 150 + row * 30; m = INK if row == 0 else SHADE
            if row == 1: h += 16
            box(bm, (x, -6, z), (x + w, h, z + 4), m)
            k = rng.random()
            if k < .35: box(bm, (x + w * .3, h, z), (x + w * .6, h + 1.6, z + 2), m)
            elif k < .6: box(bm, (x + w * .5 - .12, h, z), (x + w * .5 + .12, h + 4, z + .3), m); box(bm, (x + w * .5 - 1, h + 3, z), (x + w * .5 + 1, h + 3.2, z + .3), m)
            if row == 0:
                for wy in range(1, int(h / 2.2)):
                    for wx in range(int(w / 2)):
                        if rng.random() < .22: box(bm, (x + .7 + wx * 2, wy * 2.2, z - .05), (x + 1.5 + wx * 2, wy * 2.2 + .9, z), PAPER)
            x += w + rng.random() * 3
    export('SM_Skyline', bm, outline=0)


def simple():
    bm = bmesh.new(); disc(bm, .5, 0, SHADE, 64); export('SM_Shadow', bm, outline=0)                     # lies flat, one metre across
    bm = bmesh.new(); disc(bm, .5, 0, ACCENT, 96)
    for v in bm.verts: v.co = Vector((v.co.x, v.co.z, 0))
    for f in bm.faces: f.normal_update(); (f.normal_flip() if f.normal.z > 0 else None)
    export('SM_Disc', bm, outline=0)                                                                    # stands up facing the camera: sun and moon mask
    bm = bmesh.new(); v = [bm.verts.new(p) for p in ((-.5, -.5, 0), (-.5, .5, 0), (.5, .5, 0), (.5, -.5, 0))]; f = bm.faces.new(v); f.normal_update(); (f.normal_flip() if f.normal.z > 0 else None); f.material_index = PAPER
    export('SM_Backdrop', bm, outline=0)
    # a hole in the roof: black, with a torn paper rim
    bm = bmesh.new(); rng = random.Random(3); n = 26; pts = []
    for i in range(n):
        a = 2 * math.pi * i / n; px = max(-1, min(1, math.cos(a) * 1.35)) * .9; pz = max(-1, min(1, math.sin(a) * 1.35)) * 1.5
        pts.append((px, pz, rng.uniform(.03, .13)))
    c = bm.verts.new((0, .02, 1.2)); inner = [bm.verts.new((x, .02, 1.2 + z)) for x, z, _ in pts]; outer = [bm.verts.new((x * (1 + r), .035, 1.2 + z * (1 + r * .7))) for x, z, r in pts]
    for i in range(n):
        j = (i + 1) % n; bm.faces.new((c, inner[i], inner[j])).material_index = INK; bm.faces.new((inner[i], outer[i], outer[j], inner[j])).material_index = PAPER
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    for f in bm.faces:
        f.normal_update()
        if f.normal.y < 0: f.normal_flip()
    export('SM_Gap', bm, outline=.02, lines=.03, shortest=.01)


def main():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        if f.endswith('.fbx'): os.remove(os.path.join(OUT, f))
    figure('Hero', 'Hero', .016); figure('Crew', 'Crew', .014); figure('Thug', 'Thug', .016)
    for o in ('Delivery', 'Ronin'):
        parts, _ = load('Outfit_' + o)
        for p, bm in parts.items():
            at = joints['_hero' + p]; bm.transform(Matrix.Translation((0, 0, -at.z))); bm.normal_update(); export(f'SM_Outfit_{o}_{p}', bm, outline=.014)

    barrier(); sign()
    parts, _ = load('Train'); b = next(iter(parts.values())); b.normal_update(); contact_shadow(b, 2.4, 7.4, 2.9); export('SM_Train', b, outline=.024, lines=.022)
    coin()
    for n, h in (('Magnet', .85), ('Dash', .8)):
        b = seat(prop(n, limit=0), height=h); b.transform(Matrix.Translation((0, .3, 0))); export('SM_' + n, b, outline=.022, lines=.018)
    # side buildings: origin at the roof edge, extending away from the track and ahead
    for src, h in (('BuildingCity', 7.7), ('BuildingAlley', 9.1), ('Containers', 8.2)):
        b = seat(prop(src), height=h, x='low', z='low')
        if src == 'BuildingAlley':                                                                      # the lantern on its arm over the street is the chapter's one light
            for m in islands(b):
                e, c = extent(m), centre(m)
                if c.x < 1.6 and 2 < c.y < 5 and .25 < e[0] < 1.2 and .25 < e[2] < 1.2 and .4 < e[1] < 1.6 and len(m) > 40:
                    print('  lantern:', len(m), 'faces at', [round(x, 2) for x in c], 'size', [round(x, 2) for x in e])
                    for f in m: f.material_index = ACCENT
        export('SM_' + src, b, outline=.03, lines=.035, shortest=.12)
    parts, _ = load('KaijuShadow'); b = next(iter(parts.values()))
    for f in b.faces: f.material_index = SHADE
    b.normal_update(); export('SM_KaijuShadow', b, outline=0)
    reset(); track(); skyline(); simple()

    json.dump(manifest, open(os.path.join(PROJECT, 'ArtSource', 'manifest.json'), 'w'), indent=1)
    with open(os.path.join(PROJECT, 'Source', 'InkRun', 'Game', 'InkArt.inl'), 'w') as f:
        f.write('// Written by Tools/build_art.py. Joint positions in metres, game axes (x right, y up, z ahead).\n')
        for n, j in joints.items():
            if n[0] == '_': continue
            f.write(f'static const FInkFigureJoints {n}Joints = {{ ' + ', '.join('{ %.4ff, %.4ff, %.4ff }' % tuple(c + 0. for c in j[p]) for p in ('Body', 'Head', 'ArmL', 'ArmR', 'LegL', 'LegR')) + ' };\n')
    print('total', sum(m['tris'] for m in manifest.values()), 'triangles in', len(manifest), 'meshes')


if __name__ == '__main__': main()
