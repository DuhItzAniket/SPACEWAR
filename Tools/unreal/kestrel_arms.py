"""Materials for the weapon effects in SwWeaponView: laser, railgun, exhaust, sparks, flashes, arcs.

Called by import_kestrel.py as kestrel_arms.build(globals()). The shading lives in Tools/fx/Arms*.hlsl.
Every number that changes per instance comes from per-instance data, in the order listed here; the
lists must match what SwWeaponView.cpp puts into each pool.
"""
import os
import unreal as u

FX = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'fx')

# name: (blend, numbers per instance, tint or None, needs time, needs depth)
LOOKS = {
    'Beam': ('ADDITIVE', ('W0', 'W1', 'S0', 'S1', 'Power', 'Seed', 'Reach'), (.20, .78, 1, 1), True, False),
    'Rail': ('ADDITIVE', ('W0', 'W1', 'S0', 'S1', 'Age', 'Seed', 'Knots', 'Power'), (.34, .48, 1, 1), False, False),
    'Trail': ('ALPHA_COMPOSITE', ('W0', 'W1', 'A0', 'A1', 'S0', 'S1', 'Side', 'Fade', 'Heat'), None, False, False),
    'Streak': ('ADDITIVE', ('R', 'G', 'B', 'Shape'), None, False, False),
    'Flash': ('ADDITIVE', ('Kind', 'Age', 'Power', 'Seed', 'R', 'G', 'B', 'SunY', 'SunZ', 'Allow'), None, False, True),
    'Plume': ('ADDITIVE', ('R', 'G', 'B', 'Power', 'Seed'), None, True, False),
    'Arc': ('ADDITIVE', ('Power', 'Seed'), (.34, .48, 1, 1), True, False),
}


def build(k):
    add, code, vector, P, M = k['add'], k['code'], k['vector'], k['P'], k['M']
    for name, (blend, numbers, tint, timed, deep) in LOOKS.items():
        m = k['material']('M_Arms' + name, unlit=True, blend=getattr(u.BlendMode, 'BLEND_' + blend), two_sided=True)
        m.set_editor_property('disable_depth_test', deep)     # flashes fade against the scene by themselves
        pins = [('L', add(m, u.MaterialExpressionLocalPosition, -900, -200), '')]
        for i, n in enumerate(numbers):
            wide = n == 'Heat'
            e = add(m, u.MaterialExpressionPerInstanceCustomData3Vector if wide else u.MaterialExpressionPerInstanceCustomData, -900, 100 * i)
            e.set_editor_property('data_index', i)
            e.set_editor_property('const_default_value', u.LinearColor(0, 0, 0, 0) if wide else 0.0)
            pins.append((n, e, ''))
        if tint:
            pins.append(('Tint', vector(m, 'Tint', tint, 1200), 'RGB'))
        if timed:
            pins.append(('Time', add(m, u.MaterialExpressionTime, -900, 1400), ''))
        if deep:
            pins.append(('SceneZ', add(m, u.MaterialExpressionSceneDepth, -900, 1500), ''))
            pins.append(('PixelZ', add(m, u.MaterialExpressionPixelDepth, -900, 1600), ''))
        with open(os.path.join(FX, f'Arms{name}.hlsl')) as f:
            text = f.read()
        c = code(m, text, pins, 3, ('Alpha',) if blend == 'ALPHA_COMPOSITE' else ())
        if not (M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR) or M.connect_material_property(c, 'return', P.MP_EMISSIVE_COLOR)):
            u.log_error(f'KESTREL could not finish M_Arms{name}')
        if blend == 'ALPHA_COMPOSITE':
            M.connect_material_property(c, 'Alpha', P.MP_OPACITY)
        k['finish'](m, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    u.log(f'KESTREL {len(LOOKS)} weapon materials done')
