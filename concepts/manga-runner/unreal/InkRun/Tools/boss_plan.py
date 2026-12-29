"""The staged Shadow fight, second by second: where the monster is and what it does, the camera, the light. No Blender in here.
Places are relative to the hero (x right, y up, z ahead) unless called world; times are game seconds. The hero's own moves are in
Tests/BossDump.cpp. The monster never glides: its feet stand still on the road and it only travels by leaping or stepping.
"""
import math, numpy as np
from shadow_rig import BASE, FLAT, FOOT
ROW = 10 + 24 * 7
TITLE, STEP, LEAP, HIT, BURST, LAND, BOLT = 3.95, 20.55, 21.30, 21.95, 22.80, 23.30, 18.98
SLAMS = [(8.40, (0.,), 9.0), (11.50, (-2., 0.), 9.0), (20.05, (2.1,), None)]      # time, lanes, distance ahead (the last one: see RAMP)
SWEEP = 14.73; TRAM = dict(grab=16.72, throw=17.38, land=17.95, z=9.0, x=2.5)
# leaps: take-off, landing, then "it stands z metres ahead of him at time t", x, how high
LEAPS = [(1.35, 2.30, (2.30, 112.), 0., 16.), (2.62, 3.80, (3.80, 44.), 0., 24.), (5.60, 6.62, (8.40, 22.5), .3, 5.5), (8.86, 9.92, (11.50, 22.5), .2, 5.), (11.96, 13.02, (SWEEP, 18.), -.6, 5.), (15.16, 16.30, (16.30, 47.), .2, 5.5), (17.72, 18.70, (STEP, 14.6), -1.2, 5.)]
START = 205.
_T = np.array((0., 100.)); _D = np.array((0., 1400.))
def load(R):
    """Gives the plan the hero's own journey, so that it can keep things still on the road."""
    global _T, _D, ROOTS; _T, _D = R[:, 0].astype(float), R[:, 1].astype(float); ROOTS = [dist(tr) + z for _, _, (tr, z), _, _ in LEAPS]
def dist(t): return float(np.interp(t, _T, _D)) if t <= _T[-1] else float(_D[-1] + (t - _T[-1]) * 14)
ROOTS = [dist(tr) + z for _, _, (tr, z), _, _ in LEAPS]
def ease(a, b, x): t = min(1., max(0., (x - a) / (b - a))); return t * t * (3 - 2 * t)
CURVE = {'s': lambda t: t * t * (3 - 2 * t), 'in': lambda t: t ** 3, 'out': lambda t: 1 - (1 - t) ** 3, 'lin': lambda t: t}
class Track:
    """Keys of (time, value, how to get there)."""
    def __init__(s, *k): s.k = sorted([(q[0], np.asarray(q[1], float), q[2] if len(q) > 2 else 's') for q in k], key=lambda q: q[0])
    def __call__(s, t):
        k = s.k
        if t <= k[0][0]: return k[0][1]
        for (a, va, _), (b, vb, c) in zip(k, k[1:]):
            if t < b: return va + (vb - va) * CURVE[c]((t - a) / (b - a))
        return k[-1][1]

# ---- body language: lists of keys, filled in by the kinds of move
K = {n: [] for n in ('lean', 'twist', 'neck', 'look', 'jaw', 'sink', 'sway', 'L', 'R', 'Lf', 'Lp', 'Rf', 'Rp', 'roll')}
def key(t, how='s', **v):
    for n, x in v.items(): K[n].append((t, x, how))
def both(t, x, y, z, how='s'): key(t, how, L=(x, y, z), R=(-x, y, z))
ID = (5.4, 7.2, -4.6); F0 = dict(L=(BASE['Lf'], BASE['Lp']), R=(BASE['Rf'], BASE['Rp'])); mir = lambda s, p: (p[0] if s == 'L' else -p[0], p[1], p[2])
def palms(t, f=None, p=None, sides='LR'):
    for s in sides: a, b = (mir(s, f), mir(s, p)) if f else F0[s]; key(t, **{s + 'f': a, s + 'p': b})
