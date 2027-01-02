"""Tears the Kestrel and the raider into the sections they break into, plus five small shards.
Needs hero.blend and raider.blend from hero.py and raider.py in the output folder. Run:
  blender -b -P wreck.py -- <out folder> [kestrel raider shards]
Writes wreck.blend and wreck_parts.json. Blender axes here are X forward, Y LEFT; the JSON is +Y right."""
import sys, os, math, json, time, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
import numpy as np
from mathutils import Matrix, Vector, kdtree
from shipkit import Ship, body, foil, cr, T, R
import mats
T0 = time.time()
MATS = []


def mid(n):
    if n not in MATS:
        MATS.append(n)
    return MATS.index(n)


# --- smooth random field --------------------------------------------------------------------
def noise(p, scale, seed=0):
    """value noise in about -1..1, same answer for the same place, so both sides of a tear match"""
    q = np.asarray(p, float) / scale + seed * 17.137
    i = np.floor(q).astype(np.int64); f = q - i; f = f * f * (3 - 2 * f); out = 0
    for c in range(8):
        o = np.array((c & 1, c >> 1 & 1, c >> 2)); n = i + o
        h = (n[..., 0] * 73856093) ^ (n[..., 1] * 19349663) ^ (n[..., 2] * 83492791) ^ np.int64(seed * 7919)
        h = ((h ^ (h >> 13)) & 0xffffffff) * 1274126177 & 0x7fffffff; h = (h ^ (h >> 16)) & 0xffff
        w = np.prod(np.where(o, f, 1 - f), axis=-1); out = out + w * (h / 32767.5 - 1)
    return out


# --- triangle soup --------------------------------------------------------------------------
class Soup:
    """plain triangle lists: V points, F corners, M material, C colour per face, U per corner, Z marks torn points"""
    def __init__(s, V=None, F=None, M=None, C=None, U=None, Z=None):
        s.V = np.zeros((0, 3)) if V is None else V; s.F = np.zeros((0, 3), int) if F is None else F
        n = len(s.F); s.M = np.zeros(n, int) if M is None else M; s.C = np.ones((n, 4)) if C is None else C
        s.U = np.zeros((n, 3, 2)) if U is None else U; s.Z = np.zeros(len(s.V), bool) if Z is None else Z

    def pick(s, mask):
        F = s.F[mask]; used, inv = np.unique(F, return_inverse=True)
        return Soup(s.V[used], inv.reshape(-1, 3), s.M[mask], s.C[mask], s.U[mask], s.Z[used])

    @staticmethod
    def join(L):
        L = [q for q in L if len(q.F)]
        if not L:
            return Soup()
        o = np.cumsum([0] + [len(q.V) for q in L])
        return Soup(np.concatenate([q.V for q in L]), np.concatenate([q.F + a for q, a in zip(L, o)]), np.concatenate([q.M for q in L]),
                    np.concatenate([q.C for q in L]), np.concatenate([q.U for q in L]), np.concatenate([q.Z for q in L]))

    def normals(s):
        a, b, c = (s.V[s.F[:, i]] for i in range(3)); return np.cross(b - a, c - a)

    def smooth(s):
        n = s.normals(); N = np.zeros_like(s.V)
        for i in range(3):
            np.add.at(N, s.F[:, i], n)
        return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)

    def islands(s):
        lab = np.arange(len(s.V))
        while True:
            m = lab[s.F].min(1); new = lab.copy()
            for i in range(3):
                np.minimum.at(new, s.F[:, i], m)
            for _ in range(4):
                new = new[new]
            if (new == lab).all():
                break
            lab = new
        return np.unique(lab, return_inverse=True)[1]

    def unwrap(s):
        """same flat projection as the rest of the ship"""
        n = np.abs(s.normals()); ax = n.argmax(1); P = s.V[s.F]; off = s.C[:, 1] * 7.31
        a = np.where(ax == 0, 1, 0); b = np.where(ax == 2, 1, 2); i = np.arange(len(ax))
        s.U = np.stack([P[i, :, a] + off[:, None], P[i, :, b] + off[:, None] * .37], -1); return s

    def mirror(s):
        s.V = s.V * (1, -1, 1); s.F = s.F[:, ::-1]; s.U = s.U[:, ::-1]; return s


def from_mesh(me):
    me.calc_loop_triangles(); nt = len(me.loop_triangles)
    V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', V)
    F = np.empty(nt * 3, np.int32); me.loop_triangles.foreach_get('vertices', F); L = np.empty(nt * 3, np.int32); me.loop_triangles.foreach_get('loops', L)
    PI = np.empty(nt, np.int32); me.loop_triangles.foreach_get('polygon_index', PI)
    M = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get('material_index', M)
    U = np.empty(len(me.loops) * 2); me.uv_layers[0].data.foreach_get('uv', U); C = np.empty(len(me.loops) * 4); me.color_attributes['Col'].data.foreach_get('color', C)
    m = np.array([mid(x.name.split('.')[0]) for x in me.materials]); L = L.reshape(-1, 3)
    return Soup(V.reshape(-1, 3), F.reshape(-1, 3).astype(int), m[M[PI]], C.reshape(-1, 4)[L[:, 0]], U.reshape(-1, 2)[L])


def simplify(s, angle, far=None):
    """merges faces that lie flat next to each other; the ship's plates carry far more than wreckage needs"""
    bm = bmesh.new(); tag = bm.faces.layers.int.new('src'); was = bm.verts.layers.int.new('was'); vs = [bm.verts.new(v) for v in s.V.tolist()]
    for i, v in enumerate(vs): v[was] = i
    for i, f in enumerate(s.F.tolist()):
        try: q = bm.faces.new((vs[f[0]], vs[f[1]], vs[f[2]]))
        except ValueError: continue
        q[tag] = i; q.material_index = int(s.M[i]) * 2 + int(s.C[i, 0] > .5)
    bm.normal_update(); free = [True] * len(vs) if far is None else far.tolist(); es = [e for e in bm.edges if free[e.verts[0][was]] and free[e.verts[1][was]]]
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(angle), use_dissolve_boundaries=far is None, verts=[v for v in vs if free[v[was]]], edges=es, delimit={'MATERIAL'})
    bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.verts.index_update(); V = np.array([v.co for v in bm.verts]); F = np.array([[v.index for v in f.verts] for f in bm.faces]); src = np.array([f[tag] for f in bm.faces]); old = np.array([v[was] for v in bm.verts]); bm.free()
    return Soup(V, F, s.M[src], s.C[src], None, s.Z[old]).unwrap(), old


def thin(s, ratio):
    """collapses tiny fittings, bolts first; nobody sees their bevels on a tumbling wreck"""
    ob = emit('thin', s); ob.modifiers.clear(); m = ob.modifiers.new('d', 'DECIMATE'); m.ratio = ratio; ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()); q = from_mesh(ev.to_mesh()).unwrap(); ev.to_mesh_clear(); me = ob.data; bpy.data.objects.remove(ob); bpy.data.meshes.remove(me); return q


def refine(s, near, size):
    """splits edges longer than size on the faces where near(centres) is true, without opening seams"""
    for _ in range(7):
        P = s.V[s.F]; sel = near(P.mean(1))
        E = np.stack([s.F, np.roll(s.F, -1, 1)], -1).reshape(-1, 2); El = np.sort(E, 1); key = El[:, 0] * (len(s.V) + 1) + El[:, 1]
        u, first, inv = np.unique(key, return_index=True, return_inverse=True); ends = El[first]
        long = np.linalg.norm(s.V[ends[:, 0]] - s.V[ends[:, 1]], axis=1) > size
        want = np.zeros(len(u), bool); want[inv.reshape(-1)[np.repeat(sel, 3)]] = True; mark = want & long
        if not mark.any():
            break
        new = np.full(len(u), -1); new[mark] = len(s.V) + np.arange(mark.sum()); W = np.concatenate([s.V, s.V[ends[mark]].mean(1)]); Z = np.concatenate([s.Z, s.Z[ends[mark]].all(1)])
        h = new[inv.reshape(-1)].reshape(-1, 3); cnt = (h >= 0).sum(1); um = (s.U + np.roll(s.U, -1, 1)) / 2
        out = [(s.F[cnt == 0], s.U[cnt == 0], np.nonzero(cnt == 0)[0])]
        def rot(mask, r):
            idx = np.nonzero(mask)[0]; r = r[mask][:, None]; k = (np.arange(3)[None] + r) % 3; i = idx[:, None]; return idx, s.F[i, k], h[i, k], s.U[i, k], um[i, k]
        def tri(idx, *pairs):
            out.append((np.stack([p[0] for p in pairs], 1), np.stack([p[1] for p in pairs], 1), idx))
        i, f, e, a, b = rot(cnt == 1, h.argmax(1))                          # edge 0 is split
        tri(i, (f[:, 0], a[:, 0]), (e[:, 0], b[:, 0]), (f[:, 2], a[:, 2])); tri(i, (e[:, 0], b[:, 0]), (f[:, 1], a[:, 1]), (f[:, 2], a[:, 2]))
        i, f, e, a, b = rot(cnt == 2, (h.argmin(1) + 1) % 3)                # edges 0 and 1 are split
        tri(i, (e[:, 0], b[:, 0]), (f[:, 1], a[:, 1]), (e[:, 1], b[:, 1])); tri(i, (f[:, 0], a[:, 0]), (e[:, 0], b[:, 0]), (e[:, 1], b[:, 1])); tri(i, (f[:, 0], a[:, 0]), (e[:, 1], b[:, 1]), (f[:, 2], a[:, 2]))
        i, f, e, a, b = rot(cnt == 3, h.argmax(1))
        tri(i, *((e[:, k], b[:, k]) for k in range(3)))
        for k in range(3):
            tri(i, (f[:, k], a[:, k]), (e[:, k], b[:, k]), (e[:, k - 1], b[:, k - 1]))
        idx = np.concatenate([o[2] for o in out]); s = Soup(W, np.concatenate([o[0] for o in out]), s.M[idx], s.C[idx], np.concatenate([o[1] for o in out]), Z)
    return s


