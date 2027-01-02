"""Weapon shapes: the Kestrel's missile, and the plain surfaces the gas puff, beam and shield materials are drawn on.
blender -b -P arms.py -- <out folder>   writes arms.blend. Missile and beam point along +X, metres."""
import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
from shipkit import Ship, T, R
import mats

out = sys.argv[sys.argv.index('--') + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
mats.NG, mats.NC = 1.4, 1.6
mats.make()
mats.flat('Glass', (.010, .014, .020), .03)
mats.flat('GlowDrive', (.42, .70, 1), .3, 0, 34)
for n in ('Puff', 'Beam', 'Shell'):
    mats.flat(n, (.6, .6, .6))


def missile():
    """4.6 m long, 0.46 m body. Built along +Z from the tail, then laid along +X with its middle at the origin."""
    B = Ship(31)
    Q = T((-2.3, 0, 0)) @ R(90, 'Y')
    r = .23
    lathe = lambda prof, mat, n=48, **k: B.lathe([(a, z) for a, z in prof], mat, Q, n, **k)
    # seeker: dark dome in a metal collar, with the sensor behind the glass
    lathe([(.158, 4.20), (.157, 4.28), (.145, 4.38), (.118, 4.475), (.078, 4.55), (.036, 4.59), (0, 4.60)], 'Glass')
    lathe([(.205, 4.06), (.196, 4.12), (.182, 4.19), (.172, 4.215), (.158, 4.215), (.156, 4.19)], 'Bare', wear=(3,))
    # forward section: guidance bay, tapering to the collar
    lathe([(r, 3.42), (.229, 3.60), (.224, 3.80), (.215, 3.97), (.205, 4.06)], 'White')
    lathe([(r - .012, 3.36), (r - .012, 3.43)], 'Dark')
    for a in range(4):                                       # cold gas ports that swing the nose round in vacuum
        W = Q @ R(a * 90 + 45) @ T((.222, 0, 3.83)) @ R(90, 'Y')
        B.cham(.20, .085, .02, -.02, .016, 'Dark', W, .005)
        for x in (-.05, .05):
            B.lathe([(.030, .012), (.030, .024), (.024, .026), (.014, .010), (0, .008)], 'Bare', W @ T((x, 0, 0)), 16, wear=(1,))
    # warhead section with its warning bands
    lathe([(r, 2.60), (r + .004, 2.61), (r + .004, 3.35), (r, 3.36)], 'White')
    for z, w, m in ((3.24, .075, 'Red'), (3.13, .030, 'Red'), (2.66, .055, 'Ochre')):
        lathe([(r + .004, z), (r + .0065, z + .003), (r + .0065, z + w - .003), (r + .004, z + w)], m)
    for z in (2.585, 3.37, 1.50):                            # joint clamps
        lathe([(r - .006, z - .022), (r + .016, z - .016), (r + .016, z + .016), (r - .006, z + .022)], 'Steel', wear=(0, 2))
        for a in range(12):
            B.bolt(0, 0, 0, 'Bare', .0085, Q @ R(a * 30 + 7) @ T((r + .015, 0, z)) @ R(90, 'Y'))
    # ribbed propellant tank
    lathe([(r - .020, 1.50), (r - .020, 2.58)], 'Dark')
    for i in range(17):
        z = 1.555 + i * .0605
        lathe([(r - .020, z), (r - .002, z + .005), (r, z + .009), (r, z + .029), (r - .002, z + .033), (r - .020, z + .038)], 'Grey' if i % 8 else 'Ochre', 48, wear=(1, 3))
    # motor section, cable ducts along the whole body
    lathe([(r, .42), (r, 1.48)], 'White')
    lathe([(r + .001, .98), (r + .003, .983), (r + .003, 1.06), (r + .001, 1.063)], 'Ochre')
    for a in (0, 180):
        W = Q @ R(a) @ T((r - .004, 0, 0))
        B.prism([(-.0, -.030), (.030, -.018), (.030, .018), (0, .030)], .60, 3.44, 'Grey', .006, M=W)
        for z in (.72, 1.18, 1.66, 2.2, 2.74, 3.28):
            B.box(.040, .078, .030, 'Steel', W @ T((.012, 0, z)), .004)
    for a in (90, 270):                                      # launch rail shoes
        for z in (.86, 2.90):
            B.cham(.16, .070, .016, -.01, .040, 'Steel', Q @ R(a) @ T((r, 0, z)) @ R(90, 'Y'), .006)
    # tail: four short swept fins, each with a small moving tip
    for a in range(4):
        W = Q @ R(a * 90 + 45)
        for p, t, m in (([(.20, .30), (.20, 1.02), (.335, .78), (.42, .55), (.42, .36), (.335, .28)], .017, 'Grey'), ([(.338, .288), (.424, .368), (.424, .215), (.338, .17)], .011, 'Dark')):
            B.prism([(x, z) for x, z in p], -t, t, m, .008, 2, W @ R(90, 'X'))
        B.prism([(.195, .26), (.195, 1.08), (.248, .98), (.248, .32)], -.034, .034, 'Steel', .010, 2, W @ R(90, 'X'))
        B.prism([(.34, .745), (.42, .535), (.42, .485), (.34, .695)], -.0185, .0185, 'Red', .002, 1, W @ R(90, 'X'))
    # boat tail and vectoring nozzle
    lathe([(.150, .205), (.190, .235), (r, .33), (r, .42)], 'Steel', wear=(1,))
    lathe([(.150, .21), (.118, .215), (.112, .20), (.118, .165), (.150, .075), (.176, .004), (.180, 0), (.172, 0), (.164, .01), (.136, .085), (.100, .17), (.066, .205), (0, .205)], 'Bare', wear=(5, 6, 7))
    for i in range(20):
        B.box(.006, .010, .115, 'Steel', Q @ R(i * 18) @ T((.166, 0, .028)) @ R(-20, 'Y'), .0)
    lathe([(.064, .204), (0, .204)], 'GlowDrive', 24)
    for a in range(4):                                       # actuators that tilt the nozzle
        W = Q @ R(a * 90)
        B.pipe([(.205, 0, .30), (.188, 0, .17), (.163, 0, .07)], .010, 'Bare', W, n=8)
        B.cyl(.018, .08, 'Dark', W @ T((.197, 0, .20)) @ R(8, 'Y'), 12)
    for a, turn in ((225, 180), (135, 0)):                   # serial number on both upper flanks, readable from each side
        B.text('K7-M 04', .085, 'Stencil', Q @ R(a) @ T((r + .0055, 0, 2.94)) @ R(90, 'Y') @ R(turn), .0004)
    return B._mesh('SM_Missile', 34, 2.0)


def link(name, bm, mat, uv=None):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(bpy.data.materials[mat])
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def puff():
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new('UVMap')
    f = bm.faces.new([bm.verts.new((0, y, z)) for y, z in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5))])
    for l in f.loops:
        l[uv].uv = (l.vert.co.y + .5, l.vert.co.z + .5)
    return link('SM_Puff', bm, 'Puff')


