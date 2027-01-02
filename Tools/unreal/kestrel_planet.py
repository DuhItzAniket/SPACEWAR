"""Materials of the full-size planet: M_PlanetPaint (its maps), M_Planet (globe and air) and M_Ring.

Called by import_kestrel.py as build(globals()). Another content folder can be given for tests, which
leaves /Game/Kestrel alone.
"""
import os
import re
import unreal as u

NUMBERS = (('Air', .0022), ('AirDensity', 88))     # height scale of the air in planet radii, and how dense it is


def text(folder, name):
    """One shader file with its includes pasted in: custom nodes cannot include project files."""
    body = open(os.path.join(folder, name), encoding='utf-8').read()
    return re.sub(r'#include "([^"]+)"', lambda m: open(os.path.join(folder, m.group(1)), encoding='utf-8').read(), body)


def sight(k, m):
    """Direction of sight in the planet's own axes, which are the site's axes."""
    e = k['add'](m, u.MaterialExpressionCameraVectorWS, -1700, -200)
    back = k['add'](m, u.MaterialExpressionMultiply, -1500, -200)
    back.set_editor_property('const_b', -1.0)
    k['M'].connect_material_expressions(e, '', back, 'A')
    turn = k['add'](m, u.MaterialExpressionTransform, -1300, -200)
    turn.set_editor_property('transform_source_type', u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
    turn.set_editor_property('transform_type', u.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    k['M'].connect_material_expressions(back, '', turn, '')
    return turn


def pins(k, m, values):
    out = []
    for i, (name, v) in enumerate(values):
        out.append((name, k['vector'](m, name, v, 120 * i), 'RGB') if isinstance(v, tuple) else (name, k['scalar'](m, name, v, 120 * i), ''))
    return out


def traced(k, name, file, values, two_sided=False, maps=()):
    m = k['material'](name, unlit=True, blend=u.BlendMode.BLEND_ALPHA_COMPOSITE, two_sided=two_sided)
    m.set_editor_property('disable_depth_test', False)
    wires = [('Way', sight(k, m), '')] + pins(k, m, (('Eye', (-2, 0, 0, 1)), ('Alt', 1), ('SunDir', (1, 0, 0, 1)), ('SunPower', 21)) + values)
    for i, pin in enumerate(maps):
        e = k['add'](m, u.MaterialExpressionTextureObjectParameter, -900, 1500 + 200 * i)
        e.set_editor_property('parameter_name', pin)
        e.set_editor_property('texture', k['texture'](f"{k['W']}/screens/black.png", 'T_Black', False, u.TextureCompressionSettings.TC_DEFAULT))
        e.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        wires.append((pin, e, ''))
    c = k['code'](m, text(k['SKY'], file), wires, 3, ('Alpha',))
    M, P = k['M'], u.MaterialProperty
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR) or M.connect_material_property(c, 'return', P.MP_EMISSIVE_COLOR)
    M.connect_material_property(c, 'Alpha', P.MP_OPACITY)
    return k['finish'](m)


def paint(k):
    m = k['material']('M_PlanetPaint', unlit=True)
    wires = [('UV', k['add'](m, u.MaterialExpressionTextureCoordinate, -900, -200), '')]
    wires += pins(k, m, (('Pass', 0), ('Seed', 5), ('Sea', .5), ('Ice', 1), ('Clouds', .5), ('City', 1), ('Deep', (.006, .022, .055, 1)), ('Shallow', (.02, .13, .15, 1)),
                         ('Lush', (.045, .075, .022, 1)), ('Arid', (.26, .17, .085, 1)), ('Rock', (.12, .10, .085, 1))))
    c = k['code'](m, text(k['SKY'], 'PlanetPaint.hlsl'), wires)
    k['M'].connect_material_property(c, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    return k['finish'](m)


def build(k, folder=None):
    """k: globals() of import_kestrel.py. folder: content folder to use instead of the importer's own."""
    usual = k['D']
    k['D'] = folder or usual
    try:
        paint(k)
        air = (('AirColor', (.18, .42, 1, 1)),) + NUMBERS
        traced(k, 'M_Planet', 'Planet.hlsl', air + (('Lights', 1.1), ('RingOn', 1), ('RingSeed', 3)), maps=('Surf', 'Aux'))
        traced(k, 'M_Ring', 'Ring.hlsl', air + (('Tint', (.62, .55, .47, 1)), ('Seed', 3)), two_sided=True)
    finally:
        k['D'] = usual
    u.log('KESTREL planet done')