def clip(s, f):
    """cuts along f = 0; returns the f > 0 side and the other. New points are marked as torn."""
    f = np.where(np.abs(f) < 1e-5, 1e-5, f); g = f[s.F] > 0; n = g.sum(1); keep = (n == 0) | (n == 3)
    sides = [[s.pick(n == 3)], [s.pick(n == 0)]]; mixed = np.nonzero(~keep)[0]
    if len(mixed):
        lone_pos = n[mixed] == 1; r = np.where(lone_pos, g[mixed].argmax(1), g[mixed].argmin(1))[:, None]; k = (np.arange(3)[None] + r) % 3; i = mixed[:, None]
        F, U = s.F[i, k], s.U[i, k]; A, B, D = F.T; nV = len(s.V)
        ends = np.concatenate([np.stack([A, B], 1), np.stack([A, D], 1)]); lo, hi = ends.min(1), ends.max(1)
        _, first, inv = np.unique(lo * (nV + 1) + hi, return_index=True, return_inverse=True); inv = inv.reshape(-1)
        lo, hi = lo[first], hi[first]; t = (f[lo] / (f[lo] - f[hi]))[:, None]; V = np.concatenate([s.V, s.V[lo] * (1 - t) + s.V[hi] * t]); Z = np.concatenate([s.Z, np.ones(len(lo), bool)])
        m = len(A); ab, ad = nV + inv[:m], nV + inv[m:]; tb = (f[A] / (f[A] - f[B]))[:, None]; td = (f[A] / (f[A] - f[D]))[:, None]; ub, ud = U[:, 0] * (1 - tb) + U[:, 1] * tb, U[:, 0] * (1 - td) + U[:, 2] * td
        lone = Soup(V, np.stack([A, ab, ad], 1), s.M[mixed], s.C[mixed], np.stack([U[:, 0], ub, ud], 1), Z)
        pair = Soup(V, np.concatenate([np.stack([ab, B, D], 1), np.stack([ab, D, ad], 1)]), np.tile(s.M[mixed], 2), np.tile(s.C[mixed], (2, 1)), np.concatenate([np.stack([ub, U[:, 1], U[:, 2]], 1), np.stack([ub, U[:, 2], ud], 1)]), Z)
        two = np.tile(lone_pos, 2)
        sides[0] += [lone.pick(lone_pos), pair.pick(~two)]; sides[1] += [lone.pick(~lone_pos), pair.pick(two)]
    return [weld(Soup.join(q)) for q in sides]


def weld(s):
    """joins points that are exactly the same and equally torn, so pieces cut in steps stay one surface"""
    if not len(s.F):
        return s
    k = np.column_stack([np.round(s.V * 1e5).astype(np.int64), s.Z]); _, first, inv = np.unique(k, axis=0, return_index=True, return_inverse=True)
    F = inv.reshape(-1)[s.F]; ok = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])
    return Soup(s.V[first], F[ok], s.M[ok], s.C[ok], s.U[ok], s.Z[first])


def border(F, n):
    """edges used by one face only, in face direction"""
    E = np.stack([F, np.roll(F, -1, 1)], -1).reshape(-1, 2); El = np.sort(E, 1); _, first, c = np.unique(El[:, 0] * (n + 1) + El[:, 1], return_index=True, return_counts=True)
    return E[first[c == 1]]


def backed(s, top, thick, back, rim, hot, seed, band=.4):
    """gives the faces in top an inner skin and closes the torn edge with a strip of bare and hot metal"""
    t = s.pick(top); N = t.smooth(); thick = np.asarray(thick)[..., None] if np.ndim(thick) else thick; In = t.V - N * thick
    inner = Soup(In, t.F[:, ::-1], np.full(len(t.F), mid(back)), t.C * (0, 1, 1, 1), t.U[:, ::-1]); E = border(t.F, len(t.V)); E = E[t.Z[E].all(1)]
    if not len(E):
        return Soup.join([s, inner])
    c = t.V[E].mean(1); j = (noise(c, .22, seed) * .5 + .5)[:, None, None]; w = band * (.35 + 1.1 * j)
    a = t.V[E]; b = In[E]; m = a + (b - a) * w; n = len(E); i = np.arange(n) * 2
    def strip(p, q, mt):
        V = np.concatenate([p.reshape(-1, 3), q.reshape(-1, 3)]); o = 2 * n; F = np.concatenate([np.stack([i + 1, i, o + i], 1), np.stack([i + 1, o + i, o + i + 1], 1)])
        C = np.ones((2 * n, 4)); C[:, 0] = np.tile(np.clip(.12 + 1.1 * j[:, 0, 0] ** 1.6, 0, 1), 2); C[:, 1] = .5; return Soup(V, F, np.tile(mt, 2), C).unwrap()
    glow = noise(c, 1.7, seed + 3) + .4 * noise(c, .45, seed + 4) < hot * 2 - 1
    return Soup.join([s, inner, strip(a, m, np.where(glow, mid('WreckHot'), mid('Bare'))), strip(m, b, np.full(n, mid(rim)))])


# --- new structure --------------------------------------------------------------------------
class Kit:
    """collects built parts; every call makes closed shapes so they can be seen from any side"""
    def __init__(s, seed):
        s.L = []; s.r = random.Random(seed)

    def add(s, V, F, mat, wear=.0, rnd=None):
        F = np.asarray(F); n = len(F); C = np.zeros((n, 4)); C[:, 0] = wear; C[:, 1] = s.r.random() if rnd is None else rnd; C[:, 3] = 1
        M = np.array([mid(m) for m in mat]) if isinstance(mat, list) else np.full(n, mid(mat)); q = Soup(np.asarray(V, float), F.astype(int), M, C); s.L.append(q.unwrap()); return q

    def quads(s, V, Q, mat, **k):
        Q = np.asarray(Q); m = [x for x in mat for _ in (0, 1)] if isinstance(mat, list) else mat
        return s.add(V, np.concatenate([Q[:, [0, 1, 2]], Q[:, [0, 2, 3]]], 1).reshape(-1, 3), m, **k)

    def ship(s, fn):
        """run fn on a shipkit builder and keep what it made"""
        B = Ship(s.r.randrange(1 << 30)); fn(B)
        if B.f:
            F = [(f[0], f[i], f[i + 1], m, c) for f, m, c in zip(B.f, B.m, B.c) for i in range(1, len(f) - 1)]
            q = Soup(np.array(B.v, float), np.array([f[:3] for f in F], int), np.array([mid(B.mats[f[3]]) for f in F]), np.array([f[4] for f in F], float)); s.L.append(q.unwrap())

    def beam(s, path, side, a, b, mat, end='Bare', up=None, tip=.0):
        """bar of a by b swept along path; side is the direction of a. The far end is torn, and hot when end says so"""
        P = np.asarray(path, float); n = len(P); D = np.gradient(P, axis=0); D /= np.linalg.norm(D, axis=1, keepdims=True) + 1e-12
        S = np.broadcast_to(np.asarray(side, float), P.shape); S = S - D * (S * D).sum(1, keepdims=True); S = S / (np.linalg.norm(S, axis=1, keepdims=True) + 1e-12); H = np.cross(D, S)
        V = np.stack([P + S * (x * a / 2) + H * (y * b / 2) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))], 1); V[-1] += D[-1] * np.array([[s.r.uniform(-.5, .8) * min(max(a, b), 2.5 * min(a, b))] for _ in range(4)])
        V = V.reshape(-1, 3); Q = [(4 * i + j, 4 * i + (j + 1) % 4, 4 * i + 4 + (j + 1) % 4, 4 * i + 4 + j) for i in range(n - 1) for j in range(4)]; M = [mat] * len(Q)
        if tip and n > 2:
            M[-4:] = [end] * 4
        Q += [(3, 2, 1, 0), tuple(4 * n - 4 + j for j in range(4))]; M += [mat, end]; s.quads(V, Q, M, wear=.25)

    def tube(s, path, r, mat, n=7, end='Dark', hollow=True):
        """swept pipe; the far end is ripped open so you can look into it"""
        P = np.asarray(path, float); D = np.gradient(P, axis=0); D /= np.linalg.norm(D, axis=1, keepdims=True) + 1e-12; X = np.cross(D[0], (0, 0, 1) if abs(D[0][2]) < .9 else (1, 0, 0)); rings = []
        a = np.arange(n) * 2 * math.pi / n; j = np.array([s.r.uniform(-.8, 1) for _ in a]) * r * hollow
        for p, d in zip(P, D):
            X = X - d * (X @ d); X /= np.linalg.norm(X); Y = np.cross(d, X); rings.append(p + r * (np.cos(a)[:, None] * X + np.sin(a)[:, None] * Y))
        ro = Y * 0 + D[-1]; rings[-1] = rings[-1] + ro * j[:, None]; M = [mat] * (n * (len(P) - 1))
        if hollow:
            c = P[-1]; rings += [c + (rings[-1] - c) * .8 - ro * r * .2, c + (rings[-2] - c) * .78 - ro * r * 2.2]; M += [end] * n + ['Dark'] * n
        m = len(rings); V = np.concatenate(rings + [rings[-1].mean(0)[None]]); Q = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(m - 1) for k in range(n)]
        Q += [((m - 1) * n + k, (m - 1) * n + (k + 1) % n, m * n, m * n) for k in range(n)]; M += ['Dark' if hollow else end] * n; s.quads(V, Q, M, rnd=s.r.random())
        s.L[-1] = s.L[-1].pick(np.linalg.norm(s.L[-1].normals(), axis=1) > 1e-12)

    def sheet(s, G, thick, top, back, edge='Bare', hot=.5):
        """grid of points G[row, column] made into torn plate; the last row is the torn end"""
        G = np.asarray(G, float); m, n = G.shape[:2]; N = np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1)); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-12; B = G - N * thick; o = m * n
        I = np.arange(o).reshape(m, n); a, b, c, d = (I[:-1, :-1].ravel(), I[1:, :-1].ravel(), I[1:, 1:].ravel(), I[:-1, 1:].ravel()); k = len(a)
        Q = [np.stack([a, b, c, d], 1), np.stack([d, c, b, a], 1) + o]; M = [top] * k + [back] * k; e = I[-1]; h = ['WreckHot' if s.r.random() < hot else edge for _ in e[1:]]
        Q.append(np.stack([e[:-1], e[:-1] + o, e[1:] + o, e[1:]], 1)); M += h
        for l, f in ((I[:, 0], 1), (I[:, -1], 0), (I[0], 0)):
            q = np.stack([l[:-1], l[1:], l[1:] + o, l[:-1] + o], 1); Q.append(q if not f else q[:, ::-1]); M += [edge] * len(q)
        s.quads(np.concatenate([G.reshape(-1, 3), B.reshape(-1, 3)]), np.concatenate(Q), M, wear=.12)

    def soup(s):
        return Soup.join(s.L)


