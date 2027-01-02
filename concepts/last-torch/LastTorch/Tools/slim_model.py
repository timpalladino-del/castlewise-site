"""Makes a light game model out of a very fine one: fewer triangles, with the lost carving and the soft shade in its creases baked into pictures.

    python3 Tools/slim_model.py <fine.glb> <out.glb> [triangles] [picture size]

The result has the same three pictures as every model in ArtSource/Raw (Color, NormalGL, ORM); the red of ORM is the shade.
"""
import bpy, sys, os, tempfile, numpy as np
src, out, tris, size = sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 16000, int(sys.argv[4]) if len(sys.argv) > 4 else 2048
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene
bpy.ops.import_scene.gltf(filepath=src, merge_vertices=True); fine = next(o for o in bpy.data.objects if o.type == 'MESH'); fine.data.transform(fine.matrix_world); fine.parent = None; fine.matrix_world.identity()
pic = {i.name.split('_')[0]: i for i in bpy.data.images}; print(os.path.basename(src), len(fine.data.polygons), {k: tuple(i.size) for k, i in pic.items()}, flush=True)
low = fine.copy(); low.data = fine.data.copy(); s.collection.objects.link(low); bpy.context.view_layer.objects.active = low
k = low.modifiers.new('d', 'DECIMATE'); k.ratio = tris / len(low.data.polygons); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(low.evaluated_get(bpy.context.evaluated_depsgraph_get())); low.modifiers.clear(); low.data = me
for p in me.polygons: p.use_smooth = True
if me.has_custom_normals: me.normals_split_custom_set([(0, 0, 0)] * len(me.loops))
def target(name):
    i = bpy.data.images.new(name, size, size, float_buffer=False); i.colorspace_settings.name = 'Non-Color'; m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree.nodes.new('ShaderNodeTexImage'); n.image = i; m.node_tree.nodes.active = n; me.materials.clear(); me.materials.append(m); return i
s.render.engine = 'CYCLES'; s.cycles.device = 'CPU'; s.cycles.use_denoising = False; s.render.threads_mode = 'FIXED'; s.render.threads = int(os.environ.get('THREADS', 2)); ext = max(fine.dimensions) * .012
for o in bpy.data.objects: o.select_set(o in (fine, low))
bump = target('Bump'); s.cycles.samples = 1; bpy.ops.object.bake(type='NORMAL', use_selected_to_active=True, cage_extrusion=ext, max_ray_distance=ext * 2.5, margin=12, normal_space='TANGENT')
shade = target('Shade'); s.cycles.samples = 24; w = bpy.data.worlds.new('w'); s.world = w; w.light_settings.distance = max(fine.dimensions) * .35; fine.hide_render = True; fine.select_set(False); bpy.ops.object.bake(type='AO', margin=12)
px = lambda i: np.array(i.pixels[:], np.float32).reshape(i.size[1], i.size[0], -1)[..., :3]
from PIL import Image
T = tempfile.mkdtemp(); flip = lambda a: Image.fromarray((np.clip(a[::-1], 0, 1) * 255).astype(np.uint8))
def save(img, name): f = os.path.join(T, name + '.jpg'); img.save(f, quality=90); return f
ao = px(shade)[..., 0]; col = flip(px(pic['Color'])).resize((size, size), Image.LANCZOS); orm = np.asarray(flip(px(pic['ORM'])).resize((size, size), Image.LANCZOS)).copy(); orm[..., 0] = (ao[::-1] * 255).astype(np.uint8)
files = dict(Color=save(col, 'Color'), NormalGL=save(flip(px(bump)), 'NormalGL'), ORM=save(Image.fromarray(orm), 'ORM'))
bpy.data.objects.remove(fine); m = bpy.data.materials.new('m'); m.use_nodes = True; n = m.node_tree; b = n.nodes['Principled BSDF']; tex = {}
for key, f in files.items(): i = bpy.data.images.load(f); i.name = f'{key}_{os.path.splitext(os.path.basename(out))[0]}'; i.colorspace_settings.name = 'sRGB' if key == 'Color' else 'Non-Color'; t = n.nodes.new('ShaderNodeTexImage'); t.image = i; tex[key] = t
n.links.new(tex['Color'].outputs[0], b.inputs['Base Color']); q = n.nodes.new('ShaderNodeSeparateColor'); n.links.new(tex['ORM'].outputs[0], q.inputs[0]); n.links.new(q.outputs[1], b.inputs['Roughness']); n.links.new(q.outputs[2], b.inputs['Metallic']); nm = n.nodes.new('ShaderNodeNormalMap'); n.links.new(tex['NormalGL'].outputs[0], nm.inputs[1]); n.links.new(nm.outputs[0], b.inputs['Normal'])
me.materials.clear(); me.materials.append(m); bpy.ops.object.select_all(action='DESELECT'); low.select_set(True); bpy.ops.export_scene.gltf(filepath=out, export_format='GLB', use_selection=True, export_image_format='AUTO')
print('->', os.path.basename(out), len(me.polygons), 'triangles', os.path.getsize(out) // 1024, 'KB')
