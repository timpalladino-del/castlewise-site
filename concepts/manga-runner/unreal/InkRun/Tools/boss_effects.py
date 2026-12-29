"""Effects over the rendered Shadow fight: sprint streaks, slam dust and shock rings, the hit, the burst, comic words, glow.
    python3 Tools/boss_effects.py <frames.bin> <fps> <rendered folder> <out folder> [frames...]
"""
import sys, os, math, glob, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import boss_plan as plan
R = np.fromfile(sys.argv[1], np.float32).reshape(-1, plan.ROW); fps = float(sys.argv[2]); src, out = sys.argv[3], sys.argv[4]; os.makedirs(out, exist_ok=True); PUSH = np.round(R[:, 9] / 4); R[:, 9] -= PUSH * 4; T = R[:, 0]; DASH = R[:, 3]; CAMS = plan.cameras(R, fps)
C, M, Y = (40, 235, 255), (255, 45, 175), (255, 226, 40); COL = (C, M, Y); FONT = os.path.join(HERE, '..', 'Content', 'InkRun', 'Fonts', 'Bangers-Regular.ttf'); ease = plan.ease
def rnd(*k): v = math.sin(sum((i + 1.7) * 91.345 * float(x + 3.1) for i, x in enumerate(k))) * 43758.5453; return v - math.floor(v)
def on(t, c): return float(np.mean([np.interp(t + o, T, R[:, c]) for o in (-.03, -.015, 0, .015, .03)])) if t > 0 else 0.
class View:
    def use(s, i, W, H):
        p, a, f, roll = CAMS[i]; z = a - p; z = z / np.linalg.norm(z); x = np.cross((0, 1, 0), z); x /= np.linalg.norm(x); y = np.cross(z, x); q = math.radians(roll); s.x = x * math.cos(q) - y * math.sin(q); s.y = x * math.sin(q) + y * math.cos(q); s.z = z; s.p = p; s.g = H / 2 / math.tan(math.radians(f) / 2); s.W, s.H = W, H
    def __call__(s, *p):
        d = np.array(p, float) - s.p; w = d @ s.z; return None if w < .35 else (s.W / 2 + s.g * (d @ s.x) / w, s.H / 2 - s.g * (d @ s.y) / w, s.g / w)
V = View()
def taper(d, pts, width, col, a0, a1):
    q = [V(*p) for p in pts]; n = len(q)
    for i in range(n - 1):
        if q[i] is None or q[i + 1] is None: continue
        k, k2 = i / max(1, n - 1), (i + 1) / max(1, n - 1); (x0, y0, s0), (x1, y1, s1) = q[i], q[i + 1]; dx, dy = x1 - x0, y1 - y0; L = math.hypot(dx, dy) or 1; nx, ny = -dy / L, dx / L; w0, w1 = width(k) * s0 / 2, width(k2) * s1 / 2; a = a0 + (a1 - a0) * (k + k2) / 2; d.polygon([(x0 + nx * w0, y0 + ny * w0), (x1 + nx * w1, y1 + ny * w1), (x1 - nx * w1, y1 - ny * w1), (x0 - nx * w0, y0 - ny * w0)], fill=(*col, int(255 * max(0, min(1, a)))))
def word(size, txt, px, fill, tilt):
    """Comic lettering with a black edge."""
    f = ImageFont.truetype(FONT, int(px)); e = max(2, int(px * .09)); b = f.getbbox(txt, stroke_width=e); im = Image.new('RGBA', (b[2] - b[0] + 20, b[3] - b[1] + 20), (0, 0, 0, 0)); ImageDraw.Draw(im).text((10 - b[0], 10 - b[1]), txt, font=f, fill=fill, stroke_width=e, stroke_fill=(12, 8, 24, 255)); return im.rotate(tilt, Image.BICUBIC, expand=True)
