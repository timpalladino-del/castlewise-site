"""Effects over the rendered Shadow fight: sprint streaks, slam dust and shock rings, the hit, the burst, comic words, glow.
    python3 Tools/boss_effects.py <frames.bin> <fps> <rendered folder> <out folder> [frames...]
"""
import sys, os, math, glob, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import boss_plan as plan
R = np.fromfile(sys.argv[1], np.float32).reshape(-1, plan.ROW); fps = float(sys.argv[2]); src, out = sys.argv[3], sys.argv[4]; os.makedirs(out, exist_ok=True); PUSH = np.round(R[:, 9] / 4); R[:, 9] -= PUSH * 4; plan.load(R); T = R[:, 0]; DASH = R[:, 3]; CAMS = plan.cameras(R, fps)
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
dust += [(T[i], R[i, 4] - PUSH[i] * .2, 0, 1.4) for i in range(len(R)) if PUSH[i]] + [(plan.LAND, 0, 0, 2.4)]
big = [(t, x, z if z else plan.dist(plan.STEP) + .7 - plan.dist(t), 1.) for t, xs, z in plan.SLAMS for x in xs] + [(plan.TRAM['land'], plan.TRAM['x'], plan.TRAM['z'], 1.), (plan.FLOOR, 0, plan.dist(plan.STEP) + plan.FACE_DOWN - plan.dist(plan.FLOOR), 2.8)]
for n, l in enumerate(plan.LEAPS):                                     # it throws up dust where it pushes off and where it comes down
    where = plan.START if n == 0 else plan.ROOTS[n - 1]; big += [(l[0], l[3], where - plan.dist(l[0]), 1.2)] * (n > 0) + [(l[1], l[3], plan.ROOTS[n] - plan.dist(l[1]) - 1.5, 2.6 if n == 1 else 1.9)]
# ---- directions for the player, drawn at double size and shrunk
F = {}
def font(px): px = int(px); F.setdefault(px, ImageFont.truetype(FONT, px)); return F[px]
RED, GOLD, GREEN, NAVY = (255, 46, 84), (255, 206, 40), (40, 230, 130), (20, 14, 44)
def text(d, x, y, txt, px, fill, edge=NAVY, w=.09, anchor='mm'): d.text((x, y), txt, font=font(px), fill=fill, stroke_width=max(2, int(px * w)), stroke_fill=edge, anchor=anchor)
def bolt(d, x, y, r, fill, edge): d.polygon([(x + a * r, y + b * r) for a, b in ((.15, -1), (-.62, .14), (-.08, .14), (-.22, 1), (.62, -.24), (.06, -.24), (.42, -1))], fill=fill, outline=edge, width=max(2, int(r * .12)))
def arrow(d, x, y, dx, dy, L, w, fill, edge):
    nx, ny = -dy, dx; pts = [(-L / 2, -w / 2), (L * .08, -w / 2), (L * .08, -w * 1.15), (L / 2, 0), (L * .08, w * 1.15), (L * .08, w / 2), (-L / 2, w / 2)]; d.polygon([(x + a * dx + b * nx, y + a * dy + b * ny) for a, b in pts], fill=fill, outline=edge, width=7)
