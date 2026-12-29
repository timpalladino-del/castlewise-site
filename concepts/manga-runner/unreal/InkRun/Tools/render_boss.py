"""Renders frames of the Shadow fight:  python3 Tools/render_boss.py <frames.bin> <fps> <out folder> <width> <samples> <first:last:step | a,b,c>"""
import sys, os, time; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy; bpy.ops.wm.read_factory_settings(use_empty=True)
import slice_scene as S, boss_scene, boss_plan
R = S.rows(sys.argv[1]); boss_plan.load(R); fps = float(sys.argv[2]); out = sys.argv[3]; W = int(sys.argv[4]); spp = int(sys.argv[5]); w = sys.argv[6]; os.makedirs(out, exist_ok=True)
pick = range(*[int(x) for x in w.split(':')]) if ':' in w else [int(x) for x in w.split(',')]
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; c = sc.cycles; c.samples = spp; c.use_adaptive_sampling = True; c.adaptive_threshold = .1; c.adaptive_min_samples = 4; c.use_denoising = True; c.denoiser = 'OPENIMAGEDENOISE'; c.max_bounces = 2; c.diffuse_bounces = 1; c.glossy_bounces = 2; c.transparent_max_bounces = 8; c.caustics_reflective = c.caustics_refractive = False; c.sample_clamp_indirect = 3
sc.render.resolution_x = W; sc.render.resolution_y = W * 16 // 9; sc.render.use_motion_blur = True; sc.render.motion_blur_shutter = .42; sc.render.use_persistent_data = True; sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'; sc.view_settings.exposure = .35; sc.render.image_settings.file_format = 'PNG'
t = time.time(); street = boss_scene.Fight(R, fps); print('built', round(time.time() - t, 1), flush=True)
for i in pick:
    f = os.path.join(out, f'{i:04d}.png')
    if os.path.exists(f): continue
    t = time.time(); street.pose(i); sc.render.filepath = f; bpy.ops.render.render(write_still=True); print('frame', i, round(time.time() - t, 1), flush=True)
