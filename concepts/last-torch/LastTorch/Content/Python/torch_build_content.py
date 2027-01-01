"""Imports the Blender meshes, characters, textures and sounds, and builds the materials. Run by Tools/setup.sh:

    UnrealEditor-Cmd LastTorch.uproject -run=pythonscript -script="<project>/Content/Python/torch_build_content.py"

Safe to run again: it replaces what it made. Every mesh is checked against ArtSource/World/manifest.json, so a wrong axis or
scale stops the build here instead of showing up as a sideways city.
"""
import json, os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ART = os.path.join(PROJECT, 'ArtSource'); WORLD = os.path.join(ART, 'World')
ROOT = '/Game/LastTorch'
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
        colour = not n.endswith(('_Normal', '_ORM', '_Foam'))
        t.set_editor_property('srgb', colour)
        if n.endswith('_Normal'): t.set_editor_property('compression_settings', TC.TC_NORMALMAP); t.set_editor_property('flip_green_channel', True)      # painted for OpenGL
        elif n.endswith(('_ORM', '_Foam')): t.set_editor_property('compression_settings', TC.TC_MASKS)
        t.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD if colour else unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if n.endswith('_Normal') else unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
        if n.startswith('T_Sky'): t.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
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
    def sheet(s, param, texture, kind='COLOR'):
        """A texture handed to HLSL as it is, to be read there as often as needed."""
        n = s.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=param, texture=s.tex[texture]); n.set_editor_property('sampler_type', getattr(unreal.MaterialSamplerType, 'SAMPLERTYPE_' + kind)); return n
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


