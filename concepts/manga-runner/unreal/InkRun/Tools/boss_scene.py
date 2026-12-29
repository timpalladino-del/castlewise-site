"""The Shadow fight on the polished street: adds the monster, its ink, the storm sky, the thrown tram and the burst to slice_scene.Street."""
import bpy, math, random, numpy as np
from mathutils import Vector, Matrix, Euler
import slice_scene as S, shadow_rig as rig, boss_plan as plan
from slice_scene import P, lin, material, Shape, HAZE
mixc = lambda a, b, k: tuple(x * (1 - k) + y * k for x, y in zip(a, b))

class Fight(S.Street):
    def obstacles(self):
        self.lanes = False; before = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=S.A + 'Tram.glb'); new = set(bpy.data.objects) - before; src = next(o for o in new if o.type == 'MESH'); me = src.data; me.transform(src.matrix_world)
        for o in new: bpy.data.objects.remove(o)
        co = np.zeros(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); lo, hi = co.min(0), co.max(0); k = 2.12 / (hi[1] - lo[1]); me.vertices.foreach_set('co', ((co - [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]]) * k).reshape(-1)); self.trams = []; self.tram_len = 0; self.thrown = self.put(me, parent=False)
        M = self.M; rng = random.Random(3)
        def flat(name, c, power):                                    # see-through light on the road
            m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); e = nt.nodes.new('ShaderNodeEmission'); e.inputs[0].default_value = lin(c); e.inputs[1].default_value = power; tr = nt.nodes.new('ShaderNodeBsdfTransparent'); x = nt.nodes.new('ShaderNodeMixShader'); o = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(tr.outputs[0], x.inputs[1]); nt.links.new(e.outputs[0], x.inputs[2]); nt.links.new(x.outputs[0], o.inputs[0]); return m, x.inputs[0]
        self.warn = []
        for n, (t, lanes, z) in enumerate(plan.SLAMS[:2]):
            m, a = flat(f'Warn{n}', 'ff0a3c', 2.0); g = Shape()
            for x in lanes:
                g.face([(x - .92, .03, 1.5), (x + .92, .03, 1.5), (x + .92, .03, 24), (x - .92, .03, 24)], m); b, ba = flat(f'Edge{n}', 'ff5a9a', 6.)
                for e in (-.95, .95): g.face([(x + e - .05, .04, 1.5), (x + e + .05, .04, 1.5), (x + e + .05, .04, 24), (x + e - .05, .04, 24)], b)
                self.warn.append((ba, t, .95))
            self.warn.append((a, t, .34)); self.warn[-1] += (self.put(g.mesh('Warn'), parent=False),)
        # broken road where the fists come down
        glow = material('Lava', 'ff2f8f', glow='ff2f8f', power=5.); pit = material('Pit', '121015', rough=.35); stone = material('Stone', '55555a', rough=.9); self.bits = []
        for t, lanes, z in plan.SLAMS + [(plan.TRAM['land'], (plan.TRAM['x'],), plan.TRAM['z'])]:
            for x in lanes:
                g = Shape(); n = 26; rr = [1.25 * rng.uniform(.75, 1.2) for _ in range(n)]
                for k in range(n):
                    a, b = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n; g.face([(0, .035, 0), (rr[k] * math.cos(a), .035, rr[k] * math.sin(a)), (rr[(k + 1) % n] * math.cos(b), .035, rr[(k + 1) % n] * math.sin(b))], pit)
                for k in range(11):
                    a = 2 * math.pi * k / 11 + rng.uniform(-.2, .2); r = .3; w = .085; q = (math.cos(a) * r, math.sin(a) * r)
                    for j in range(5):
                        a += rng.uniform(-.5, .5); r2 = rng.uniform(.35, .75); q2 = (q[0] + math.cos(a) * r2, q[1] + math.sin(a) * r2); nx, nz = -math.sin(a), math.cos(a); w2 = w * .72; g.face([(q[0] - nx * w, .045, q[1] - nz * w), (q[0] + nx * w, .045, q[1] + nz * w), (q2[0] + nx * w2, .045, q2[1] + nz * w2), (q2[0] - nx * w2, .045, q2[1] - nz * w2)], glow); q, w = q2, w2
                self.bits.append(('pit', t, self.put(g.mesh('Pit'), x, 0, self.at(t) + z)))
                for k in range(14):
                    g = Shape(); h = rng.uniform(.10, .30); g.box((-h, -h * .7, -h), (h, h * .7, h * .8), stone); a = rng.uniform(0, 6.28); sp = rng.uniform(1.5, 5); self.bits.append(('rock', t, self.put(g.mesh('Rock'), parent=False), (x, .3, z), (math.cos(a) * sp, rng.uniform(5, 11), math.sin(a) * sp), rng.uniform(-9, 9)))
        self.monster()

    def monster(self):
        D = rig.D; m = bpy.data.materials.new('Shadow'); m.use_nodes = True; nt = m.node_tree; N = nt.nodes.new; L = nt.links.new; b = nt.nodes['Principled BSDF']
        def tex(f, d): t = N('ShaderNodeTexImage'); t.image = S.image(f, d); return t.outputs[0]
        def math_(op, a, c=None):
            n = N('ShaderNodeMath'); n.operation = op
            for i, q in enumerate((a, c)):
                if q is None: continue
                if hasattr(q, 'links'): L(q, n.inputs[i])
                else: n.inputs[i].default_value = q
            return n.outputs[0]
        col = tex('T_Shadow_Color.jpg', False); dk = N('ShaderNodeMix'); dk.data_type = 'RGBA'; dk.blend_type = 'MULTIPLY'; dk.inputs[0].default_value = 1; L(col, dk.inputs[6]); dk.inputs[7].default_value = (.55, .50, .72, 1); L(dk.outputs[2], b.inputs['Base Color'])
        s = N('ShaderNodeSeparateColor'); L(tex('T_Shadow_ORM.jpg', True), s.inputs[0]); L(math_('MULTIPLY', s.outputs[1], .72), b.inputs['Roughness']); n = N('ShaderNodeNormalMap'); L(tex('T_Shadow_Normal.jpg', True), n.inputs['Color']); L(n.outputs[0], b.inputs['Normal'])
        c = N('ShaderNodeSeparateColor'); L(col, c.inputs[0]); mx = math_('MAXIMUM', math_('MAXIMUM', c.outputs[0], c.outputs[1]), c.outputs[2]); mn = math_('MINIMUM', math_('MINIMUM', c.outputs[0], c.outputs[1]), c.outputs[2]); r = N('ShaderNodeMapRange'); L(math_('SUBTRACT', mx, mn), r.inputs[0]); r.inputs[1].default_value = .07; r.inputs[2].default_value = .30
        # wounds: a web of light that opens over the whole skin
        at = N('ShaderNodeAttribute'); at.attribute_name = 'rest'; vo = N('ShaderNodeTexVoronoi'); vo.feature = 'DISTANCE_TO_EDGE'; vo.inputs['Scale'].default_value = 13; L(at.outputs['Vector'], vo.inputs['Vector']); self.wound = N('ShaderNodeValue').outputs[0]; crack = math_('LESS_THAN', vo.outputs['Distance'], math_('MULTIPLY', self.wound, .030)); crack = math_('MULTIPLY', crack, math_('GREATER_THAN', self.wound, .01))
        sep = N('ShaderNodeSeparateXYZ'); L(at.outputs['Vector'], sep.inputs[0]); rp = N('ShaderNodeValToRGB'); rp.color_ramp.elements[0].color = lin('ffd21e'); rp.color_ramp.elements[1].color = lin('28e6ff'); q = rp.color_ramp.elements.new(.5); q.color = lin('ff2da6'); L(math_('FRACT', math_('MULTIPLY', sep.outputs[1], 2.3)), rp.inputs[0])
        cm = N('ShaderNodeMix'); cm.data_type = 'RGBA'; L(crack, cm.inputs[0]); L(col, cm.inputs[6]); L(rp.outputs[0], cm.inputs[7]); L(cm.outputs[2], b.inputs['Emission Color']); self.power = N('ShaderNodeValue').outputs[0]; L(math_('ADD', math_('MULTIPLY', r.outputs[0], self.power), math_('MULTIPLY', crack, 2.2)), b.inputs['Emission Strength'])
        me = bpy.data.meshes.new('Shadow'); v, _ = rig.skin(plan.monster(0)); me.from_pydata(v.tolist(), [], D['tri'].tolist()); me.uv_layers.new().data.foreach_set('uv', D['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.attributes.new('rest', 'FLOAT_VECTOR', 'POINT').data.foreach_set('vector', D['pos'].reshape(-1)); me.materials.append(m); me.update(); self.mon = me; self.mon_ob = self.put(me, parent=False)
        # the pool of ink it stands in, and the drops it bursts into
        ink = self.ink = material('Ink', '08070c', rough=.10, haze=False); ink.node_tree.nodes['Principled BSDF'].inputs['Coat Weight'].default_value = .6
        nr, na = 22, 64; r = np.linspace(0, 1, nr); a = np.linspace(0, 2 * np.pi, na, endpoint=False); self.pr, self.pa = np.meshgrid(r, a, indexing='ij'); idx = lambda i, j: i * na + j % na; f = [(idx(i, j), idx(i, j + 1), idx(i + 1, j + 1), idx(i + 1, j)) for i in range(nr - 1) for j in range(na)]
        me = bpy.data.meshes.new('Pool'); me.from_pydata(np.zeros((nr * na, 3)).tolist(), [], f); me.polygons.foreach_set('use_smooth', np.ones(len(f), bool)); me.materials.append(ink); self.pool = me; self.pool_ob = self.put(me, parent=False)
        rng = random.Random(11); self.drops = []; blobs = []
        for kind in range(5):                                          # splashes: a lump with a few long necks
            bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=1); o = bpy.context.object; b3 = o.data; bpy.data.objects.remove(o); c3 = np.zeros(len(b3.vertices) * 3); b3.vertices.foreach_get('co', c3); c3 = c3.reshape(-1, 3); r3 = np.full(len(c3), .62)
            for _ in range(5 + kind): d3 = np.array([rng.gauss(0, 1) for _ in range(3)]); d3 /= np.linalg.norm(d3); r3 += rng.uniform(.5, 1.5) * np.clip((c3 @ d3 - .80) / .2, 0, 1) ** 1.6
            b3.vertices.foreach_set('co', (c3 * r3[:, None]).reshape(-1)); b3.polygons.foreach_set('use_smooth', np.ones(len(b3.polygons), bool)); b3.materials.append(ink); blobs.append(b3)
        ball = blobs[0]
        neon = [material('Neon' + c, c, glow=c, power=6., haze=False) for c in ('28e6ff', 'ff2da6', 'ffd21e')]; balls = [ball] + [ball.copy() for _ in neon]
        for b2, m2 in zip(balls[1:], neon): b2.materials[0] = m2
        for k in range(190): d = Vector((rng.gauss(0, 1), rng.gauss(.25, .8), rng.gauss(0, 1))).normalized(); self.drops.append((self.put(blobs[k % 5] if k % 4 else balls[1 + (k // 4) % 3], parent=False), (rng.uniform(-3.4, 3.4), rng.uniform(2, 15.5), rng.uniform(-3.5, 2.5)), d * rng.uniform(4, 17), rng.uniform(.10, .75) ** 1.3 * (1 if k % 4 else .5)))
        self.rise = [(self.put(ball, parent=False), rng.uniform(0, 6.28), rng.uniform(1.5, 6.5), rng.uniform(5, 13), rng.uniform(.12, .45), rng.uniform(1.3, 3.0)) for _ in range(46)]

    def coins(self):
        super().coins(); me = self.coin[0][0].data
        for o, *_ in self.coin: bpy.data.objects.remove(o)
        self.coin = []
        for a, b, x in ((.5, 2.4, 0), (5.45, 6.0, -2), (7.0, 7.6, 2), (10.35, 10.8, 0), (15.35, 16.85, 0)):
            for d in np.arange(self.at(a), self.at(b), 2.1): t = float(np.interp(d, self.dist, self.t)); self.coin.append((self.put(me, x, 1., d), t, x, 1.))
        for k in range(10): self.coin.append((self.put(me, 0, 1., float(self.dist[-1]) + 2 + k * 2.2), 99, 0, 1.))
        self.bolt[0].location = P(0, 1.25, self.at(plan.BOLT)); self.bolt = (self.bolt[0], plan.BOLT); rng = random.Random(5); self.rain = [(self.put(me, parent=False), (rng.uniform(-3, 3), rng.uniform(4, 14), rng.uniform(-3, 2)), (rng.gauss(0, 3.4), rng.uniform(3, 13), rng.gauss(-3.5, 3.5)), rng.uniform(4, 9), rng.uniform(0, 6)) for _ in range(95)]

    def sky(self):
        super().sky(); m = self.sky_ob.data.materials[0]; g = Shape(); step = .5417 / 8; fold = lambda n: abs((n / 16 + .5 + 1) % 2 - 1)        # a round sky, for the side-on shot; the clouds repeat mirrored
        for n in range(-40, 40): a, b = n * step, (n + 1) * step; q = lambda w, y: (240 * math.sin(w), y, 240 * math.cos(w)); g.face([q(a, 0), q(b, 0), q(b, 380), q(a, 380)], m, [(fold(n), 0), (fold(n + 1), 0), (fold(n + 1), 2.6), (fold(n), 2.6)])
        self.sky_ob.data = g.mesh('RoundSky'); nt = self.sky_ob.data.materials[0].node_tree; e = next(n for n in nt.nodes if n.type == 'EMISSION'); t = next(n for n in nt.nodes if n.type == 'TEX_IMAGE'); u = nt.nodes.new('ShaderNodeUVMap'); s = nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(u.outputs[0], s.inputs[0]); r = nt.nodes.new('ShaderNodeValToRGB'); nt.links.new(s.outputs[1], r.inputs[0]); c = r.color_ramp; c.elements[0].position = .0; c.elements[0].color = lin('ffb27a'); c.elements[1].position = 1.; c.elements[1].color = lin('30104f')
        for p, h in ((.10, 'ff5f86'), (.22, 'e04aa8'), (.42, '9a44d8'), (.70, '6a2aa0')): c.elements.new(p).color = lin(h)
        # clouds stay, tinted by the storm
        bw = nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(t.outputs[0], bw.inputs[0]); mr = nt.nodes.new('ShaderNodeMapRange'); mr.inputs[1].default_value = .35; mr.inputs[2].default_value = 1.; mr.inputs[4].default_value = .55; nt.links.new(bw.outputs[0], mr.inputs[0]); a = nt.nodes.new('ShaderNodeMix'); a.data_type = 'RGBA'; nt.links.new(mr.outputs[0], a.inputs[0]); nt.links.new(r.outputs[0], a.inputs[6]); a.inputs[7].default_value = lin('ffb0a0')
        m = nt.nodes.new('ShaderNodeMix'); m.data_type = 'RGBA'; nt.links.new(t.outputs[0], m.inputs[6]); nt.links.new(a.outputs[2], m.inputs[7]); nt.links.new(m.outputs[2], e.inputs[0]); self.storm = m.inputs[0]; self.sun = bpy.data.objects['Sun'].data; self.bg = self.sc.world.node_tree.nodes['Background']
        rim = bpy.data.objects.new('Rim', bpy.data.lights.new('Rim', 'SUN')); rim.data.color = (1, .35, .62); rim.data.angle = .1; rim.rotation_euler = Vector(P(-.35, -.5, -1)).to_track_quat('-Z', 'Y').to_euler(); self.sc.collection.objects.link(rim); self.rim = rim.data; self.glow = bpy.data.objects.new('Glow', bpy.data.lights.new('Glow', 'POINT')); self.glow.data.shadow_soft_size = .4; self.sc.collection.objects.link(self.glow)
        self.hazes = [n.inputs[0] for m in bpy.data.materials if m.use_nodes for n in m.node_tree.nodes if n.type == 'EMISSION' and all(abs(a - b) < 1e-4 for a, b in zip(n.inputs[0].default_value, HAZE))]; self.lifts = [m.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'] for n, m in self.M.items() if n.startswith('Facades')]

    def camera_rig(self): super().camera_rig(); self.shots = plan.cameras(self.R, self.fps)
    def view(self, i): (p, a, f, roll) = self.shots[i]; self.shots[i] = (tuple(p), tuple(a), f, roll); return super().view(i)

    def pose(self, i):
        r = self.R[i]; T = float(r[0]); k = plan.dark(T); q = plan.monster(T); gone = T >= plan.BURST
        v, info = rig.skin(q); self.mon.vertices.foreach_set('co', v.reshape(-1)); self.mon.update(); self.mon_ob.hide_render = bool(gone or T < 1.); self.info = info
        self.wound.default_value = plan.hurt(T); self.power.default_value = 2.2 + 3.5 * max(0, float(q['jaw']) - 6) / 14 + 4 * plan.hurt(T)
        self.storm.default_value = k; self.sun.energy = 4.6 - 1.9 * k; self.sun.color = mixc((1, .95, .86), (1, .62, .66), k); self.bg.inputs[0].default_value = mixc(lin('b4d4f4'), lin('8f78d8'), k); self.bg.inputs[1].default_value = 1.35 - .55 * k; self.rim.energy = 2.6 * k
        for h in self.hazes: h.default_value = mixc(HAZE, lin('d0588f'), k)
        for h in self.lifts: h.default_value = .34 - .20 * k
        # ink pool
        past = max(0., T - plan.BURST); w = plan.ease(.5, 2.3, T) * (1 - plan.ease(plan.BURST + .3, plan.BURST + 1.8, T)); self.pool_ob.hide_render = w < .01; R0 = 6.9 * w * (1 + .10 * np.sin(self.pa * 5 + T * 2) + .07 * np.sin(self.pa * 9 - T * 3)); x = float(q['x']) * .4 + self.pr * R0 * np.cos(self.pa); z = float(q['z']) - 1 - 13 * past + self.pr * R0 * 1.25 * np.sin(self.pa); d = np.hypot(x, z - float(q['z']) + 13 * past); y = .06 + w * (1 - .8 * plan.ease(0, .4, past)) * (1 - self.pr ** 3) * (.22 + .8 * np.exp(-(d / 2.6) ** 2) * (1 if not gone else .2) + .20 * np.sin(x * 1.7 + T * 5) * np.sin(z * 1.4 - T * 6)) - .12 * (self.pr > .999)
        self.pool.vertices.foreach_set('co', np.stack((z, -x, y), -1).astype(np.float32).reshape(-1)); self.pool.update()
        for o, a, rad, up, size, t0 in self.rise:                    # ink thrown up as it comes out of the ground
            t = T - t0; y = up * t - 9.8 * t * t; o.hide_render = bool(t < 0 or y < -.3); o.location = P(float(q['x']) + math.cos(a) * (rad + t * 1.5), y, float(q['z']) + math.sin(a) * (rad + t * 1.5)); o.scale = (size * .8, size * .8, size * 1.4)
        zb = float(plan.monster(plan.BURST)['z']); t = T - plan.BURST
        for o, p, vel, size in self.drops:
            y = p[1] + vel[1] * t - 8 * t * t; o.hide_render = bool(t < 0 or t > 2.6)
            if t < 0: continue
            g = y < size * .2; o.location = P(p[0] + vel[0] * t * .8, max(y, .05), zb + p[2] + vel[2] * t * .8 - 5 * t); vv = Vector(P(vel[0] * .8, vel[1] - 16 * t, vel[2] * .8)); o.rotation_euler = (0, 0, 0) if g else vv.to_track_quat('Z', 'Y').to_euler(); s = size * (1 - plan.ease(1.7, 2.6, t)) * plan.ease(1.0, 6.5, zb + p[2] + vel[2] * t * .8 - 5 * t); o.scale = (s * 1.8, s * 1.8, .05) if g else (s, s, s * (1 + min(1.6, vv.length * .07)))
        for n, (o, p, vel, spin, ph) in enumerate(self.rain):
            y = p[1] + vel[1] * t - 8 * t * t; b = 0
            while y < .4 and b < 4 and t > 0: b += 1; y = abs(y - .4) * .35 + .4
            o.hide_render = bool(t < 0 or t > 2.4); o.location = P(p[0] + vel[0] * t, y, zb + p[2] + vel[2] * t - 4 * t); o.rotation_euler = (ph, spin * max(t, 0), ph * 2 + spin * .7 * max(t, 0))
        for b in self.bits:
            if b[0] == 'pit': b[2].hide_render = bool(T < b[1]); continue
            _, t0, o, p, vel, spin = b; t2 = T - t0; y = p[1] + vel[1] * t2 - 13 * t2 * t2; o.hide_render = bool(t2 < 0 or y < 0); o.location = P(p[0] + vel[0] * t2, y, p[2] + vel[2] * t2 - 14 * t2); o.rotation_euler = (spin * t2, spin * .7 * t2, spin * .4 * t2)
        for a, t0, most, *ob in self.warn:
            u = (T - (t0 - .95)) / .95; a.default_value = most * plan.ease(0, .25, u) * (.62 + .38 * math.sin(u * 26)) if 0 < u < 1 else 0.
            for o in ob: o.hide_render = not 0 < u < 1
        c = plan.tram(T); self.thrown.hide_render = c is None
        if c: p, (yaw, pitch, roll) = c; self.thrown.location = P(*p); self.thrown.rotation_euler = Euler((math.radians(roll), math.radians(pitch), math.radians(-yaw)), 'XYZ')
        l = self.glow; l.location = P(float(r[4]) - .8, float(r[5]) + 1.2, -1.9); l.data.energy = 60 * k + 260 * float(r[3]) * k; l.data.color = (.45, .85, 1)
        super().pose(i); self.hero_ob.location = (0, 0, 0)