dust = [(T[i], x, R[i, 5], .6) for i in range(len(R)) for x, c in ((R[i, 4] - .1, 8), (R[i, 4] + .1, 9)) if R[i, c] > .5 and R[i, 5] < .05]
dust += [(T[i], R[i, 4] - PUSH[i] * .2, 0, 1.4) for i in range(len(R)) if PUSH[i]] + [(15.05, 0, 0, 2.4)]
big = [(t, x, z) for t, xs, z in plan.SLAMS for x in xs] + [(plan.TRAM['land'], plan.TRAM['x'], plan.TRAM['z'])]
def frame(i):
    im = Image.open(os.path.join(src, f'{i:04d}.png')).convert('RGB'); W, H = im.size; k = 2; V.use(i, W * k, H * k); t = float(T[i]); D = float(DASH[i]); dk = plan.dark(t)
    haze = Image.new('RGBA', (W * k, H * k), (0, 0, 0, 0)); hd = ImageDraw.Draw(haze); neon = Image.new('RGBA', (W * k, H * k), (0, 0, 0, 0)); nd = ImageDraw.Draw(neon)
    for n, (t0, x, y, s) in enumerate(dust):
        a = (t - t0) / .42
        if 0 <= a < 1:
            for j in range(int(6 + 4 * s)):
                q = V(x + (rnd(n, j) - .5) * (.3 + 1.5 * a * s), .05 + (.12 + .5 * rnd(n, j, 1)) * a * s * .8, -.15 - 2.4 * a)
                if q: r = (.05 + .16 * a) * s ** .5 * q[2]; hd.ellipse((q[0] - r, q[1] - r * .8, q[0] + r, q[1] + r * .8), fill=(255, 255, 255, int(120 * (1 - a) ** 1.4)))
    for n, (t0, x, z) in enumerate(big):                               # fists and tram: dust wall and a ring of light along the road
        a = (t - t0) / .75
        if not 0 <= a < 1: continue
        z0 = z - 14 * (t - t0)
        for j in range(34):
            an = rnd(n, j) * 6.283; rr = (.8 + 4.6 * a ** .6) * (.7 + .5 * rnd(n, j, 1)); q = V(x + math.cos(an) * rr, .25 + 1.9 * a * rnd(n, j, 2), z0 + math.sin(an) * rr * .7)
            if q: r = (.25 + .75 * a) * q[2]; hd.ellipse((q[0] - r, q[1] - r * .7, q[0] + r, q[1] + r * .7), fill=(255, 255, 255, int(88 * (1 - a) ** 1.3)))
        e = (t - t0) / .34
        if e < 1:
            rr = 1 + 6 * e ** .6; ring = [(x + math.cos(b) * rr, .08, z0 + math.sin(b) * rr) for b in np.linspace(0, 6.2832, 49)]; taper(nd, ring, lambda q: .16 * (1 - e) + .02, M, 1 - e, 1 - e)
    if D > .02:
        air = on(t, 5) > .3
        for j in range(int((t - .5) * 95), int(t * 95) + 1):
            b = j / 95; a = (t - b) / .46
            if b <= 0 or not 0 <= a < 1 or rnd(j) > on(b, 3) * .72 or on(b, 5) > .3 or air: continue
            r1, r2, r3 = (rnd(j, q) for q in (1, 2, 3)); s = r1 * 2 - 1; s = math.copysign(.35 + .65 * abs(s), s); x0 = on(b, 4) + s * .38; L = .4 + .8 * r2; pt = lambda q: (x0 + s * 1.5 * q, .05 + .05 * r3, -.35 - 4.3 * q); fd = min(1, a * 6) * (1 - a) ** .5; taper(nd, [pt(max(0, a + q * L * .24)) for q in np.linspace(0, 1, 6)], lambda q: .055 * math.sin(math.pi * min(1, q * .85 + .1)), COL[j % 3], fd, fd)
        # ribbons follow where he has been: up the arm, through the flip, into the kick
        calm = 1 - ease(14.0, 14.2, t) * (1 - ease(15.3, 15.6, t))                 # none while he drops back to the street
        for j, (ox, oy, c, wd) in enumerate(((-.42, .55, C, .06), (.44, .62, M, .06), (-.26, .16, Y, .045), (.28, 1.0, C, .04), (0, .35, M, .04))):
            pts = [(on(t - q * .34, 4) + ox * (1 + .6 * q), on(t - q * .34, 5) + oy + .05 * math.sin((t - q * .3) * 23 + j), -.45 - (3.6 if not air else 4.4) * q) for q in np.linspace(1, 0, 30)]; taper(nd, pts, lambda q, wd=wd: wd * math.sin(math.pi * min(1, .06 + q * .80)), c, 0., .95 * min(1, D * 1.4) * calm)
    def rays(e, x, y, z, n, r, seed):
        for j in range(n):
            a = j / n * 6.283 + rnd(j, seed); q0, q1 = V(x + math.cos(a) * r * .25 * (1 + 3 * e), y + math.sin(a) * r * .25 * (1 + 3 * e), z), V(x + math.cos(a) * r * (.4 + (1 + rnd(j, seed, 5)) * e ** .6), y + math.sin(a) * r * (.4 + (1 + rnd(j, seed, 5)) * e ** .6), z)
            if q0 and q1: nd.line((q0[0], q0[1], q1[0], q1[1]), fill=(*COL[j % 3], int(255 * (1 - e))), width=int(2 + 12 * (1 - e)))
    lx, hy = float(R[i, 4]), float(R[i, 5])
    for t0, l, a in ((plan.BOLT, .5, (lx, 1.1, 0, 26, 1.3, 1)), (plan.HIT, .42, (lx, hy + .8, 1.4, 44, 3.0, 2)), (plan.BURST, .7, (0, 10, 15, 60, 9, 3))):
        if 0 <= (t - t0) / l < 1: rays((t - t0) / l, *a)
    fog = haze.getchannel('A').filter(ImageFilter.GaussianBlur(15)).resize((W, H), Image.LANCZOS); tint = tuple(int(a * (1 - dk) + b * dk) for a, b in zip((226, 219, 206), (214, 160, 196))); im.paste(tint, (0, 0, W, H), fog)
    neon = neon.resize((W, H), Image.LANCZOS); a = np.asarray(neon).astype(float); pre = a[:, :, :3] * a[:, :, 3:] / 255; P8 = Image.fromarray(pre.astype('uint8')); glow = sum(np.asarray(P8.filter(ImageFilter.GaussianBlur(r * W / 540))).astype(float) * g for r, g in ((5, .8), (16, .75)))
    b = np.asarray(im).astype(float); g = (b @ np.array((.3, .59, .11)))[..., None]; b = np.clip(g + (b - g) * (1.32 - .06 * dk), 0, 255) / 255; b = 255 * np.clip((b * .70 + .30 * b * b * (3 - 2 * b)) * np.array((1.045, 1.01, .975)) * (1 + .10 * dk), 0, 1)
    lum = b.max(2); sat = lum - b.min(2); hot = b * (np.clip((lum - 175) / 60, 0, 1) * np.clip(sat / 70, .12, 1))[..., None]; H8 = Image.fromarray(np.clip(hot, 0, 255).astype('uint8')); b = 255 - (255 - b) * (255 - np.clip(sum(np.asarray(H8.filter(ImageFilter.GaussianBlur(r * W / 540))).astype(float) * q for r, q in ((6, .38), (24, .42))), 0, 220)) / 255
    al = a[:, :, 3:] / 255; img = b * (1 - al) + pre + 255 * al * np.clip(al - .55, 0, 1) * .5; img = 255 - (255 - np.clip(img, 0, 255)) * (255 - np.clip(glow, 0, 235)) / 255
    yy, xx = np.mgrid[0:H, 0:W]; rad = np.hypot((xx - W / 2) / (W / 2), (yy - H * .45) / (H * .55)); img *= (1 - .30 * dk * np.clip(rad - .75, 0, 1))[..., None]
    lines = max(D * .5, .9 * (1 - abs(t - plan.HIT) / .3) if abs(t - plan.HIT) < .3 else 0)
    if lines > .02: seg = np.floor(np.arctan2(yy - H * .45, xx - W / 2) * 38); ran = np.modf(np.abs(np.sin(seg * 12.99 + math.floor(i / 2) * 7.7) * 43758.5))[0]; ln = ((ran > .86) * np.clip((rad - .92) * 2.2, 0, 1) * lines)[..., None]; img = img * (1 - ln) + 255 * ln
    fl = max(math.exp(-(t - plan.HIT) * 16) * .92 if t >= plan.HIT else 0, math.exp(-(t - plan.BURST) * 6) * .95 if t >= plan.BURST else 0); img = img * (1 - fl) + np.array((255, 246, 252)) * fl
    im = Image.fromarray(np.clip(img, 0, 255).astype('uint8')).convert('RGBA')
    def say(t0, l, txt, px, col, x, y, tilt):
        u = (t - t0) / l
        if not 0 <= u < 1: return
        s = 1 + .9 * (1 - ease(0, .12, u)) + .10 * u; w = word(W, txt, px * W / 540 * s, col, tilt); fit = min(1, .95 * W / w.width); w = w.resize((int(w.width * fit), int(w.height * fit)), Image.LANCZOS) if fit < 1 else w; fade = 1 - ease(.78, 1, u); w.putalpha(w.getchannel('A').point(lambda v: int(v * fade))); im.alpha_composite(w, (max(0, min(W - w.width, int(x * W - w.width / 2))), max(0, int(y * H - w.height / 2))))
    say(3.35, 1.0, 'THE SHADOW', 104, (255, 255, 255, 255), .5, .115, 3)
    for (t0, l, txt, px, col, x, y, tl) in ((5.12, .5, 'WHAM!', 92, (255, 226, 40, 255), .74, .40, -9), (6.62, .5, 'KRAKK!', 98, (255, 70, 170, 255), .30, .36, 8), (10.14, .45, 'CRASH!', 84, (40, 235, 255, 255), .32, .42, 8), (plan.HIT + .02, .30, 'KA-POW!', 120, (255, 226, 40, 255), .52, .22, 6), (15.35, 1.35, 'SHADOW DOWN!', 90, (255, 255, 255, 255), .5, .22, 3)): say(t0, l, txt, px, col, x, y, tl)
    im.convert('RGB').save(os.path.join(out, f'{i:04d}.png'))
want = [int(x) for x in sys.argv[5:]] or [int(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(src, '*.png')))]
for i in want: frame(i)
print('effects on', len(want))