def hud(im, i, t, W, H):
    k = 2 * W / 540; L = Image.new('RGBA', (int(540 * k), int(960 * k)), (0, 0, 0, 0)); d = ImageDraw.Draw(L); X = lambda v: v * k
    over = ease(plan.BURST + .0, plan.BURST + .2, t); a = ease(plan.BAR, plan.BAR + .3, t) * (1 - over)
    if a > .01:                                                        # the boss bar, and four charges for the kick
        dy = -110 * (1 - a); took = (.24, .26, .50); left = 1 - sum(ease(h, h + .10, t) * q for h, q in zip(plan.HITS, took)); ghost = 1 - sum(ease(h + .14, h + .34, t) * q for h, q in zip(plan.HITS, took)); jig = 6 * math.sin(i * 2.7) * max(max(0, 1 - abs(t - h - .1) / .16) for h in plan.HITS)
        x0, x1, y0, y1 = 34 + jig, 506 + jig, 50 + dy, 72 + dy; d.rounded_rectangle([X(x0 - 5), X(y0 - 5), X(x1 + 5), X(y1 + 5)], X(14), fill=(*NAVY, 235)); d.rounded_rectangle([X(x0), X(y0), X(x1), X(y1)], X(10), fill=(74, 48, 104, 255))
        for v, c in ((ghost, (255, 240, 200)), (left, (255, 44, 140))):
            if v > .03: d.rounded_rectangle([X(x0), X(y0), X(x0 + (x1 - x0) * v), X(y1)], X(10), fill=(*c, 255))
        if left > .05: d.rounded_rectangle([X(x0 + 6), X(y0 + 4), X(x0 + (x1 - x0) * left - 6), X(y0 + 9)], X(3), fill=(255, 150, 205, 255))
        text(d, X(40 + jig), X(y0 - 14), 'THE SHADOW', 30 * k, (255, 255, 255), anchor='lm'); got = sum(t >= q for q in plan.DODGES); full = got == 4 and t < plan.HIT; text(d, X(40), X(y1 + 26), 'KICK READY!' if full else 'KICK CHARGE', 27 * k, GOLD if full else (255, 255, 255), anchor='lm')
        for n, q in enumerate(plan.DODGES):
            on_ = t >= q and t < plan.HIT + .05; pop = 1 + .9 * (1 - ease(0, .3, t - q)) * (t >= q) + (.12 * math.sin(t * 16 + n) if full else 0) + (.25 * max(0, math.sin((t - 5.6) * 9 - n * .8)) if 5.6 < t < 7. else 0); bolt(d, X(238 + n * 48), X(y1 + 27), X(20 * pop), (*GOLD, 255) if on_ else (150, 122, 190, 255), (*NAVY, 255))
    for n, q in enumerate(plan.DODGES):
        u = (t - q) / .72
        if 0 <= u < 1: f = 1 - ease(.7, 1, u); s = 1 + .5 * (1 - ease(0, .16, u)); d.text((X(270), X(566 - 22 * u)), f'DODGED!  {n + 1}/4', font=font(54 * k * s), fill=(*GREEN, int(255 * f)), stroke_width=int(5 * k), stroke_fill=(*NAVY, int(255 * f)), anchor='mm')
    for n, q in enumerate(plan.HITS):
        u = (t - q - .03) / (.38, .42, .5)[n]
        if 0 <= u < 1: f = 1 - ease(.7, 1, u); s = 1 + .5 * (1 - ease(0, .16, u)); d.text((X(270), X((330 if n == 2 else 884) - 10 * u)), f'HIT!  {n + 1}/3', font=font(56 * k * s), fill=(*GOLD, int(255 * f)), stroke_width=int(5 * k), stroke_fill=(*NAVY, int(255 * f)), anchor='mm')
    for a0, b0, big_, small, sign, kind in plan.SAY:
        u = t - a0
        if not 0 <= t - a0 < b0 - a0: continue
        s = 1 + .35 * (1 - ease(0, .14, u)) + .025 * math.sin(u * 11); f = ease(0, .06, u) * (1 - ease(b0 - .12, b0, t)); c = RED if kind == 'red' else GOLD; ink = (255, 255, 255) if kind == 'red' else NAVY; y = 166 if t > plan.BAR else 120; P = Image.new('RGBA', L.size, (0, 0, 0, 0)); e = ImageDraw.Draw(P)
        px = 52 * k * s; w = font(px).getlength(big_); px *= min(1, X(440) / w); w = font(px).getlength(big_) / 2 + X(30); h = X(33 * s); e.rounded_rectangle([X(270) - w - X(5), X(y) - h - X(5), X(270) + w + X(5), X(y) + h + X(5)], X(24), fill=(*NAVY, 255)); e.rounded_rectangle([X(270) - w, X(y) - h, X(270) + w, X(y) + h], X(20), fill=(*c, 255)); e.text((X(270), X(y + 1)), big_, font=font(px), fill=ink, anchor='mm')
        if small: text(e, X(270), X(y + 54), small, 31 * k, (255, 255, 255), w=.13)
        if sign:                                                       # a fingertip shows the swipe, over and over
            V.use(i, W * 2, H * 2); at = V(float(R[i, 4]), float(R[i, 5]) + 1.0, 0) or (W, H * 1.4); cx, cy = at[0], at[1]; cy = min(cy, X(800)); cx += X(120) if t > plan.HIT - 1 and cx < X(300) else -X(120) if t > plan.HIT - 1 else 0; n = 2 if sign == 'right2' else 1; way = {'left': (-1, 0), 'right': (1, 0), 'right2': (1, 0), 'down': (0, 1), 'tap': (0, 0)}[sign]; q = (u / .52) % 1; g = ease(.05, .75, q)
            if sign == 'tap':
                cx, cy = X(456), X(880)                                     # the thumb's own corner, so that it never covers him
                for z in (0, .5): v = (u * 4 + z) % 1; rr = X(30 + 60 * v); e.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], outline=(255, 255, 255, int(255 * (1 - v))), width=int(6 * k))
                rr = X(26 - 6 * math.sin(u * 25)); e.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=(255, 255, 255, 235), outline=(*NAVY, 255), width=int(4 * k))
            else:
                dx, dy = way; far = X(150 if dy == 0 else 110); sx, sy = cx - dx * far * .25, (cy if dy == 0 else cy - X(50)); sx = min(max(sx, X(150) if dx < 0 else X(60)), X(480) if dx < 0 else X(390))
                for m in range(n): arrow(e, sx + dx * (far * .62 + m * X(92)), sy + dy * far * .62 - (X(74) if dy == 0 else 0), dx, dy, X(104), X(34), (*c, 255), (255, 255, 255, 255))
                fx, fy = sx + dx * far * g, sy + dy * far * g
                for m in range(14): v = m / 14; tx, ty = sx + (fx - sx) * v, sy + (fy - sy) * v; rr = X(6 + 14 * v); e.ellipse([tx - rr, ty - rr, tx + rr, ty + rr], fill=(255, 255, 255, int(150 * v * v)))
                rr = X(23); e.ellipse([fx - rr, fy - rr, fx + rr, fy + rr], fill=(255, 255, 255, 240), outline=(*NAVY, 255), width=int(4 * k))
        if f < 1: P.putalpha(P.getchannel('A').point(lambda v: int(v * f)))
        L = Image.alpha_composite(L, P); d = ImageDraw.Draw(L)
    im.alpha_composite(L.resize((W, H), Image.LANCZOS)); return im