# Everything in the world is painted in colour near her torch and sinks into blue dusk further off. Reach: where she is, and how far.
REACH = '''
float R = distance(P.xy, Reach.xy); float K = smoothstep(Reach.w * 0.72, Reach.w * 1.05, R); float L = dot(C, float3(0.3, 0.59, 0.11));
return lerp(C, lerp(C, L * float3(0.55, 0.66, 1.05), 0.60) * 0.80, K);'''
# What stands on the road thins out once it is between her and the camera, so nothing ever hides her.
NEAR = '''
float Hers = distance(Eye, Reach.xyz + float3(0, 0, 90)); float D = distance(Eye, P) / max(Hers, 1); float K = smoothstep(0.70, 0.96, D); K = max(K, 1 - smoothstep(30, 100, P.z - Reach.z));
float2 At = Parameters.SvPosition.xy; return K > frac(52.9829189 * frac(dot(At, float2(0.06711056, 0.00583715)))) ? 1 : 0;'''
RIM = '''
float R = distance(P.xy, Reach.xy); float E = (R - Reach.w * 0.86) / (Reach.w * 0.05 + 60);
return C * Lift + E0 + C * float3(1.0, 0.42, 0.10) * exp(-E * E) * 0.9;'''
SIDES = 'float3 W = pow(abs(N), 4); W /= W.x + W.y + W.z; '
ROCKY = 'Texture2DSample(Cliff, CliffSampler, float2(P.y, -P.z) / Size).rgb * W.x + Texture2DSample(Cliff, CliffSampler, float2(P.x, -P.z) / Size).rgb * W.y + Texture2DSample(Cliff, CliffSampler, P.yx / Size).rgb * W.z'
BUMPY = '''
float2 A = Texture2DSample(Bump, BumpSampler, float2(P.y, -P.z) / Size).rg * 2 - 1, B = Texture2DSample(Bump, BumpSampler, float2(P.x, -P.z) / Size).rg * 2 - 1, C = Texture2DSample(Bump, BumpSampler, P.yx / Size).rg * 2 - 1;
return normalize(N + Deep * (W.x * float3(0, A.x, -A.y) + W.y * float3(B.x, 0, -B.y) + W.z * float3(C.y, C.x, 0)));'''
SKYMAP = 'float U = 0.5 + atan2(D.y, D.x) / 3.14159265; U = U > 1 ? 2 - U : U < 0 ? -U : U; float2 At = float2(U, 1 - clamp(asin(saturate(D.z)) * 57.2958 / 78, 0.004, 0.996)); '
SEA = '''
float3 N1 = Texture2DSample(Bump, BumpSampler, P.yx / 2100 + T * float2(0.008, -0.021)).rgb * 2 - 1, N2 = Texture2DSample(Bump, BumpSampler, P.yx / 760 + T * float2(-0.017, -0.026)).rgb * 2 - 1, N3 = Texture2DSample(Bump, BumpSampler, P.yx / 9500 + T * float2(0.004, -0.006)).rgb * 2 - 1;
float3 See = Eye - P; float Far = length(See); See /= Far; float Calm = 1 / (1 + Far / 16000);
float2 S = (N1.yx * 0.55 + N2.yx * 0.40) * lerp(0.25, 1, Calm) + N3.yx * 0.45; float3 N = normalize(float3(S * 0.34, 1));
float3 D = reflect(-See, N); D.z = abs(D.z); ''' + SKYMAP + '''
float3 Sky = lerp(Texture2DSampleLevel(Gold, GoldSampler, At, 3).rgb, Texture2DSampleLevel(Dusk, DuskSampler, At, 3).rgb, Storm) * Tint;
float F = min(0.03 + 0.97 * pow(1 - saturate(dot(N, See)), 5), 0.24);
float3 Light = Soft * 0.55 + Sun * 0.75; Light = lerp(Light, dot(Light, 0.3333), 0.75) * 1.25; float3 Water = lerp(Deep * 1.7, Shallow, saturate(V.g * 1.1 + N3.x * 0.12 + 0.10)) * Light * (0.85 + 0.9 * saturate(N1.x * 0.5 + N2.x * 0.5));
float3 C = lerp(Water, Sky, F) + Sun * (pow(saturate(dot(D, SunTo)), 260) * 7 + pow(saturate(dot(D, SunTo)), 24) * 0.06);
float Lace = Texture2DSample(Foam, FoamSampler, P.yx / 900 + N1.xy * 0.035 + T * float2(0.006, -0.01)).r, Cloud = Texture2DSample(Foam, FoamSampler, P.yx / 2600 - T * 0.008).g;
float Edge = saturate(V.r * 1.25 - 0.10 + (Cloud - 0.5) * 0.5 * step(0.01, V.r)); float White = saturate(Edge * Edge * 1.5 * (0.25 + Lace) + Edge * Lace * 0.9) + Lace * Cloud * 0.10 * Calm;
return lerp(C, float3(0.92, 0.97, 1.0) * (Soft * 0.5 + Sun * 0.8), saturate(White));'''
BL, SM = unreal.BlendMode, unreal.MaterialShadingModel
MODELS = ('Goddess', 'Colossus', 'Temple', 'Olive', 'Boulder', 'Coral', 'Crystal', 'Dolphin')