def idle(t): both(t, *ID); palms(t); key(t, lean=10, twist=0, neck=10, look=0, jaw=3, sink=.5, sway=0, roll=0)
def leap(n):
    a, b = LEAPS[n][:2]; away = n >= 2
    key(a - .16, sink=3.1, lean=20 if away else 30, neck=18); both(a - .16, 5.6, 3.6, .6); palms(a - .16)                          # coil
    key(a + .10, 'out', sink=-.5, lean=-4 if away else 24, neck=8 if away else 24, jaw=8); both(a + .16, 6.8, 11.5, -3.4, 'out'); palms(a + .2, (.25, .6, -.75), (-.3, -.3, -.9))
    m = (a + b) / 2; key(m, sink=.4, lean=8 if away else 14, neck=14); both(b - .16, 6.8, 12.5, -4.5); palms(b - .14, (.1, .2, -1), (0, -1, -.2)); key(b - .05, sink=-.3, lean=10, neck=20)
    key(b + .10, 'out', sink=3.5, lean=38, neck=30, jaw=2); both(b + .08, 4.6, 1.1, -7.4, 'in'); palms(b + .06, FLAT['f'], FLAT['p']); both(b + .26, 4.8, 1.1, -7.2); palms(b + .26, FLAT['f'], FLAT['p'])   # lands on feet and fists
    key(b + .28, sink=3.0, lean=34, neck=30); idle(b + .66)
def slam(t, sides, xs, reach=-13.5):
    one = len(sides) == 1; s0 = sides[0]; g = 1 if s0 == 'L' else -1
    idle(t - 1.0) if t - 1.0 > 0 else None
    for s, x in zip(sides, xs):
        q = mir(s, (4.6, 15.6, -3.4)); key(t - .46, **{s: q}); key(t - .24, **{s: (q[0], 16.2, -2.6)}); key(t, 'in', **{s: (x, 1., reach)}); key(t + .26, **{s: (x, 1., reach)}); key(t + .5, **{s: mir(s, ID)})
        palms(t - .36, (0, .8, -.6), (0, -.6, -.8), s); palms(t, FLAT['f'], FLAT['p'], s); palms(t + .26, FLAT['f'], FLAT['p'], s); palms(t + .5, None, None, s)
    key(t - .40, lean=-6, neck=14, jaw=13, sink=-.2, twist=-16 * g if one else 0, sway=-.7 * g if one else 0); key(t - .22, lean=-9, neck=14, jaw=15); key(t, 'in', lean=34, neck=30, sink=2.0, twist=14 * g if one else 0, sway=.5 * g if one else 0, jaw=5); key(t + .26, lean=32, neck=26, sink=1.9, twist=10 * g if one else 0)