class Break:
    """One open end of one hull shape. w runs into the piece from the nominal cut, c across the section, t from belly to back."""
    def __init__(b, S, axis, at, s, k, off, kind, D, seed, mirror=1, sides=1):
        b.S, b.A, b.at, b.s, b.k, b.kind, b.D, b.r, b.sg, b.off = S, np.array(axis, float), at, s, k, kind, D, random.Random(seed), mirror, off
        us = np.linspace(0, 1, 400); al = np.array([np.dot(S.p(u, .25) * .5 + S.p(u, .75) * .5, b.A) for u in us]); o = al.argsort(); b.W = np.linspace(-3 * k, D + .6 * k, 15)
        b.U = np.interp(at - s * b.W, al[o], us[o]); n = 56; q = np.arange(n) / n
        b.L = np.array([[S.p(u, v) for v in q] for u in b.U]); b.N = np.array([[S.n(u, v) for v in q] for u in b.U])
        h = n // 2 + 1; b.top = b.L[:, :h]; b.bot = b.L[:, -np.arange(h) % n]; b.T = np.linalg.norm(b.L - b.L[:, -np.arange(n) % n], axis=2)
        b.ci = 1 if kind == 'body' else 0; b.cn = np.linspace(0, 1, 80); tp, bt = [], []
        for i in range(len(b.W)):                                            # even steps across, whatever the outline does
            x = b.top[i][:, b.ci]; lo, hi = x.min(), x.max(); g = lo + (hi - lo) * b.cn; o = np.argsort(x, kind='stable')
            tp.append([np.interp(g, x[o], b.top[i][o, j]) for j in range(3)]); bt.append([np.interp(g, b.bot[i][o, b.ci], b.bot[i][o, j]) for j in range(3)])
        b.tp, b.bt = np.array(tp).transpose(0, 2, 1), np.array(bt).transpose(0, 2, 1)
        b.width = abs(b.top[6][-1, b.ci] - b.top[6][0, b.ci]); b.height = np.linalg.norm(b.tp[6] - b.bt[6], axis=1).max(); b.kit = Kit(seed + 1)

    def q(b, w, c, t):
        """point in the section; the shape tapers with the hull"""
        w, c, t = np.broadcast_arrays(*(np.asarray(x, float) for x in (w, c, t))); i = np.clip(np.searchsorted(b.W, w) - 1, 0, len(b.W) - 2); f = ((w - b.W[i]) / (b.W[i + 1] - b.W[i]))[..., None]
        x = np.clip(c, 0, 1) * 79; j = np.minimum(x.astype(int), 78); g = (x - j)[..., None]
        def look(A): return (A[i, j] * (1 - g) + A[i, j + 1] * g) * (1 - f) + (A[i + 1, j] * (1 - g) + A[i + 1, j + 1] * g) * f
        p, r = look(b.tp), look(b.bt); return r + (p - r) * t[..., None]

    def edge(b, p):
        """how far past the nominal cut the real torn edge lies here"""
        return b.s * b.off(np.asarray(p, float) * (1, b.sg, 1))

    def bulkhead(b):
        k, D = b.k, b.D; c = np.linspace(.004, .996, 40); lo, hi = b.q(D, c, 0), b.q(D, c, 1); n = len(c); V = np.concatenate([lo, hi]); Q = [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)]
        nrm = np.cross(V[n // 2 + 1] - V[n // 2], V[n + n // 2] - V[n // 2]); Q = Q if nrm @ b.A * b.s > 0 else [q[::-1] for q in Q]; b.kit.quads(V, Q, 'Grey', wear=.05)
        X = b.q(D, .6, .5) - b.q(D, .4, .5); X = Vector(X).normalized(); Z = Vector(b.A * b.s); Y = Z.cross(X)
        def M(c, t, h=0.): p = b.q(D - h, c, t); return Matrix(((X.x, Y.x, Z.x, p[0]), (X.y, Y.y, Z.y, p[1]), (X.z, Y.z, Z.z, p[2]), (0, 0, 0, 1)))
        m = max(2, int(b.width / (1.5 * k)))
        for i in range(1, m):                                                # stiffeners
            c = i / m; h = np.linalg.norm(b.q(D, c, 1) - b.q(D, c, 0))
            if h > .5 * k:
                b.kit.beam([b.q(D - .09 * k, c, .03), b.q(D - .09 * k, c, .97)], b.A, .18 * k, .10 * k, 'Steel', 'Steel')
        def fit(B):
            for _ in range(int(3 + b.width * b.height / (3.6 * k * k))):
                c, t = b.r.uniform(.06, .94), b.r.uniform(.12, .88); h = np.linalg.norm(b.q(D, c, 1) - b.q(D, c, 0))
                if h < .8 * k:
                    continue
                Q = M(c, t, .02 * k) @ R(b.r.choice((0, 90))) @ Matrix.Scale(k, 4)
                if b.r.random() < .55 and h > 1.6 * k: B.cham(b.r.uniform(.5, 1.5), b.r.uniform(.4, 1.0), .08, 0, b.r.uniform(.15, .7), b.r.choice(('Steel', 'Dark', 'Steel', 'Bare', 'Ochre', 'Dark')), Q, 0); b.bits(B, Q, 1.1, .7, 2, .3)
                else: b.bits(B, Q, .9, .9, 3)
        b.kit.ship(fit)

    def bits(b, B, Q, w, d, n, z=0.):
        for _ in range(n):
            p = T((b.r.uniform(-w / 2, w / 2), b.r.uniform(-d / 2, d / 2), z - .02)); B.cham(b.r.uniform(.15, .6), b.r.uniform(.1, .4), .03, 0, b.r.uniform(.06, .3), b.r.choice(('Steel', 'Bare', 'Dark', 'Steel', 'Ochre')), Q @ p, 0)

    def rings(b):
        """frames that follow the hull, broken where the tear runs across them"""
        k = b.k; n = b.L.shape[1]; J = np.arange(n); body_ = b.kind == 'body'; deep = (.75 if b.height > 5 * k else .4) * k
        for w in [x * k for x in (.45, 1.55, 2.9, 4.2)]:
            if w > b.D - .3 * k: break
            i = np.searchsorted(b.W, w) - 1; f = (w - b.W[i]) / (b.W[i + 1] - b.W[i]); P = b.L[i] * (1 - f) + b.L[i + 1] * f; N = b.N[i] * (1 - f) + b.N[i + 1] * f; th = b.T[i]
            d0 = np.full((n, 1), .24 * k) if body_ else np.minimum(.24 * k, .12 * th)[:, None]; d1 = d0 + (deep if body_ else np.minimum(deep, .30 * th)[:, None])
            ok = (w > -b.edge(P) + .15 * k) & (noise(P, 2.2 * k, int(w * 10) + 5) > (-.45 if w < k else -.8)); ok &= np.ones(n, bool) if body_ else th > .35 * k; A = b.A * b.s
            def rail(h, a): return P - N * h + A * a
            def strip(a, b_, mt, out):                                       # out says which way each face has to look; the game draws one side only
                Q = []
                for j in J:
                    h = (j + 1) % n
                    if ok[j] and ok[h]: q = (j, h, n + h, n + j); Q.append(q if np.cross(a[h] - a[j], b_[j] - a[j]) @ (out if out.ndim == 1 else out[j]) > 0 else q[::-1])
                if Q: b.kit.quads(np.concatenate([a, b_]), Q, mt, wear=.15)
            o = .035 * k; l = .17 * k; e = .05 * k
            strip(rail(d1, o), rail(d0, o), 'Grey', A); strip(rail(d0, -o), rail(d1, -o), 'Grey', -A); strip(rail(d1, l), rail(d1, -l), 'Bare' if w < k else 'Grey', -N); strip(rail(d1 - e, -l), rail(d1 - e, l), 'Steel', N); strip(rail(d1 - e, l), rail(d1, l), 'Steel', A); strip(rail(d1, -l), rail(d1 - e, -l), 'Steel', -A)
            for j in J:                                                      # torn ends and stiffening gussets
                x = ok[j] and not ok[(j + 1) % n], ok[j] and not ok[j - 1]
                if any(x): b.kit.beam([P[j] - N[j] * d0[j], P[j] - N[j] * d1[j] * 1.02], A, .13 * k, .10 * k, 'Bare', 'WreckHot' if b.r.random() < .4 else 'Bare')
                elif ok[j] and j % 3 == 0: b.kit.beam([P[j] - N[j] * d0[j], P[j] - N[j] * d1[j]], A, l * 1.7, .04 * k, 'Grey', 'Grey')

    def stringers(b):
        k = b.k; i = 6; P = b.L[i]; seg = np.linalg.norm(np.roll(P, -1, 0) - P, axis=1); cum = np.concatenate([[0], np.cumsum(seg)]); m = int(cum[-1] / (.95 * k)); n = len(P)
        for a in range(m):
            j = int(np.searchsorted(cum, cum[-1] * (a + .5) / m) - 1) % n
            if b.kind != 'body' and b.T[i][j] < .5 * k: continue
            e = b.edge(P[j]) + b.r.choice((b.r.uniform(-.9, .1), b.r.uniform(.0, .9), b.r.uniform(.2, 1.9))) * k;
            ws = np.array([b.D, max(b.D * .5, -e + 1.3 * k), -e + 1.0 * k, -e + .65 * k, -e + .3 * k, -e]); L = np.stack([np.stack([np.interp(w, b.W, b.L[:, j, x]) for x in range(3)]) for w in ws]); N = b.N[i][j]; ins = min(.30 * k, .2 * b.T[i][j])
            bend = b.r.gauss(.12, .5) * k; yaw = b.r.gauss(0, .35) * k; u = np.clip((1.0 * k - (ws + e)) / k, 0, 1)[:, None] ** 2; side = np.cross(b.A, N)
            b.kit.beam(L - N * ins + N * bend * u + side * yaw * u, side, .07 * k, .17 * k, b.r.choice(('Steel', 'Grey', 'Grey', 'Bare')), 'WreckHot' if b.r.random() < .25 else 'Bare')

    def torn(b, P, k0=1., reach=(-.9, .5)):
        """extent of a plate past the nominal cut for a row of points: local edge, big bites, small teeth"""
        k = b.k; return b.edge(P) + k0 * k * (noise(P, 1.3 * k, 11) * .8 + noise(P, .35 * k, 12) * .35 + b.r.uniform(*reach))

    def decks(b, levels, walls):
        k = b.k; rows = np.array([0, .45, .68, .82, .93, 1.]); h = np.linalg.norm(b.tp - b.bt, axis=2)
        for z in levels:
            zt = b.tp[6][:, 2]; zb = b.bt[6][:, 2]; inside = np.nonzero((zt > z + .35 * k) & (zb < z - .35 * k))[0]
            if len(inside) < 8: continue
            c0, c1 = b.cn[inside[0]] + .035, b.cn[inside[-1]] - .035; x = c0
            tt = lambda w, c: np.clip((z - b.q(w, c, 0)[..., 2]) / np.maximum(b.q(w, c, 1)[..., 2] - b.q(w, c, 0)[..., 2], .1), .02, .98)
            while x < c1 - .01:
                wd = b.r.uniform(1.2, 2.6) * k / b.width; y = min(x + wd, c1); c = np.linspace(x, y - .03 * k / b.width, 6); p = b.q(0, c, tt(0, c)); e = b.torn(p); G = []; sag = b.r.gauss(0, .55) * k; tw = b.r.gauss(0, .35) * k
                for r in rows:
                    w = b.D + (-e - b.D) * r; P = b.q(w, c, tt(w, c)); u = np.clip((1.5 * k - (w + e)) / (1.5 * k), 0, 1) ** 2; P[:, 2] += sag * u + tw * u * np.linspace(-1, 1, 6); G.append(P)
                G = np.array(G); G = G if b.s * b.sgn(G) > 0 else G[:, ::-1]; b.kit.sheet(G, .07 * k, 'Grey', 'Dark', hot=.3)
                G2 = G.copy(); G2[..., 2] -= .42 * k; G2[-3:] -= (G2[-3:] - G2[-4:-3]) * np.array([.35, .5, .65])[:, None, None]; b.kit.sheet(G2, .05 * k, 'Dark', b.r.choice(('Bone', 'Grey', 'Bone')), hot=.1)
                for g in (0, 3):                                             # joists between floor and ceiling skins
                    L = G[:, g].copy(); L[:, 2] -= .25 * k; L[-1] += (L[-1] - L[-2]) * b.r.uniform(-.5, 4); b.kit.beam(L, (0, 0, 1), .30 * k, .08 * k, 'Steel', 'WreckHot' if b.r.random() < .25 else 'Bare')
                x = y
        lv = [-99] + list(levels) + [99]
        for c in walls:
            for lo, hi in zip(lv, lv[1:]):
                def tr(w): a, d = b.q(w, c, 0)[2], b.q(w, c, 1)[2]; return max(.03, (lo - a) / (d - a)), min(.97, (hi - .45 * k - a) / (d - a))
                a, d = tr(0.)
                if (d - a) * b.height < .8 * k or b.r.random() < .15: continue
                m = 8; f = np.linspace(0, 1, m); p = np.array([b.q(0, c, a + (d - a) * y) for y in f]); e = b.torn(p, 1.2, (-1.6, .1)); G = []; sw = b.r.gauss(0, .5) * k
                for r in rows:
                    ww = b.D + (-e - b.D) * r; P = np.array([b.q(w, c, (lambda z: z[0] + (z[1] - z[0]) * y)(tr(w))) for w, y in zip(ww, f)]); P[:, 1] += sw * np.clip((1.5 * k - (ww + e)) / (1.5 * k), 0, 1) ** 2; G.append(P)
                b.kit.sheet(G, .06 * k, b.r.choice(('Bone', 'Grey')), b.r.choice(('Bone', 'Grey')), hot=.25)
                for g in (1, 4, 6): b.kit.beam(np.array(G)[:, g], (0, 1, 0), .16 * k, .06 * k, 'Steel', 'WreckHot')

    def sgn(b, G):
        """+1 when a sheet laid as rows into columns faces up"""
        return b.s * np.sign(np.cross(G[1, 0] - G[0, 0], G[0, -1] - G[0, 0])[2]) or 1

    def spars(b):
        k = b.k; m = max(2, round(b.width / (3.4 * k))); rows = np.array([0, .45, .7, .86, 1.])
        for i in range(1, m + 1):
            c = (i - .35 + b.r.uniform(-.15, .15)) / (m + .3); h = np.linalg.norm(b.q(0, c, 1) - b.q(0, c, 0))
            if h < .35 * k: continue
            f = np.linspace(.07, .93, 6); p = b.q(0, c, f); e = b.torn(p, 1., (-.7, 1.1)); G = []; sw = b.r.gauss(0, .5) * k
            for r in rows:
                w = b.D + (-e - b.D) * r; P = b.q(w, c, f); P[:, 0] += sw * np.clip((1.6 * k - (w + e)) / (1.6 * k), 0, 1) ** 2; G.append(P)
            b.kit.sheet(G, .07 * k, 'Grey', 'Grey', hot=.35); G = np.array(G)
            for g, ou in ((0, 1), (-1, 1)): L = G[:, g].copy(); L[-1] += (L[-1] - L[-2]) * b.r.uniform(-.4, 2.2); b.kit.beam(L, (1, 0, 0), .42 * k, .07 * k, 'Bare' if b.r.random() < .4 else 'Steel', 'WreckHot' if b.r.random() < .35 else 'Bare')

    def lines(b, count, zone=(.08, .92)):
        """pipes and cable bundles, pulled out and snapped"""
        k = b.k
        for _ in range(count):
            c, t = b.r.uniform(*zone), b.r.uniform(.14, .86); h = np.linalg.norm(b.q(0, c, 1) - b.q(0, c, 0)); big = b.r.random()
            if h < .5 * k: continue
            p = b.q(0, c, t); e0 = float(b.edge(p)); w0 = np.array([b.D, b.D * .6, .9 * k - e0, .2 * k - e0]); base = b.q(w0, c, t); A = b.A * b.s
            def pull(n, L, wild):                                            # free end wanders; there is no weight to straighten it
                P = [base[-1]]; d = A.copy()
                for _ in range(n): d = d + np.array([b.r.gauss(0, wild) for _ in range(3)]); d /= np.linalg.norm(d); P.append(P[-1] + d * L / n)
                return np.array(P[1:])
            if big < .5:
                r = b.r.choice((.06, .08, .11, .16)) * k * (1 if h > 1.5 * k else .5); b.kit.tube(np.concatenate([base, pull(4, b.r.uniform(.2, 1.5) * k, .22)]), r, b.r.choice(('Steel', 'Bare', 'Ochre', 'Steel')), 8, 'WreckHot' if b.r.random() < .3 else 'Bare')
                if b.r.random() < .7:                                        # clamp collar
                    q = base[2] * .7 + base[1] * .3; b.kit.tube([q, q + A * .12 * k], r * 1.35, 'Dark', 8, 'Dark', False)
            else:
                m = b.r.randint(4, 6)
                for _ in range(m):
                    o = np.array([b.r.gauss(0, .07) * k for _ in range(3)]); b.kit.tube(np.concatenate([base + o, pull(4, b.r.uniform(.5, 2.3) * k, .36) + o]), b.r.uniform(.022, .04) * k, b.r.choice(('Dark', 'Dark', 'Ochre', 'Bare', 'Steel')), 3, 'WreckHot' if b.r.random() < .2 else 'Bare', False)

    def quilt(b, count):
        """scraps of insulation hanging out from under the hull skin"""
        k = b.k; n = b.L.shape[1]
        for _ in range(count):
            j = b.r.randrange(n); N = b.N[6][j]; P = b.L[6][j]
            if b.T[6][j] < .8 * k: continue
            e = float(b.edge(P)); sd = np.cross(b.A, N); sd /= np.linalg.norm(sd); wd = b.r.uniform(.5, 1.3) * k; L = b.r.uniform(.5, 1.5) * k; a = np.linspace(-.5, .5, 5); G = []; cu = b.r.gauss(0, .5)
            for r in np.linspace(0, 1, 6):
                p = P - N * .33 * k + b.A * b.s * (e - .9 * k + L * r) + sd[None] * (a * wd * (1 - .3 * r))[:, None]; G.append(p + N * ((noise(p, .28 * k, 21) * .13 + cu * r * r * .5) * k)[:, None] + b.A * (noise(p, .2 * k, 22) * .12 * k * r)[:, None])
            b.kit.sheet(G, .035 * k, b.r.choice(('Ochre', 'Ochre', 'Bare')), 'Dark', 'Dark', 0)

    def machines(b, count):
        k = b.k
        def go(B):
            for _ in range(count):
                c, t, w = b.r.uniform(.12, .88), b.r.uniform(.2, .8), b.r.uniform(.45, .85) * b.D; h = np.linalg.norm(b.q(w, c, 1) - b.q(w, c, 0))
                if h < 1.1 * k: continue
                p = b.q(w, c, t); r = min(.42 * k * b.r.uniform(.6, 1.3), h * .24); Q = T(p) @ Vector(b.A).to_track_quat('Z', 'Y').to_matrix().to_4x4()
                if b.r.random() < .5:                                        # pressure bottle with bands
                    L = b.r.uniform(1.1, 2.2) * k; B.lathe([(0, -L / 2), (r * .5, -L / 2 + r * .08), (r * .85, -L / 2 + r * .35), (r, -L / 2 + r * .8), (r, L / 2 - r * .8), (r * .85, L / 2 - r * .35), (r * .5, L / 2 - r * .08), (0, L / 2)], b.r.choice(('Bare', 'Ochre', 'Steel', 'Bare')), Q, 14)
                    for z in (-.25, .25): B.lathe([(r * 1.0, -.05 * k), (r * 1.06, -.04 * k), (r * 1.06, .04 * k), (r, .05 * k)], 'Dark', Q @ T((0, 0, z * L)), 14)
                else:
                    a = r * b.r.uniform(1.6, 2.8); B.cham(a, r * 1.7, .12 * k, -.6 * k, .6 * k, b.r.choice(('Dark', 'Steel', 'Bare', 'Ochre')), Q, 0); b.bits(B, Q @ T((0, 0, .6 * k)) @ Matrix.Scale(k, 4), .9, .7, 4)
        b.kit.ship(go)

    def rotor(b, p, r):
        """compressor shaft of an engine duct, snapped off"""
        k = b.k
        def go(B):
            Q = T(p) @ Vector(b.A * b.s).to_track_quat('Z', 'Y').to_matrix().to_4x4(); B.lathe([(r * .30, -b.D), (r * .30, 0), (r * .2, .1 * k), (r * .22, .5 * k), (r * .12, .75 * k), (0, .8 * k)], 'Steel', Q, 24)
            for i, z in enumerate((-.3, -.95, -1.6, -2.3)):
                B.lathe([(r * .30, z * k - .12 * k), (r * .5, z * k - .1 * k), (r * .5, z * k + .1 * k), (r * .30, z * k + .12 * k)], 'Bare', Q, 20)
                for a in range(16):
                    if b.r.random() < (.72 if i == 0 else .97): B.box(r * .46, r * .17, .035 * k, 'Steel' if i else 'Bare', Q @ R(a * 22.5 + i * 7) @ T((r * .70, 0, z * k)) @ R(36 + b.r.gauss(0, 14 if i == 0 else 1), 'X'), .0)
        b.kit.ship(go)

    def inside(b, s):
        """drops parts that would poke through the hull skin behind the tear"""
        V, k, l = s.V, b.k, s.islands(); w = (b.at - V @ b.A) * b.s; wc = np.clip(w, b.W[0], b.W[-1]); i = np.clip(np.searchsorted(b.W, wc) - 1, 0, len(b.W) - 2); f = (wc - b.W[i]) / (b.W[i + 1] - b.W[i])
        lo, hi = (b.tp[i, j, b.ci] * (1 - f) + b.tp[i + 1, j, b.ci] * f for j in (0, 79)); c = (V[:, b.ci] - lo) / (hi - lo); a, d = b.q(wc, c, 0), b.q(wc, c, 1); up = d - a; h = np.linalg.norm(up, axis=1); t = ((V - a) * up).sum(1) / np.maximum(h, 1e-6)
        tol = .05 * k; out = (t < -tol) | (t > h + tol) | (c < -.02) | (c > 1.02); behind = w > -b.edge(np.column_stack([V[:, 0], V[:, 1], V[:, 2]])) + .9 * k
        bad = np.bincount(l, out & behind) > 0; return s.pick(~bad[l[s.F[:, 0]]])

    def done(b, hide=None):
        s = b.inside(b.kit.soup())
        if b.sg < 0: s.mirror()
        if hide is not None:
            s = s.pick(~hide(s.V[s.F].mean(1)))
        return s


# --- ship descriptions: key rows are the same as in hero.py and raider.py ---------------------
def hull_test(K, grow):
    """points inside a superellipse hull whose wall is moved out by grow"""
    t = np.linspace(0, 1, 500); R_ = np.array([cr(K, x) for x in t]); o = R_[:, 0].argsort(); R_ = R_[o]
    def inside(p, grow=grow):
        x, y, z, w, tp, bt, e = (np.interp(p[:, 0], R_[:, 0], R_[:, i]) for i in range(7)); dz = p[:, 2] - z; v = (np.abs(p[:, 1] - y) / np.maximum(w + grow, .02)) ** e + (np.abs(dz) / np.maximum(np.where(dz > 0, tp, bt) + grow, .02)) ** e
        return (v < 1) & (p[:, 0] > R_[0, 0]) & (p[:, 0] < R_[-1, 0])
    return inside


def tear(scale, seed, lim=1e9):
    """offset of a torn edge: long wander, then bites, then teeth"""
    def f(p):
        v = noise(p, 4.2 * scale, seed) * .95 + noise(p, 1.5 * scale, seed + 1) * .62 + noise(p, .55 * scale, seed + 2) * .38 + np.abs(noise(p, .8 * scale, seed + 3)) * .35 - .12
        return np.clip(v * scale, -lim, lim)
    return f


class Wreck:
    """model of one ship: how it is cut, which shapes need insides, and the fixed part names"""
    def __init__(w, name, k, parts, xcuts, surfs, wing, tip, fin, fuse, groups=(), world=1.):
        w.name, w.k, w.parts, w.xcuts, w.S, w.wing, w.tip, w.fin, w.fuse, w.groups, w.world = name, k, parts, xcuts, surfs, wing, tip, fin, fuse, groups, world

    def side(w, p, n): return n + ('Left' if p > 0 else 'Right')


def kestrel():
    K = [(50, 0, -.5, .25, .14, .12, 2), (44, 0, -.35, 3.0, 1.15, .9, 1.75), (35, 0, -.1, 6.2, 2.6, 1.8, 1.72), (22, 0, .1, 9.4, 4.4, 3.5, 1.75), (8, 0, .3, 11.8, 5.4, 4.65, 2.15), (-8, 0, .4, 13.4, 5.65, 4.95, 2.35), (-24, 0, .4, 13.6, 5.1, 4.6, 2.4), (-37, 0, .4, 12.2, 4.0, 3.5, 2.6), (-42, 0, .4, 11.4, 3.3, 2.9, 2.8)]
    SK = [(14.2, 0, 4.6, 1.3, .75, 1, 2.6), (10, 0, 5.0, 2.2, 1.3, 1.3, 2.8), (0, 0, 5.3, 2.6, 1.6, 1.5, 2.9), (-16, 0, 5.1, 2.7, 1.75, 1.5, 2.9), (-32, 0, 4.0, 2.4, 1.4, 1.5, 3), (-41, 0, 3.1, 1.9, .9, 1.5, 3)]
    NK = [(21, 11.2, -2.5, 2.5, 1.5, 1.4, 4.5), (17, 11.5, -2.6, 2.8, 1.75, 1.65, 4), (4, 12.2, -2.7, 3.2, 2.0, 2.0, 3.4), (-14, 12.4, -2.4, 3.2, 2.0, 2.1, 2.9), (-34, 11.0, -1.4, 2.7, 1.7, 1.9, 2.4)]
    W = foil([(30, 6.5, -.15, 70, 5.0), (20, 11.0, -.2, 58, 3.6), (7, 16, -.2, 44.5, 2.5), (-10, 25, .3, 27, 1.5), (-23, 34.5, 1.6, 13.5, .8), (-29.5, 40.5, 3.9, 7, .42), (-31.5, 42.6, 6.4, 4.6, .26)])
    F = foil([(-16, 8.5, 3.2, 23, 1.6), (-20, 10.6, 6.4, 18.5, 1.1), (-26.5, 14.2, 12, 12, .65), (-30, 16, 15, 8.2, .4)])
    def bump(p, at, r, h): return h * np.exp(-((p - at) ** 2).sum(-1) / (r * r))
    t4, t20, t24 = tear(1.35, 40), tear(1.35, 50), tear(1.2, 60)
    def n4(p): q = np.abs(p * (0, 1, 0)) + p * (1, 0, 1); return t4(p) + bump(q, (4, 7.3, 4.5), 3.2, 2.6) + bump(p, (4, 0, 7), 2.2, 1.8)    # the break walks round the turret and the dish
    def n20(p): return t20(p) - bump(p, (-20, 0, -4.5), 3, 1.8)
    parts = [('Nose', .08), ('Fore', .18), ('Mid', .24), ('Engines', .26), ('WingLeft', .07), ('WingRight', .07), ('TipLeft', .03), ('TipRight', .03), ('FinLeft', .02), ('FinRight', .02)]
    return Wreck('Kestrel', 1., parts, [(24, t24, 'Nose'), (4, n4, 'Fore'), (-20, n20, 'Mid')], dict(H=(body(K), hull_test(K, 0)), SP=(body(SK), hull_test(SK, 0)), N=(body(NK), hull_test(NK, 0)), W=(W, None), F=(F, None)),
                 (15.3, tear(1.15, 70, 1.35)), (27.3, tear(.95, 80)), ((8.5, 3.2), (.553, .833), 2.9, tear(.55, 90, .75)), 'Engines',
                 groups=[((3.5, 7.3, 6), 4.6, 'Mid'), ((3.5, -7.3, 6), 4.6, 'Mid'), ((4, 0, 8.4), 1.35, 'Mid'), ((28, -7.4, 3), 2.6, 'Nose'), ((-18, 0, -6), 3.0, 'Mid'), ((5.6, 11.6, 1.2), 1.1, 'Fore'), ((5.6, -11.6, 1.2), 1.1, 'Fore')])


def raider():
    K = [(14, 0, -.3, .2, .15, .15, 2), (11, 0, -.2, 1.2, .6, .5, 1.7), (6, 0, 0, 2.3, 1.35, .95, 1.7), (0, 0, .1, 3.0, 1.75, 1.25, 1.8), (-7, 0, .1, 3.1, 1.6, 1.3, 2.1), (-12, 0, .1, 2.5, 1.2, 1.1, 2.6)]
    W = foil([(-1, 2.3, .1, 9, 1.1), (0.5, 5.0, -.2, 7, .7), (5, 8.6, -1.0, 4.4, .42), (11.5, 11.2, -2.0, 2.2, .18)]); F = foil([(-6, 1.6, 1.1, 6, .5), (-9, 3.0, 4.6, 2.6, .2)])
    parts = [('Nose', .14), ('Body', .30), ('Drive', .30), ('ClawLeft', .10), ('ClawRight', .10), ('FinLeft', .03), ('FinRight', .03)]
    return Wreck('Raider', .45, parts, [(4.3, tear(.5, 140), 'Nose'), (-4.9, tear(.5, 150), 'Body')], dict(H=(body(K), hull_test(K, 0)), W=(W, None), F=(F, None)), (3.75, tear(.45, 170, .45)), None, ((1.6, 1.1), (.371, .928), 1.05, tear(.25, 190, .3)), 'Drive', world=2.2)


def build(w, whole):
    k = w.k; Hin = w.S['H'][1]; wing0, wingN = w.wing; (fy, fz), (dy, dz), f0, finN = w.fin; rnd = np.random.default_rng(7)
    def ay(p): return np.abs(p[:, 1])
    def along(p): return (ay(p) - fy) * dy + (p[:, 2] - fz) * dz
    cuts = {'wing': lambda p: ay(p) - wing0 - wingN(p), 'fin': lambda p: along(p) - f0 - finN(p)}
    if w.tip: cuts['tip'] = lambda p: ay(p) - w.tip[0] - w.tip[1](p)
    for i, (x, n, _) in enumerate(w.xcuts): cuts[f'x{i}'] = lambda p, x=x, n=n: p[:, 0] - x - n(p)
    # sort every loose shape into hull, pod, wing or fin: only wing shapes are torn by the wing tear, and so on
    def sort(s):
        lab = s.islands(); n = lab.max() + 1; cnt = np.bincount(lab); cen = np.stack([np.bincount(lab, s.V[:, i]) / cnt for i in range(3)], 1)
        lo = np.full((n, 3), 1e9); hi = -lo; np.minimum.at(lo, lab, s.V); np.maximum.at(hi, lab, s.V); size = (hi - lo).max(1); area = np.bincount(lab[s.F[:, 0]], np.linalg.norm(s.normals(), axis=1) / 2, n); skin = (size > 11 * k) & (cnt > 700) & (area > 2.5 * k * size)
        return lab, n, cen, lo, hi, size, skin
    lab, n, cen, lo, hi, size, skin = sort(whole); m = skin[lab[whole.F[:, 0]]]; whole = Soup.join([whole.pick(m), simplify(whole.pick(~m), 2.)[0]]); lab, n, cen, lo, hi, size, skin = sort(whole); fl = lab[whole.F[:, 0]]; m2 = (np.bincount(fl, minlength=n) > 40) & (size < 1.7 * k); m2[fl[np.isin(whole.M, [mid('Stencil'), mid('StencilR')])]] = False; m2 = m2[fl]; a = int(m2.sum()); whole = Soup.join([whole.pick(~m2), thin(whole.pick(m2), .27)]); print('FITTINGS', a); lab, n, cen, lo, hi, size, skin = sort(whole); print('SIMPLER', len(m), len(whole.F), 'skins', int(m.sum()))
    sc = np.stack([ay(cen), cen[:, 2]], 1); perp = np.abs((sc[:, 0] - fy) * dz - (sc[:, 1] - fz) * dy)
    fx = w.S['F'][0].p(0, 0)[0], w.S['F'][0].p(0, .5)[0]
    cls = np.zeros(n, int); cls[ay(cen) > (wing0 - 2.0 * k)] = 2; cls[(perp < .9 * k) & (along(cen) > f0 - 1.5 * k) & (cen[:, 0] < fx[1] + k) & (sc[:, 1] > fz + .5 * k)] = 3
    if 'N' in w.S:
        pod = np.abs(cen) * (0, 1, 0) + cen * (1, 0, 1); cls[w.S['N'][1](pod, .45) & (pod[:, 2] < -.95) & (cls != 3)] = 1
    for i in np.nonzero(skin)[0]:                                            # the big skins are known by where they reach
        cls[i] = 3 if lo[i, 2] > fz - .6 * k and hi[i, 2] > fz + 2.5 * k and min(abs(lo[i, 1]), abs(hi[i, 1])) > .8 * fy else 2 if max(abs(lo[i, 1]), abs(hi[i, 1])) > wing0 + 4 * k else cls[i]
    print('ISLANDS', n, 'skins', [(int(cls[i]), np.round(lo[i], 1).tolist(), np.round(hi[i], 1).tolist()) for i in np.nonzero(skin)[0]])
    fl = lab[whole.F[:, 0]]; gone = np.zeros(len(fl), bool)                  # skins buried in the hull are never seen
    buried = np.zeros(n, bool); buried[skin & ((cls == 2) | (cls == 3))] = True
    for i in np.nonzero(skin & (cls == 0))[0]: buried[i] = 'SP' in w.S and lo[i, 2] > 1.2 and hi[i, 2] > 5.5
    for i in np.nonzero(skin & (cls == 1))[0]: buried[i] = True
    deep = Hin(whole.V, -.3 * k); gone = buried[fl] & deep[whole.F].all(1); print('BURIED faces dropped', int(gone.sum()))
    whole = whole.pick(~gone)
    part = {}; names = ('fus', 'pod', 'wing', 'fin'); xkeys = [f'x{i}' for i in range(len(w.xcuts))]
    def give(name, c, kind, s):
        if len(s.F): part.setdefault(name, {}).setdefault((c, kind), []).append(s)
    def halves(s, key, kind):
        """splits s along one tear. Plates mostly come away whole, some rip; long shapes always rip."""
        f = cuts[key](s.V)
        if kind == 'skin':
            if (f > 0).all() or (f <= 0).all(): return (s, Soup()) if f[0] > 0 else (Soup(), s)
            s = refine(s, lambda p: np.abs(cuts[key](p)) < .9 * k, .5 * k); return clip(s, cuts[key](s.V))
        l = s.islands(); m = l.max() + 1; c = np.bincount(l); mn = np.full(m, 1e9); mx = -mn; np.minimum.at(mn, l, f); np.maximum.at(mx, l, f); mean = np.bincount(l, f) / c; L = np.full((m, 3), 1e9); H = -L; np.minimum.at(L, l, s.V); np.maximum.at(H, l, s.V); big = (H - L).max(1)
        rip = (mn < -.06 * k) & (mx > .06 * k) & ((big > 4.5 * k) | (rnd.random(m) < .5)); t = l[s.F[:, 0]]; r = s.pick(rip[t]); a, b = s.pick(~rip[t] & (mean[t] > 0)), s.pick(~rip[t] & (mean[t] <= 0))
        if len(r.F): r = refine(r, lambda p: np.abs(cuts[key](p)) < .8 * k, .62 * k); x, y = clip(r, cuts[key](r.V)); a, b = Soup.join([a, x]), Soup.join([b, y])
        return a, b
    def fuselage(s, c, kind):
        for (x, _, name), key in zip(w.xcuts, xkeys):
            a, s = halves(s, key, kind); give(name, c, kind, a)
        give(w.fuse, c, kind, s)
    def sided(s, name, c, kind):
        y = np.bincount(np.repeat(np.arange(len(s.F)), 3), s.V[s.F].reshape(-1, 3)[:, 1]) if len(s.F) else np.zeros(0); l = s.islands() if len(s.F) else []
        if not len(s.F): return
        m = np.bincount(l, s.V[:, 1]) > 0; t = m[l[s.F[:, 0]]]; give(name + 'Left', c, kind, s.pick(t)); give(name + 'Right', c, kind, s.pick(~t))
    fl = fl[~gone]; grouped = np.full(n, -1)
    for g, (c, r, _) in enumerate(w.groups):
        d = np.linalg.norm(cen - c, axis=1) < r
        grouped[d & ~skin & ~Hin(cen, .16) & (size < 9)] = g
    for g, (_, _, name) in enumerate(w.groups): give(name, 'fus', 'kit', whole.pick(grouped[fl] == g))
    wn = 'Wing' if w.tip else 'Claw'
    for ci, c in enumerate(names):
        for kind, mask in (('skin', skin), ('plate', ~skin)):
            s = whole.pick((cls[fl] == ci) & mask[fl] & (grouped[fl] < 0))
            if not len(s.F): continue
            if c == 'wing':
                o, s = halves(s, 'wing', kind)
                if w.tip: t, o = halves(o, 'tip', kind); sided(t, 'Tip', c, kind)
                sided(o, wn, c, kind)
            if c == 'fin': o, s = halves(s, 'fin', kind); sided(o, 'Fin', c, kind)
            fuselage(s, c, kind)
    print('CUT', round(time.time() - T0))
    # which tears touch which piece, and on which side of them it lies
    touch = {p: [] for p, _ in w.parts}; order = [q[2] for q in w.xcuts] + [w.fuse]
    for i in range(len(w.xcuts)): touch[order[i]].append((f'x{i}', 1, None)); touch[order[i + 1]].append((f'x{i}', -1, None))
    for p in order: touch[p] += [('wing', -1, 'wing'), ('fin', -1, 'fin')]
    for s_ in ('Left', 'Right'):
        touch[wn + s_].append(('wing', 1, 'wing')); touch['Fin' + s_].append(('fin', 1, 'fin'))
        if w.tip: touch['Wing' + s_].append(('tip', -1, 'wing')); touch['Tip' + s_].append(('tip', 1, 'wing'))
    # the insides
    inner = {p: [] for p, _ in w.parts}; seed = 300; Nin = w.S.get('N', (0, 0))[1]
    def room(S, ax, at, s, off, kind, D, big, sg=1):
        nonlocal seed; seed += 7; return Break(S, ax, at, s, k, off, kind, D, seed, sg)
    X = (1, 0, 0)
    for i, (x, nf, name) in enumerate(w.xcuts):
        for s, p in ((-1, name), (1, order[i + 1])):
            b = room(w.S['H'][0], X, x, s, nf, 'body', 4.6 * k, 1); b.bulkhead(); b.rings(); b.stringers()
            b.decks((.3, -3., 3.1) if k == 1 else (-.1,), (.30, .70) if k == 1 else (.5,)); b.lines(int(26 if k == 1 else 16)); b.quilt(20 if k == 1 else 12); b.machines(18 if k == 1 else 8); inner[p].append(('fus', b.done()))
            if 'SP' in w.S and x < 14:
                b = room(w.S['SP'][0], X, x, s, nf, 'body', 3.4 * k, 0); b.rings(); b.stringers(); b.lines(9, (.2, .8)); b.quilt(4); b.bulkhead(); inner[p].append(('fus', b.done(lambda q: Hin(q, -.05))))
            if Nin and x < 21:
                for sg in (1, -1):
                    b = room(w.S['N'][0], X, x, s, nf, 'body', 3.6 * k, 0, sg); b.rings(); b.stringers(); b.lines(9); b.quilt(5); b.bulkhead(); c = b.q(0, .5, .5); b.rotor(c, 1.35); inner[p].append(('pod', b.done(lambda q: Hin(q, .05))))
    Y, Z = (0, 1, 0), (0, dy, dz)
    for sg, sd in ((1, 'Left'), (-1, 'Right')):
        runs = [(w.S['W'][0], Y, wing0, -1, wingN, 3.2, wn + sd, 'wing'), (w.S['W'][0], Y, wing0, 1, wingN, 1.9, None, 'wing'), (w.S['F'][0], Z, fy * dy + fz * dz + f0, -1, finN, 2.2, 'Fin' + sd, 'fin'), (w.S['F'][0], Z, fy * dy + fz * dz + f0, 1, finN, 1.2, None, 'fin')]
        if w.tip: runs += [(w.S['W'][0], Y, w.tip[0], -1, w.tip[1], 2.6, 'Tip' + sd, 'wing'), (w.S['W'][0], Y, w.tip[0], 1, w.tip[1], 2.6, 'Wing' + sd, 'wing')]
        for S, ax, at, s, off, D, p, c in runs:
            b = room(S, ax, at, s, off, 'foil', D * k, 0, sg); b.bulkhead(); b.rings(); b.stringers(); b.spars(); L = b.width / k; b.lines(int(L * .4)); b.quilt(int(L * .25)); b.machines(int(L * .2)); q = b.done(lambda q: Hin(q, -.05 * k))
            if p: inner[p].append((c, q)); continue
            for (x, _, name), key in zip(w.xcuts, xkeys):                    # the stub stays on the hull, so the hull tears cut it too
                l = q.islands(); f = cuts[key](q.V); big = np.bincount(l, f) / np.bincount(l); a = big[l[q.F[:, 0]]] > 0; g = f[q.F]; m = l.max() + 1; lo_ = np.full(m, 1e9); hi_ = -lo_; np.minimum.at(lo_, l, f); np.maximum.at(hi_, l, f); wide = (hi_ - lo_)[l[q.F[:, 0]]] > 3 * k; a = np.where(wide, g.mean(1) > 0, a); inner[name].append((c, q.pick(a))); q = q.pick(~a)
            inner[w.fuse].append((c, q))
    print('INSIDES', round(time.time() - T0), {p: sum(len(q.F) for _, q in v) for p, v in inner.items()})
    # bend everything near a tear the same way, then curl single plates and give the edges thickness
    out = {}
    for name, _ in w.parts:
        L = []; P = part[name]; skins = [(c, Soup.join(q)) for (c, kd), q in P.items() if kd == 'skin']; tree_v = np.concatenate([q.V for _, q in skins]); tree_n = np.concatenate([q.smooth() for _, q in skins])
        def depth(p, c, need=99.):
            d = np.full(len(p), 99.); g = np.zeros((len(p), 3))
            for key, s, only in touch[name]:
                if only and only != c: continue
                v = cuts[key](p) * s; a = np.array(X if key[0] == 'x' else Z if key == 'fin' else Y, float) * -s; a = a * np.where(p[:, 1:2] > 0, 1, -1) ** (np.array((0, 1, 0))) if key[0] != 'x' else np.broadcast_to(a, p.shape); m = v < d; d = np.where(m, v, d); g[m] = a[m]
            return d, g
        near = []
        for c, q in skins: near.append(depth(q.V, c)[0] < 4.5 * k)
        near = np.concatenate(near); idx = np.nonzero(near)[0]; kd = kdtree.KDTree(max(1, len(idx)))
        for i in idx: kd.insert(tree_v[i], int(i))
        kd.balance()
        def lift(p): return k * (1.55 * np.maximum(noise(p, 2.3 * k, 31), 0) ** 1.2 + .5 * np.maximum(noise(p, .9 * k, 32), 0) - .55 * np.maximum(noise(p, 3.1 * k, 33) - .1, 0))
        def bend(q, c, soft):
            d, _ = depth(q.V, c); m = np.nonzero(d < 2.4 * k)[0]
            if not len(m) or not len(idx): return q
            f = np.clip(1 - d[m] / (2.4 * k), 0, 1.35) ** 2 * lift(q.V[m]); N = np.zeros((len(m), 3)); g = np.ones(len(m))
            for a, i in enumerate(m):
                r = kd.find_n(q.V[i], 3); N[a] = sum(tree_n[x[1]] for x in r)
                if soft: g[a] = max(0, 1 - r[0][2] / (1.9 * k))
            N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9; q.V = q.V.copy(); q.V[m] += N * (f * g)[:, None]; return q
        for c, q in skins:
            d0 = depth(q.V, c)[0]; q, old = simplify(bend(q, c, False), 3.3, d0 > 2.5 * k); d0 = d0[old]; D = d0[q.F].max(1) < 5.3 * k
            if D.any() and not (q.M == mid('Glass')).all():
                tv = .2 * k if c in ('fus', 'pod') else .11 * k; q = backed(q, D, tv, 'Grey', 'Steel', .40, 5)
            elif D.any(): q = backed(q, D, .06 * k, 'Glass', 'Glass', 0, 5)
            L.append(q)
        for (c, kd_), qs in P.items():
            if kd_ == 'skin': continue
            q = Soup.join(qs)
            if kd_ == 'kit': L.append(q); continue
            l = q.islands(); m = l.max() + 1; d, g = depth(q.V, c); dm = np.full(m, 99.); np.minimum.at(dm, l, d); dx = np.full(m, -99.); np.maximum.at(dx, l, d); close = dm < 1.7 * k; t = l[q.F[:, 0]]; L.append(bend(q.pick(~close[t]), c, False))
            z = q.pick(close[t])
            if not len(z.F): continue
            z = bend(refine(z, lambda p: depth(p, c)[0] < 1.5 * k, 1.0 * k), c, False); l = z.islands(); ord_ = np.argsort(l[z.F[:, 0]], kind='stable'); lf = l[z.F[:, 0]][ord_]; st = np.searchsorted(lf, np.arange(l.max() + 2)); stretch = Soup(z.V, z.F[ord_], z.M[ord_], z.C[ord_], z.U[ord_], z.Z)
            for i in range(l.max() + 1):
                a = Soup(stretch.V, stretch.F[st[i]:st[i + 1]], stretch.M[st[i]:st[i + 1]], stretch.C[st[i]:st[i + 1]], stretch.U[st[i]:st[i + 1]], stretch.Z).pick(slice(None)); e = a.V.max(0) - a.V.min(0)
                if not len(border(a.F, len(a.V))) or max(e) < .35 * k or len(a.F) < 6: L.append(a); continue          # bolts, tubes and other closed bits
                nn = a.normals(); ar = np.linalg.norm(nn, axis=1); un = nn / np.maximum(ar, 1e-12)[:, None]; big = un[ar > np.quantile(ar, .6)].mean(0); big /= np.linalg.norm(big) + 1e-9
                top = un @ big > .55; d_, g_ = depth(a.V.mean(0)[None], c); r = rnd.random()
                if d_[0] < .55 * k and r < .22: continue                     # blown clean off
                a = backed(a, top, .11 * k, 'Dark' if r < .5 else 'Grey', 'Bare', .22, 9, .8)
                if r < .80 and d_[0] < 1.5 * k:                              # curl it back from its inner edge
                    G = g_[0] - big * (g_[0] @ big); G /= np.linalg.norm(G) + 1e-9; G = G + np.cross(big, G) * rnd.normal(0, .35); G /= np.linalg.norm(G); s = (a.V - a.V.mean(0)) @ G; h = (a.V - a.V.mean(0)) @ big; s0, Ln = s.min(), np.ptp(s) + 1e-6
                    th = abs(rnd.normal(.25, .5)) * (1 - max(0, d_[0]) / (1.6 * k)) * 1.3 + .03; u = (s - s0); R_ = Ln / th; ph = u / R_; flat = a.V - np.outer(s, G) - np.outer(h, big); a.V = flat + np.outer(s0 + (R_ - h) * np.sin(ph), G) + np.outer(R_ - (R_ - h) * np.cos(ph), big) + np.cross(big, G) * (rnd.normal(0, .12) * (u / Ln) ** 2 * k)[:, None]
                L.append(a)
        sofar = sum(len(q.F) for q in L[:len(skins)]), sum(len(q.F) for q in L[len(skins):]); before = sum(len(q.F) for v in P.values() for q in v)
        for c, q in inner[name]:
            d = depth(q.V, c)[0]; L.append(bend(q, c, True))
        s = Soup.join(L); d = np.full(len(s.F), 99.)
        for c in names:                                                      # soot near the tears goes into the blue channel
            d = np.minimum(d, depth(s.V[s.F].mean(1), c)[0]) if any(o == c for _, _, o in touch[name]) else d
        d = np.minimum(d, depth(s.V[s.F].mean(1), 'fus')[0]); s.C = s.C.copy(); s.C[:, 2] = np.clip(1 - d / (5 * k), 0, 1) * (.65 + .35 * noise(s.V[s.F].mean(1), 1.2 * k, 77)); hot = s.M == mid('WreckHot'); s.C[:, 2][hot] = 0
        out[name] = s; print(w.name, name, len(s.F), 'skins', sofar[0], 'rest', sofar[1], 'before', before, round(time.time() - T0))
    return out


# --- output ---------------------------------------------------------------------------------
def emit(name, s, sharp=36):
    area = np.linalg.norm(s.normals(), axis=1) / 2; s = s.pick(area > 1e-8); me = bpy.data.meshes.new(name); nF = len(s.F); used = np.unique(s.M)
    me.vertices.add(len(s.V)); me.vertices.foreach_set('co', s.V.ravel()); me.loops.add(nF * 3); me.loops.foreach_set('vertex_index', s.F.ravel().astype(np.int32)); me.polygons.add(nF); me.polygons.foreach_set('loop_start', np.arange(nF, dtype=np.int32) * 3)
    for i in used: me.materials.append(bpy.data.materials.get(MATS[i]) or bpy.data.materials.new(MATS[i]))
    me.polygons.foreach_set('material_index', np.searchsorted(used, s.M).astype(np.int32)); me.update(calc_edges=True); bad = me.validate(clean_customdata=False)
    if bad: print('REPAIRED', name, nF - len(me.polygons))
    if len(me.polygons) == nF:
        me.uv_layers.new(name='UVMap').data.foreach_set('uv', s.U.ravel()); me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER').data.foreach_set('color', np.repeat(np.clip(s.C, 0, 1), 3, 0).ravel())
    else: raise SystemExit(f'{name}: faces were lost')
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(sharp)); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); m = ob.modifiers.new('wn', 'WEIGHTED_NORMAL'); m.keep_sharp = True; m.weight = 60; return ob


