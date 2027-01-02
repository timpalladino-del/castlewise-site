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
        plain = ('_ORM', '_Foam', 'T_Noise', 'T_Falls'); colour = not n.endswith(('_Normal',) + plain)
        t.set_editor_property('srgb', colour)
        if n.endswith('_Normal'): t.set_editor_property('compression_settings', TC.TC_NORMALMAP); t.set_editor_property('flip_green_channel', True)      # painted for OpenGL
        elif n.endswith(plain): t.set_editor_property('compression_settings', TC.TC_MASKS)
        t.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD if colour else unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if n.endswith('_Normal') else unreal.TextureGroup.TEXTUREGROUP_WORLD_SPECULAR)
        if n.startswith(('T_Sky', 'T_Mountains')): t.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
        t.modify(); lib.save_loaded_asset(t); out[n] = t
    return out


def import_pictures():
    """The painted pages. They fill the screen, so they stay whole: no smaller copies, no streaming."""
    here = os.path.join(ART, 'UI'); files = sorted(f for f in os.listdir(here) if f.startswith('UI_') and f.endswith(('.jpg', '.png')))
    tools.import_asset_tasks([task(os.path.join(here, f), 'Textures') for f in files])
    for f in files:
        t = unreal.load_asset(f'{ROOT}/Textures/{os.path.splitext(f)[0]}')
        if not isinstance(t, unreal.Texture2D): problems.append(f'{f}: not imported'); continue
        for k, v in dict(srgb=True, compression_settings=unreal.TextureCompressionSettings.TC_BC7, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, never_stream=True, address_x=unreal.TextureAddress.TA_CLAMP, address_y=unreal.TextureAddress.TA_CLAMP).items(): t.set_editor_property(k, v)
        t.modify(); lib.save_loaded_asset(t)
    return len(files)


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


# Everything in the world is painted in full colour near her torch and grows quiet and blue further off. Reach: where she is, and how far.
# The shadows of slow clouds drift over all of it.
REACH = '''
float Cloud = smoothstep(0.40, 0.62, Texture2DSampleLevel(Noise, NoiseSampler, P.xy / 21000 + T * float2(0.004, 0.0026), 2).r); C *= lerp(float3(0.82, 0.84, 0.92), float3(1.07, 1.04, 0.99), Cloud);
float R = distance(P.xy, Reach.xy); float K = smoothstep(Reach.w * 0.70, Reach.w * 1.5, R); float L = dot(C, float3(0.3, 0.59, 0.11));
return lerp(C, lerp(C, L * float3(0.80, 0.90, 1.10), 0.26) * 0.94, K);'''
# What stands on the road thins out once it is between her and the camera, so nothing ever hides her.
NEAR = '''
float Hers = distance(Eye, Reach.xyz + float3(0, 0, 90)); float D = distance(Eye, P) / max(Hers, 1); float K = smoothstep(0.70, 0.96, D); K = max(K, 1 - smoothstep(30, 100, P.z - Reach.z));
float2 At = Parameters.SvPosition.xy; return K > frac(52.9829189 * frac(dot(At, float2(0.06711056, 0.00583715)))) ? 1 : 0;'''
RIM = '''
float R = distance(P.xy, Reach.xy); float E = (R - Reach.w * 0.92) / (Reach.w * 0.09 + 90);
return C * Lift + E0 + C * float3(1.0, 0.46, 0.14) * exp(-E * E) * 0.45;'''
SIDES = 'float3 W = pow(abs(N), 4); W /= W.x + W.y + W.z; '
ON = lambda tex, size: f'(Texture2DSample({tex}, {tex}Sampler, float2(P.y, -P.z) / ({size})).rgb * W.x + Texture2DSample({tex}, {tex}Sampler, float2(P.x, -P.z) / ({size})).rgb * W.y + Texture2DSample({tex}, {tex}Sampler, P.yx / ({size})).rgb * W.z)'
BUMPY = '''
float2 A = Texture2DSample(Bump, BumpSampler, float2(P.y, -P.z) / Size).rg * 2 - 1, B = Texture2DSample(Bump, BumpSampler, float2(P.x, -P.z) / Size).rg * 2 - 1, C = Texture2DSample(Bump, BumpSampler, P.yx / Size).rg * 2 - 1;
return normalize(N0 + Deep * (W.x * float3(0, A.x, -A.y) + W.y * float3(B.x, 0, -B.y) + W.z * float3(C.y, C.x, 0)));'''
SKYMAP = 'float U = 0.5 + atan2(D.y, D.x) / 3.14159265; U = U > 1 ? 2 - U : U < 0 ? -U : U; float2 At = float2(U, 1 - clamp(asin(saturate(D.z)) * 57.2958 / 78, 0.004, 0.996)); '
# Three sizes of wave, each running its own way. What is steep and turned to the eye lets the light of the water through; what lies flat mirrors the sky.
SEA = '''
float3 See = Eye - P; float Far = length(See); See /= Far; float Calm = 1 / (1 + Far / 15000), Wild = lerp(1, 1.5, Storm); float2 Q = P.yx;
float2 A = Q / 2600 + T * float2(0.006, -0.016) * Wild, B = Q.yx * float2(1, -1) / 1150 + T * float2(-0.014, 0.018) * Wild, G = Q / 430 + T * float2(0.021, -0.040) * Wild, H = Q / 9400 + T * float2(0.003, -0.005);
float3 FA = Texture2DSample(Foam, FoamSampler, A).rgb, FH = Texture2DSample(Foam, FoamSampler, H).rgb; float2 NA = Texture2DSample(Bump, BumpSampler, A).rg * 2 - 1, NB = Texture2DSample(Bump, BumpSampler, B).rg * 2 - 1, NG = Texture2DSample(Bump, BumpSampler, G).rg * 2 - 1, NH = Texture2DSample(Bump, BumpSampler, H).rg * 2 - 1;
float2 S = NA * 0.60 + float2(-NB.y, NB.x) * 0.34 * lerp(0.4, 1, Calm) + NG * 0.30 * Calm + NH * 0.55; S = S.yx * Wild;
float3 N = normalize(float3(S * 0.36, 1)), Smooth = normalize(float3(S * 0.13, 1)); float3 D = reflect(-See, Smooth); D.z = abs(D.z) + 0.05; D = normalize(D); ''' + SKYMAP + '''
float3 Sky = lerp(Texture2DSampleLevel(Gold, GoldSampler, At, 5).rgb, Texture2DSampleLevel(Dusk, DuskSampler, At, 5).rgb, Storm) * Tint; Sky = lerp(Sky, dot(Sky, 0.3333) * float3(0.50, 0.98, 1.22), 0.70) * 0.85;
float F = min(0.02 + 0.98 * pow(1 - saturate(dot(N, See)), 5), 0.26); float High = saturate(FA.b * 0.62 + FH.b * 0.38);
float3 Light = Soft * 0.60 + Sun * 0.62; Light = lerp(Light, dot(Light, 0.3333), 0.6) * 1.2;
float3 Body = lerp(Deep * 1.35, Shallow, saturate(V.g * 1.05 + (High - 0.5) * 0.9 * (0.35 + V.g))); float Through = saturate(dot(N.xy, See.xy) * 2.2) * smoothstep(0.45, 0.85, High);
float3 C = lerp(Body * Light * (0.42 + 1.02 * High * High), Sky, F) + Shallow * Light * Through * 0.55;
float3 DN = reflect(-See, N); DN.z = abs(DN.z); float Spark = pow(saturate(dot(DN, SunTo)), 420); C += Sun * (Spark * 9 + pow(saturate(dot(DN, SunTo)), 40) * 0.05) * (1 - 0.55 * Storm);
float Lace = Texture2DSample(Foam, FoamSampler, Q / 1050 + S * 0.05 + T * float2(0.004, -0.008)).r, Lace2 = Texture2DSample(Foam, FoamSampler, Q / 520 - S * 0.04 + T * float2(-0.006, -0.010)).r;
float Roll = 0.5 + 0.5 * sin(V.r * 11 - T * 0.9 + FH.g * 9); float Edge = saturate(V.r * 1.3 - 0.08 + (FH.g - 0.5) * 0.5 * step(0.01, V.r)); float White = Edge * Edge * (0.35 + 1.3 * Lace) + Edge * Roll * (0.25 + Lace2) * 0.8;
float Crest = smoothstep(0.66 - 0.10 * Storm, 0.90, High) * (0.15 + 1.25 * Lace2 * (0.4 + Lace)) * lerp(0.55, 1.25, Storm); White = saturate(White + Crest * lerp(0.35, 1, Calm));
C = lerp(C, float3(0.90, 0.97, 1.0) * (Soft * 0.62 + Sun * 0.62), White);
return lerp(C, lerp(Haze, Body * Light * 1.2, 0.45), pow(smoothstep(20000, 400000, Far), 0.8) * 0.80);'''
BL, SM = unreal.BlendMode, unreal.MaterialShadingModel
MODELS = ('Goddess', 'Colossus', 'Temple', 'Olive', 'Boulder', 'Coral', 'Crystal', 'Dolphin', 'Seahorse', 'Tripod', 'Thunder', 'Amphora')
ON_ROAD = ('Fallen', 'Mast', 'DarkColumn', 'Garland', 'Yardarm', 'Lintel', 'Lion', 'Treasure', 'Boulder', 'Crystal', 'Seahorse')