def make_materials(tex):
    out = {}; E, U = unreal, unreal.MaterialUsage; grey = (1., 1., 1.)
    def start(name, **p):
        g = Graph(name, tex, **p); g.P = g.node(E.MaterialExpressionWorldPosition); g.N = g.node(E.MaterialExpressionVertexNormalWS); g.V = g.node(E.MaterialExpressionVertexColor); g.reach = g.node(E.MaterialExpressionVectorParameter, parameter_name='Reach', default_value=E.LinearColor(0, 0, 0, 9e6))
        for u in (U.MATUSAGE_INSTANCED_STATIC_MESHES,): mel.set_material_usage(g.m, u)
        return g
    def finish(g, colour, extra=None, lift=.05, **links):
        """Colour near the torch, dusk beyond it, and a warm rim where the two meet."""
        c = g.code(REACH, F3, C=colour, P=g.P, Reach=(g.reach, 'RGBA')); none = g.node(E.MaterialExpressionConstant3Vector, constant=E.LinearColor(0, 0, 0, 0))
        if g.name.endswith('_Near'): links['OPACITY_MASK'] = g.code(NEAR, F1, P=g.P, Eye=g.node(E.MaterialExpressionCameraPositionWS), Reach=(g.reach, 'RGBA'))
        return g.out(BASE_COLOR=c, EMISSIVE_COLOR=g.code(RIM, F3, C=c, P=g.P, Reach=(g.reach, 'RGBA'), Lift=g.scalar('Lift', lift), E0=extra or none), **links)
    white = lambda g: g.colour('Tint', grey); near = lambda name: dict(blend_mode=BL.BLEND_MASKED) if name.endswith('_Near') else {}
    PAINT = 'pow(max(V, 0.0001), 2.2)'

    g = start('M_Land', tangent_space_normal=False); cliff, grass = g.sheet('Cliff', 'T_Cliff'), g.sheet('Grass', 'T_Grass'); size = g.scalar('Size', 900.)
    c = g.code(SIDES + 'float3 Rock = ' + ROCKY + '; Rock = lerp(Rock, ' + ROCKY.replace('Size', '(Size * 2.63)') + ', 0.5); float Broad = dot(Texture2DSample(Cliff, CliffSampler, float2(P.x + P.y, -P.z * 1.7) / 5200).rgb, 0.3333); Rock *= lerp(0.72, 1.5, Broad); Rock *= lerp(float3(1, 1, 1), float3(0.40, 0.34, 0.66), V.g);'
        'float3 Green = Texture2DSample(Grass, GrassSampler, P.yx / 700).rgb * lerp(0.70, 1.55, Texture2DSample(Grass, GrassSampler, P.yx / 6100).g * 1.6); return lerp(Rock, Green * float3(1.05, 1.0, 0.85), V.r) * lerp(1, V.b, 0.65) * Tint;', F3, P=g.P, N=g.N, V=(g.V, ''), Cliff=cliff, Grass=grass, Size=size, Tint=white(g))
    out['Land'] = finish(g, c, NORMAL=g.code(SIDES + BUMPY, F3, P=g.P, N=g.N, Bump=g.sheet('Bump', 'T_Cliff_Normal', 'NORMAL'), Size=size, Deep=g.code('return lerp(1.0, 0.25, V.r);', F1, V=(g.V, ''))), ROUGHNESS=g.scalar('Rough', .9), SPECULAR=g.scalar('Shine', .25))

    g = start('M_Road'); uv = g.uv(); c = g.code('return T * ' + PAINT + ' * Tint * 0.85;', F3, T=g.picture('Sheet', 'T_Road'), V=(g.V, ''), Tint=white(g)); out['Road'] = finish(g, c, NORMAL=(g.picture('Bumps', 'T_Road_Normal', 'NORMAL'), ''), ROUGHNESS=g.scalar('Rough', .72), SPECULAR=g.scalar('Shine', .35))

    for name, size, much, rough in (('Marble', 350., .5, .55), ('Marble_Near', 350., .5, .55), ('Rock', 800., 1., .85)):
        g = start('M_' + name, tangent_space_normal=False, **near(name)); k = g.scalar('Size', size)
        c = g.code(SIDES + 'float3 Grain = ' + ROCKY + '; return ' + PAINT + ' * lerp(float3(1, 1, 1), Grain * 1.1, Much) * Tint;', F3, P=g.P, N=g.N, V=(g.V, ''), Cliff=g.sheet('Cliff', 'T_Cliff'), Size=k, Much=g.scalar('Much', much), Tint=white(g))
        out[name] = finish(g, c, NORMAL=g.code(SIDES + BUMPY, F3, P=g.P, N=g.N, Bump=g.sheet('Bump', 'T_Cliff_Normal', 'NORMAL'), Size=k, Deep=g.scalar('Deep', .45 if 'Marble' in name else 1.)), ROUGHNESS=g.scalar('Rough', rough), SPECULAR=g.scalar('Shine', .4))

    for name, metal, rough in (('Gold', .75, .34), ('Gold_Near', .75, .34), ('Bronze', .55, .40), ('Bronze_Near', .55, .40), ('Wood', 0., .8)):
        g = start('M_' + name, **near(name)); c = g.code(SIDES + 'float3 Grain = ' + ROCKY + '; return ' + PAINT + ' * lerp(float3(1, 1, 1), dot(Grain, 0.3333) * 2.4, Much) * Tint;', F3, P=g.P, N=g.N, V=(g.V, ''), Cliff=g.sheet('Cliff', 'T_Cliff'), Size=g.scalar('Size', 260.), Much=g.scalar('Much', .5 if 'Bronze' in name else .22), Tint=white(g)); out[name] = finish(g, c, lift=.16 if metal else .05, METALLIC=g.scalar('Metal', metal), ROUGHNESS=g.scalar('Rough', rough))

    for name, power in (('Glow', 3.2), ('Glow_Near', 3.2), ('Glass', 1.0), ('Glass_Near', 1.0), ('Leaf_Near', .12)):
        g = start('M_' + name, **near(name), **(dict(two_sided=True) if 'Leaf' in name else {})); c = g.code('return ' + PAINT + ' * Tint;', F3, V=(g.V, ''), Tint=white(g)); f = g.node(E.MaterialExpressionFresnel)
        out[name] = finish(g, c, g.code('return C * Power * (0.55 + 1.6 * F);', F3, C=c, F=f, Power=g.scalar('Power', power)), ROUGHNESS=g.scalar('Rough', .18))

    # leaves, grass and petals: lit as one soft surface from both sides, and moved by the wind (V of the map says how freely)
    g = start('M_Leaf', two_sided=True, tangent_space_normal=False); uv = g.uv(); c = g.code('return ' + PAINT + ' * Tint;', F3, V=(g.V, ''), Tint=white(g))
    blow = g.code('float K = saturate(1 - UV.y); float A = T * 1.7 + P.x * 0.006 + P.y * 0.004; return float3(sin(A) * 0.6 + sin(A * 2.7 + P.y * 0.02) * 0.3, cos(A * 0.8) * 0.5 + 0.4, -0.15 * abs(sin(A))) * K * Wind;', F3, UV=uv, P=g.P, T=g.node(E.MaterialExpressionTime), Wind=g.scalar('Wind', 9.))
    out['Leaf'] = finish(g, c, lift=.16, NORMAL=g.code('return N * S;', F3, N=g.N, S=g.node(E.MaterialExpressionTwoSidedSign)), ROUGHNESS=g.scalar('Rough', .75), SPECULAR=g.scalar('Shine', .2), WORLD_POSITION_OFFSET=blow)

    g = start('M_Far', two_sided=True); out['Far'] = g.out(BASE_COLOR=g.code('return Tint * (0.7 + 0.5 * saturate(P.z / 50000));', F3, Tint=g.colour('Tint', (.09, .07, .17)), P=g.P), ROUGHNESS=g.scalar('Rough', 1.))

    # the sea is painted rather than lit: its own colour, the painted sky mirrored in it, the sun's road, and foam where it is shallow
    g = start('M_Sea', shading_model=SM.MSM_UNLIT); eye = g.node(E.MaterialExpressionCameraPositionWS)
    c = g.code(SEA, F3, P=g.P, V=(g.V, ''), Eye=eye, T=g.node(E.MaterialExpressionTime), Bump=g.sheet('Bump', 'T_Sea_Normal', 'NORMAL'), Foam=g.sheet('Foam', 'T_Sea_Foam', 'MASKS'), Gold=g.sheet('Gold', 'T_SkyGold'), Dusk=g.sheet('Dusk', 'T_SkyStorm'), Storm=g.scalar('Storm', 0.), Tint=g.colour('SkyTint'), SunTo=g.colour('SunTo', (.9, -.3, .36)), Sun=g.colour('SunColour', (1., .6, .3)), Soft=g.colour('Soft', (.3, .4, .8)), Deep=g.colour('Deep', (.01, .1, .18)), Shallow=g.colour('Shallow', (.04, .5, .5)))
    out['Sea'] = g.out(EMISSIVE_COLOR=c)

    # the haze stops before the painted sky (see the game's fog cut-off); it sinks into the haze at the horizon by itself
    g = Graph('M_Sky', tex, shading_model=SM.MSM_UNLIT, two_sided=True); uv = g.uv()
    out['Sky'] = g.out(EMISSIVE_COLOR=g.code('return lerp(lerp(A, B, Storm) * Tint * Power, Haze, 0.75 * smoothstep(0.90, 1.0, UV.y));', F3, A=g.picture('Gold', 'T_SkyGold'), B=g.picture('Dusk', 'T_SkyStorm'), Storm=g.scalar('Storm', 0.), Tint=g.colour('SkyTint'), Haze=g.colour('Haze', (.9, .6, .4)), Power=g.scalar('Power', 1.05), UV=uv))

    # painted models: colour, bumps, and roughness with metal in one picture each
    def model(name, moving):
        g = start(name); 
        if moving: mel.set_material_usage(g.m, U.MATUSAGE_SKELETAL_MESH)
        first = 'Hero' if moving else 'Temple'; t = g.picture('Colour', f'T_{first}_Color'); orm = g.picture('ORM', f'T_{first}_ORM', 'MASKS'); c = g.code('return T * Tint;', F3, T=t, Tint=white(g)); links = dict(NORMAL=(g.picture('Bumps', f'T_{first}_Normal', 'NORMAL'), ''), ROUGHNESS=(orm, 'G'))
        if not moving: return finish(g, c, g.code('return C * Glow;', F3, C=c, Glow=g.scalar('Glow', 0.)), **links)
        f = g.node(E.MaterialExpressionFresnel)
        return g.out(BASE_COLOR=c, EMISSIVE_COLOR=g.code('return C * Lift + F * (Rim * 0.35 + Charge * float3(0.25, 1.1, 2.4)) + Charge * C * 0.7;', F3, C=c, Lift=g.scalar('Lift', .12), F=f, Rim=g.colour('Rim', (1., .62, .34)), Charge=g.scalar('Charge', 0.)), **links)
    still, live = model('M_Model', False), model('M_Body', True)
    def instance(name, parent, values=(), rim=None, **pics):
        i = fresh(name, 'Materials', E.MaterialInstanceConstant, E.MaterialInstanceConstantFactoryNew()); mel.set_material_instance_parent(i, parent)
        for k, v in pics.items(): mel.set_material_instance_texture_parameter_value(i, k, tex[v])
        for k, v in values: mel.set_material_instance_scalar_parameter_value(i, k, v)
        if name == 'MI_Griffin': mel.set_material_instance_vector_parameter_value(i, 'Tint', E.LinearColor(1., .60, .30, 1))
        if rim: mel.set_material_instance_vector_parameter_value(i, 'Rim', E.LinearColor(*rim, 1))
        mel.update_material_instance(i); lib.save_loaded_asset(i); return i
    look = {'Crystal': (('Glow', .30),), 'Olive': (('Lift', .12),), 'Hydra': (('Lift', .10),), 'Hero': (('Lift', .16),)}
    for who in MODELS + ('Hero', 'Hydra', 'Griffin'): out[who] = instance('MI_' + who, still if who in MODELS else live, look.get(who, ()), {'Hydra': (.02, .32, .38), 'Griffin': (.5, .32, .2)}.get(who), Colour=f'T_{who}_Color', ORM=f'T_{who}_ORM', Bumps=f'T_{who}_Normal')

    SOFT = 'float2 Q = UV * 2 - 1; float S = pow(saturate(1 - dot(Q, Q)), 1.6); '
    g = Graph('M_Glow_Fx', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_ADDITIVE, two_sided=True, use_translucency_vertex_fog=False); v = g.node(E.MaterialExpressionVertexColor)
    g.out(EMISSIVE_COLOR=g.code(SOFT + 'return pow(max(C, 0.0001), 2.2) * A * S * Power;', F3, C=(v, ''), A=(v, 'A'), UV=g.uv(), Power=g.scalar('Power', 2.4)))
    g = Graph('M_Dust', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_TRANSLUCENT, two_sided=True); v = g.node(E.MaterialExpressionVertexColor)
    g.out(EMISSIVE_COLOR=g.code('return pow(max(C, 0.0001), 2.2) * Bright;', F3, C=(v, ''), Bright=g.scalar('Bright', .9)), OPACITY=g.code(SOFT + 'return A * S;', F1, A=(v, 'A'), UV=g.uv()))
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