def measure(s, scale):
    """centre of the surface and the radius that holds 70 percent of it, in ship axes"""
    a = np.linalg.norm(s.normals(), axis=1); c = s.V[s.F].mean(1); m = (c * a[:, None]).sum(0) / a.sum(); d = np.linalg.norm(c - m, axis=1); o = d.argsort(); cum = np.cumsum(a[o]) / a.sum()
    p = lambda f: round(float(d[o][np.searchsorted(cum, f)]) * scale, 2); return [round(float(x) * scale, 2) for x in m * (1, -1, 1)], p(.7), p(.9), [[round(float(v) * scale, 2) for v in q] for q in (s.V.min(0) * (1, 1, 1), s.V.max(0))]


def main():
    A = sys.argv[sys.argv.index('--') + 1:]; out = A[0]; what = A[1:] or ['kestrel', 'raider', 'shards']; res = {}; bpy.ops.wm.read_factory_settings(use_empty=True); pf = out + '/wreck_parts.json'
    for key, make, src in (('kestrel', kestrel, 'hero'), ('raider', raider, 'raider')):
        if key not in what: continue
        with bpy.data.libraries.load(f'{out}/{src}.blend') as (a, b): b.objects = [n for n in a.objects if n.startswith('SM_')]
        w = make(); whole = Soup.join([from_mesh(o.data) for o in b.objects]); tris = len(whole.F)
        for o in list(b.objects): bpy.data.objects.remove(o)
        got = build(w, whole); rows = []
        for i, (n, share) in enumerate(w.parts):
            s = got[n]; ob = emit(f'SM_Wreck_{w.name}_{n}', s); c, r70, r90, bb = measure(s, w.world); lo, hi = bb; rows.append(dict(index=i, name=n, mesh=ob.name, centre=c, radius=r70, radius90=r90, massShare=share, triangles=len(s.F), boundsMin=[lo[0], -hi[1], lo[2]], boundsMax=[hi[0], -lo[1], hi[2]])); print(rows[-1])
        res[w.name] = dict(modelScale=w.world, trianglesWhole=tris, trianglesPieces=sum(r['triangles'] for r in rows), parts=rows); print('RATIO', res[w.name]['trianglesPieces'] / tris)
    if 'shards' in what: shards()
    for m in list(bpy.data.materials):
        if m.users == 0: bpy.data.materials.remove(m)
    json.dump(dict(axes='ship axes: +X forward, +Y right, +Z up, world metres', **res), open(pf, 'w'), indent=1); bpy.ops.wm.save_as_mainfile(filepath=out + '/wreck.blend', compress=True); print('WRECK OK', round(time.time() - T0))