def make_materials(tex):
    out = {}; E, U = unreal, unreal.MaterialUsage; grey = (1., 1., 1.)
    def start(name, **p):
        g = Graph(name, tex, **p); g.P = g.node(E.MaterialExpressionWorldPosition); g.N = g.node(E.MaterialExpressionVertexNormalWS); g.V = g.node(E.MaterialExpressionVertexColor); g.T = g.node(E.MaterialExpressionTime); g.noise = g.sheet('Noise', 'T_Noise', 'MASKS'); g.reach = g.node(E.MaterialExpressionVectorParameter, parameter_name='Reach', default_value=E.LinearColor(0, 0, 0, 9e6))
        for u in (U.MATUSAGE_INSTANCED_STATIC_MESHES,): mel.set_material_usage(g.m, u)
        return g
    def finish(g, colour, extra=None, lift=.05, **links):
        '''Colour near the torch, quiet blue beyond it, and a warm rim where the two meet.'''
        c = g.code(REACH, F3, C=colour, P=g.P, T=g.T, Noise=g.noise, Reach=(g.reach, 'RGBA')); none = g.node(E.MaterialExpressionConstant3Vector, constant=E.LinearColor(0, 0, 0, 0))
        if g.name.endswith('_Near'): links['OPACITY_MASK'] = g.code(NEAR, F1, P=g.P, Eye=g.node(E.MaterialExpressionCameraPositionWS), Reach=(g.reach, 'RGBA'))
        return g.out(BASE_COLOR=c, EMISSIVE_COLOR=g.code(RIM, F3, C=c, P=g.P, Reach=(g.reach, 'RGBA'), Lift=g.scalar('Lift', lift), E0=extra or none), **links)
    white = lambda g: g.colour('Tint', grey); near = lambda name: dict(blend_mode=BL.BLEND_MASKED) if name.endswith('_Near') else {}
    PAINT = 'pow(max(V, 0.0001), 2.2)'

    # the land: blocks of rock in two sizes with bands of warmer and cooler stone, wet and green at the waterline, moss on the ledges, trodden earth, and grass in many greens
    g = start('M_Land', tangent_space_normal=False); cliff, grass = g.sheet('Cliff', 'T_Cliff'), g.sheet('Grass', 'T_Grass'); size = g.scalar('Size', 1150.)
    c = g.code(SIDES + 'float3 Wide = ' + ON('Noise', '7300') + ', Mid = ' + ON('Noise', '1900') + '; float3 One = ' + ON('Cliff', 'Size') + ', Two = ' + ON('Cliff', 'Size * 2.37') + '; float3 Rock = lerp(One, Two * 1.04, smoothstep(0.42, 0.58, Mid.r)); '
        'float Band = Texture2DSample(Noise, NoiseSampler, float2(P.z / 5200 + Wide.r * 0.09, 0.37)).r; Rock *= lerp(float3(0.74, 0.70, 0.72), float3(1.22, 1.10, 0.94), smoothstep(0.34, 0.64, Band)) * lerp(0.74, 1.22, Wide.g); Rock *= lerp(1, 0.62, saturate(Mid.g - 0.62) * 2.2 * W.x + saturate(Mid.g - 0.62) * 2.2 * W.y);'
        'float Ledge = smoothstep(0.50, 0.82, N.z + (Mid.r - 0.5) * 0.5); Rock = lerp(Rock, float3(0.15, 0.23, 0.055) * (0.55 + Mid.b * 0.9), Ledge * (1 - V.g) * 0.80); float Wet = 1 - smoothstep(40, 420, P.z + (Mid.r - 0.5) * 300); Rock = lerp(Rock, Rock * float3(0.42, 0.52, 0.46), Wet);'
        'Rock *= lerp(float3(1, 1, 1), float3(0.50, 0.47, 0.72), V.g); float3 Earth = lerp(float3(0.30, 0.205, 0.125), float3(0.46, 0.35, 0.23), Mid.r) * (0.62 + 0.75 * Mid.b); Rock = lerp(Rock, Earth, smoothstep(0.88, 0.97, N.z) * (1 - V.g));'
        'float3 Green = lerp(Texture2DSample(Grass, GrassSampler, P.yx / 640).rgb, Texture2DSample(Grass, GrassSampler, P.xy / 1510).rgb, smoothstep(0.35, 0.65, Mid.r)); Green *= lerp(float3(0.66, 0.86, 0.70), float3(1.50, 1.24, 0.76), smoothstep(0.30, 0.70, Wide.r)) * lerp(0.82, 1.22, Mid.b);'
        'return lerp(Rock, Green, smoothstep(0.25, 0.75, V.r + (Mid.b - 0.5) * 0.7)) * V.b * lerp(1, V.b, 0.4) * 1.16 * Tint;', F3, P=g.P, N=g.N, V=(g.V, ''), Cliff=cliff, Grass=grass, Noise=g.noise, Size=size, Tint=white(g))
    out['Land'] = finish(g, c, NORMAL=g.code(SIDES + 'float3 N0 = N; ' + BUMPY, F3, P=g.P, N=g.N, Bump=g.sheet('Bump', 'T_Cliff_Normal', 'NORMAL'), Size=size, Deep=g.code('return lerp(1.15, 0.22, V.r);', F1, V=(g.V, ''))), ROUGHNESS=g.code('return lerp(0.42, 0.92, smoothstep(40, 420, P.z));', F1, P=g.P), SPECULAR=g.scalar('Shine', .28))

    # the road: every flagstone a little different, polished where feet have gone
    g = start('M_Road'); c = g.code('float3 A = Texture2DSample(Noise, NoiseSampler, P.yx / 2300).rgb, B = Texture2DSample(Noise, NoiseSampler, P.yx / 520).rgb; return S * lerp(float3(0.80, 0.76, 0.76), float3(1.10, 1.02, 0.90), smoothstep(0.32, 0.66, A.r)) * lerp(0.84, 1.10, B.r) * ' + PAINT + ' * Tint * 0.80;', F3, S=g.picture('Sheet', 'T_Road'), V=(g.V, ''), P=g.P, Noise=g.noise, Tint=white(g))
    out['Road'] = finish(g, c, NORMAL=(g.picture('Bumps', 'T_Road_Normal', 'NORMAL'), ''), ROUGHNESS=g.code('return lerp(0.50, 0.86, smoothstep(0.34, 0.62, Texture2DSample(Noise, NoiseSampler, P.yx / 900).r));', F1, P=g.P, Noise=g.noise), SPECULAR=g.scalar('Shine', .38))

    # glazed little stones, worn down to the road in places
    for name in ('Border', 'Mosaic'):
        g = start('M_' + name); t = g.picture('Sheet', 'T_' + name); bare = g.code('float2 A = float2(Texture2DSample(Noise, NoiseSampler, P.yx / 1700).r, Texture2DSample(Noise, NoiseSampler, P.yx / 330).g); return smoothstep(Much, Much + 0.05, A.x * 0.75 + A.y * 0.25);', F1, P=g.P, Noise=g.noise, Much=g.scalar('Worn', .60 if name == 'Border' else .66))
        c = g.code('return lerp(S, Texture2DSample(Old, OldSampler, P.yx / 660).rgb * 0.72, Bare) * ' + PAINT + ' * Tint;', F3, S=t, V=(g.V, ''), P=g.P, Bare=bare, Old=g.sheet('Old', 'T_Road'), Tint=white(g))
        out[name] = finish(g, c, lift=.07, NORMAL=(g.picture('Bumps', f'T_{name}_Normal', 'NORMAL'), ''), METALLIC=g.code('return smoothstep(0.30, 0.60, S.r - S.b) * 0.30 * (1 - Bare);', F1, S=t, Bare=bare), ROUGHNESS=g.code('return lerp(0.46, 0.8, Bare);', F1, Bare=bare), SPECULAR=g.scalar('Shine', .38))

    for name in ('Marble', 'Marble_Near'):
        g = start('M_' + name, tangent_space_normal=False, **near(name)); k = g.scalar('Size', 240.)
        c = g.code(SIDES + 'float3 Grain = ' + ON('Stone', 'Size') + '; float Run = Texture2DSample(Noise, NoiseSampler, float2(P.x + P.y, -P.z * 0.16) / 260).r * (1 - W.z) + 0.4 * W.z; float Big = Texture2DSample(Noise, NoiseSampler, (P.yx + P.z) / 1300).r; return ' + PAINT + ' * lerp(float3(1, 1, 1), Grain * 1.28, Much) * lerp(float3(0.62, 0.60, 0.55), float3(1.05, 1.03, 1.0), smoothstep(0.26, 0.52, Run)) * lerp(0.86, 1.08, Big) * Tint;', F3, P=g.P, N=g.N, V=(g.V, ''), Stone=g.sheet('Stone', 'T_Marble'), Noise=g.noise, Size=k, Much=g.scalar('Much', .9), Tint=white(g))
        out[name] = finish(g, c, NORMAL=g.code(SIDES + 'float3 N0 = N; ' + BUMPY, F3, P=g.P, N=g.N, Bump=g.sheet('Bump', 'T_Marble_Normal', 'NORMAL'), Size=k, Deep=g.scalar('Deep', .8)), ROUGHNESS=g.scalar('Rough', .50), SPECULAR=g.scalar('Shine', .45))
    g = start('M_Rock', tangent_space_normal=False); k = g.scalar('Size', 700.)
    c = g.code(SIDES + 'float3 Grain = lerp(' + ON('Cliff', 'Size') + ', ' + ON('Cliff', 'Size * 2.3') + ', 0.35); float Mid = Texture2DSample(Noise, NoiseSampler, (P.yx + P.z) / 1500).r; float3 C = ' + PAINT + ' * Grain * lerp(0.80, 1.25, Mid); float Wet = 1 - smoothstep(30, 380, P.z + (Mid - 0.5) * 420); return lerp(C, C * float3(0.40, 0.56, 0.46), Wet) * Tint;', F3, P=g.P, N=g.N, V=(g.V, ''), Cliff=g.sheet('Cliff', 'T_Cliff'), Noise=g.noise, Size=k, Tint=white(g))
    out['Rock'] = finish(g, c, NORMAL=g.code(SIDES + 'float3 N0 = N; ' + BUMPY, F3, P=g.P, N=g.N, Bump=g.sheet('Bump', 'T_Cliff_Normal', 'NORMAL'), Size=k, Deep=g.scalar('Deep', 1.)), ROUGHNESS=g.scalar('Rough', .85), SPECULAR=g.scalar('Shine', .35))

    for name, metal, rough in (('Gold', .75, .30), ('Gold_Near', .75, .30), ('Bronze', .55, .38), ('Bronze_Near', .55, .38), ('Wood', 0., .8), ('Wood_Near', 0., .8)):
        g = start('M_' + name, **near(name)); grain = g.code(SIDES + 'return ' + ON('Noise', 'Size') + ';', F3, P=g.P, N=g.N, Noise=g.noise, Size=g.scalar('Size', 120.)); c = g.code('float K = lerp(1, lerp(0.45, 1.15, smoothstep(0.25, 0.60, Grain.r)) * lerp(0.9, 1.1, Grain.b), Much); return ' + PAINT + ' * K * Tint;', F3, V=(g.V, ''), Grain=grain, Much=g.scalar('Much', .8 if 'Bronze' in name else .55), Tint=white(g))
        out[name] = finish(g, c, lift=.14 if metal else .05, METALLIC=g.scalar('Metal', metal), ROUGHNESS=g.code('return saturate(Rough + (0.5 - Grain.r) * 0.45);', F1, Grain=grain, Rough=g.scalar('Rough', rough)))

    # window panes and lanterns: dark blue glass until her fire comes past, then each lights in its own moment (red: how late, green: its own flicker, blue: a lantern)
    for name in ('Window', 'Window_Near'):
        g = start('M_' + name, **near(name)); on = g.code('return smoothstep(0, 260, Reach.x + 6200 - 3400 * V.r - P.x);', F1, V=(g.V, ''), P=g.P, Reach=(g.reach, 'RGBA'))
        c = g.code('return lerp(float3(0.018, 0.032, 0.075), float3(0.95, 0.46, 0.12), On) * Tint;', F3, On=on, Tint=white(g))
        out[name] = finish(g, c, g.code('float Flick = 0.88 + 0.08 * sin(T * (5 + 7 * V.g) + V.g * 40) + 0.05 * sin(T * 13.7 + V.r * 70); return lerp(float3(0.010, 0.022, 0.060), float3(1.0, 0.40, 0.085) * Power * lerp(0.80 + 0.35 * V.g, 1.5, V.b) * Flick, On);', F3, V=(g.V, ''), T=g.T, On=on, Power=g.scalar('Power', 1.45)), ROUGHNESS=g.scalar('Rough', .22))

    for name, power in (('Glow', 3.2), ('Glow_Near', 3.2), ('Glass', 1.0), ('Glass_Near', 1.0), ('Leaf_Near', .12)):
        g = start('M_' + name, **near(name), **(dict(two_sided=True) if 'Leaf' in name else {})); c = g.code('return ' + PAINT + ' * Tint;', F3, V=(g.V, ''), Tint=white(g)); f = g.node(E.MaterialExpressionFresnel)
        out[name] = finish(g, c, g.code('return C * Power * (0.55 + 1.6 * F);', F3, C=c, F=f, Power=g.scalar('Power', power)), ROUGHNESS=g.scalar('Rough', .18))

    # leaves, grass and petals: lit as one soft surface from both sides, each plant its own shade, the sun shining through them, and waves of wind running over the meadow (V of the map says how freely they move)
    g = start('M_Leaf', two_sided=True, tangent_space_normal=False); uv = g.uv(); wave = g.code('return Texture2DSampleLevel(Noise, NoiseSampler, P.xy / 3800 - T * float2(0.10, 0.045), 1).r;', F1, P=g.P, T=g.T, Noise=g.noise)
    c = g.code('float Wide = Texture2DSampleLevel(Noise, NoiseSampler, P.yx / 7300, 1).r; float3 K = lerp(float3(0.78, 0.90, 0.80), float3(1.28, 1.12, 0.78), saturate(smoothstep(0.30, 0.70, Wide) * 0.65 + R * 0.35)); return ' + PAINT + ' * K * lerp(0.92, 1.22, smoothstep(0.45, 0.72, Wave) * saturate(1 - UV.y)) * Tint;', F3, V=(g.V, ''), P=g.P, UV=uv, Wave=wave, R=g.node(E.MaterialExpressionPerInstanceRandom), Noise=g.noise, Tint=white(g))
    blow = g.code('float K = saturate(1 - UV.y); K *= K; float A = T * 2.1 + P.x * 0.012 + P.y * 0.009; float G = smoothstep(0.35, 0.75, Wave); return float3(-1.0 * G - 0.25 + sin(A) * (0.25 + 0.3 * G), 0.45 * G + cos(A * 0.8) * 0.28, -0.35 * G) * K * Wind;', F3, UV=uv, P=g.P, T=g.T, Wave=wave, Wind=g.scalar('Wind', 15.))
    through = g.code('float3 See = normalize(Eye - P); return C * SunColour * pow(saturate(dot(-See, SunTo)), 3) * 0.55;', F3, C=c, P=g.P, Eye=g.node(E.MaterialExpressionCameraPositionWS), SunTo=g.colour('SunTo', (.9, -.3, .36)), SunColour=g.colour('SunColour', (1., .6, .3)))
    out['Leaf'] = finish(g, c, through, lift=.13, NORMAL=g.code('return N * S;', F3, N=g.N, S=g.node(E.MaterialExpressionTwoSidedSign)), ROUGHNESS=g.scalar('Rough', .70), SPECULAR=g.scalar('Shine', .22), WORLD_POSITION_OFFSET=blow)

    # the shield: painted metal whose green eyes burn; and the wave, water lit from inside with the sky in it
    g = start('M_Shield'); t = g.picture('Sheet', 'T_Shield'); c = g.code('return S * 1.15 * Tint;', F3, S=t, Tint=white(g))
    out['Shield'] = finish(g, c, g.code('float Green = saturate((S.g - max(S.r, S.b)) * 3.2); return S * 0.16 + float3(0.10, 1.0, 0.35) * Green * Green * Power;', F3, S=t, Power=g.scalar('Power', 2.2)), lift=.14, NORMAL=(g.picture('Bumps', 'T_Shield_Normal', 'NORMAL'), ''), METALLIC=g.code('return smoothstep(0.02, 0.22, S.r - S.b) * 0.6;', F1, S=t), ROUGHNESS=g.scalar('Rough', .38))
    g = start('M_Feather'); c = g.code('return ' + PAINT + ' * Tint;', F3, V=(g.V, ''), Tint=white(g)); out['Feather'] = finish(g, c, lift=.5, ROUGHNESS=g.scalar('Rough', .5))
    g = start('M_Wave', two_sided=True); f = g.node(E.MaterialExpressionFresnel)
    c = g.code('float2 U = float2(P.y / 260, P.x / 1500 + P.z / 700); float A = Texture2DSample(Noise, NoiseSampler, U + float2(T * 0.03, T * 0.35)).r, B = Texture2DSample(Noise, NoiseSampler, U * 2.3 - float2(T * 0.04, -T * 0.6)).g; return ' + PAINT + ' * lerp(0.62, 1.55, smoothstep(0.3, 0.72, A * 0.55 + B * 0.45)) * Tint;', F3, V=(g.V, ''), P=g.P, T=g.T, Noise=g.noise, Tint=white(g))
    out['Wave'] = finish(g, c, g.code('return C * (0.55 + 0.5 * F) + float3(0.25, 0.75, 0.85) * F * 0.5;', F3, C=c, F=f), lift=.2, ROUGHNESS=g.scalar('Rough', .12))

    # the far ranges: a painting lit by whatever light there is, standing in the haze (red of the corners: how far back)
    clear = dict(shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_TRANSLUCENT, two_sided=True, use_translucency_vertex_fog=False)
    g = Graph('M_Far', tex, **clear); t = g.picture('Sheet', 'T_Mountains'); v = g.node(E.MaterialExpressionVertexColor)
    out['Far'] = g.out(EMISSIVE_COLOR=g.code('float3 Light = SunColour * 0.60 + Soft * 0.52; float3 C = S * Light; C = lerp(C, dot(C, 0.3333) * float3(0.62, 0.86, 1.30), Storm * 0.55); float H = lerp(0.22, 0.50, V.r) + 0.42 * smoothstep(0.35, 0.95, UV.y); float Grey = dot(C, 0.3333); C = lerp(float3(Grey, Grey, Grey), C, 1.25); return lerp(C * 1.08, Haze * lerp(1, float3(0.80, 0.92, 1.20), lerp(0.8, 0.3, UV.y)), saturate(H)) * Tint;', F3, S=t, V=(v, ''), UV=g.uv(), SunColour=g.colour('SunColour', (1., .7, .4)), Soft=g.colour('Soft', (.3, .4, .8)), Haze=g.colour('Haze', (.9, .6, .4)), Storm=g.scalar('Storm', 0.), Tint=g.colour('Tint', grey)), OPACITY=(t, 'A'))

    # falling water: long threads and the clots that fall with them, white at the lip and the foot; red of the corners: the glowing falls of the underworld
    g = Graph('M_Falls', tex, **clear); v = g.node(E.MaterialExpressionVertexColor); pins = dict(UV=g.uv(), T=g.node(E.MaterialExpressionTime), Falls=g.sheet('Falls', 'T_Falls', 'MASKS')); look = 'float Y = pow(UV.y, 0.72); float3 A = Texture2DSample(Falls, FallsSampler, float2(UV.x * 0.9, Y * 1.1 - T * 0.34)).rgb, B = Texture2DSample(Falls, FallsSampler, float2(UV.x * 1.7 + 0.3, Y * 1.7 - T * 0.55)).rgb; float Foam = saturate(A.r * 0.55 + B.r * 0.45 + 0.9 * saturate(0.06 - UV.y) * 10 + smoothstep(0.80, 1.0, UV.y) * 0.5); float X = frac(UV.x / max(Wide, 0.01)); '
    wide = g.scalar('Wide', 1.5)
    out['Falls'] = g.out(EMISSIVE_COLOR=g.code(look + 'float3 C = lerp(float3(0.20, 0.46, 0.52), float3(0.94, 0.98, 1.0), smoothstep(0.30, 0.72, Foam)) * (SunColour * 0.55 + Soft * 0.65); return lerp(C, lerp(float3(0.20, 0.06, 0.55), float3(0.75, 0.60, 1.0), smoothstep(0.35, 0.8, Foam)) * 1.1, V.r);', F3, V=(v, ''), Wide=wide, SunColour=g.colour('SunColour', (1., .7, .4)), Soft=g.colour('Soft', (.3, .4, .8)), **pins),
        OPACITY=g.code(look + 'return saturate(smoothstep(0.16, 0.50, Foam) * 1.05) * smoothstep(0, 0.02, UV.y) * (1 - 0.6 * smoothstep(0.93, 1.0, UV.y));', F1, Wide=wide, **pins))

    # the sea is painted rather than lit: its own colour, the painted sky mirrored in it, the sun's road, and foam where it is shallow and on the crests
    g = start('M_Sea', shading_model=SM.MSM_UNLIT); eye = g.node(E.MaterialExpressionCameraPositionWS)
    c = g.code(SEA, F3, P=g.P, V=(g.V, ''), Eye=eye, T=g.T, Bump=g.sheet('Bump', 'T_Sea_Normal', 'NORMAL'), Foam=g.sheet('Foam', 'T_Sea_Foam', 'MASKS'), Gold=g.sheet('Gold', 'T_SkyGold'), Dusk=g.sheet('Dusk', 'T_SkyStorm'), Storm=g.scalar('Storm', 0.), Tint=g.colour('SkyTint'), Haze=g.colour('Haze', (.9, .6, .4)), SunTo=g.colour('SunTo', (.9, -.3, .36)), Sun=g.colour('SunColour', (1., .6, .3)), Soft=g.colour('Soft', (.3, .4, .8)), Deep=g.colour('Deep', (.01, .1, .18)), Shallow=g.colour('Shallow', (.04, .5, .5)))
    out['Sea'] = g.out(EMISSIVE_COLOR=c)

    # the haze stops before the painted sky (see the game's fog cut-off); it sinks into the haze at the horizon by itself, and glows round the sun
    g = Graph('M_Sky', tex, shading_model=SM.MSM_UNLIT, two_sided=True); uv = g.uv()
    out['Sky'] = g.out(EMISSIVE_COLOR=g.code('''float3 D = normalize(P - Eye); float S = saturate(dot(D, SunTo)); float3 C = lerp(A, B, Storm) * Tint * Power; if (Stars > 0.01) {
            float L = dot(B, 0.3333), Gap = 1 - smoothstep(0.03, 0.13, L); float3 Night = lerp(float3(0.006, 0.014, 0.058), float3(0.30, 0.46, 0.84), smoothstep(0.02, 0.62, L)) + B * 0.10; float2 W = D.xy / (1.15 + D.z);
            float Way = exp(-pow(dot(D, normalize(float3(-0.30, 0.80, 0.52))) * 3.6 - 0.9, 2)) * smoothstep(0.30, 0.75, Texture2DSample(Noise, NoiseSampler, W * 1.7).r * 0.6 + Texture2DSample(Noise, NoiseSampler, W * 5.1).g * 0.4); Night += float3(0.16, 0.20, 0.42) * Way * (0.25 + 0.75 * Gap);
            for (int k = 0; k < 3; k++) { float2 Q = W * (k == 0 ? 30 : k == 1 ? 74 : 150) + k * 7.3, I = floor(Q); float4 H = frac(sin(dot(I, float2(127.1, 311.7)) + float4(0, 1.7, 3.1, 4.9)) * 43758.5453); float Near = distance(Q - I, 0.25 + 0.5 * H.xy) / (k == 0 ? 0.055 : k == 1 ? 0.085 : 0.13); Night += lerp(float3(1.0, 0.82, 0.62), float3(0.66, 0.82, 1.3), H.w) * exp(-Near * Near) * step(k == 2 ? 0.55 : 0.68, H.z) * (0.7 + 0.3 * sin(T * (1 + 3 * H.x) + H.y * 40)) * (k == 0 ? 2.2 : k == 1 ? 1.3 : 0.7) * (0.12 + 0.88 * Gap); }
            float Moon = smoothstep(0.99935, 0.99950, S); float2 Face = float2(dot(D, normalize(cross(SunTo, float3(0, 0, 1)))), D.z - SunTo.z); Night = lerp(Night, float3(1.5, 1.62, 1.75) * lerp(0.72, 1.05, smoothstep(0.32, 0.60, Texture2DSampleLevel(Noise, NoiseSampler, Face * 4.5 + 0.3, 2).r)), Moon); Night += float3(0.40, 0.56, 1.0) * (pow(S, 420) * 0.75 + pow(S, 40) * 0.20) * (1 - Moon);
            C = lerp(C, Night, Stars); }
        C = lerp(C, Haze, 0.85 * smoothstep(0.88, 1.0, UV.y)); return C + SunColour * (pow(S, 900) * 6 + pow(S, 60) * 0.35 + pow(S, 9) * 0.16) * (1 - 0.8 * Storm) * (1 - Stars);''', F3, Stars=g.scalar('Stars', 0.), Noise=g.sheet('Noise', 'T_Noise', 'MASKS'), T=g.node(E.MaterialExpressionTime), A=g.picture('Gold', 'T_SkyGold'), B=g.picture('Dusk', 'T_SkyStorm'), Storm=g.scalar('Storm', 0.), Tint=g.colour('SkyTint'), Haze=g.colour('Haze', (.9, .6, .4)), Power=g.scalar('Power', 1.05), SunTo=g.colour('SunTo', (.9, -.3, .36)), SunColour=g.colour('SunColour', (1., .6, .3)), P=g.node(E.MaterialExpressionWorldPosition), Eye=g.node(E.MaterialExpressionCameraPositionWS), UV=uv))

    # painted models: colour, bumps, and shade, roughness and metal in one picture each. Big ones get the grain of real stone on top, and moss where it is flat.
    def model(name):
        g = start(name, tangent_space_normal=False, **near(name)); t = g.picture('Colour', 'T_Temple_Color'); orm = g.picture('ORM', 'T_Temple_ORM', 'MASKS'); k = g.scalar('GrainSize', 420.); much = g.scalar('Grain', 0.)
        c = g.code(SIDES + 'float3 C = T0; float3 Mid = ' + ON('Noise', '900') + '; float3 Stone = ' + ON('Cliff', 'Size') + '; C *= lerp(float3(1, 1, 1), Stone * 2.15 * lerp(0.84, 1.2, Mid.r), Much); float Top = smoothstep(0.35, 0.80, N.z + (Mid.r - 0.5) * 0.9); C = lerp(C, float3(0.14, 0.22, 0.05) * (0.5 + Mid.b), Top * Moss); float Wet = (1 - smoothstep(30, 330, P.z + (Mid.r - 0.5) * 260)) * saturate(Much * 3); C *= lerp(float3(1, 1, 1), float3(0.46, 0.58, 0.50), Wet); float3 Other = float3(C.g * 0.55, C.b * 0.95, C.b * 0.92); C = lerp(C, Other, Odd * step(0.60, R)); return C * lerp(0.50, 1, O.r) * lerp(0.25, 1, V) * Tint;', F3, R=g.node(E.MaterialExpressionPerInstanceRandom), Odd=g.scalar('Odd', 0.), T0=t, O=orm, V=(g.V, ''), P=g.P, N=g.N, Noise=g.noise, Cliff=g.sheet('Cliff', 'T_Cliff'), Size=k, Much=much, Moss=g.scalar('Moss', 0.), Tint=white(g))
        turn = g.node(E.MaterialExpressionTransform, transform_source_type=E.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT, transform_type=E.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        if not mel.connect_material_expressions(g.picture('Bumps', 'T_Temple_Normal', 'NORMAL'), '', turn, ''): problems.append(f'{name}: could not turn the bumps')
        bump = g.code(SIDES + 'N0 = normalize(N0); ' + BUMPY, F3, P=g.P, N=g.N, N0=turn, Bump=g.sheet('Bump', 'T_Cliff_Normal', 'NORMAL'), Size=k, Deep=g.code('return Much * 1.3;', F1, Much=much))
        return finish(g, c, g.code('float K = saturate((max(T0.r, max(T0.g, T0.b)) - min(T0.r, min(T0.g, T0.b))) * 2); return C * (Glow + Gleam * K * K);', F3, C=c, T0=t, Glow=g.scalar('Glow', 0.), Gleam=g.scalar('Gleam', 0.)), lift=.07, NORMAL=bump, ROUGHNESS=g.code('return saturate(O.g * Rough);', F1, O=orm, Rough=g.scalar('Rough', .92)), METALLIC=g.code('return O.b * Metal;', F1, O=orm, Metal=g.scalar('Metal', .55)))
    def body():
        # the living: the sun catches their edges from behind, and the torch warms the side that faces it
        g = start('M_Body'); mel.set_material_usage(g.m, U.MATUSAGE_SKELETAL_MESH); t = g.picture('Colour', 'T_Hero_Color'); orm = g.picture('ORM', 'T_Hero_ORM', 'MASKS'); c = g.code('return T0 * lerp(0.45, 1, O.r) * Tint;', F3, T0=t, O=orm, Tint=white(g)); f = g.node(E.MaterialExpressionFresnel)
        glow = g.code('float3 See = normalize(Eye - P); float Back = saturate(dot(N, SunTo) * 0.6 + 0.4) * saturate(0.35 - dot(See, SunTo) * 0.65); return C * Lift + F * (Rim * 0.22 + SunColour * Back * 0.85) * (0.35 + C * 1.6) + F * Charge * float3(0.25, 1.1, 2.4) + Charge * C * 0.7 + lerp(float3(2.6, 0.62, 0.07), float3(2.4, 1.30, 0.34), Kind) * smoothstep(0.62, 0.22, Seam) * Heat * (0.75 + 0.25 * sin(T * 2.6 + P.z * 0.006 + P.y * 0.004));', F3, Seam=(orm, 'R'), Heat=g.scalar('Heat', 0.), Kind=g.scalar('Kind', 0.), T=g.T, C=c, P=g.P, N=g.N, Eye=g.node(E.MaterialExpressionCameraPositionWS), SunTo=g.colour('SunTo', (.9, -.3, .36)), SunColour=g.colour('SunColour', (1., .6, .3)), Lift=g.scalar('Lift', .12), F=f, Rim=g.colour('Rim', (1., .62, .34)), Charge=g.scalar('Charge', 0.))
        # the wind of her own running in curls, hem and feathers; Wind points the way it blows, in centimetres
        blow = g.code('float Ph = V.b * 19; float Much = length(Wind); float3 Side = float3(-Wind.y, Wind.x, 0); float3 Curl = Wind * (0.62 + 0.26 * sin(T * 8.3 + Ph) + 0.12 * sin(T * 14.1 + Ph * 1.7)) + Side * 0.30 * sin(T * 6.7 + Ph * 1.3) + float3(0, 0, Much * 0.34) * sin(T * 10.3 + Ph * 0.8); float3 Hem = Wind * (0.42 + 0.34 * sin(T * 11.7 + Ph * 1.4)) + Side * 0.24 * sin(T * 9.1 + Ph) + float3(0, 0, Much * 0.16) * (1 + sin(T * 12.9 + Ph)); return Curl * V.r + Hem * V.g;', F3, V=(g.V, ''), T=g.T, Wind=g.colour('Wind', (0., 0., 0.)))
        return g.out(WORLD_POSITION_OFFSET=blow, BASE_COLOR=c, EMISSIVE_COLOR=glow, NORMAL=(g.picture('Bumps', 'T_Hero_Normal', 'NORMAL'), ''), ROUGHNESS=g.code('return saturate(O.g * Rough);', F1, O=orm, Rough=g.scalar('Rough', .95)), METALLIC=g.code('return O.b * Metal;', F1, O=orm, Metal=g.scalar('Metal', 0.)))
    still, thinned, live = model('M_Model'), model('M_Model_Near'), body()
    def instance(name, parent, values=(), rim=None, **pics):
        i = fresh(name, 'Materials', E.MaterialInstanceConstant, E.MaterialInstanceConstantFactoryNew()); mel.set_material_instance_parent(i, parent)
        for k, v in pics.items(): mel.set_material_instance_texture_parameter_value(i, k, tex[v])
        for k, v in values: mel.set_material_instance_scalar_parameter_value(i, k, v)
        if hue.get(name[3:].replace('_Near', '')): mel.set_material_instance_vector_parameter_value(i, 'Tint', E.LinearColor(*hue[name[3:].replace('_Near', '')], 1))
        if rim: mel.set_material_instance_vector_parameter_value(i, 'Rim', E.LinearColor(*rim, 1))
        mel.update_material_instance(i); lib.save_loaded_asset(i); return i
    big = lambda grain, size, moss=0.: (('Grain', grain), ('GrainSize', size), ('Moss', moss)); metal = (('Metal', .30), ('Lift', .20), ('Rough', .72))
    look = {'Crystal': (('Glow', .42), ('Rough', .35), ('Odd', 1.)), 'Olive': (('Lift', .13),), 'Goddess': big(.55, 520., .25), 'Colossus': big(.7, 1500., .5), 'Temple': big(.55, 620., .30), 'Boulder': big(.60, 420., .55), 'Coral': big(.60, 620., .0) + (('Lift', .16),), 'Mast': (('Lift', .17),), 'Yardarm': (('Lift', .17),), 'Fallen': (('Lift', .09),), 'Hydra': (('Lift', .10),), 'Hero': (('Lift', .15),), 'Talos': (('Lift', .16), ('Metal', .45), ('Rough', .78)), 'Tripod': metal, 'Thunder': metal + (('Gleam', .9), ('Glow', .15)), 'Amphora': metal + (('Glow', .22),), 'Lintel': (('Gleam', .5), ('Lift', .16)), 'DarkColumn': (('Gleam', .5), ('Lift', .16)), 'Garland': (('Lift', .10),)}
    hue = {'Talos': (2.5, 1.75, 1.05), 'Plaster': (1.30, 1.18, 1.02), 'Olive': (.96, 1.16, .74), 'Mast': (1.45, 1.38, 1.30), 'Yardarm': (1.45, 1.38, 1.30), 'DarkColumn': (1.5, 1.5, 1.6), 'Lintel': (1.5, 1.5, 1.6), 'Tripod': (1.5, 1.3, 1.1)}
    sheets = lambda who: dict(Colour=f'T_{who}_Color', ORM=f'T_{who}_ORM', Bumps=f'T_{who}_Normal')
    for who in MODELS + ('Hero', 'Hydra', 'Griffin', 'Talos'): out[who] = instance('MI_' + who, still if who in MODELS else live, look.get(who, ()), {'Hydra': (.02, .32, .38), 'Griffin': (.5, .32, .2), 'Talos': (.45, .62, 1.)}.get(who), **sheets(who))
    out['Plaster'] = instance('MI_Plaster', out['Marble'], (('Much', .30), ('Deep', .35), ('Rough', .78), ('Shine', .25), ('Lift', .17)))
    for who in ON_ROAD: out[who + '_Near'] = instance(f'MI_{who}_Near', thinned, big(.35, 300.) if who == 'Boulder' else look.get(who, ()), **sheets(who))

    # the effects. U of the map carries a whole number that makes each puff and flame its own.
    SOFT = 'float2 Q = float2(frac(UV.x), UV.y) * 2 - 1; float S = pow(saturate(1 - dot(Q, Q)), 1.6); '
    g = Graph('M_Glow_Fx', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_ADDITIVE, two_sided=True, use_translucency_vertex_fog=False); v = g.node(E.MaterialExpressionVertexColor)
    g.out(EMISSIVE_COLOR=g.code(SOFT + 'return pow(max(C, 0.0001), 2.2) * A * S * Power;', F3, C=(v, ''), A=(v, 'A'), UV=g.uv(), Power=g.scalar('Power', 2.4)))
    g = Graph('M_Dust', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_TRANSLUCENT, two_sided=True); v = g.node(E.MaterialExpressionVertexColor); pins = dict(UV=g.uv(), Noise=g.sheet('Noise', 'T_Noise', 'MASKS'), T=g.node(E.MaterialExpressionTime)); puff = SOFT + 'float I = floor(UV.x); float2 R = Q * 0.17 + I * float2(0.37, 0.61); float M = Texture2DSampleLevel(Noise, NoiseSampler, R + T * 0.02, 1).r, Lump = Texture2DSampleLevel(Noise, NoiseSampler, R - float2(0.03, 0.04), 1).r; float Body = I < 1 ? S : smoothstep(0.10, 0.46, S - (M - 0.38) * 0.9); '
    g.out(EMISSIVE_COLOR=g.code(puff + 'return pow(max(C, 0.0001), 2.2) * Bright * (I < 1 ? 1 : lerp(0.66, 1.25, saturate(0.5 + (M - Lump) * 3.5 - Q.y * 0.25)));', F3, C=(v, ''), Bright=g.scalar('Bright', .9), **pins), OPACITY=g.code(puff + 'return A * Body;', F1, A=(v, 'A'), **pins))
    # fire with a body: tongues torn by rising noise, in clear steps from a white heart through gold and orange to a dark red edge
    g = Graph('M_Flame', tex, shading_model=SM.MSM_UNLIT, blend_mode=BL.BLEND_TRANSLUCENT, two_sided=True, use_translucency_vertex_fog=False); v = g.node(E.MaterialExpressionVertexColor); pins = dict(UV=g.uv(), A=(v, 'A'), Noise=g.sheet('Noise', 'T_Noise', 'MASKS'), T=g.node(E.MaterialExpressionTime))
    flame = '''float I = floor(UV.x), X = frac(UV.x) * 2 - 1, Y = 1 - UV.y; float2 O = I * float2(0.377, 0.213); float N1 = Texture2DSampleLevel(Noise, NoiseSampler, float2(X * 0.10, Y * 0.16 - T * 0.55) + O, 2).r, N2 = Texture2DSampleLevel(Noise, NoiseSampler, float2(X * 0.24, Y * 0.30 - T * 0.95) + O.yx, 2).r;
X += (N1 - 0.5) * 1.9 * Y + (N2 - 0.5) * 0.7 * Y * Y; float Wide = 0.78 * pow(saturate(1 - Y), 0.72) * pow(saturate(Y * 5 + 0.28), 0.55) + 0.02; float K = 1 - abs(X) / Wide - saturate(Y - 0.18) * (N2 * 1.35 - 0.18) * 1.1; K *= smoothstep(0.0, 0.05, Y); '''
    g.out(EMISSIVE_COLOR=g.code(flame + 'float3 F = lerp(float3(0.45, 0.03, 0.005), float3(1.7, 0.26, 0.02), smoothstep(0.02, 0.20, K)); F = lerp(F, float3(2.3, 0.78, 0.06), smoothstep(0.28, 0.44, K)); F = lerp(F, float3(2.8, 1.75, 0.55), smoothstep(0.62, 0.84, K + 0.10 * (1 - Y))); return F * pow(max(C, 0.0001), 2.2) * Power;', F3, C=(v, ''), Power=g.scalar('Power', .85), **pins), OPACITY=g.code(flame + 'return smoothstep(0.0, 0.07, K) * A;', F1, **pins))
    return out


def options(skeletal):
    ui = unreal.FbxImportUI(); kind = unreal.FBXImportType.FBXIT_SKELETAL_MESH if skeletal else unreal.FBXImportType.FBXIT_STATIC_MESH
    for k, v in dict(automated_import_should_detect_type=False, mesh_type_to_import=kind, import_as_skeletal=skeletal, import_mesh=True, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False).items(): ui.set_editor_property(k, v)
    if skeletal:
        d = ui.skeletal_mesh_import_data
        for k, v in dict(normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, use_t0_as_ref_pose=False, vertex_color_import_option=unreal.VertexColorImportOption.REPLACE).items(): d.set_editor_property(k, v)
    else:
        d = ui.static_mesh_import_data
        for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, build_nanite=False, remove_degenerates=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, vertex_color_import_option=unreal.VertexColorImportOption.REPLACE).items(): d.set_editor_property(k, v)
    return ui


