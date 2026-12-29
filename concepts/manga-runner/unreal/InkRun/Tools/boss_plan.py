"""The staged Shadow fight, second by second: where the monster is and what it does, the camera, the light. No Blender in here.
Places are relative to the hero (x right, y up, z ahead) unless called world; times are game seconds. The hero's own moves are in
Tests/BossDump.cpp. The monster never glides: its feet stand still on the road and it only travels by leaping or stepping.
"""
import math, numpy as np
from shadow_rig import BASE, FLAT, FOOT
ROW = 10 + 24 * 7
SIZE = .78                                                             # of the 19 m it was modelled at: taller than the houses, narrower than its arena
ARENA = (60., 14.55, 1.3)                                              # the street opens up here: from this distance on, walls this far out, houses this much bigger
TITLE, STEP, LEAP, BOLT = 3.95, 20.55, 21.35, 18.98
HITS = (21.80, 22.28, 23.45); APEX, FLOOR, LAND, BURST = 23.02, 23.62, 24.42, 24.74      # uppercut, spinning kick, smash; its head meets the road
HIT = HITS[2]
SLAMS = [(8.40, (0.,), 9.0), (11.50, (-2., 0.), 9.0), (20.05, (2.1,), None)]      # time, lanes, distance ahead (the last one: see RAMP)
SWEEP = 14.73; TRAM = dict(grab=16.72, throw=17.38, land=17.95, z=9.0, x=2.5)
# leaps: take-off, landing, then "it stands z metres ahead of him at time t", x, how high
LEAPS = [(1.35, 2.30, (2.30, 112.), 0., 16.), (2.62, 3.80, (3.80, 44.), 0., 24.), (5.60, 6.62, (8.40, 19.5), .3, 5.), (8.86, 9.92, (11.50, 19.5), .2, 4.6), (11.96, 13.02, (SWEEP, 14.4), -.5, 4.6), (15.16, 16.30, (16.30, 47.), .2, 5.), (17.72, 18.70, (STEP, 11.5), -.9, 4.6)]
START = 205.; FACE_DOWN = 6.                                          # how far past the arm its head meets the road
LIMB = (15, 22, 22); BLOWS = [(0., 1.9, 0.)] * 3                       # right hand, right foot, right foot; where each blow lands, seen from the hero
def strike(row, j): return tuple(float(v) for v in row[10 + j * 7 + 4:10 + j * 7 + 7])
_T = np.array((0., 100.)); _D = np.array((0., 1400.))
def load(R):
    """Gives the plan the hero's own journey, so that it can keep things still on the road."""
    global _T, _D, ROOTS, BLOWS; BLOWS = [strike(R[int(np.argmin(abs(R[:, 0] - t)))], j) for t, j in zip(HITS, LIMB)]; _T, _D = R[:, 0].astype(float), R[:, 1].astype(float); ROOTS = [dist(tr) + z for _, _, (tr, z), _, _ in LEAPS]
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
    key(a - .16, sink=3.1, lean=20 if away else 30, neck=18); both(a - .16, 5.6, 5.4, .6); palms(a - .16, (.1, -.35, -.9), (-1, 0, 0))                          # coil
    key(a + .10, 'out', sink=-.5, lean=-4 if away else 24, neck=8 if away else 24, jaw=8); both(a + .16, 6.8, 11.5, -3.4, 'out'); palms(a + .2, (.25, .6, -.75), (-.3, -.3, -.9))
    m = (a + b) / 2; key(m, sink=.4, lean=8 if away else 14, neck=14); both(b - .16, 6.8, 12.5, -4.5); palms(b - .14, (.1, .2, -1), (0, -1, -.2)); key(b - .05, sink=-.3, lean=10, neck=20)
    key(b + .10, 'out', sink=3.5, lean=38, neck=30, jaw=2); both(b + .08, 4.6, 1.5, -7.4, 'in'); palms(b + .06, FLAT['f'], FLAT['p']); both(b + .26, 4.8, 1.5, -7.2); palms(b + .26, FLAT['f'], FLAT['p'])   # lands on feet and fists
    key(b + .28, sink=3.0, lean=34, neck=30); idle(b + .66)