def beam(n=24):
    """u runs along the beam, v round it; the seam keeps its own corners so v does not wrap back"""
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new('UVMap')
    ring = [[bm.verts.new((x, math.cos(2 * math.pi * i / n), math.sin(2 * math.pi * i / n))) for i in range(n)] for x in (0, .25, .5, .75, 1)]
    for k in range(4):
        for i in range(n):
            j = (i + 1) % n
            f = bm.faces.new((ring[k][i], ring[k + 1][i], ring[k + 1][j], ring[k][j]))
            for l, c in zip(f.loops, ((k / 4, i / n), ((k + 1) / 4, i / n), ((k + 1) / 4, (i + 1) / n), (k / 4, (i + 1) / n))):
                l[uv].uv = c
    f = next(iter(bm.faces))
    f.normal_update()
    c = f.calc_center_median()
    if f.normal.y * c.y + f.normal.z * c.z < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
    return link('SM_Beam', bm, 'Beam')


def shell():
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=5, radius=1)
    uv = bm.loops.layers.uv.new('UVMap')
    for f in bm.faces:
        c = math.atan2(f.calc_center_median().y, f.calc_center_median().x)
        for l in f.loops:
            p = l.vert.co
            a = math.atan2(p.y, p.x)
            a += math.tau * round((c - a) / math.tau)
            l[uv].uv = (a / math.tau + .5, math.asin(max(-1, min(1, p.z))) / math.pi + .5)
    return link('SM_Shell', bm, 'Shell')


for o in (missile(), puff(), beam(), shell()):
    o.data.calc_loop_triangles()
    print('ARMS', o.name, 'size', [round(v, 3) for v in o.dimensions], 'triangles', len(o.data.loop_triangles), [m.name for m in o.data.materials])
for m in list(bpy.data.materials):
    if m.users == 0:
        bpy.data.materials.remove(m)
bpy.ops.wm.save_as_mainfile(filepath=out + '/arms.blend', compress=True)
print('ARMS OK')