LIGHTER = ('Poppy', 'Daisy', 'Iris', 'Guardian', 'Column', 'ColumnBroken', 'GrassA', 'GrassB', 'Low_Cliffs', 'Low_Ocean', 'Low_Underworld', 'High_Cliffs', 'High_Ocean', 'High_Underworld', 'Block_Cliffs', 'Block_Ocean', 'Block_Underworld', 'Brazier', 'GateOcean', 'GateUnderworld', 'Olive', 'Boulder', 'Temple', 'Coral', 'Crystal', 'Cypress', 'BushPink', 'BushGreen', 'Goddess', 'Colossus', 'House0', 'House1', 'House2', 'House3', 'House4', 'Boat', 'BoatMast', 'Cargo', 'Stall', 'Bollard', 'OldLight', 'Low_Harbour', 'High_Harbour', 'Block_Harbour')
def thin(name, mesh):
    """Lighter copies for the distance: what is small on screen needs few triangles."""
    try:
        o = unreal.EditorScriptingMeshReductionOptions(); o.set_editor_property('auto_compute_lod_screen_size', False); steps = []
        for part, size in ((1., 1.), (.4, .22), (.12, .07), (.035, .025)): r = unreal.EditorScriptingMeshReductionSettings(); r.set_editor_property('percent_triangles', part); r.set_editor_property('screen_size', size); steps.append(r)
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
            if f.startswith(('S_music', 'S_amb')): a.set_editor_property('looping', True)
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
painted = import_pictures()
sky_cube()
mats = make_materials(pictures)
meshes = import_meshes(mats)
sounds = import_audio()
for p in problems: unreal.log_error('TorchContent: ' + p)
unreal.log(f'TorchContent: {len(pictures)} textures, {painted} painted pages, {len(mats)} materials, {meshes} meshes, {sounds} sounds, {len(problems)} problems')