def slam(t, sides, xs, reach=-13.5):
    one = len(sides) == 1; s0 = sides[0]; g = 1 if s0 == 'L' else -1
    idle(t - 1.0) if t - 1.0 > 0 else None
    for s, x in zip(sides, xs):
        q = mir(s, (4.6, 15.6, -3.4)); key(t - .46, **{s: q}); key(t - .24, **{s: (q[0], 16.2, -2.6)}); key(t, 'in', **{s: (x, 1.45, reach)}); key(t + .15, **{s: (x, 1.45, reach)}); key(t + .5, **{s: mir(s, ID)})
        palms(t - .36, (0, .8, -.6), (0, -.6, -.8), s); palms(t, FLAT['f'], FLAT['p'], s); palms(t + .24, FLAT['f'], FLAT['p'], s); palms(t + .5, None, None, s)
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
g, th = TRAM['grab'], TRAM['throw']; key(g - .06, L=(4.4, 2.3, -8.), R=(.4, 2.3, -8.), lean=42, sink=3., neck=30, sway=.9); key(g + .02, L=(4.4, 2.3, -8.), R=(.4, 2.3, -8.)); key(th - .18, L=(3.6, 18.2, .6), R=(-3.6, 18.2, .6), lean=-14, neck=12, jaw=14, sink=0., sway=0); key(th + .02, 'in', L=(3.4, 13.5, -9), R=(-3.4, 13.5, -9), lean=28, neck=24); palms(g, (0, -.4, -.9), (-1, 0, 0)); palms(th - .2, (-.2, 1, .1), (-1, 0, 0)); palms(th + .02, (0, .5, -.8), (-1, 0, 0))
# holds the arm down while he runs up it; an uppercut snaps its head back, a spinning kick throws it sideways, and the smash drives it into the road
U, V_, W_ = HITS; key(SLAMS[2][0] + .02, lean=42, sink=2.9, neck=30, twist=12)
for n in ('L', 'Lf', 'Lp', 'R'): K[n] = [k for k in K[n] if k[0] < STEP - .3]
key(STEP + .3, lean=42, sink=2.9, neck=26, twist=12, jaw=8, look=-14); key(LEAP + .05, lean=30, sink=2.0, neck=16, look=-14, jaw=10, twist=6); key(U - .03, lean=14, sink=.6, neck=4, look=0, jaw=17, twist=0)
key(U + .02, lean=13, neck=8, jaw=6, sink=.5); key(U + .17, 'out', lean=-16, neck=46, jaw=3, sink=-.5); key(V_ - .05, lean=2, neck=16, jaw=14, sink=.4, look=0, twist=0, roll=0)
key(V_ + .02, look=-10, twist=-4, lean=3, neck=14); key(V_ + .17, 'out', look=-62, twist=-30, roll=-10, lean=8, neck=4, jaw=22, sink=1.4); key(V_ + .36, look=-54, twist=-26, roll=-8, lean=10, sink=1.6, jaw=18)
key(APEX - .02, look=0, twist=0, roll=0, lean=-6, neck=38, jaw=24, sink=.2); key(W_ - .02, lean=2, neck=34, jaw=20, sink=.3); key(FLOOR, 'in', lean=64, neck=40, jaw=2, sink=5.0); key(FLOOR + .13, 'out', lean=57, neck=46, jaw=12, sink=5.0); key(FLOOR + .30, 'in', lean=63, neck=41, jaw=5, sink=4.9); key(BURST, lean=62, neck=42, jaw=9, sink=4.8)
key(LEAP + .05, L=(3.3, 1.4, -13.5), Lf=FLAT['f'], Lp=FLAT['p'], R=(-6., 5.5, -4.)); key(U - .02, L=(8.5, 5., -2), R=(-8., 7., -5.)); key(U + .20, 'out', L=(9.5, 10., 2.5), R=(-9.5, 11.5, 1.)); palms(U + .2, (.35, .4, -.8), (-.6, .2, -.7))
key(V_ - .02, L=(8., 8., -3), R=(-8., 8., -4.)); key(V_ + .2, 'out', L=(8.5, 6., 5.), R=(-7.5, 9., -6.)); key(APEX, L=(8.5, 7.5, -4.5), R=(-4.5, 17.5, -8.)); key(W_ - .05, L=(8.5, 8.5, -5.), R=(-6.5, 16., -8.)); palms(APEX, (.2, .75, -.6), (-.4, -.3, -.85)); palms(W_, (.2, .75, -.6), (-.4, -.3, -.85))
key(FLOOR + .02, 'in', L=(8.2, 1.5, -9.), R=(-8.2, 1.5, -9.)); palms(FLOOR, FLAT['f'], FLAT['p']); key(BURST, L=(8.4, 1.5, -9.), R=(-8.4, 1.5, -9.))
T = {n: Track(*k) for n, k in K.items()}
SWING = Track((SWEEP - .45, (-6.6, 2.9, 3.0)), (SWEEP + .03, (2.2, 2.65, .8), 'lin'), (SWEEP + .35, (6.6, 3.0, 2.8), 'lin'))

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
    q = dict(BASE); q.update({k: f(t) * (SIZE if k in ('L', 'R', 'sink', 'sway') else 1) for k, f in T.items()}); q['t'] = t; q['puff'] = SIZE; r, n, u = root(t); r[2] -= dist(t); feet = {}
    for s, g in (('L', 1), ('R', -1)):
        f = (FOOT(s) + np.array((.35 * g, 0, -.9 * g))) * SIZE; toe = 0.
        if n is not None: way = 1 if n >= 2 else -1; f = f + np.array((0, 1.7 * math.sin(math.pi * u), -way * 2.6 * math.sin(math.pi * min(1, u * 1.35)) * (1 - u))); toe = -34 * math.sin(math.pi * min(1, u * 1.5)) * (1 - u) + 12 * math.sin(math.pi * u) * u
        feet[s] = f; q['toe' + s] = toe
    # staggers back on its feet, one and then the other
    h = HITS[1]; kr, hr = hop(h + .06, h + .30, t, 1.1); kl, hl = hop(h + .28, h + .54, t, 1.2); back = 2.4 * ease(h + .04, h + .54, t); r[2] += back; feet['R'] = feet['R'] + (0, hr, 2.4 * kr - back); feet['L'] = feet['L'] + (0, hl, 2.4 * kl - back)
    q['x'], q['y'], q['z'] = r; q['footL'], q['footR'] = feet['L'], feet['R']
    def hold(s, w, at): q[s] = q[s] * (1 - w) + (np.asarray(at, float) - r) * w
    for ts, lanes, z in SLAMS[:2]:                                     # a fist stays where it struck
        w = ease(ts - .1, ts, t) * (1 - ease(ts + .16, ts + .34, t)); back = dist(t) - dist(ts)
        if w > 0:
            for s, x in zip('R' if len(lanes) == 1 else 'LR', (0.,) if len(lanes) == 1 else (0., -2.4)): hold(s, w, (x, 1.15, z - back))
    w = ease(SWEEP - .75, SWEEP - .45, t) * (1 - ease(SWEEP + .35, SWEEP + .62, t))
    if w > 0: hold('R', w, SWING(t))
    ts = SLAMS[2][0]; w = ease(ts - .1, ts, t) * (1 - ease(LEAP + .08, LEAP + .36, t))
    if w > 0: hold('L', w, (2.2, 1.1, dist(STEP) + .7 - dist(t)))
    return q