def shards():
    """five torn bits about a metre across"""
    def G(f, m=9, n=9): return np.array([[f(i / (m - 1), j / (n - 1)) for j in range(n)] for i in range(m)], float)
    def jag(G_, s, a):
        G_ = G_.copy()
        for row, d in ((G_[-1], (1, 0, 0)), (G_[0], (-1, 0, 0))): row += np.array(d) * (noise(row, .11, s) * a)[:, None]
        for col, d in ((G_[:, -1], (0, 1, 0)), (G_[:, 0], (0, -1, 0))): col += np.array(d) * (noise(col, .13, s + 1) * a)[:, None]
        return G_
    def save(i, K): s = K.soup(); s.V = s.V - (s.V.max(0) + s.V.min(0)) / 2; print('SHARD', i, len(s.F), np.round(np.ptp(s.V, axis=0), 2)); emit(f'SM_Shard_{i}', s, 40)
    K = Kit(1); f = lambda u, v: (u * 1.05 - .5, v * .74 - .37, .30 * (u - .35) ** 2 + .10 * v * u - .12 * max(0, v - .7)); g = jag(G(f, 11, 9), 1, .12); K.sheet(g, .03, 'White', 'Dark', 'Bare', 0)   # bent hull plate on its ribs
    for c in (2, 6): L = g[:, c] - (0, 0, .065); K.beam(L, (0, 1, 0), .035, .085, 'Steel'); K.beam(L - (0, 0, .045), (0, 1, 0), .11, .015, 'Steel')
    for r in (3, 8): K.beam(g[r] - (0, 0, .06), (1, 0, 0), .03, .07, 'Steel')
    save(1, K)
    K = Kit(2); a = np.linspace(0, 1, 9); P = np.stack([a * 1.1, .10 * np.sin(a * 2.6), .26 * a ** 3], 1); K.tube(P, .11, 'Bare', 18, 'Bare'); K.tube(P[:3][::-1] * 1. + (0, 0, 0), .1101, 'Bare', 18, 'Bare')                # pipe with flanges
    for t in (1, 5): d = P[t + 1] - P[t]; d /= np.linalg.norm(d); K.tube([P[t], P[t] + d * .05], .165, 'Steel', 18, 'Steel', False); K.tube([P[t] + d * .055, P[t] + d * .09], .165, 'Dark', 18, 'Dark', False)
    K.tube(P[1:7] + (0, .16, .03), .025, 'Dark', 8, 'Bare'); K.sheet(jag(G(lambda u, v: (.27 + .30 * u, .03 + .145 * math.cos(1.2 + 3.6 * v), .02 + .145 * math.sin(1.2 + 3.6 * v)), 5, 9), 7, .14), .012, 'Grey', 'Dark', 'Bare', 0); save(2, K)
    K = Kit(3); rng = K.r; q = lambda i, j: np.array((i * .28 + rng.gauss(0, .02), (j % 2) * .26 - .13 + (.05 * i * i * .25 if i > 2 else 0), (j // 2) * .26 - .13 + .03 * i * i * .5)); N_ = [[q(i, j) for j in range(4)] for i in range(5)]                         # lattice girder
    for j in range(4): K.beam([N_[i][j] for i in range(5 - (j == 2))], (0, 1, 0), .045, .045, 'Steel')
    for i in range(5):
        for x, y in ((0, 1), (1, 3), (3, 2), (2, 0)):
            if i < 4 or rng.random() < .5: K.beam([N_[i][x], N_[i][y]], (1, 0, 0), .028, .028, 'Steel')
            if i < 4 and rng.random() < .85: K.beam([N_[i][x], N_[i + 1][y]], (0, .3, 1), .026, .018, 'Bare' if rng.random() < .3 else 'Steel')
        for j in (0, 3): K.ship(lambda B: B.box(.10, .10, .07, 'Dark', T(Vector(N_[i][j]) - Vector((0, 0, .035))), .008))
    save(3, K)
    K = Kit(4); f = lambda u, v: np.array((u * 1.0, v * .72, 0.)); g = G(f, 15, 11); g = jag(g, 5, .2); g[..., 2] = noise(g, .26, 41) * .24 + noise(g, .12, 42) * .10 + .28 * (g[..., 0] - .3) ** 2; h = g + (0, 0, .05); h[..., 2] += noise(h, .1, 43) * .05; K.sheet(g, .012, 'Bare', 'Dark', 'Dark', 0); K.sheet(h[2:, 1:-1], .03, 'Grey', 'Dark', 'Dark', 0); save(4, K)   # insulation scrap with foil
    K = Kit(5)                                                                 # access panel with bolts
    def panel(B):
        B.cham(.95, .62, .09, 0, .028, 'White', bevel=0); B.cham(.60, .34, .05, .028, .045, 'Grey', bevel=.006); B.cham(.86, .54, .07, -.05, -.005, 'Dark', bevel=0)
        for x in (-.42, -.14, .14, .42):
            for y in (-.27, .27): B.lathe([(.026, .026), (.024, .034), (.018, .046), (0, .046)], 'Bare', T((x * .97, y, 0)), 7)
        B.pipe([(-.16, 0, .04), (-.16, 0, .10), (.16, 0, .10), (.16, 0, .04)], .014, 'Steel', n=8, bend=.03)
    K.ship(panel); s = K.soup(); v = s.V; s.V = np.stack([v[:, 0], v[:, 1], v[:, 2] + .35 * np.maximum(v[:, 0] - .05, 0) ** 2 * 1.6 - .5 * np.maximum(-v[:, 1] - v[:, 0] * .5 - .1, 0) ** 2], 1); s = refine(s, lambda p: p[:, 0] > -9, .3); K.L = [s]
    for y in (-.2, .12): K.beam([(.40, y, .0), (.52, y * 1.1, .05), (.62, y * 1.25, .16)], (0, 1, 0), .06, .02, 'Steel')
    save(5, K)


if __name__ == '__main__':
    main()
