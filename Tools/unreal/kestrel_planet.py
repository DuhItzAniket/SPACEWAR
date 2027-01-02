"""Materials of the full-size planets: M_PlanetPaint (its maps) and M_Planet (globe and air), once for each kind of world, and M_Ring.

Called by import_kestrel.py as build(globals()). Another content folder can be given for tests, which
leaves /Game/Kestrel alone. The five pictures the ground and the clouds are made of up close come from
Tools/sky/planet_tiles.py and Tools/sky/world_tiles.py, which have to run once before this: they write them to the work folder.
"""
import os
import re
import unreal as u

TILES = {'Land': 'planet_land.png', 'Puff': 'planet_puff.png', 'Crater': 'planet_crater.png', 'Frost': 'planet_ice.png', 'Swirl': 'planet_swirl.png'}
# One pair of materials per WorldKind (StarSystem.h), in its order: the end of their names, and the pictures they read.
WORLDS = (('', ('Land', 'Puff')), ('RedGarden', ('Land', 'Puff')), ('Rust', ('Land', 'Puff', 'Crater')), ('Ice', ('Land', 'Puff', 'Frost')),
          ('GasGiant', ('Puff', 'Swirl')), ('Moon', ('Crater',)))
NUMBERS = (('Air', .0022), ('AirDensity', 88))     # height scale of the air in planet radii, and how dense it is


def text(folder, name):
    """One shader file with its includes pasted in, and theirs: custom nodes cannot include project files."""
    body = open(os.path.join(folder, name), encoding='utf-8').read()
    return re.sub(r'#include "([^"]+)"', lambda m: text(folder, m.group(1)), body)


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
        out.append((name, k['vector'](m, name, v, 120 * i), 'RGBA' if name == 'Shape' else 'RGB') if isinstance(v, tuple) else (name, k['scalar'](m, name, v, 120 * i), ''))
    return out


def tile(k, name, file):
    """A repeating picture of plain numbers: exact 8 bits, all sizes kept in memory because the shader picks the size itself."""
    path = f"{k['W']}/tex/{file}"
    if not os.path.exists(path):
        u.log_error(f'KESTREL {path} is missing. Run Tools/sky/planet_tiles.py and world_tiles.py first.')
    t = k['texture'](path, name, False, u.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP, fresh=os.path.exists(path))
    t.set_editor_property('mip_gen_settings', u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    t.set_editor_property('never_stream', True)
    k['E'].save_loaded_asset(t)
    return t


def traced(k, name, file, values, two_sided=False, maps=(), tiles=(), world=None):
    m = k['material'](name, unlit=True, blend=u.BlendMode.BLEND_ALPHA_COMPOSITE, two_sided=two_sided)
    m.set_editor_property('disable_depth_test', False)
    wires = [('Way', sight(k, m), '')] + pins(k, m, (('Eye', (-2, 0, 0, 1)), ('Alt', 1), ('SunDir', (1, 0, 0, 1)), ('SunPower', 21), ('SunTint', (1, 1, 1, 1))) + values)
    black = k['texture'](f"{k['W']}/screens/black.png", 'T_Black', False, u.TextureCompressionSettings.TC_DEFAULT)
    for i, (pin, picture) in enumerate([(pin, black) for pin in maps] + list(tiles)):
        e = k['add'](m, u.MaterialExpressionTextureObjectParameter, -900, 1500 + 200 * i)
        e.set_editor_property('parameter_name', pin)
        e.set_editor_property('texture', picture)
        e.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        wires.append((pin, e, ''))
    c = k['code'](m, ('' if world is None else f'#define WORLD {world}\n') + text(k['SKY'], file), wires, 3, ('Alpha',))
    M, P = k['M'], u.MaterialProperty
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR) or M.connect_material_property(c, 'return', P.MP_EMISSIVE_COLOR)
    M.connect_material_property(c, 'Alpha', P.MP_OPACITY)
    return k['finish'](m)


def paint(k, kind, name):
    m = k['material']('M_PlanetPaint' + name, unlit=True)
    wires = [('UV', k['add'](m, u.MaterialExpressionTextureCoordinate, -900, -200), '')]
    wires += pins(k, m, (('Pass', 0), ('Seed', 5), ('Sea', .5), ('Ice', 1), ('Clouds', .5), ('City', 1), ('Deep', (.006, .022, .055, 1)), ('Shallow', (.02, .13, .15, 1)),
                         ('Lush', (.045, .075, .022, 1)), ('Arid', (.26, .17, .085, 1)), ('Rock', (.12, .10, .085, 1)), ('Shape', (0, 0, 0, 0))))
    c = k['code'](m, f'#define WORLD {kind}\n' + text(k['SKY'], 'PlanetPaint.hlsl'), wires)
    k['M'].connect_material_property(c, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    return k['finish'](m)


def build(k, folder=None):
    """k: globals() of import_kestrel.py. folder: content folder to use instead of the importer's own."""
    usual = k['D']
    k['D'] = folder or usual
    try:
        air = (('AirColor', (.18, .42, 1, 1)),) + NUMBERS
        black = k['texture'](f"{k['W']}/screens/black.png", 'T_Black', False, u.TextureCompressionSettings.TC_DEFAULT)
        pictures = {pin: tile(k, 'T_Planet' + pin, file) for pin, file in TILES.items()}
        for kind, (name, used) in enumerate(WORLDS):
            paint(k, kind, name)
            # The shader names every picture, also those a world never looks at: these get a black dot instead of 22 MB.
            named = used if kind < 2 else ('Land', 'Puff', 'Swirl') if kind == 4 else ('Land', 'Puff', 'Crater', 'Frost')
            traced(k, 'M_Planet' + name, 'Planet.hlsl', air + (('Lights', 1.1), ('RingOn', 1), ('RingSeed', 3), ('Shape', (0, 0, 0, 0))), maps=('Surf', 'Aux'),
                   tiles=tuple((pin, pictures[pin] if pin in used else black) for pin in named), world=kind)
        traced(k, 'M_Ring', 'Ring.hlsl', air + (('Tint', (.62, .55, .47, 1)), ('Seed', 3)), two_sided=True)
    finally:
        k['D'] = usual
    u.log('KESTREL planet done')