def there(t): return t > LEAPS[0][0]
def dark(t): return ease(.7, 3.0, t) * (1 - ease(BURST + .05, BURST + 1.1, t))
def hurt(t): return sum(ease(h, h + .10, t) * a for h, a in zip(HITS, (.03, .05, .27))) + ease(HIT + .1, BURST, t) * .65
SHAKES = [(LEAPS[0][1], .10), (LEAPS[1][1], .32), (4.32, .16)] + [(l[1], .20) for l in LEAPS[2:]] + [(s[0], .30) for s in SLAMS] + [(TRAM['land'], .28), (HITS[0], .16), (HITS[1], .20), (HIT, .22), (FLOOR, .40), (BURST, .22)]
def shake(t): return sum(a * math.exp(-5.5 * (t - s)) for s, a in SHAKES if t >= s)
def tram(t):
    """Place, then yaw, pitch, roll in degrees, of the tram it throws. It stands on its rails until it is picked up."""
    g, th, ld = TRAM['grab'], TRAM['throw'], TRAM['land']; park = lambda t: np.array((2.45, 0., ROOTS[5] - 6.7 - dist(t)))
    if t < 9 or t > 19.2: return None
    if t < g: return park(t), (0, 0, 0)
    held = lambda t: (lambda q: np.array((q['x'] + (q['L'][0] + q['R'][0]) / 2, q['y'] + (q['L'][1] + q['R'][1]) / 2 + .5, q['z'] + (q['L'][2] + q['R'][2]) / 2)))(monster(t))
    if t < th: k = ease(g, g + .22, t); return park(t) * (1 - k) + held(t) * k, (90 * ease(g, th - .15, t), 0, 0)
    if t < ld: u = (t - th) / (ld - th); p = held(th) * (1 - u) + np.array((TRAM['x'], .2, TRAM['z'])) * u; p[1] += 7 * u * (1 - u); return p, (90 - 75 * u, -360 * u, 0)
    u = t - ld; return np.array((TRAM['x'] + .25 * u, .15 + .5 * abs(math.sin(min(u * 7, math.pi))), TRAM['z'] - 23 * u)), (15 + 22 * u, 0, 0)