idle(0)
for n in range(len(LEAPS)): leap(n)
# the roar after it lands
key(3.98, lean=20, neck=10, sink=1.6); both(4.0, 5.6, 5., -4.); key(4.30, 'out', lean=-12, neck=24, jaw=21, sink=-.2); both(4.30, 8.4, 10.8, -3.6, 'out'); palms(4.30, (.35, .25, -.9), (-.6, .2, -.7)); key(5.0, lean=-9, neck=21, jaw=19, sink=0); both(5.0, 8.1, 10.2, -3.6); palms(5.0, (.35, .25, -.9), (-.6, .2, -.7)); key(5.25, jaw=5)
slam(SLAMS[0][0], 'R', (0.,)); slam(SLAMS[1][0], 'LR', (0., -2.4)); slam(SLAMS[2][0], 'L', (3.3,), -14.)
# the arm sweep: drawn right back first, so it can be seen coming
s0 = SWEEP; key(s0 - .95, lean=14, twist=0, sink=1.); key(s0 - .42, lean=30, twist=30, neck=26, jaw=12, sink=2.4, sway=-.8); key(s0 - .50, R=(-9.5, 6.5, -4.)); key(s0 - .30, R=(-9.2, 5., -8.)); key(s0 + .34, 'lin', R=(8., 4.5, -9.), twist=-26, lean=36, sway=.8); key(s0 + .40, sink=2.2, neck=24, jaw=4)
palms(s0 - .45, (.6, -.1, -.7), (.7, 0, .6), 'R'); key(s0 - .3, Rf=(1, -.1, -.05), Rp=(.05, 0, -1)); key(s0 + .34, Rf=(1, 0, .25), Rp=(-.25, 0, -1))
# picks the tram up off its rails, over its head, and throws it
g, th = TRAM['grab'], TRAM['throw']; key(g - .06, L=(4.4, 1.9, -8.), R=(.4, 1.9, -8.), lean=42, sink=3., neck=30, sway=.9); key(g + .02, L=(4.4, 1.9, -8.), R=(.4, 1.9, -8.)); key(th - .18, L=(3.6, 18.2, .6), R=(-3.6, 18.2, .6), lean=-14, neck=12, jaw=14, sink=0., sway=0); key(th + .02, 'in', L=(3.4, 13.5, -9), R=(-3.4, 13.5, -9), lean=28, neck=24); palms(g, (0, -.4, -.9), (-1, 0, 0)); palms(th - .2, (-.2, 1, .1), (-1, 0, 0)); palms(th + .02, (0, .5, -.8), (-1, 0, 0))
# holds the arm down while he runs up it, comes up after him, and is kicked in the face
key(SLAMS[2][0] + .02, lean=42, sink=2.9, neck=30, twist=12); key(STEP + .3, lean=42, sink=2.9, neck=26, twist=12, jaw=8, look=-14); key(LEAP + .05, lean=34, sink=2.0, neck=16, look=-16, jaw=10, twist=8); key(HIT - .02, lean=10, sink=0., neck=4, look=0, jaw=16, twist=0); key(HIT + .05, lean=7, neck=10, sink=0.); key(HIT + .34, 'out', lean=-24, neck=44, jaw=24, sink=1.2); key(BURST, lean=-14, neck=40, jaw=22, sink=.6)
K['L'] = [k for k in K['L'] if k[0] < STEP - .3]; K['Lf'] = [k for k in K['Lf'] if k[0] < STEP - .3]; K['Lp'] = [k for k in K['Lp'] if k[0] < STEP - .3]; K['R'] = [k for k in K['R'] if k[0] < STEP - .25]
key(LEAP + .1, L=(3.3, 1., -13.5), Lf=FLAT['f'], Lp=FLAT['p'], R=(-6., 5.5, -4.)); key(HIT, L=(8.5, 5., 0), R=(-7., 6., -4.)); key(HIT + .34, 'out', L=(10., 9., 3.5), R=(-9., 13., -2.), Lf=(.5, .6, -.5), Lp=(-.5, 0, -.8), Rf=(-.5, .6, -.5), Rp=(.5, 0, -.8)); key(BURST, L=(9.5, 10.5, 2.), R=(-8.6, 12., 0))
T = {n: Track(*k) for n, k in K.items()}
SWING = Track((SWEEP - .45, (-7.4, 3.2, 3.4)), (SWEEP + .03, (2.2, 2.75, .9), 'lin'), (SWEEP + .35, (7.4, 3.6, 3.), 'lin'))

def root(t):
    """World place of the point between its feet, and the leap it is in: (x, y, z), leap number or None, how far through."""
    z, x = START, 0.
    for n, (a, b, _, x1, h) in enumerate(LEAPS):
        if t < a: break
        if t < b: u = (t - a) / (b - a); return np.array((x + (x1 - x) * u, 4 * h * u * (1 - u), z + (ROOTS[n] - z) * u)), n, u
        z, x = ROOTS[n], x1
    return np.array((x, 0., z)), None, 0.