LIGHTER = ('Olive', 'Boulder', 'Temple', 'Coral', 'Crystal', 'Cypress', 'BushPink', 'BushGreen', 'Goddess', 'Colossus')
def thin(name, mesh):
    """Lighter copies for the distance: what is small on screen needs few triangles."""
    try:
        o = unreal.EditorScriptingMeshReductionOptions(); o.set_editor_property('auto_compute_lod_screen_size', False); steps = []
        for part, size in ((1., 1.), (.4, .22), (.12, .07)): r = unreal.EditorScriptingMeshReductionSettings(); r.set_editor_property('percent_triangles', part); r.set_editor_property('screen_size', size); steps.append(r)
        o.set_editor_property('reduction_settings', steps); unreal.EditorStaticMeshLibrary.set_lods(mesh, o)
    except Exception as e: unreal.log_warning(f'TorchContent: {name} keeps its full detail at every distance: {e}')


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
            if skeletal: s.set_editor_property('material_interface', mats[role]); slots[i] = s
            else: mesh.set_material(i, mats[role])
        if skeletal: mesh.set_editor_property('materials', slots); b = mesh.get_bounds(); lo, hi = b.origin - b.box_extent, b.origin + b.box_extent; slack = .06
        else: b = mesh.get_bounding_box(); lo, hi = b.min, b.max; slack = .01
        if len(slots) != len(want['slots']): problems.append(f'{name}: material slots {seen}, expected {want["slots"]}')
        off = max(abs(a - c) for a, c in zip((lo.x, lo.y, lo.z, hi.x, hi.y, hi.z), want['min'] + want['max'])); size = max(h - l for l, h in zip(want['min'], want['max']))
        if off > max(1., size * slack): problems.append(f'{name}: bounds ({lo.x:.0f},{lo.y:.0f},{lo.z:.0f})..({hi.x:.0f},{hi.y:.0f},{hi.z:.0f}) but Blender wrote {want["min"]}..{want["max"]}')
        if name[3:] in LIGHTER: thin(name, mesh)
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
        else:
            if f.startswith('S_music'): a.set_editor_property('looping', True)
            lib.save_loaded_asset(a)
    return len(files)


def sky_cube():
    """The small sky picture that lights the shadows becomes a cube."""
    tools.import_asset_tasks([task(os.path.join(WORLD, 'T_Ambient.hdr'), 'Textures')]); t = unreal.load_asset(f'{ROOT}/Textures/T_Ambient')
    if not isinstance(t, unreal.TextureCube): problems.append(f'T_Ambient.hdr came in as {type(t).__name__}, not as a cube'); return
    lib.save_loaded_asset(t)


for d in ('Meshes', 'Materials', 'Textures'):                     # everything in these folders is made by this script
    if lib.does_directory_exist(f'{ROOT}/{d}'): lib.delete_directory(f'{ROOT}/{d}')
pictures = import_textures()
sky_cube()
mats = make_materials(pictures)
meshes = import_meshes(mats)
sounds = import_audio()
for p in problems: unreal.log_error('TorchContent: ' + p)
unreal.log(f'TorchContent: {len(pictures)} textures, {len(mats)} materials, {meshes} meshes, {sounds} sounds, {len(problems)} problems')