# the finish has its own camera: behind him up the arm, round to the side for the first two blows, up behind him for the smash, down with him to the road
CAM = dict(p=Track((19.75, (0, 2.35, -5.6)), (20.6, (.2, 2.3, -5.6)), (LEAP - .1, (-1.2, 1.9, -5.6)), (HITS[0] - .06, (-4.6, .7, -2.9)), (HITS[0] + .16, (-4.9, .5, -2.9)), (HITS[1], (-4.5, 1.1, -3.3)), (HITS[1] + .2, (-4.4, .6, -4.6)), (APEX - .1, (-2.3, 1.9, -3.7)), (APEX + .12, (-2.6, 1.9, -3.7)), (HIT - .03, (-3.9, 1.7, -3.9)), (FLOOR, (-4.6, 1.5, -5.4)), (FLOOR + .28, (-3.4, -1.5, -4.6)), (LAND - .04, (-2.0, 1.9, -5.4)), (BURST + .4, (0, 2.5, -5.6)), (LAND + 2.4, (0, 2.95, -4.7))),
           a=Track((19.75, (0, 4.0, 8)), (20.6, (.3, 3.4, 7)), (LEAP - .1, (.2, 3.0, 5)), (HITS[0] - .06, (.2, 1.45, .95)), (HITS[0] + .16, (.2, 1.5, 1.1)), (HITS[1], (.3, 1.15, 1.1)), (HITS[1] + .2, (.3, 1.2, 1.9)), (APEX - .1, (.1, .15, 2.4)), (APEX + .12, (.1, .1, 2.4)), (HIT - .03, (.1, .3, 1.8)), (FLOOR, (0, .6, 1.9)), (FLOOR + .28, (.1, .9, 1.6)), (LAND - .04, (0, 1.7, 5.)), (BURST + .4, (0, 2.6, 7)), (LAND + 2.4, (0, 1.55, 4.2))),
           f=Track((0, 60), (1.2, 60), (3.8, 67), (BOLT, 68), (BOLT + .5, 74), (LEAP, 72), (HITS[0] - .1, 60), (HITS[1] + .1, 62), (APEX, 72), (HIT - .05, 66), (FLOOR, 74), (LAND, 70), (LAND + 2.4, 60)))