def hop(a, b, t, h): u = min(1., max(0., (t - a) / (b - a))); return ease(0, 1, u), h * math.sin(math.pi * u)
def monster(t):
    q = dict(BASE); q.update({k: f(t) for k, f in T.items()}); q['t'] = t; r, n, u = root(t); r[2] -= dist(t); feet = {}
    for s, g in (('L', 1), ('R', -1)):
        f = FOOT(s) + np.array((.35 * g, 0, -.9 * g)); toe = 0.
        if n is not None: way = 1 if n >= 2 else -1; f = f + np.array((0, 1.7 * math.sin(math.pi * u), -way * 2.6 * math.sin(math.pi * min(1, u * 1.35)) * (1 - u))); toe = -34 * math.sin(math.pi * min(1, u * 1.5)) * (1 - u) + 12 * math.sin(math.pi * u) * u
        feet[s] = f; q['toe' + s] = toe
    # staggers back on its feet, one and then the other
    kr, hr = hop(HIT + .10, HIT + .38, t, 1.5); kl, hl = hop(HIT + .36, HIT + .66, t, 1.6); back = 6. * ease(HIT + .06, HIT + .66, t); r[2] += back; feet['R'] = feet['R'] + (0, hr, 6. * kr - back); feet['L'] = feet['L'] + (0, hl, 6. * kl - back)
    q['x'], q['y'], q['z'] = r; q['footL'], q['footR'] = feet['L'], feet['R']
    def hold(s, w, at): q[s] = q[s] * (1 - w) + (np.asarray(at, float) - r) * w
    for ts, lanes, z in SLAMS[:2]:                                     # a fist stays where it struck
        w = ease(ts - .1, ts, t) * (1 - ease(ts + .26, ts + .5, t)); back = dist(t) - dist(ts)
        if w > 0:
            for s, x in zip('R' if len(lanes) == 1 else 'LR', (0.,) if len(lanes) == 1 else (0., -2.4)): hold(s, w, (x, 1., z - back))
    w = ease(SWEEP - .75, SWEEP - .45, t) * (1 - ease(SWEEP + .35, SWEEP + .62, t))
    if w > 0: hold('R', w, SWING(t))
    ts = SLAMS[2][0]; w = ease(ts - .1, ts, t) * (1 - ease(LEAP + .1, HIT, t))
    if w > 0: hold('L', w, (2.2, .95, dist(STEP) + .7 - dist(t)))
    return q
def there(t): return t > LEAPS[0][0]
def dark(t): return ease(.7, 3.0, t) * (1 - ease(BURST + .05, BURST + 1.1, t))
def hurt(t): return ease(HIT, HIT + .12, t) * .55 + ease(HIT + .12, BURST, t) * .45
SHAKES = [(LEAPS[0][1], .10), (LEAPS[1][1], .32), (4.32, .16)] + [(l[1], .20) for l in LEAPS[2:]] + [(s[0], .30) for s in SLAMS] + [(TRAM['land'], .28), (HIT, .24), (BURST, .22)]
def shake(t): return sum(a * math.exp(-5.5 * (t - s)) for s, a in SHAKES if t >= s)
def tram(t):
    """Place, then yaw, pitch, roll in degrees, of the tram it throws. It stands on its rails until it is picked up."""
    g, th, ld = TRAM['grab'], TRAM['throw'], TRAM['land']; park = lambda t: np.array((2.45, 0., ROOTS[5] - 8.6 - dist(t)))
    if t < 9 or t > 19.2: return None
    if t < g: return park(t), (0, 0, 0)
    held = lambda t: (lambda q: np.array((q['x'] + (q['L'][0] + q['R'][0]) / 2, q['y'] + (q['L'][1] + q['R'][1]) / 2 + .5, q['z'] + (q['L'][2] + q['R'][2]) / 2)))(monster(t))
    if t < th: k = ease(g, g + .22, t); return park(t) * (1 - k) + held(t) * k, (90 * ease(g, th - .15, t), 0, 0)
    if t < ld: u = (t - th) / (ld - th); p = held(th) * (1 - u) + np.array((TRAM['x'], .2, TRAM['z'])) * u; p[1] += 7 * u * (1 - u); return p, (90 - 75 * u, -360 * u, 0)
    u = t - ld; return np.array((TRAM['x'] + .25 * u, .15 + .5 * abs(math.sin(min(u * 7, math.pi))), TRAM['z'] - 23 * u)), (15 + 22 * u, 0, 0)