def frame(i):
    im = Image.open(os.path.join(src, f'{i:04d}.png')).convert('RGB'); W, H = im.size; k = 2; V.use(i, W * k, H * k); t = float(T[i]); D = float(DASH[i]); dk = plan.dark(t)
    haze = Image.new('RGBA', (W * k, H * k), (0, 0, 0, 0)); hd = ImageDraw.Draw(haze); neon = Image.new('RGBA', (W * k, H * k), (0, 0, 0, 0)); nd = ImageDraw.Draw(neon)
    for n, (t0, x, y, s) in enumerate(dust):
        a = (t - t0) / .42
        if 0 <= a < 1:
            for j in range(int(6 + 4 * s)):
                q = V(x + (rnd(n, j) - .5) * (.3 + 1.5 * a * s), .05 + (.12 + .5 * rnd(n, j, 1)) * a * s * .8, -.15 - 2.4 * a)
                if q: r = (.05 + .16 * a) * s ** .5 * q[2]; hd.ellipse((q[0] - r, q[1] - r * .8, q[0] + r, q[1] + r * .8), fill=(255, 255, 255, int(120 * (1 - a) ** 1.4)))
    for n, (t0, x, z, B) in enumerate(big):                               # fists and tram: dust wall and a ring of light along the road
        a = (t - t0) / (.6 + .22 * B)
        if not 0 <= a < 1: continue
        z0 = z - (plan.dist(t) - plan.dist(t0))
        for j in range(int(26 + 20 * B)):
            an = rnd(n, j) * 6.283; rr = B * (.8 + 4.6 * a ** .6) * (.7 + .5 * rnd(n, j, 1)); q = V(x + math.cos(an) * rr, .25 + 1.9 * B * a * rnd(n, j, 2), z0 + math.sin(an) * rr * .7)
            if q: r = (.25 + .75 * a) * B ** .7 * q[2]; hd.ellipse((q[0] - r, q[1] - r * .7, q[0] + r, q[1] + r * .7), fill=(255, 255, 255, int(88 * (1 - a) ** 1.3)))
        e = (t - t0) / .34
        if e < 1:
            rr = B * (1 + 6 * e ** .6); ring = [(x + math.cos(b) * rr, .08, z0 + math.sin(b) * rr) for b in np.linspace(0, 6.2832, 49)]; taper(nd, ring, lambda q: .16 * (1 - e) + .02, M, 1 - e, 1 - e)
    if D > .02:
        air = on(t, 5) > .3
        for j in range(int((t - .5) * 95), int(t * 95) + 1):
            b = j / 95; a = (t - b) / .46
            if b <= 0 or not 0 <= a < 1 or rnd(j) > on(b, 3) * .72 or on(b, 5) > .3 or air: continue
            r1, r2, r3 = (rnd(j, q) for q in (1, 2, 3)); s = r1 * 2 - 1; s = math.copysign(.35 + .65 * abs(s), s); x0 = on(b, 4) + s * .38; L = .4 + .8 * r2; pt = lambda q: (x0 + s * 1.5 * q, .05 + .05 * r3, -.35 - 4.3 * q); fd = min(1, a * 6) * (1 - a) ** .5; taper(nd, [pt(max(0, a + q * L * .24)) for q in np.linspace(0, 1, 6)], lambda q: .055 * math.sin(math.pi * min(1, q * .85 + .1)), COL[j % 3], fd, fd)
        # ribbons follow where he has been: up the arm, through the flip, into the kick
        calm = (1 - ease(plan.HIT - .22, plan.HIT - .02, t) * (1 - ease(plan.FLOOR + .06, plan.FLOOR + .16, t))) * (1 - ease(plan.LAND - .12, plan.LAND + .03, t))                 # none while he drops back to the street
        for j, (ox, oy, c, wd) in enumerate(((-.42, .55, C, .06), (.44, .62, M, .06), (-.26, .16, Y, .045), (.28, 1.0, C, .04), (0, .35, M, .04))):
            pts = [(on(t - q * .34, 4) + ox * (1 + .6 * q), on(t - q * .34, 5) + oy + .05 * math.sin((t - q * .3) * 23 + j), -.45 - (3.6 if not air else 4.4) * q) for q in np.linspace(1, 0, 30)]; taper(nd, pts, lambda q, wd=wd: wd * math.sin(math.pi * min(1, .06 + q * .80)), c, 0., .95 * min(1, D * 1.4) * calm)
    def rays(e, x, y, z, n, r, seed):
        for j in range(n):
            a = j / n * 6.283 + rnd(j, seed); q0, q1 = V(x + math.cos(a) * r * .25 * (1 + 3 * e), y + math.sin(a) * r * .25 * (1 + 3 * e), z), V(x + math.cos(a) * r * (.4 + (1 + rnd(j, seed, 5)) * e ** .6), y + math.sin(a) * r * (.4 + (1 + rnd(j, seed, 5)) * e ** .6), z)
            if q0 and q1: nd.line((q0[0], q0[1], q1[0], q1[1]), fill=(*COL[j % 3], int(255 * (1 - e))), width=int(2 + 12 * (1 - e)))
    lx, hy = float(R[i, 4]), float(R[i, 5])
    # the fist, then the heel, leaves a crescent of light behind it
    for j, (t0, a0, b0) in zip(plan.LIMB, ((plan.HITS[0], .26, .16), (plan.HITS[1], .24, .22), (plan.HIT, .20, .17))):
        if t0 - a0 < t < t0 + b0:
            f = ease(t0 - a0, t0 - a0 + .08, t) * (1 - ease(t0 + b0 - .10, t0 + b0, t)); back = np.linspace(max(t0 - a0, t - .16), t, 26); path = [np.array([np.interp(q, T, R[:, 10 + j * 7 + c]) for c in (4, 5, 6)]) + (0, 0, plan.dist(q) - plan.dist(t)) for q in back]
            for w, c, o in ((.30, M, .10), (.22, C, -.07), (.11, (255, 255, 255), 0)): taper(nd, [p + (o, o, 0) for p in path], lambda q, w=w: w * q ** 1.4 * (1 - ease(.86, 1., q) * .85), c, 0., .9 * f)
    if plan.APEX - .22 < t < plan.HIT + .03:                             # lightning gathers round the foot he will bring down
        g = ease(plan.APEX - .22, plan.APEX + .05, t); at = np.array(plan.strike(R[i], 22))
        for j in range(9):
            a = rnd(j, i // 2) * 6.283; e = rnd(j, i // 2, 3) * 3.1 - 1.55; way = np.array((math.cos(a) * math.cos(e), math.sin(e), math.sin(a) * math.cos(e))); pts = [at + way * (.08 + .72 * g * q) + (0 if q in (0, 1) else .13) * np.array([rnd(j, i // 2, q, z) * 2 - 1 for z in (5, 6, 7)]) for q in np.linspace(0, 1, 6)]; taper(nd, pts, lambda q: .075 * (1 - q) + .012, (C, Y, (255, 255, 255))[j % 3], g, .2 * g)
        c = V(*at)
        if c: r = (.07 + .06 * g + .02 * math.sin(i * 2.1)) * c[2]; nd.ellipse((c[0] - r, c[1] - r, c[0] + r, c[1] + r), fill=(190, 250, 255, int(190 * g)))
    for t0, l, a in ((plan.BOLT, .5, (lx, 1.1, 0, 26, 1.3, 1)), (plan.HITS[0], .30, (*plan.BLOWS[0], 30, 1.7, 2)), (plan.HITS[1], .32, (*plan.BLOWS[1], 36, 2.2, 4)), (plan.HIT, .40, (*plan.BLOWS[2], 48, 3.2, 5)), (plan.FLOOR, .45, (0, .6, plan.dist(plan.STEP) + plan.FACE_DOWN - plan.dist(t), 44, 5., 6)), (plan.BURST, .7, (0, 3., plan.dist(plan.STEP) + plan.FACE_DOWN + 2 - plan.dist(t), 60, 8, 3))):
        if 0 <= (t - t0) / l < 1: rays((t - t0) / l, *a)
    for n, t0 in enumerate(plan.HITS):                                    # a jagged comic star while the blow lands
        e = (t - t0) / .085
        if 0 <= e < 1:
            c = V(plan.BLOWS[n][0], plan.BLOWS[n][1], plan.BLOWS[n][2])
            if c:
                for s, col in ((1., M), (.74, Y), (.46, (255, 255, 255))): rr = (.42, .50, .80)[n] * s * c[2] * (.75 + .5 * e ** .5) * (1 - .5 * e * e); nd.polygon([(c[0] + math.cos(q * math.pi / 11 + n) * rr * (1.25 + .5 * rnd(q, n) if q % 2 else .56), c[1] + math.sin(q * math.pi / 11 + n) * rr * (1.25 + .5 * rnd(q, n) if q % 2 else .56)) for q in range(22)], fill=(*col, 255 if e < .7 else int(255 * (1 - e) / .3)))
    fog = haze.getchannel('A').filter(ImageFilter.GaussianBlur(15)).resize((W, H), Image.LANCZOS); tint = tuple(int(a * (1 - dk) + b * dk) for a, b in zip((226, 219, 206), (214, 160, 196))); im.paste(tint, (0, 0, W, H), fog)
    neon = neon.resize((W, H), Image.LANCZOS); a = np.asarray(neon).astype(float); pre = a[:, :, :3] * a[:, :, 3:] / 255; P8 = Image.fromarray(pre.astype('uint8')); glow = sum(np.asarray(P8.filter(ImageFilter.GaussianBlur(r * W / 540))).astype(float) * g for r, g in ((5, .8), (16, .75)))
    b = np.asarray(im).astype(float); g = (b @ np.array((.3, .59, .11)))[..., None]; b = np.clip(g + (b - g) * (1.32 - .06 * dk), 0, 255) / 255; b = 255 * np.clip((b * .70 + .30 * b * b * (3 - 2 * b)) * np.array((1.045, 1.01, .975)) * (1 + .10 * dk), 0, 1)
    lum = b.max(2); sat = lum - b.min(2); hot = b * (np.clip((lum - 175) / 60, 0, 1) * np.clip(sat / 70, .12, 1))[..., None]; H8 = Image.fromarray(np.clip(hot, 0, 255).astype('uint8')); b = 255 - (255 - b) * (255 - np.clip(sum(np.asarray(H8.filter(ImageFilter.GaussianBlur(r * W / 540))).astype(float) * q for r, q in ((6, .38), (24, .42))), 0, 220)) / 255
    al = a[:, :, 3:] / 255; img = b * (1 - al) + pre + 255 * al * np.clip(al - .55, 0, 1) * .5; img = 255 - (255 - np.clip(img, 0, 255)) * (255 - np.clip(glow, 0, 235)) / 255
    yy, xx = np.mgrid[0:H, 0:W]; rad = np.hypot((xx - W / 2) / (W / 2), (yy - H * .45) / (H * .55)); img *= (1 - .30 * dk * np.clip(rad - .75, 0, 1))[..., None]
    lines = max(D * .5, max(.85 * max(0, 1 - abs(t - h) / .2) for h in plan.HITS))
    if lines > .02: seg = np.floor(np.arctan2(yy - H * .45, xx - W / 2) * 38); ran = np.modf(np.abs(np.sin(seg * 12.99 + math.floor(i / 2) * 7.7) * 43758.5))[0]; ln = ((ran > .86) * np.clip((rad - .92) * 2.2, 0, 1) * lines)[..., None]; img = img * (1 - ln) + 255 * ln
    fl = max(max((math.exp(-(t - h) * 60) * a if t >= h else 0) for h, a in zip(plan.HITS, (.35, .40, .62))), math.exp(-(t - plan.BURST) * 6) * .95 if t >= plan.BURST else 0); img = img * (1 - fl) + np.array((255, 246, 252)) * fl
    im = Image.fromarray(np.clip(img, 0, 255).astype('uint8')).convert('RGBA')
    def say(t0, l, txt, px, col, x, y, tilt):
        u = (t - t0) / l
        if not 0 <= u < 1: return
        s = 1 + .9 * (1 - ease(0, .12, u)) + .10 * u; w = word(W, txt, px * W / 540 * s, col, tilt); fit = min(1, .95 * W / w.width); w = w.resize((int(w.width * fit), int(w.height * fit)), Image.LANCZOS) if fit < 1 else w; fade = 1 - ease(.78, 1, u); w.putalpha(w.getchannel('A').point(lambda v: int(v * fade))); im.alpha_composite(w, (max(0, min(W - w.width, int(x * W - w.width / 2))), max(0, int(y * H - w.height / 2))))
    im = hud(im, i, t, W, H)
    say(plan.TITLE, 1.35, 'THE SHADOW', 112, (255, 255, 255, 255), .5, .13, 3); [say(h, l, w, p, (255, 226, 40, 255), x, y, a) for (h, w), l, p, x, y, a in zip(plan.HITWORDS, (.26, .30, .40), (118, 122, 132), (.5, .5, .5), (.80, .80, .22), (6, -5, 4))]; say(plan.BURST + .10, 1.75, 'YOU WIN!', 128, (255, 226, 40, 255), .5, .20, 3)
    im.convert('RGB').save(os.path.join(out, f'{i:04d}.png'))
want = [int(x) for x in sys.argv[5:]] or [int(os.path.basename(f)[:-4]) for f in sorted(glob.glob(os.path.join(src, '*.png')))]
for i in want: frame(i)
print('effects on', len(want))