def cameras(R, fps):
    x = h = roll = 0.; tilt = -9.; out = []
    for i, r in enumerate(R):
        t, lane, high = float(r[0]), float(r[4]), float(r[5]); m, _, _ = root(t); z = m[2] - dist(t); up = math.degrees(math.atan2(15.6 * SIZE + m[1] * .55 - 2.5, max(6., z + 5.4))); k0 = ease(1.1, 2.6, t); aim = -9 * (1 - k0) + k0 * min(11.5, max(-7., up - 11.5))
        for _ in range(4): k = 1 / fps / 4; x += (lane * .72 - x) * (1 - math.exp(-7 * k)); h += (high - h) * (1 - math.exp(-14 * k)); roll += ((lane * .78 - x) * 1.4 - roll) * (1 - math.exp(-8 * k)); tilt += (aim - tilt) * (1 - math.exp(-4.5 * k))
        p0 = np.array((0, 2.95 - .6 * k0, -4.7 - .9 * k0)); a0 = p0 + (0, 13.6 * math.tan(math.radians(tilt)), 13.6); w = ease(19.9, 20.5, t); p, a = p0 * (1 - w) + CAM['p'](t) * w, a0 * (1 - w) + CAM['a'](t) * w
        fly = sum(ease(a - .1, a + .25, t) * (1 - ease(b - .25, b + .25, t)) for a, b, *_ in LEAPS[2:]); p = p - (0, .25 * fly, 1.3 * fly)            # drops back a little when it jumps away, to keep it all in view
        s = shake(t); p = p + (x + s * math.sin(i * 2.9), h + s * math.sin(i * 3.7 + 1), 0); a = a + (x + s * .5 * math.sin(i * 2.3 + 2), h, 0); out.append((p, a, float(CAM['f'](t)) + 7 * fly, roll + s * 5 * math.sin(i * 2.1)))
    return out

# ---- what the player is told: from, until, words, small words, gesture, colour
SAY = [(.95, 2.25, 'WARNING!', 'SOMETHING BIG IS COMING', None, 'red'), (5.45, 7.10, 'DODGE 4 ATTACKS', 'TO CHARGE YOUR KICK', None, 'gold'),
       (7.22, 8.22, 'SWIPE LEFT', 'RED LANE = DANGER', 'left', 'red'), (10.30, 11.32, 'SWIPE RIGHT TWICE', 'GET TO THE GREEN LANE', 'right2', 'red'), (13.55, 14.72, 'SWIPE DOWN', 'SLIDE UNDER ITS ARM', 'down', 'red'), (16.78, 17.75, 'SWIPE LEFT', 'TRAM INCOMING', 'left', 'red'),
       (18.10, 18.96, 'GRAB THE BOLT', 'YOUR KICK IS CHARGED', None, 'gold'), (19.10, 20.12, 'SWIPE RIGHT', 'RUN UP ITS ARM', 'right', 'gold'), (21.36, 22.24, 'TAP! TAP!', 'PUNCH AND KICK', 'tap', 'gold'), (22.62, 23.30, 'SWIPE DOWN', 'SMASH IT!', 'down', 'gold')]
HITWORDS = [(HITS[0], 'POW!'), (HITS[1], 'WHAM!'), (HITS[2], 'KA-BOOM!')]
DODGES = [8.45, 11.55, 15.0, 18.02]; BAR = 5.35
LANES = [(7.15, 8.40, (0.,), (-2.,)), (10.22, 11.50, (-2., 0.), (2.,)), (13.55, 14.78, (-2., 0., 2.), ()), (16.80, 17.95, (2.,), (0.,)), (19.10, 20.05, (), (2.,))]     # from, until, danger lanes, safe lanes