o = 8.25                                                               # the finish has its own camera moves
CAM = dict(p=Track((11.5 + o, (0, 2.35, -5.6)), (12.35 + o, (.2, 2.5, -5.8)), (LEAP, (-1.2, 1.8, -5.8)), (HIT - .08, (-5.3, .5, -3.6)), (HIT + .25, (-5.0, .6, -5.2)), (BURST + .1, (-.8, 2.0, -6.6)), (LAND + .25, (0, 2.6, -5.6)), (LAND + 1.3, (0, 2.95, -4.7))),
           a=Track((11.5 + o, (0, 4.3, 8)), (12.35 + o, (.3, 3.9, 7)), (LEAP, (.2, 3.2, 5)), (HIT - .08, (.5, 1.5, 1.9)), (HIT + .25, (.3, 2.6, 4.2)), (BURST + .1, (0, .6, 6)), (LAND + .25, (0, 1.9, 6)), (LAND + 1.3, (0, 1.55, 4.2))),
           f=Track((0, 60), (1.2, 60), (3.8, 67), (BOLT, 68), (BOLT + .5, 74), (LEAP, 72), (HIT - .1, 62), (HIT + .25, 74), (BURST + .1, 70), (LAND + .35, 66), (LAND + 1.3, 60)))
def cameras(R, fps):
    x = h = roll = 0.; tilt = -9.; out = []
    for i, r in enumerate(R):
        t, lane, high = float(r[0]), float(r[4]), float(r[5]); m, _, _ = root(t); z = m[2] - dist(t); up = math.degrees(math.atan2(15.6 + m[1] * .55 - 2.5, max(6., z + 5.4))); k0 = ease(1.1, 2.6, t); aim = -9 * (1 - k0) + k0 * min(11.5, max(-7., up - 11.5))
        for _ in range(4): k = 1 / fps / 4; x += (lane * .72 - x) * (1 - math.exp(-7 * k)); h += (high - h) * (1 - math.exp(-14 * k)); roll += ((lane * .78 - x) * 1.4 - roll) * (1 - math.exp(-8 * k)); tilt += (aim - tilt) * (1 - math.exp(-4.5 * k))
        p0 = np.array((0, 2.95 - .6 * k0, -4.7 - .9 * k0)); a0 = p0 + (0, 13.6 * math.tan(math.radians(tilt)), 13.6); w = ease(19.9, 20.5, t); p, a = p0 * (1 - w) + CAM['p'](t) * w, a0 * (1 - w) + CAM['a'](t) * w
        fly = sum(ease(a - .1, a + .25, t) * (1 - ease(b - .25, b + .25, t)) for a, b, *_ in LEAPS[2:]); p = p - (0, .25 * fly, 1.3 * fly)            # drops back a little when it jumps away, to keep it all in view
        s = shake(t); p = p + (x + s * math.sin(i * 2.9), h + s * math.sin(i * 3.7 + 1), 0); a = a + (x + s * .5 * math.sin(i * 2.3 + 2), h, 0); out.append((p, a, float(CAM['f'](t)) + 7 * fly, roll + s * 5 * math.sin(i * 2.1)))
    return out

# ---- what the player is told: from, until, words, small words, gesture, colour
SAY = [(.95, 2.25, 'WARNING!', 'SOMETHING BIG IS COMING', None, 'red'), (5.45, 7.10, 'DODGE 4 ATTACKS', 'TO CHARGE YOUR KICK', None, 'gold'),
       (7.22, 8.22, 'SWIPE LEFT', 'RED LANE = DANGER', 'left', 'red'), (10.30, 11.32, 'SWIPE RIGHT TWICE', 'GET TO THE GREEN LANE', 'right2', 'red'), (13.55, 14.72, 'SWIPE DOWN', 'SLIDE UNDER ITS ARM', 'down', 'red'), (16.78, 17.75, 'SWIPE LEFT', 'TRAM INCOMING', 'left', 'red'),
       (18.10, 18.96, 'GRAB THE BOLT', 'YOUR KICK IS CHARGED', None, 'gold'), (19.10, 20.12, 'SWIPE RIGHT', 'RUN UP ITS ARM', 'right', 'gold'), (21.48, 21.93, 'TAP TO KICK!', None, 'tap', 'gold')]
DODGES = [8.45, 11.55, 15.0, 18.02]; BAR = 5.35
LANES = [(7.15, 8.40, (0.,), (-2.,)), (10.22, 11.50, (-2., 0.), (2.,)), (13.55, 14.78, (-2., 0., 2.), ()), (16.80, 17.95, (2.,), (0.,)), (19.10, 20.05, (), (2.,))]     # from, until, danger lanes, safe lanes
