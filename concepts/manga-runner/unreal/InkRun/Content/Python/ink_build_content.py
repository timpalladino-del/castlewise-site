"""Imports the Blender meshes, characters, textures and sounds, and builds the materials. Run by Tools/setup.sh:

    UnrealEditor-Cmd InkRun.uproject -run=pythonscript -script="<project>/Content/Python/ink_build_content.py"

Safe to run again: it replaces what it made. Every mesh is checked against ArtSource/World/manifest.json, so a wrong axis or
scale stops the build here instead of showing up as a sideways city.
"""
import json, os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ART = os.path.join(PROJECT, 'ArtSource'); WORLD = os.path.join(ART, 'World')
ROOT = '/Game/InkRun'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
problems = []
manifest = json.load(open(os.path.join(WORLD, 'manifest.json')))


def fresh(name, folder, cls, factory):
    path = f'{ROOT}/{folder}/{name}'
    if lib.does_asset_exist(path): lib.delete_asset(path)
    asset = tools.create_asset(name, f'{ROOT}/{folder}', cls, factory)
    if not asset: raise RuntimeError(f'could not create {path}')
    return asset


def task(file, folder, options=None):
    t = unreal.AssetImportTask()
    t.filename = file; t.destination_path = f'{ROOT}/{folder}'; t.destination_name = os.path.splitext(os.path.basename(file))[0]
    t.automated = True; t.replace_existing = True; t.save = False
    if options: t.options = options
    return t


def import_textures():
    files = sorted(f for f in os.listdir(WORLD) if f.startswith('T_') and f.endswith(('.jpg', '.png')))
    tools.import_asset_tasks([task(os.path.join(WORLD, f), 'Textures') for f in files]); out = {}
    TC = unreal.TextureCompressionSettings
    for f in files:
        n = os.path.splitext(f)[0]; t = unreal.load_asset(f'{ROOT}/Textures/{n}')
        if not isinstance(t, unreal.Texture2D): problems.append(f'{f}: not imported'); continue
        colour = not n.endswith(('_Normal', '_ORM', '_Cut', '_Lit'))
        t.set_editor_property('srgb', colour)
        if n.endswith('_Normal'): t.set_editor_property('compression_settings', TC.TC_NORMALMAP); t.set_editor_property('flip_green_channel', True)      # painted for OpenGL
        elif n.endswith(('_ORM', '_Cut', '_Lit')): t.set_editor_property('compression_settings', TC.TC_MASKS)
        t.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD if colour else unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if n.endswith('_Normal') else unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
        t.modify(); lib.save_loaded_asset(t); out[n] = t
    return out


class Graph:
    """A few lines of material graph: inputs, small pieces of HLSL, and what they drive."""
    def __init__(s, name, textures, **props):
        s.m = fresh(name, 'Materials', unreal.Material, unreal.MaterialFactoryNew()); s.name = name; s.tex = textures; s.y = -600
        for k, v in props.items(): s.m.set_editor_property(k, v)
    def node(s, cls, x=-900, **props):
        n = mel.create_material_expression(s.m, cls, x, s.y); s.y += 130
        for k, v in props.items(): n.set_editor_property(k, v)
        return n
    def colour(s, name, rgb=(1, 1, 1)): return s.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*rgb, 1))
    def scalar(s, name, v): return s.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=v)
    def picture(s, param, texture, kind='COLOR'):
        n = s.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=param, texture=s.tex[texture]); n.set_editor_property('sampler_type', getattr(unreal.MaterialSamplerType, 'SAMPLERTYPE_' + kind)); return n
    def uv(s): return s.node(unreal.MaterialExpressionTextureCoordinate)
    def code(s, text, out, **pins):
        """HLSL whose inputs are nodes, or (node, output name)."""
        n = s.node(unreal.MaterialExpressionCustom, -350, output_type=out, code=text); names = []
        for k in pins: p = unreal.CustomInput(); p.set_editor_property('input_name', k); names.append(p)
        n.set_editor_property('inputs', names)
        for k, v in pins.items():
            src, pin = v if isinstance(v, tuple) else (v, '')
            if not mel.connect_material_expressions(src, pin, n, k): problems.append(f'{s.name}: could not connect {k}')
        return n
    def out(s, **links):
        for k, v in links.items():
            src, pin = v if isinstance(v, tuple) else (v, '')
            if not mel.connect_material_property(src, pin, getattr(MP, 'MP_' + k)): problems.append(f'{s.name}: could not connect {k}')
        mel.recompile_material(s.m); lib.save_loaded_asset(s.m); return s.m


