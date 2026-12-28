"""Adds the effects the game draws over the scene: neon sprint streaks, dust, coin and power-up bursts, glow.
    python3 Tools/slice_effects.py <frames.bin> <fps> <rendered folder> <out folder> [frames...]
"""
import sys, os, math, glob, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ROW = 10 + 24 * 7; R = np.fromfile(sys.argv[1], np.float32).reshape(-1, ROW); fps = float(sys.argv[2]); src, out = sys.argv[3], sys.argv[4]; os.makedirs(out, exist_ok=True)
C, M, Y = (40, 235, 255), (255, 45, 175), (255, 226, 40); COL = (C, M, Y); T = R[:, 0]; DASH = R[:, 3]; PUSH = np.round(R[:, 9] / 4); R[:, 9] -= PUSH * 4; GRAB = 4.7 if T[-1] < 9 else 6.5
def rnd(*k): v = math.sin(sum((i + 1.7) * 91.345 * float(x + 3.1) for i, x in enumerate(k))) * 43758.5453; return v - math.floor(v)
def on(t, c): return float(np.mean([np.interp(t + o, T, R[:, c]) for o in (-.03, -.015, 0, .015, .03)])) if t > 0 else 0.
class View:
    """The same camera springs as slice_scene.camera_rig."""
    def __init__(s):
        x = y = 0.; f = 60.; roll = 0.; s.k = []; dt = 1 / fps
        for i, r in enumerate(R):
            for _ in range(4): h = dt / 4; x += (r[4] * .78 - x) * (1 - math.exp(-7 * h)); y += (r[5] * .42 - y) * (1 - math.exp(-9 * h)); f += (60 + 17 * r[3] - f) * (1 - math.exp(-5 * h)); roll += ((r[4] * .78 - x) * 1.6 - roll) * (1 - math.exp(-8 * h))
            sh = .012 * r[3] * math.sin(i * 2.9) + .010 * math.sin(4 * math.pi * r[7]); s.k.append((np.array((x, 2.95 + y - .45 * r[3] + sh, -4.7 + .95 * r[3])), np.array((x * .92, 1.55 + y * .8 + .1 * r[3], 4.2)), f, roll))
    def use(s, i, W, H):
        p, a, f, roll = s.k[i]; z = a - p; z = z / np.linalg.norm(z); x = np.cross((0, 1, 0), z); x /= np.linalg.norm(x); y = np.cross(z, x); q = math.radians(roll); s.x = x * math.cos(q) - y * math.sin(q); s.y = x * math.sin(q) + y * math.cos(q); s.z = z; s.p = p; s.g = H / 2 / math.tan(math.radians(f) / 2); s.W, s.H = W, H
    def __call__(s, *p):
        d = np.array(p, float) - s.p; w = d @ s.z; return None if w < .35 else (s.W / 2 + s.g * (d @ s.x) / w, s.H / 2 - s.g * (d @ s.y) / w, s.g / w)
V = View()
def taper(d, pts, width, col, a0, a1):
    """A streak that starts thin and dim and ends bright."""
    q = [V(*p) for p in pts]; n = len(q)
    for i in range(n - 1):
        if q[i] is None or q[i + 1] is None: continue
        k = i / max(1, n - 1); k2 = (i + 1) / max(1, n - 1); (x0, y0, s0), (x1, y1, s1) = q[i], q[i + 1]; dx, dy = x1 - x0, y1 - y0; L = math.hypot(dx, dy) or 1; nx, ny = -dy / L, dx / L; w0, w1 = width(k) * s0 / 2, width(k2) * s1 / 2
        a = a0 + (a1 - a0) * (k + k2) / 2; d.polygon([(x0 + nx * w0, y0 + ny * w0), (x1 + nx * w1, y1 + ny * w1), (x1 - nx * w1, y1 - ny * w1), (x0 - nx * w0, y0 - ny * w0)], fill=(*col, int(255 * max(0, min(1, a)))))
