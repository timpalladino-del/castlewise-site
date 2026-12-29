"""The Shadow fight on the polished street: adds the monster, the storm sky, the danger and safe lanes, broken road, the thrown tram and the shattering to slice_scene.Street."""
import bpy, math, random, numpy as np
from mathutils import Vector, Matrix, Euler
import slice_scene as S, shadow_rig as rig, boss_plan as plan
from slice_scene import P, lin, material, Shape, HAZE
mixc = lambda a, b, k: tuple(x * (1 - k) + y * k for x, y in zip(a, b))

class Fight(S.Street):
    wide = plan.ARENA
    def lay(self):
        super().lay(); M = self.M; s = Shape(); z0, wall, _ = self.wide; T = self.total; M['Inlay'] = material('Inlay', 'c9786a', rough=.8); M['InlayDark'] = material('InlayDark', '6d6873', rough=.85)
        q = lambda x0, x1, a, b, m, y: s.face([(x0, y, a), (x1, y, a), (x1, y, b), (x0, y, b)], m)
        for sg in (-1, 1):                                             # the square: bands of coloured paving, a border along each side
            for a, b, m in ((7.7, 8.1, 'Inlay'), (12.0, 12.25, 'InlayDark')): q(*sorted((sg * a, sg * b)), z0, T, M[m], .156)
            z = z0
            while z < T: q(*sorted((sg * 8.1, sg * 12.0)), z, z + 1.3, M['Inlay'], .157); q(*sorted((sg * 8.6, sg * 11.5)), z + 4.6, z + 5.1, M['InlayDark'], .157); z += 9.2
        self.put(s.mesh('Square'))

    def furniture(self):
        """Cherry trees, lanterns and flower beds along the arena, all well out of the monster's reach."""
        super().furniture(); M = self.M; rng = random.Random(11); z0, wall, _ = self.wide
        for n, c in (('Bloom', 'ff9ec4'), ('Bloom2', 'ffc6dc'), ('Bloom3', 'e8649e')): M[n] = material(n, c, rough=.75, glow=c, power=.10)
        M['Bark'] = material('Bark', '4a3430', rough=.9); M['Paper'] = material('Paper', 'ff5a3c', rough=.6, glow='ff4a22', power=2.4); kinds = []
        for k in range(3):
            s = Shape(); top = Vector((.25 * (k - 1), 2.7, .1)); s.tube([(0, 0, 0), (.10 * (k - 1), 1.3, .05), top], .15, M['Bark'], 7); s.box((-.75, 0, -.75), (.75, .32, .75), M['Pave']); blobs = [(0, 4.1, 0, 1.15), (.75, 3.6, .35, .85), (-.7, 3.7, -.25, .9), (.1, 3.6, -.85, .8), (-.15, 3.5, .85, .8), (.35, 4.8, .1, .7)]
            for x, y, z, r in blobs[:4]: s.tube([top, (x * .8, y - .3, z * .8)], .06, M['Bark'], 5)
            for x, y, z, r in blobs:
                for _ in range(330):                                  # a cloud of petals over each branch
                    d = Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized(); p = Vector((x, y, z)) + d * r * rng.uniform(.72, 1.06); u = d.cross(Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), .3))).normalized() * rng.uniform(.10, .17); w = d.cross(u).normalized() * u.length; j = d * rng.uniform(-.06, .06); s.face([p - u + j, p - w, p + u - j, p + w], M[('Bloom', 'Bloom2', 'Bloom3')[0 if d.y > .1 and rng.random() < .55 else 1 if d.y > -.2 else 2]])
            kinds.append(s.mesh('Cherry'))
        lamp = Shape(); lamp.tube([(0, 0, 0), (0, 3.6, 0)], .06, M['Dark'], 8); lamp.box((-.2, 0, -.2), (.2, .25, .2), M['Dark']); lamp.tube([(-.42, 3.45, 0), (.42, 3.45, 0)], .035, M['Dark'])
        for x in (-.4, .4): lamp.tube([(x, 2.72, 0), (x, 3.30, 0)], .2, M['Paper'], 12); lamp.tube([(x, 2.66, 0), (x, 2.72, 0)], .14, M['Dark'], 10); lamp.tube([(x, 3.30, 0), (x, 3.36, 0)], .14, M['Dark'], 10)
        lamp = lamp.mesh('Lantern'); bed = Shape(); bed.box((-.38, 0, -1.5), (.38, .42, 1.5), M['Pot'])
        for _ in range(150): p = Vector((rng.uniform(-.36, .36), .42 + rng.random() * .4, rng.uniform(-1.45, 1.45))); u = Vector((rng.uniform(-1, 1), rng.uniform(.2, 1), rng.uniform(-1, 1))).normalized() * .16; e = u.cross(Vector((.3, .2, 1))).normalized() * .07; bed.face([p, p + u * .5 + e, p + u, p + u * .5 - e], M[rng.choice(('Leaf', 'Leaf2', 'Leaf2', 'Bloom3'))])
        bed = bed.mesh('Bed'); z = z0 + 3.
        while z < self.total:
            for sg in (-1, 1): self.put(rng.choice(kinds), sg * 11.9, .15, z, yaw=rng.uniform(0, 6.28), scale=rng.uniform(.92, 1.12)); self.put(lamp, sg * 10.9, .15, z + 4.6); self.put(bed, sg * 10.9, .15, z + 9.2 - 1.9 if sg > 0 else z + 2.2)
            z += 9.2

    def obstacles(self):
        self.lanes = False; before = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=S.A + 'Tram.glb'); new = set(bpy.data.objects) - before; src = next(o for o in new if o.type == 'MESH'); me = src.data; me.transform(src.matrix_world)
        for o in new: bpy.data.objects.remove(o)
        co = np.zeros(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); lo, hi = co.min(0), co.max(0); k = 2.12 / (hi[1] - lo[1]); me.vertices.foreach_set('co', ((co - [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, lo[2]]) * k).reshape(-1)); self.trams = []; self.tram_len = 0; self.thrown = self.put(me, parent=False)
        M = self.M; rng = random.Random(3)
        def flat(name, c, power):                                    # see-through light on the road
            m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); e = nt.nodes.new('ShaderNodeEmission'); e.inputs[0].default_value = lin(c); e.inputs[1].default_value = power; tr = nt.nodes.new('ShaderNodeBsdfTransparent'); x = nt.nodes.new('ShaderNodeMixShader'); o = nt.nodes.new('ShaderNodeOutputMaterial'); nt.links.new(tr.outputs[0], x.inputs[1]); nt.links.new(e.outputs[0], x.inputs[2]); nt.links.new(x.outputs[0], o.inputs[0]); return m, x.inputs[0]
        self.warn = []                                                # lanes light up: red where it will hit, green where to go
        for a0, b0, bad, good in plan.LANES:
            for xs, c, hot, up in ((bad, 'ff1230', 'ff8a96', -1), (good, '18e070', 'b8ffd4', 1)):
                for x in xs:
                    m1, k1 = flat('Lane' + c, c, 1.7); m2, k2 = flat('Mark' + c, hot, 4.2); g = Shape(); g.face([(x - .93, .03, 1.2), (x + .93, .03, 1.2), (x + .93, .03, 27), (x - .93, .03, 27)], m1)
                    for e in (-.95, .95): g.face([(x + e - .055, .04, 1.2), (x + e + .055, .04, 1.2), (x + e + .055, .04, 27), (x + e - .055, .04, 27)], m2)
                    h = Shape()
                    for q in range(11):                               # arrow heads: towards him in red, onwards in green
                        z = 1.6 + q * 2.4
                        for e in (-1, 1): h.face([(x, .05, z + .55 * up), (x + e * .62, .05, z - .15 * up), (x + e * .62, .05, z - .62 * up), (x, .05, z + .08 * up)], m2)
                    self.warn.append((k1, k2, a0, b0, up, self.put(g.mesh('Lane'), parent=False), self.put(h.mesh('Marks'), parent=False)))
        # broken road where the fists come down
        glow = material('Lava', 'ff2f8f', glow='ff2f8f', power=2.6); pit = material('Pit', '1d1b20', rough=.95); stone = material('Stone', '4a464e', rough=.95); tar = material('Tar', '2b2930', rough=.95); self.bits = []
        spots = [(t, xs, z if z else plan.dist(plan.STEP) + .7 - plan.dist(t), 1.) for t, xs, z in plan.SLAMS] + [(plan.TRAM['land'], (plan.TRAM['x'],), plan.TRAM['z'], 1.), (plan.FLOOR, (0.,), plan.dist(plan.STEP) + plan.FACE_DOWN - plan.dist(plan.FLOOR), 2.6)] + [(l[1], (l[3] - 2.7, l[3] + 2.7), plan.ROOTS[n] - plan.dist(l[1]) - 1.5, 1.9 if n == 1 else 1.35) for n, l in enumerate(plan.LEAPS)]
        for t, lanes, z, big in spots:
            for x in lanes:
                g = Shape(); n = 26; rr = [1.25 * big * rng.uniform(.75, 1.2) for _ in range(n)]
                for k in range(n):
                    a, b = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n; g.face([(0, .035, 0), (rr[k] * math.cos(a), .035, rr[k] * math.sin(a)), (rr[(k + 1) % n] * math.cos(b), .035, rr[(k + 1) % n] * math.sin(b))], pit)
                for k in range(11):
                    a = 2 * math.pi * k / 11 + rng.uniform(-.2, .2); r = .3; w = .085 * big; q = (math.cos(a) * r, math.sin(a) * r)
                    for j in range(5):
                        a += rng.uniform(-.5, .5); r2 = rng.uniform(.35, .75) * big; q2 = (q[0] + math.cos(a) * r2, q[1] + math.sin(a) * r2); nx, nz = -math.sin(a), math.cos(a); w2 = w * .72; g.face([(q[0] - nx * w, .045, q[1] - nz * w), (q[0] + nx * w, .045, q[1] + nz * w), (q2[0] + nx * w2, .045, q2[1] + nz * w2), (q2[0] - nx * w2, .045, q2[1] - nz * w2)], glow); q, w = q2, w2
                self.bits.append(('pit', t, self.put(g.mesh('Pit'), x, 0, self.at(t) + z)))
                for k in range(int(14 * big)):
                    g = Shape(); h = rng.uniform(.06, .20) * min(big, 1.35); c = [Vector((x1 * h, y1 * h * .7, z1 * h)) * rng.uniform(.6, 1.25) for x1 in (-1, 1) for y1 in (-1, 1) for z1 in (-1, 1)]; stone2 = (stone, tar, tar)[k % 3]      # a broken lump of road
                    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): g.face([c[q] for q in f[:3]], stone2); g.face([c[f[0]], c[f[2]], c[f[3]]], stone2)
                    a = rng.uniform(0, 6.28) if big < 2.5 else rng.uniform(-.5, 3.64); sp = rng.uniform(1.5, 5) * big; self.bits.append(('rock', t, self.put(g.mesh('Rock'), parent=False), (x, .3, z), (math.cos(a) * sp, rng.uniform(5, 11), math.sin(a) * sp), rng.uniform(-9, 9)))
        hot = material('Chip', 'a02a6c', glow='ff2f9f', power=1.3); dark = material('ChipDark', '2a2438', rough=.7)
        for n, (t, (x, y, z)) in enumerate(zip(plan.HITS, plan.BLOWS)):  # armour breaks off its face where each blow lands, and flies the way the blow went
            push = ((0, 6, 2), (9, 1, 2), (0, 2, -3))[n]
            for k in range((26, 34, 40)[n]):
                g = Shape(); h = rng.uniform(.04, .13); g.face([(-h, -h * .5, 0), (h * .8, -h, .3 * h), (h, h * .7, 0), (-h * .3, h, -.2 * h)], hot if k % 3 == 0 else dark); g.face([(-h, -h * .5, 0), (-h * .3, h, -.2 * h), (0, 0, h)], hot if k % 3 == 0 else dark); g.face([(h * .8, -h, .3 * h), (-h, -h * .5, 0), (0, 0, h)], dark)
                self.bits.append(('rock', t, self.put(g.mesh('Chip'), parent=False), (x + rng.uniform(-.4, .4), y + rng.uniform(-.4, .4), z + .1), (push[0] + rng.gauss(0, 4), push[1] + rng.gauss(2, 4), push[2] + rng.uniform(-1, 5)), rng.uniform(-14, 14)))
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
        col = tex('T_Shadow_Color.jpg', False); dk = N('ShaderNodeMix'); dk.data_type = 'RGBA'; dk.blend_type = 'MULTIPLY'; dk.inputs[0].default_value = 1; L(col, dk.inputs[6]); dk.inputs[7].default_value = (1.5, 1.35, 1.75, 1); ad = N('ShaderNodeMix'); ad.data_type = 'RGBA'; ad.blend_type = 'ADD'; ad.inputs[0].default_value = 1; L(dk.outputs[2], ad.inputs[6]); ad.inputs[7].default_value = (.030, .026, .046, 1); no = N('ShaderNodeTexNoise'); no.inputs['Scale'].default_value = 60; no.inputs['Detail'].default_value = 5; rs = N('ShaderNodeAttribute'); rs.attribute_name = 'rest'; L(rs.outputs['Vector'], no.inputs['Vector']); gr = N('ShaderNodeMix'); gr.data_type = 'RGBA'; gr.blend_type = 'MULTIPLY'; gr.inputs[0].default_value = 1; L(ad.outputs[2], gr.inputs[6]); mr = N('ShaderNodeMapRange'); mr.inputs[1].default_value = .3; mr.inputs[2].default_value = .7; mr.inputs[3].default_value = .55; mr.inputs[4].default_value = 1.5; L(no.outputs[0], mr.inputs[0]); L(mr.outputs[0], gr.inputs[7]); L(gr.outputs[2], b.inputs['Base Color'])
        s = N('ShaderNodeSeparateColor'); L(tex('T_Shadow_ORM.jpg', True), s.inputs[0]); L(math_('ADD', math_('MULTIPLY', s.outputs[1], .25), .66), b.inputs['Roughness']); b.inputs['Specular IOR Level'].default_value = .28; n = N('ShaderNodeNormalMap'); n.inputs['Strength'].default_value = 1.5; L(tex('T_Shadow_Normal.jpg', True), n.inputs['Color']); L(n.outputs[0], b.inputs['Normal'])
        c = N('ShaderNodeSeparateColor'); L(col, c.inputs[0]); mx = math_('MAXIMUM', math_('MAXIMUM', c.outputs[0], c.outputs[1]), c.outputs[2]); mn = math_('MINIMUM', math_('MINIMUM', c.outputs[0], c.outputs[1]), c.outputs[2]); r = N('ShaderNodeMapRange'); L(math_('SUBTRACT', mx, mn), r.inputs[0]); r.inputs[1].default_value = .07; r.inputs[2].default_value = .30
        # wounds: a web of light that opens over the whole skin
        at = N('ShaderNodeAttribute'); at.attribute_name = 'rest'; vo = N('ShaderNodeTexVoronoi'); vo.feature = 'DISTANCE_TO_EDGE'; vo.inputs['Scale'].default_value = 13; L(at.outputs['Vector'], vo.inputs['Vector']); self.wound = N('ShaderNodeValue').outputs[0]; crack = math_('LESS_THAN', vo.outputs['Distance'], math_('MULTIPLY', self.wound, .030)); crack = math_('MULTIPLY', crack, math_('GREATER_THAN', self.wound, .01))
        sep = N('ShaderNodeSeparateXYZ'); L(at.outputs['Vector'], sep.inputs[0]); rp = N('ShaderNodeValToRGB'); rp.color_ramp.elements[0].color = lin('ffd21e'); rp.color_ramp.elements[1].color = lin('28e6ff'); q = rp.color_ramp.elements.new(.5); q.color = lin('ff2da6'); L(math_('FRACT', math_('MULTIPLY', sep.outputs[1], 2.3)), rp.inputs[0])
        cm = N('ShaderNodeMix'); cm.data_type = 'RGBA'; L(crack, cm.inputs[0]); L(col, cm.inputs[6]); L(rp.outputs[0], cm.inputs[7]); L(cm.outputs[2], b.inputs['Emission Color']); self.power = N('ShaderNodeValue').outputs[0]; L(math_('ADD', math_('MULTIPLY', r.outputs[0], self.power), math_('MULTIPLY', crack, 2.2)), b.inputs['Emission Strength'])
        me = bpy.data.meshes.new('Shadow'); v, _ = rig.skin(plan.monster(0)); me.from_pydata(v.tolist(), [], D['tri'].tolist()); me.uv_layers.new().data.foreach_set('uv', D['uv'].reshape(-1)); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.attributes.new('rest', 'FLOAT_VECTOR', 'POINT').data.foreach_set('vector', D['pos'].reshape(-1)); me.materials.append(m); me.update(); self.mon = me; self.mon_ob = self.put(me, parent=False)
        # the same skin cut into shards that fly apart; their broken insides glow
        rng = np.random.default_rng(4); tri = D['tri']; c0 = D['pos'][tri].mean(1); seeds = c0[rng.choice(len(c0), 230, replace=False)]; self.piece = np.concatenate([((c[:, None] - seeds[None]) ** 2).sum(2).argmin(1) for c in np.array_split(c0, 20)]); self.cut = tri.reshape(-1); self.cut_piece = np.repeat(self.piece, 3)
        me2 = bpy.data.meshes.new('Shards'); n3 = len(self.cut); me2.from_pydata(np.zeros((n3, 3)).tolist(), [], np.arange(n3).reshape(-1, 3).tolist()); me2.uv_layers.new().data.foreach_set('uv', D['uv'].reshape(-1)); me2.attributes.new('rest', 'FLOAT_VECTOR', 'POINT').data.foreach_set('vector', D['pos'][self.cut].reshape(-1))
        m2 = m.copy(); nt2 = m2.node_tree; geo = nt2.nodes.new('ShaderNodeNewGeometry'); em = nt2.nodes.new('ShaderNodeEmission'); em.inputs[0].default_value = lin('3a1c34'); em.inputs[1].default_value = .7; mx2 = nt2.nodes.new('ShaderNodeMixShader'); out = next(q for q in nt2.nodes if q.type == 'OUTPUT_MATERIAL'); old = out.inputs[0].links[0].from_socket; nt2.links.new(geo.outputs['Backfacing'], mx2.inputs[0]); nt2.links.new(old, mx2.inputs[1]); nt2.links.new(em.outputs[0], mx2.inputs[2]); nt2.links.new(mx2.outputs[0], out.inputs[0]); self.wound2 = next(q for q in nt2.nodes if q.name == self.wound.node.name).outputs[0]; me2.materials.append(m2); self.shards = me2; self.shard_ob = self.put(me2, parent=False); self.shard_ob.hide_render = True
        v, _ = rig.skin(plan.monster(plan.BURST)); self.v0 = np.c_[-v[:, 1], v[:, 2], v[:, 0]][self.cut]; n = len(seeds); cnt = np.maximum(1, np.bincount(self.cut_piece, minlength=n)); self.mid = np.stack([np.bincount(self.cut_piece, self.v0[:, a], n) / cnt for a in range(3)], 1); way = self.mid - (0, .5, self.mid[:, 2].mean()); way /= np.linalg.norm(way, axis=1, keepdims=True) + .3; self.fly = way * rng.uniform(4, 15, (n, 1)) + np.c_[rng.normal(0, 2, n), rng.uniform(1, 9, n), rng.normal(1.5, 2.5, n)]; ax = rng.normal(0, 1, (n, 3)); self.axis = ax / np.linalg.norm(ax, axis=1, keepdims=True); self.spin = rng.uniform(1.5, 7, n)

    def coins(self):
        super().coins(); me = self.coin[0][0].data
        for o, *_ in self.coin: bpy.data.objects.remove(o)
        self.coin = []
        for a, b, x in ((.4, 1.9, 0), (5.7, 7.0, 0), (8.75, 10.1, -2), (12.0, 13.5, 2), (18.15, 18.8, 0), (plan.LAND + .95, plan.LAND + 2.8, 0)):
            for d in np.arange(self.at(a), self.at(b), 2.1): t = float(np.interp(d, np.maximum.accumulate(self.dist), self.t)); self.coin.append((self.put(me, x, 1., d), t, x, 1.))
        for k in range(10): self.coin.append((self.put(me, 0, 1., float(self.dist[-1]) + 2 + k * 2.2), 99, 0, 1.))
        self.bolt[0].location = P(0, 1.25, self.at(plan.BOLT)); self.bolt = (self.bolt[0], plan.BOLT); rng = random.Random(5); self.rain = [(self.put(me, parent=False), (rng.uniform(-3, 3), rng.uniform(1, 6), rng.uniform(-6, 2)), (rng.gauss(0, 3.4), rng.uniform(6, 16), rng.gauss(-2.5, 3.5)), rng.uniform(4, 9), rng.uniform(0, 6)) for _ in range(95)]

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
        v, info = rig.skin(q); self.mon.vertices.foreach_set('co', v.reshape(-1)); self.mon.update(); self.mon_ob.hide_render = bool(gone or not plan.there(T)); self.info = info
        self.wound.default_value = plan.hurt(T); self.power.default_value = 2.2 + 3.5 * max(0, float(q['jaw']) - 6) / 14 + 4 * plan.hurt(T)
        self.storm.default_value = k; self.sun.energy = 4.6 - 1.9 * k; self.sun.color = mixc((1, .95, .86), (1, .62, .66), k); self.bg.inputs[0].default_value = mixc(lin('b4d4f4'), lin('8f78d8'), k); self.bg.inputs[1].default_value = 1.35 - .55 * k; self.rim.energy = 2.6 * k
        for h in self.hazes: h.default_value = mixc(HAZE, lin('d0588f'), k)
        for h in self.lifts: h.default_value = .34 - .20 * k
        zb = float(plan.monster(plan.BURST)['z']); t = T - plan.BURST; self.shard_ob.hide_render = bool(t < 0 or t > 2.3); self.wound2.default_value = 1.
        if 0 <= t <= 2.3:                                              # every shard flies, tumbles and shrinks away
            a = (self.spin * t)[:, None]; ax = self.axis; d = self.v0 - self.mid[self.cut_piece]; k3 = ax[self.cut_piece]; a3 = a[self.cut_piece]; d = d * np.cos(a3) + np.cross(k3, d) * np.sin(a3) + k3 * (k3 * d).sum(1, keepdims=True) * (1 - np.cos(a3))
            at = self.mid + self.fly * t; at[:, 1] -= 9. * t * t; at[:, 0] = np.clip(at[:, 0], -12.4, 12.4); low = at[:, 1] < .5; at[:, 1] = np.where(low, .5, at[:, 1]); at[:, 2] -= plan.dist(T) - plan.dist(plan.BURST); near = np.clip((at[:, 2] - .5) / 5, 0, 1); size = (1 - plan.ease(1.2, 2.3, t)) * near; w = d * size[self.cut_piece][:, None] + at[self.cut_piece]; self.shards.vertices.foreach_set('co', np.c_[w[:, 2], -w[:, 0], w[:, 1]].astype(np.float32).reshape(-1)); self.shards.update()
        for n, (o, p, vel, spin, ph) in enumerate(self.rain):
            y = p[1] + vel[1] * t - 8 * t * t; b = 0
            while y < .4 and b < 4 and t > 0: b += 1; y = abs(y - .4) * .35 + .4
            o.hide_render = bool(t < 0 or t > 2.4); o.location = P(p[0] + vel[0] * t, y, zb + p[2] + vel[2] * t - .6 * (plan.dist(T) - plan.dist(plan.BURST))); o.rotation_euler = (ph, spin * max(t, 0), ph * 2 + spin * .7 * max(t, 0))
        for b in self.bits:
            if b[0] == 'pit': b[2].hide_render = bool(T < b[1]); continue
            _, t0, o, p, vel, spin = b; t2 = T - t0; y = p[1] + vel[1] * t2 - 13 * t2 * t2; o.hide_render = bool(t2 < 0 or y < 0); o.location = P(p[0] + vel[0] * t2, y, p[2] + vel[2] * t2 - (plan.dist(T) - plan.dist(t0))); o.rotation_euler = (spin * t2, spin * .7 * t2, spin * .4 * t2)
        for k1, k2, a0, b0, up, o1, o2 in self.warn:
            u = (T - a0) / (b0 - a0); on = 0 < u < 1; o1.hide_render = o2.hide_render = not on; beat = .5 + .5 * math.sin((T - a0) * (16 + 14 * max(0, u)) if up < 0 else (T - a0) * 9); f = plan.ease(0, .12, u) if on else 0.; k1.default_value = f * (.26 + .22 * beat); k2.default_value = f * (.55 + .4 * beat); o2.location = P(0, 0, (up * (T - a0) * 5) % 2.4)
        c = plan.tram(T); self.thrown.hide_render = c is None
        if c: p, (yaw, pitch, roll) = c; self.thrown.location = P(*p); self.thrown.rotation_euler = Euler((math.radians(roll), math.radians(pitch), math.radians(-yaw)), 'XYZ')
        l = self.glow; l.location = P(float(r[4]) - .8, float(r[5]) + 1.2, -1.9); l.data.energy = 60 * k + 260 * float(r[3]) * k; l.data.color = (.45, .85, 1)
        super().pose(i); self.hero_ob.location = (0, 0, 0)