HOLES = '''
float Keep = 1;
Keep *= (P.x > A.x && P.x < A.y && abs(P.y - A.z) < A.w) ? 0 : 1;
Keep *= (P.x > B.x && P.x < B.y && abs(P.y - B.z) < B.w) ? 0 : 1;
Keep *= (P.x > C.x && P.x < C.y && abs(P.y - C.z) < C.w) ? 0 : 1;
Keep *= (P.x > D.x && P.x < D.y && abs(P.y - D.z) < D.w) ? 0 : 1;
return Keep;'''
DYE = '''
float Other = max(T.g, T.b); float W = Dye * smoothstep(0.30, 0.10, Other / max(T.r, 0.001)) * smoothstep(0.01, 0.05, T.r);
return lerp(T, Jacket * T.r * 1.7 + Other * 0.6, W) * Tint;'''
BL, SM = unreal.BlendMode, unreal.MaterialShadingModel


def make_materials(tex):
    out = {}
    def holes(g):                                                # open trenches in the road: ahead from, ahead to, sideways centre, half width
        none = unreal.LinearColor(0, 0, 0, 0); p = [g.node(unreal.MaterialExpressionVectorParameter, parameter_name=f'Hole{i}', default_value=none) for i in range(4)]
        return g.code(HOLES, F1, P=g.node(unreal.MaterialExpressionWorldPosition), **{k: (n, 'RGBA') for k, n in zip('ABCD', p)})
    def paint(name, cut):
        """Solid colours painted on the corners. U holds roughness (+2 for metal), V the glow; the importer turns V upside down."""
        g = Graph(name, tex, two_sided=True, **({'blend_mode': BL.BLEND_MASKED} if cut else {})); v = g.node(unreal.MaterialExpressionVertexColor); uv = g.uv(); tint = g.colour('Tint')
        c = g.code('return pow(max(V, 0.0001), 2.2) * Tint;', F3, V=(v, ''), Tint=tint)
        e = g.code('float G = max(0, 1 - UV.y); return C * (G * (G > 1 ? Glow : Shine) + Lift);', F3, C=c, UV=uv, Glow=g.scalar('Glow', 1.), Shine=g.scalar('Shine', 1.), Lift=g.scalar('Lift', .06))
        links = dict(BASE_COLOR=c, EMISSIVE_COLOR=e, METALLIC=g.code('return UV.x > 1.5 ? 0.85 : 0;', F1, UV=uv), ROUGHNESS=g.code('return UV.x > 1.5 ? UV.x - 2 : UV.x;', F1, UV=uv))
        if cut: links['OPACITY_MASK'] = holes(g)
        return g.out(**links)
    out['Paint'] = paint('M_InkPaint', False); out['RoadPaint'] = paint('M_InkRoadPaint', True)
    def sheet(name, cut):
        g = Graph(name, tex, two_sided=True, **({'blend_mode': BL.BLEND_MASKED} if cut else {})); t = g.picture('Sheet', 'T_Facades'); c = g.code('return T * Tint;', F3, T=t, Tint=g.colour('Tint'))
        links = dict(BASE_COLOR=c, EMISSIVE_COLOR=g.code('float3 Warm = float3(1.0, 0.42, 0.10); return C * Lift + Warm * (0.30 + C * 1.6) * Lit * Windows * 3.2;', F3, C=c, Lift=g.scalar('Lift', .34), Lit=(g.picture('Lights', 'T_Facades_Lit', 'MASKS'), 'R'), Windows=g.scalar('Windows', 0.)), ROUGHNESS=g.scalar('Rough', .62))
        if cut: links['OPACITY_MASK'] = (g.picture('Mask', 'T_Facades_Cut', 'MASKS'), 'R')
        return g.out(**links)
    whole, cutout = sheet('M_InkSheet', False), sheet('M_InkSheetCut', True)
    def instance(name, parent, **pics):
        i = fresh(name, 'Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); mel.set_material_instance_parent(i, parent)
        for k, v in pics.items(): mel.set_material_instance_texture_parameter_value(i, k, tex[v])
        mel.update_material_instance(i); lib.save_loaded_asset(i); return i
    for f in ('Facades', 'Facades2'): out[f] = instance('MI_' + f, whole, Sheet='T_' + f, Lights=f'T_{f}_Lit'); out[f + 'Cut'] = instance(f'MI_{f}Cut', cutout, Sheet='T_' + f, Mask=f'T_{f}_Cut', Lights=f'T_{f}_Lit')
    g = Graph('M_InkRoad', tex, blend_mode=BL.BLEND_MASKED); t = g.picture('Sheet', 'T_Road'); c = g.code('return T * Tint;', F3, T=t, Tint=g.colour('Tint'))
    out['Road'] = g.out(BASE_COLOR=c, EMISSIVE_COLOR=g.code('return C * 0.05;', F3, C=c), ROUGHNESS=g.scalar('Rough', .78), OPACITY_MASK=holes(g))
    g = Graph('M_InkSkin', tex); mel.set_material_usage(g.m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    # outfits: anything clearly red on him takes the outfit's colour, keeping its folds and highlights
    c = g.code(DYE, F3, T=g.picture('Colour', 'T_Hero_Color'), Tint=g.colour('Tint'), Jacket=g.colour('Jacket'), Dye=g.scalar('Dye', 0.)); orm = g.picture('ORM', 'T_Hero_ORM', 'MASKS')
    out['Skin'] = g.out(BASE_COLOR=c, EMISSIVE_COLOR=g.code('return C * Lift;', F3, C=c, Lift=g.scalar('Lift', .10)), ROUGHNESS=(orm, 'G'), NORMAL=(g.picture('Bumps', 'T_Hero_Normal', 'NORMAL'), ''))
    for who in ('Hero', 'Crew', 'Tram'): out[who] = instance('MI_' + who, out['Skin'], Colour=f'T_{who}_Color', ORM=f'T_{who}_ORM', Bumps=f'T_{who}_Normal')
    # the painted sky is drawn as see-through so that the haze leaves it alone
    g = Graph('M_InkSky', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_TRANSLUCENT, use_translucency_vertex_fog=False, two_sided=True)
    out['Sky'] = g.out(EMISSIVE_COLOR=g.code('return T * Tint * Power;', F3, T=g.picture('Sheet', 'T_Sky'), Tint=g.colour('Tint'), Power=g.scalar('Power', 1.)), OPACITY=g.scalar('Cover', 1.))
    g = Graph('M_InkGlow', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_ADDITIVE, two_sided=True, use_translucency_vertex_fog=False); v = g.node(unreal.MaterialExpressionVertexColor); uv = g.uv()
    out['Glow'] = g.out(EMISSIVE_COLOR=g.code('float E = saturate(1 - abs(UV.x * 2 - 1)); float3 H = pow(max(C, 0.0001), 2.2); return (H * E * Power + pow(E, 4) * 1.2 * (0.35 + H)) * A;', F3, C=(v, ''), A=(v, 'A'), UV=uv, Power=g.scalar('Power', 4.)))
    g = Graph('M_InkDust', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_TRANSLUCENT, two_sided=True); v = g.node(unreal.MaterialExpressionVertexColor); uv = g.uv()
    out['Dust'] = g.out(EMISSIVE_COLOR=g.code('return pow(max(C, 0.0001), 2.2) * Bright;', F3, C=(v, ''), Bright=g.scalar('Bright', 1.)), OPACITY=g.code('float R = length(UV * 2 - 1); return A * smoothstep(1, 0.1, R);', F1, A=(v, 'A'), UV=uv))
    return out


def options(skeletal):
    ui = unreal.FbxImportUI(); kind = unreal.FBXImportType.FBXIT_SKELETAL_MESH if skeletal else unreal.FBXImportType.FBXIT_STATIC_MESH
    for k, v in dict(automated_import_should_detect_type=False, mesh_type_to_import=kind, import_as_skeletal=skeletal, import_mesh=True, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False).items(): ui.set_editor_property(k, v)
    if skeletal:
        d = ui.skeletal_mesh_import_data
        for k, v in dict(normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, use_t0_as_ref_pose=False).items(): d.set_editor_property(k, v)
    else:
        d = ui.static_mesh_import_data
        for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, build_nanite=False, remove_degenerates=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, vertex_color_import_option=unreal.VertexColorImportOption.REPLACE).items(): d.set_editor_property(k, v)
    return ui


def import_meshes(mats):
    solid, moving = options(False), options(True)
    for n in manifest:                                           # an asset of the other kind, or an old skeleton, would make the importer ask
        for p in (f'{ROOT}/Meshes/{n}', f'{ROOT}/Meshes/{n}_Skeleton'):
            if lib.does_asset_exist(p): lib.delete_asset(p)
    tools.import_asset_tasks([task(os.path.join(WORLD, n + '.fbx'), 'Meshes', moving if n.startswith('SK_') else solid) for n in manifest])
    for name, want in manifest.items():
        mesh = unreal.load_asset(f'{ROOT}/Meshes/{name}'); skeletal = name.startswith('SK_')
        if not isinstance(mesh, unreal.SkeletalMesh if skeletal else unreal.StaticMesh): problems.append(f'{name}: not imported'); continue
        slots = list(mesh.get_editor_property('materials' if skeletal else 'static_materials')); seen = []
        for i, s in enumerate(slots):
            label = str(s.get_editor_property('material_slot_name')); role = next((r for r in sorted(mats, key=len, reverse=True) if label == r or label.startswith((r + '_', r + '.'))), None); seen.append(label)
            if not role: problems.append(f'{name}: unknown material slot {label}'); continue
            if name == 'SM_RoadPaint' and role == 'Paint': role = 'RoadPaint'
            if skeletal: s.set_editor_property('material_interface', mats[role]); slots[i] = s
            else: mesh.set_material(i, mats[role])
        if skeletal: mesh.set_editor_property('materials', slots); b = mesh.get_bounds(); lo, hi = b.origin - b.box_extent, b.origin + b.box_extent; slack = .06
        else: b = mesh.get_bounding_box(); lo, hi = b.min, b.max; slack = .01
        if len(slots) != len(want['slots']): problems.append(f'{name}: material slots {seen}, expected {want["slots"]}')
        off = max(abs(a - c) for a, c in zip((lo.x, lo.y, lo.z, hi.x, hi.y, hi.z), want['min'] + want['max'])); size = max(h - l for l, h in zip(want['min'], want['max']))
        if off > max(1., size * slack): problems.append(f'{name}: bounds ({lo.x:.0f},{lo.y:.0f},{lo.z:.0f})..({hi.x:.0f},{hi.y:.0f},{hi.z:.0f}) but Blender wrote {want["min"]}..{want["max"]}')
        lib.save_loaded_asset(mesh)
    for n in manifest:
        if n.startswith('SK_') and lib.does_asset_exist(f'{ROOT}/Meshes/{n}_Skeleton'): lib.save_asset(f'{ROOT}/Meshes/{n}_Skeleton')
    return len(manifest)


def import_audio():
    files = sorted(f for f in os.listdir(os.path.join(ART, 'Audio')) if f.endswith('.wav'))
    tools.import_asset_tasks([task(os.path.join(ART, 'Audio', f), 'Audio') for f in files])
    for f in files:
        a = unreal.load_asset(f'{ROOT}/Audio/{f[:-4]}')
        if not isinstance(a, unreal.SoundWave): problems.append(f'{f}: not imported')
        else: lib.save_loaded_asset(a)
    return len(files)


def sky_cube():
    """The engine's own soft daylight cube lights the shadows. A copy inside the project makes sure it is packaged."""
    to = f'{ROOT}/Textures/T_Ambient'
    if lib.does_asset_exist(to): return
    for p in ('/Engine/MapTemplates/Sky/DaylightAmbientCubemap', '/Engine/EngineResources/GrayLightTextureCube', '/Engine/EngineResources/DefaultTextureCube'):
        if lib.does_asset_exist(p) and lib.duplicate_asset(p, to): lib.save_asset(to); unreal.log('InkContent: ambient light from ' + p); return
    problems.append('no ambient cube map found in the engine')


for d in ('Meshes', 'Materials', 'Textures'):                     # everything in these folders is made by this script
    if lib.does_directory_exist(f'{ROOT}/{d}'): lib.delete_directory(f'{ROOT}/{d}')
pictures = import_textures()
sky_cube()
mats = make_materials(pictures)
meshes = import_meshes(mats)
sounds = import_audio()
for p in problems: unreal.log_error('InkContent: ' + p)
unreal.log(f'InkContent: {len(pictures)} textures, {len(mats)} materials, {meshes} meshes, {sounds} sounds, {len(problems)} problems')
