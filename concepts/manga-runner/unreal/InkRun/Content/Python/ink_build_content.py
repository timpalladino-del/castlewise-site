"""Imports the Blender meshes and the sounds, and builds the ink materials. Run by Tools/setup.sh:

    UnrealEditor-Cmd InkRun.uproject -run=pythonscript -script="<project>/Content/Python/ink_build_content.py"

Safe to run again: it replaces what it made. Every imported mesh is checked against ArtSource/manifest.json, so a wrong
axis or scale stops the build here instead of showing up as a sideways city.
"""
import json, os, sys
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ART = os.path.join(PROJECT, 'ArtSource')
ROOT = '/Game/InkRun'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
problems = []

# Same two-step shading as the original: paper where the light reaches, screentone dots where it does not.
INK_HLSL = '''
float NdotL = dot(normalize(N), normalize(float3(-0.527, 0.369, 0.766))) * 0.5 + 0.5;
float Cell = max(3.0, ResolvedView.ViewSizeAndInvSize.y * 7.0 / 1920.0);
float2 P = frac(Parameters.SvPosition.xy / Cell) - 0.5;
float Ink = step(NdotL, Threshold) * step(dot(P, P), 0.1089);
return lerp(Base, float3(0.006, 0.006, 0.006), Ink);
'''
ROLES = {'InkPaper': ((255, 255, 255), True), 'InkAccent': ((224, 32, 42), True), 'InkTone': ((191, 191, 191), True), 'InkSkin': ((255, 242, 230), True),
         'Ink': ((18, 18, 18), False), 'InkOutline': ((18, 18, 18), False), 'InkShade': ((191, 191, 191), False), 'InkFlat': ((255, 255, 255), False)}


def fresh(name, folder, cls, factory):
    path = f'{ROOT}/{folder}/{name}'
    if lib.does_asset_exist(path): lib.delete_asset(path)
    asset = tools.create_asset(name, f'{ROOT}/{folder}', cls, factory)
    if not asset: raise RuntimeError(f'could not create {path}')
    return asset


def make_materials():
    m = fresh('M_Ink', 'Materials', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    base = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -700, -100)
    base.set_editor_property('parameter_name', 'Base'); base.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
    shade = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 120)
    shade.set_editor_property('parameter_name', 'Threshold'); shade.set_editor_property('default_value', 0.45)
    normal = mel.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -700, 240)
    code = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -350, 0)
    code.set_editor_property('description', 'Ink and screentone'); code.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3); code.set_editor_property('code', INK_HLSL)
    pins = []
    for n in ('Base', 'Threshold', 'N'):
        p = unreal.CustomInput(); p.set_editor_property('input_name', n); pins.append(p)
    code.set_editor_property('inputs', pins)
    for src, pin in ((base, 'Base'), (shade, 'Threshold'), (normal, 'N')):
        if not mel.connect_material_expressions(src, '', code, pin): problems.append(f'M_Ink: could not connect {pin}')
    if not mel.connect_material_property(code, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR): problems.append('M_Ink: could not connect emissive')
    mel.recompile_material(m); lib.save_loaded_asset(m)
    out = {}
    for role, (rgb, dots) in ROLES.items():
        i = fresh('MI_' + role, 'Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(i, m)
        lin = [c / 255 / 12.92 if c / 255 <= .04045 else ((c / 255 + .055) / 1.055) ** 2.4 for c in rgb]
        mel.set_material_instance_vector_parameter_value(i, 'Base', unreal.LinearColor(*lin, 1)); mel.set_material_instance_scalar_parameter_value(i, 'Threshold', .45 if dots else -1.)
        mel.update_material_instance(i); lib.save_loaded_asset(i); out[role] = i
    return out


def task(file, folder, options=None):
    t = unreal.AssetImportTask()
    t.filename = file; t.destination_path = f'{ROOT}/{folder}'; t.destination_name = os.path.splitext(os.path.basename(file))[0]
    t.automated = True; t.replace_existing = True; t.save = False
    if options: t.options = options
    return t


def import_meshes(mats):
    ui = unreal.FbxImportUI()
    ui.set_editor_property('automated_import_should_detect_type', False); ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property('import_as_skeletal', False); ui.set_editor_property('import_materials', False); ui.set_editor_property('import_textures', False); ui.set_editor_property('import_animations', False)
    d = ui.static_mesh_import_data
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, build_nanite=False, remove_degenerates=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items(): d.set_editor_property(k, v)
    manifest = json.load(open(os.path.join(ART, 'manifest.json')))
    tasks = [task(os.path.join(ART, 'Meshes', n + '.fbx'), 'Meshes', ui) for n in manifest]
    tools.import_asset_tasks(tasks)
    for name, want in manifest.items():
        mesh = unreal.load_asset(f'{ROOT}/Meshes/{name}')
        if not isinstance(mesh, unreal.StaticMesh): problems.append(f'{name}: not imported'); continue
        slots = mesh.get_editor_property('static_materials')
        for i, s in enumerate(slots):
            label = str(s.get_editor_property('material_slot_name'))
            role = next((r for r in sorted(ROLES, key=len, reverse=True) if label == r or label.startswith(r + '_') or label.startswith(r + '.')), None)
            if not role: problems.append(f'{name}: unknown material slot {label}'); continue
            mesh.set_material(i, mats[role])
        if len(slots) != len(want['slots']): problems.append(f'{name}: {len(slots)} material slots, expected {len(want["slots"])}')
        b = mesh.get_bounding_box(); lo, hi = b.min, b.max
        off = max(abs(a - c) for a, c in zip((lo.x, lo.y, lo.z, hi.x, hi.y, hi.z), want['min'] + want['max'])); size = max(h - l for l, h in zip(want['min'], want['max']))
        if off > max(1., size * .01): problems.append(f'{name}: bounds ({lo.x:.0f},{lo.y:.0f},{lo.z:.0f})..({hi.x:.0f},{hi.y:.0f},{hi.z:.0f}) but Blender wrote {want["min"]}..{want["max"]}')
        lib.save_loaded_asset(mesh)
    return len(manifest)


def import_audio():
    files = sorted(f for f in os.listdir(os.path.join(ART, 'Audio')) if f.endswith('.wav'))
    tools.import_asset_tasks([task(os.path.join(ART, 'Audio', f), 'Audio') for f in files])
    for f in files:
        a = unreal.load_asset(f'{ROOT}/Audio/{f[:-4]}')
        if not isinstance(a, unreal.SoundWave): problems.append(f'{f}: not imported')
        else: lib.save_loaded_asset(a)
    return len(files)


mats = make_materials()
meshes = import_meshes(mats)
sounds = import_audio()
for p in problems: unreal.log_error('InkContent: ' + p)
unreal.log(f'InkContent: {len(mats)} materials, {meshes} meshes, {sounds} sounds, {len(problems)} problems')
