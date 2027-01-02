"""Materials for everything that breaks: gas, flashes, sparks and torn hot metal. SwWreckView.cpp draws with them.

Called by import_kestrel.py with its own helpers: kestrel_wreck.build(globals()). The shader text lives in Tools/fx.
The numbers given to own() are places in each instance's custom data and must match SwWreckView.cpp.
"""
import os
import unreal as u

FX = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'fx')


def shader(name):
    with open(os.path.join(FX, 'WreckNoise.hlsl')) as a, open(os.path.join(FX, name + '.hlsl')) as b:
        return a.read() + b.read()


def build(k):
    material, finish, add, code, scalar, vector, instance = (k[n] for n in ('material', 'finish', 'add', 'code', 'scalar', 'vector', 'instance'))
    lib, prop = k['M'], k['P']
    nanite, inst = u.MaterialUsage.MATUSAGE_NANITE, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
    over, glow = u.BlendMode.BLEND_ALPHA_COMPOSITE, u.BlendMode.BLEND_ADDITIVE   # gas hides what is behind it, light only adds

    def own(m, index, default=0.0):
        e = add(m, u.MaterialExpressionPerInstanceCustomData, -900, 60 * index)
        e.set_editor_property('data_index', index)
        e.set_editor_property('const_default_value', float(default))
        return e

    def own3(m, index):
        e = add(m, u.MaterialExpressionPerInstanceCustomData3Vector, -900, 60 * index)
        e.set_editor_property('data_index', index)
        e.set_editor_property('const_default_value', u.LinearColor(3, 0, 0, 0))
        return e

    def local(m):
        return ('L', add(m, u.MaterialExpressionLocalPosition, -900, -120), '')

    def sunlight(m, direction=True):
        pins = [('SunPower', scalar(m, 'SunPower', 2.6, 900), '')]
        return pins + ([('SunDir', vector(m, 'SunDir', (-.62, -.58, .53, 1), 1000), 'RGB')] if direction else [])

    def depth(m):
        return [('SceneZ', add(m, u.MaterialExpressionSceneDepth, -900, 1200), ''), ('PixelZ', add(m, u.MaterialExpressionPixelDepth, -900, 1300), '')]

    def light(m, c, see_through):
        lib.connect_material_property(c, '', prop.MP_EMISSIVE_COLOR) or lib.connect_material_property(c, 'return', prop.MP_EMISSIVE_COLOR)
        if see_through:
            lib.connect_material_property(c, 'Alpha', prop.MP_OPACITY)
        finish(m, inst)

    # The big volumes. Only their far side is drawn and the scene depth ends the march, so the depth test is off.
    m = material('M_WreckBlast', unlit=True, blend=over, two_sided=True)
    m.set_editor_property('disable_depth_test', True)
    text = 'float2 Spot = Parameters.SvPosition.xy; float Frame = View.StateFrameIndexMod8;\n' + shader('WreckBlast')
    pins = [local(m), ('Age', own(m, 0), ''), ('Seed', own(m, 1), ''), ('Density', own(m, 2), ''), ('Temp', own(m, 3), ''), ('Eye', own3(m, 4), ''), ('Dust', own(m, 7), '')]
    light(m, code(m, text, pins + depth(m) + sunlight(m), 3, ('Alpha',)), True)

    m = material('M_WreckGas', unlit=True, blend=over, two_sided=True)
    text = 'float Gap = SceneZ - PixelZ;\n' + shader('WreckGas')
    pins = [local(m), ('Age', own(m, 0), ''), ('Seed', own(m, 1), ''), ('Density', own(m, 2), ''), ('Heat', own(m, 3), ''), ('Sun', own3(m, 4), ''), ('Kind', own(m, 7), ''), ('Tilt', own(m, 8, 1), ''),
            ('Clock', own(m, 9), ''), ('Size', own(m, 10, 100), '')]
    light(m, code(m, text, pins + depth(m) + sunlight(m, False), 3, ('Alpha',)), True)

    m = material('M_WreckShell', unlit=True, blend=glow, two_sided=True)
    pins = [local(m), ('Age', own(m, 0), ''), ('Seed', own(m, 1), ''), ('Strength', own(m, 2), ''), ('Eye', own3(m, 3), '')]
    light(m, code(m, 'float Alpha;\n' + shader('WreckShell'), pins + sunlight(m)), False)

    m = material('M_WreckGlare', unlit=True, blend=glow, two_sided=True)
    pins = [local(m), ('Strength', own(m, 0), ''), ('Seed', own(m, 1), ''), ('Temp', own(m, 2, 4), ''), ('Rays', own(m, 3), '')]
    light(m, code(m, 'float Alpha;\n' + shader('WreckGlare'), pins), False)

    m = material('M_WreckSpark', unlit=True, blend=glow)
    light(m, code(m, shader('WreckSpark'), [local(m), ('Temp', own(m, 0), ''), ('Bright', own(m, 1), ''), ('Ice', own(m, 2), '')]), False)

    # Torn metal: M_WreckHot on the big sections (Heat is set on each), M_WreckShard on the flying plates (heat per instance,
    # strongest at the far ends of the plate).
    def torn(name, heat, seed, edge, *usages):
        m = material(name)
        pins = lambda: [local(m), ('Seed', seed(m), ''), ('Grain', scalar(m, 'Grain', .02, 500), '')]
        c = code(m, shader('WreckHot'), pins() + [('Heat', heat(m), ''), ('Edge', scalar(m, 'Edge', edge, 600), '')])
        lib.connect_material_property(c, '', prop.MP_EMISSIVE_COLOR)
        c = code(m, shader('WreckScorch'), pins(), 3, ('RoughOut', 'MetalOut'))
        lib.connect_material_property(c, '', prop.MP_BASE_COLOR) or lib.connect_material_property(c, 'return', prop.MP_BASE_COLOR)
        lib.connect_material_property(c, 'RoughOut', prop.MP_ROUGHNESS)
        lib.connect_material_property(c, 'MetalOut', prop.MP_METALLIC)
        return finish(m, *usages)
    hot = torn('M_WreckHot', lambda m: scalar(m, 'Heat', 0, 300), lambda m: scalar(m, 'Seed', 0, 400), 0, nanite, inst)
    instance('WreckHot', hot)   # the name dress() looks for on a slot called WreckHot
    torn('M_WreckShard', lambda m: own(m, 0), lambda m: own(m, 1), 1, nanite, inst)
    u.log('KESTREL wreck materials done')