pops = []; land = []
for i in range(1, len(R)):
    for s in (0, 1):
        if R[i, 8 + s] > .5: land.append((T[i], s, R[i, 4], .5 + .5 * DASH[i]))
    if R[i - 1, 5] > .02 >= R[i, 5]: land += [(T[i], 2, R[i, 4], 1.6)]
    if PUSH[i] and R[i, 5] < .05: land += [(T[i], 4, R[i, 4] - PUSH[i] * .22, 1.35), (T[i] + .28, 2, R[i, 4] + PUSH[i] * 2., .9)]      # the push-off, and the catch on the far side
    if R[i, 6] == 4 and i % 2 == 0: land.append((T[i], 3, R[i, 4], .8))
def frame(i):
    f = os.path.join(src, f'{i:04d}.png'); im = Image.open(f).convert('RGB'); W, H = im.size; k = 2; V.use(i, W * k, H * k); t = float(T[i]); D = float(DASH[i]); lx, hy = float(R[i, 4]), float(R[i, 5])
    dust = Image.new('RGBA', (W * k, H * k), (0, 0, 0, 0)); dd = ImageDraw.Draw(dust); neon = Image.new('RGBA', (W * k, H * k), (0, 0, 0, 0)); nd = ImageDraw.Draw(neon)
    for (tt, s, x, big) in land:
        a = (t - tt) / .42
        if not 0 <= a < 1: continue
        n = {2: 14, 3: 5, 4: 16}.get(s, 7)
        for j in range(n):
            r1, r2, r3 = rnd(tt, s, j), rnd(tt, s, j, 1), rnd(tt, s, j, 2); px = x + (0 if s > 1 else (-.1, .1)[s]) + (r1 - .5) * (.3 + 1.5 * a * big); py = .05 + (.12 + .5 * r2) * a * big * .8; pz = -.15 - (1.2 + 2.6 * r3) * a - (.9 if s == 3 else 0); q = V(px, py, pz)
            if q is None: continue
            rad = (.04 + .15 * a * (.6 + r2)) * big ** .5 * q[2]; al = int(150 * (1 - a) ** 1.4); dd.ellipse((q[0] - rad, q[1] - rad * .8, q[0] + rad, q[1] + rad * .8), fill=(214, 200, 180, al))
            if s != 3 and j < 3 and D > .2: sp = V(px + (r1 - .5) * .6, py + .2 * a, pz - .5 * a); sp and nd.ellipse((sp[0] - 3, sp[1] - 3, sp[0] + 3, sp[1] + 3), fill=(*Y, int(255 * (1 - a))))
    # streaks on the road: born at his feet, fanning out past the camera
    rate = 95.
    for j in range(int((t - .5) * rate), int(t * rate) + 1):
        b = j / rate; a = (t - b) / .46
        if b <= 0 or not 0 <= a < 1 or rnd(j) > on(b, 3) * .72: continue
        r1, r2, r3, r4 = (rnd(j, q) for q in (1, 2, 3, 4)); c = COL[j % 3]; side = r1 * 2 - 1; side = math.copysign(.35 + .65 * abs(side), side); x0 = on(b, 4) + side * .38; x1 = x0 + side * 1.9; L = .4 + .8 * r2; h0 = .03 + .05 * r3 + (.5 * r3 if r4 > .8 else 0); pt = lambda q: (x0 + (x1 - x0) * q, h0, -.35 - 4.3 * q); fade = min(1, a * 6) * (1 - a) ** .5
        if r4 < .34:                                                # lightning
            pts = [pt(max(0, a + (e / 6) * L * .26)) for e in range(7)]; pts = [(x + (.11 if e % 2 else -.11) * (1 if 0 < e < 6 else 0), y, z) for e, (x, y, z) in enumerate(pts)]; taper(nd, pts, lambda q: .035 * (1 - abs(q * 2 - 1) * .7), c, fade, fade)
        else: taper(nd, [pt(max(0, a + q * L * .24)) for q in np.linspace(0, 1, 6)], lambda q: .055 * math.sin(math.pi * min(1, q * .85 + .1)), c, fade, fade)
    # ribbons that follow the path his body took
    if D > .02:
        for j, (ox, oy, c, wd) in enumerate(((-.42, .55, C, .042), (.44, .62, M, .042), (-.30, .12, Y, .034), (.32, .10, C, .034))):
            far = .30; pts = []
            for q in np.linspace(1, 0, 30):
                lag = q * far; tt = t - lag; w = .05 * math.sin(tt * 19 + j * 2.1) * q; pts.append((on(tt, 4) + ox * (1 + .9 * q) + w, on(tt, 5) + oy * (1 - .35 * q) + .04 * math.sin(tt * 23 + j), -.45 - 3.6 * q))
            taper(nd, pts, lambda q, wd=wd: wd * math.sin(math.pi * min(1, .06 + q * .80)), c, 0., .95 * min(1, D * 1.4))
    # burst when he grabs the power-up, and sparkles from coins
    e = (t - GRAB) / .5
    if 0 <= e < 1:
        for j in range(26):
            a = j / 26 * 6.283 + rnd(j); r0, r1 = .25 + 1.6 * e, .45 + (2.0 + rnd(j, 5)) * e ** .7; q0, q1 = V(lx + math.cos(a) * r0, 1.1 + math.sin(a) * r0, 0), V(lx + math.cos(a) * r1, 1.1 + math.sin(a) * r1, 0)
            if q0 and q1: nd.line((q0[0], q0[1], q1[0], q1[1]), fill=(*COL[j % 3], int(255 * (1 - e))), width=int(2 + 9 * (1 - e)))
    neon = neon.resize((W, H), Image.LANCZOS); soft = dust.getchannel('A').filter(ImageFilter.GaussianBlur(17)).resize((W, H), Image.LANCZOS).point(lambda v: int(v * .62)); im.paste((226, 219, 206), (0, 0, W, H), soft)
    a = np.asarray(neon).astype(float); pre = a[:, :, :3] * a[:, :, 3:] / 255; P8 = Image.fromarray(pre.astype('uint8')); glow = sum(np.asarray(P8.filter(ImageFilter.GaussianBlur(r * W / 540))).astype(float) * g for r, g in ((5, .8), (16, .75)))
    base = np.asarray(im).astype(float); g = base @ np.array((.3, .59, .11)); base = np.clip(g[..., None] + (base - g[..., None]) * 1.32, 0, 255) / 255; base = 255 * np.clip((base * (1 - .30) + .30 * base * base * (3 - 2 * base)) * np.array((1.045, 1.01, .975)), 0, 1)
    hot = Image.fromarray((np.clip(base - 205, 0, 50) * 5).astype('uint8')).filter(ImageFilter.GaussianBlur(9 * W / 540)); base = base + np.asarray(hot).astype(float) * .10
    al = a[:, :, 3:] / 255; core = pre + 255 * al * np.clip(al - .55, 0, 1) * .5; img = base * (1 - al) + core; img = 255 - (255 - np.clip(img, 0, 255)) * (255 - np.clip(glow, 0, 235)) / 255
    if D > .02:                                                    # edge speed lines and a slight colour push while sprinting
        yy, xx = np.mgrid[0:H, 0:W]; rad = np.hypot((xx - W / 2) / (W / 2), (yy - H * .42) / (H * .58)); ang = np.arctan2(yy - H * .42, xx - W / 2); seg = np.floor(ang * 38); ran = np.modf(np.abs(np.sin(seg * 12.99 + math.floor(t * 20) * 7.7) * 43758.5))[0]; ln = (ran > .86) * np.clip((rad - .92) * 2.2, 0, 1) * D * .55; img = img * (1 - ln[..., None]) + 255 * ln[..., None]
        g = img.mean(2, keepdims=True); img = g + (img - g) * (1 + .16 * D)
    Image.fromarray(np.clip(img, 0, 255).astype('uint8')).save(os.path.join(out, f'{i:04d}.png'))
want = [int(x) for x in sys.argv[5:]] or [int(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(src, '*.png')))]
for i in want: frame(i)
print('effects on', len(want))
