"""Builds everything under /Game/Kestrel: textures, materials, meshes and the playable map.

Source files come from a neutral work folder (SPACEWAR_ART_WORK, default C:/SpaceWarArt), because
Unreal stores the source path inside each asset. Run parts with SPACEWAR_PARTS, for example materials,sounds,map.
"""
import os
import unreal as u

W = os.environ.get('SPACEWAR_ART_WORK', 'C:/SpaceWarArt').replace('\\', '/')
SKY = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'sky')
D = '/Game/Kestrel'
PARTS = os.environ.get('SPACEWAR_PARTS', 'materials,meshes,interior,sounds,map').split(',')
E = u.EditorAssetLibrary
M = u.MaterialEditingLibrary
T = u.AssetToolsHelpers.get_asset_tools()
P = u.MaterialProperty
ST = u.MaterialSamplerType


def lin(c):
    return [((x + .055) / 1.055) ** 2.4 if x > .04045 else x / 12.92 for x in c] + [1]


def bring_in(path, dest, name='', options=None):
    t = u.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = path, dest, name
    t.automated, t.replace_existing, t.save = True, True, False
    if options:
        t.options = options
    T.import_asset_tasks([t])
    return [u.load_asset(x) for x in t.imported_object_paths]


def texture(path, name, srgb, compression):
    full = f'{D}/Textures/{name}'
    if not E.does_asset_exist(full):
        bring_in(path, D + '/Textures', name)
    t = u.load_asset(full)
    t.set_editor_property('srgb', srgb)
    t.set_editor_property('compression_settings', compression)
    E.save_loaded_asset(t)
    return t


def material(name, unlit=False, blend=None, two_sided=False):
    full = f'{D}/Materials/{name}'
    if E.does_asset_exist(full):
        m = u.load_asset(full)                       # edit in place, so meshes keep their links
        M.delete_all_material_expressions(m)
    else:
        m = T.create_asset(name, D + '/Materials', u.Material, u.MaterialFactoryNew())
    if unlit:
        m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    if blend:
        m.set_editor_property('blend_mode', blend)
    m.set_editor_property('two_sided', two_sided)
    return m


def finish(m, *usages):
    for use in usages:
        M.set_base_material_usage(m, use)
    M.recompile_material(m)
    E.save_loaded_asset(m)
    return m


def add(m, cls, x=-900, y=0):
    return M.create_material_expression(m, cls, x, y)


def scalar(m, name, value, y=0):
    e = add(m, u.MaterialExpressionScalarParameter, -900, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', float(value))
    return e


def vector(m, name, value, y=0):
    e = add(m, u.MaterialExpressionVectorParameter, -900, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', u.LinearColor(*value))
    return e


def code(m, text, inputs, out=3, extra=()):
    """Custom HLSL node. inputs: [(name, expression, output pin)]"""
    c = add(m, u.MaterialExpressionCustom, -350, 0)
    c.set_editor_property('code', text)
    kinds = {1: u.CustomMaterialOutputType.CMOT_FLOAT1, 2: u.CustomMaterialOutputType.CMOT_FLOAT2, 3: u.CustomMaterialOutputType.CMOT_FLOAT3}
    c.set_editor_property('output_type', kinds[out])
    pins = []
    for name, _, _ in inputs:
        i = u.CustomInput()
        i.set_editor_property('input_name', name)
        pins.append(i)
    c.set_editor_property('inputs', pins)
    outs = []
    for name in extra:
        o = u.CustomOutput()
        o.set_editor_property('output_name', name)
        o.set_editor_property('output_type', kinds[1])
        outs.append(o)
    c.set_editor_property('additional_outputs', outs)
    for name, e, pin in inputs:
        if not M.connect_material_expressions(e, pin, c, name):
            u.log_error(f'KESTREL could not connect {name}')
    return c


def sample(m, name, tex, kind, coord, y=0, mip0=False):
    e = add(m, u.MaterialExpressionTextureSampleParameter2D, -700, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('texture', tex)
    e.set_editor_property('sampler_type', kind)
    if mip0:
        e.set_editor_property('mip_value_mode', u.TextureMipValueMode.TMVM_MIP_LEVEL)
        e.set_editor_property('const_mip_value', 0)
    M.connect_material_expressions(coord, '', e, 'UVs')
    return e


def instance(name, parent, scalars=None, vectors=None, textures=None):
    full = f'{D}/Materials/MI_{name}'
    i = u.load_asset(full) if E.does_asset_exist(full) else T.create_asset('MI_' + name, D + '/Materials', u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    M.set_material_instance_parent(i, parent)
    for k, v in (textures or {}).items():
        M.set_material_instance_texture_parameter_value(i, k, v)
    for k, v in (scalars or {}).items():
        M.set_material_instance_scalar_parameter_value(i, k, float(v))
    for k, v in (vectors or {}).items():
        M.set_material_instance_vector_parameter_value(i, k, u.LinearColor(*v))
    E.save_loaded_asset(i)
    return i


SURFACE = '''
N1=(N1-NMean)/NDev*.16+.5; N2=(N2-NMean)/NDev*.16+.5; N3=(N3-NMean)/NDev*.16+.5;
float lum=dot(Col,float3(.33,.34,.33));
float big=saturate((N1-.46)/.24), mid=N2, fine=N3;
float chips=saturate((mid*.62+fine*.38-.50)/.06);
float edge=EdgeMask*saturate(chips+.16);
float spots=saturate((mid*.55+N1*.45-.70)/.03)*.7;
float Wr=saturate(max(edge,spots)*Wear);
float G=saturate((big*.65+saturate((mid-.5)/.3)*.35)*Grime);
float3 b=Tint*(1+(Rnd-.5)*2*Var)*(1+(lum-.5)*.25);
b=lerp(b,Tint*.30,G); b=lerp(b,WearCol,Wr);
RoughOut=clamp(RoughBase+(Rgh-.5)*.5+G*.22-Wr*.12+(fine-.5)*.06,.09,.95);
MetalOut=saturate(max(Wr*WearMetal,Metal));
return b;'''

# name: (texture set, colour, roughness, metal, size in metres, wear, grime, variation, worn colour)
SURFACES = {
    'White': ('Metal016', (.80, .79, .755), .52, 0, 1.4, .75, .45, .07, (.62, .60, .57)), 'Bone': ('Metal016', (.69, .675, .63), .56, 0, 1.4, .75, .55, .10, (.62, .60, .57)),
    'Tile': ('Metal016', (.70, .69, .66), .66, 0, 1.0, .45, .60, .16, (.34, .33, .32)), 'Grey': ('Metal027', (.33, .34, .355), .50, 0, 1.0, .70, .40, .10, (.62, .60, .57)),
    'Dark': ('Metal027', (.115, .12, .13), .55, 0, .8, .60, .30, .10, (.45, .44, .43)), 'Ochre': ('Metal016', (.72, .40, .10), .50, 0, 1.2, .80, .50, .10, (.62, .60, .57)),
    'Red': ('Metal016', (.52, .085, .06), .48, 0, 1.2, .80, .40, .10, (.62, .60, .57)), 'Bare': ('Metal050C', (.72, .715, .70), .34, 1, .7, .20, .35, .10, (.85, .84, .82)),
    'Steel': ('Metal046B', (.42, .415, .41), .42, 1, .8, .40, .40, .10, (.70, .69, .67)), 'Panel': ('Metal027', (.20, .205, .215), .58, 0, .5, .55, .22, .10, (.50, .49, .48)),
    'Frame': ('Metal016', (.52, .525, .51), .50, 0, .9, .70, .40, .04, (.62, .60, .57)), 'Rubber': ('Metal027', (.05, .05, .052), .74, 0, .6, 0, .1, 0, (.1, .1, .1)),
    'Stencil': ('Metal016', (.08, .082, .088), .62, 0, 1, 0, .3, 0, (.1, .1, .1)), 'StencilW': ('Metal016', (.78, .78, .75), .6, 0, 1, 0, .1, 0, (.1, .1, .1)),
    'StencilR': ('Metal016', (.62, .09, .06), .6, 0, 1, 0, .3, 0, (.1, .1, .1)), 'Pad': ('Metal027', (.045, .045, .048), .84, 0, .3, 0, .1, 0, (.1, .1, .1)),
    'Key': ('Metal027', (.13, .135, .14), .56, 0, .4, 0, .1, 0, (.1, .1, .1)), 'Glass': ('Metal027', (.03, .035, .045), .10, 0, 4, 0, 0, 0, (.1, .1, .1)),
    'Rock': ('Metal046B', (.30, .27, .24), .92, 0, .5, 0, .9, .25, (.1, .1, .1)),
}
GLOWS = {'Lamp': (1, .86, .66, 30), 'GlowAmber': (1, .55, .16, 5), 'GlowTeal': (.25, .95, .86, 4), 'GlowRed': (1, .1, .05, 5), 'GlowDrive': (.42, .70, 1, 34),
         'GlowWin': (1, .78, .48, 7), 'GlowHeat': (1, .17, .015, 3), 'GlowGreen': (.1, 1, .3, 20)}
EFFECTS = {'ShotPlayer': (1, .72, .32, 60), 'ShotRaider': (1, .06, .10, 60), 'Spark': (1, .42, .12, 40), 'Dust': (.55, .62, .70, .55), 'Drift': (1, .58, .18, 2.2)}


def build_materials():
    masks, normal, colour = u.TextureCompressionSettings.TC_MASKS, u.TextureCompressionSettings.TC_NORMALMAP, u.TextureCompressionSettings.TC_DEFAULT
    tx = {}
    for a in ('Metal016', 'Metal027', 'Metal046B', 'Metal050C'):
        for k, srgb, c in (('Color', True, colour), ('NormalDX', False, normal), ('Roughness', False, masks)):
            tx[a, k] = texture(f'{W}/tex/{a}/{a}_2K-JPG_{k}.jpg', f'T_{a}_{k}', srgb, c)
    screen = texture(f'{W}/screens/nav.png', 'T_Screen_Default', True, colour)
    nanite, inst = u.MaterialUsage.MATUSAGE_NANITE, u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES

    m = material('M_HardSurface')
    uv = add(m, u.MaterialExpressionTextureCoordinate, -1900)
    size = scalar(m, 'Scale', 1)
    div = add(m, u.MaterialExpressionDivide, -1700)
    M.connect_material_expressions(uv, '', div, 'A')
    M.connect_material_expressions(size, '', div, 'B')
    nscale = scalar(m, 'NoiseScale', 1, 100)
    nuv = add(m, u.MaterialExpressionMultiply, -1700, 200)
    M.connect_material_expressions(uv, '', nuv, 'A')
    M.connect_material_expressions(nscale, '', nuv, 'B')
    col = sample(m, 'Color', tx['Metal016', 'Color'], ST.SAMPLERTYPE_COLOR, div, 0)
    nrm = sample(m, 'Normal', tx['Metal016', 'NormalDX'], ST.SAMPLERTYPE_NORMAL, div, 250)
    rgh = sample(m, 'Rough', tx['Metal016', 'Roughness'], ST.SAMPLERTYPE_MASKS, div, 500)
    noise = []
    for i, k in enumerate((.21, 1.9, 6.3)):
        mul = add(m, u.MaterialExpressionMultiply, -1450, 800 + 250 * i)
        mul.set_editor_property('const_b', k)
        M.connect_material_expressions(nuv, '', mul, 'A')
        noise.append(sample(m, f'Noise{i}', tx['Metal046B', 'Roughness'], ST.SAMPLERTYPE_MASKS, mul, 800 + 250 * i))
    vc = add(m, u.MaterialExpressionVertexColor, -900, 1600)
    pins = [('Col', col, 'RGB'), ('Rgh', rgh, 'R'), ('N1', noise[0], 'R'), ('N2', noise[1], 'R'), ('N3', noise[2], 'R'), ('EdgeMask', vc, 'R'), ('Rnd', vc, 'G'),
            ('Tint', vector(m, 'Tint', (.6, .6, .58, 1), 1700), 'RGB'), ('WearCol', vector(m, 'WearCol', (.34, .32, .29, 1), 1900), 'RGB')]
    for i, (k, v) in enumerate((('RoughBase', .52), ('Metal', 0), ('Wear', .7), ('Grime', .45), ('Var', .07), ('WearMetal', 1))):
        pins.append((k, scalar(m, k, v, 2100 + 90 * i), ''))
    stats = eval(open(f'{W}/tex/noise.txt').read())
    c = code(m, SURFACE.replace('NMean', str(stats[0])).replace('NDev', str(stats[1])), pins, 3, ('RoughOut', 'MetalOut'))
    M.connect_material_property(c, '', P.MP_BASE_COLOR) or M.connect_material_property(c, 'return', P.MP_BASE_COLOR)
    M.connect_material_property(c, 'RoughOut', P.MP_ROUGHNESS)
    M.connect_material_property(c, 'MetalOut', P.MP_METALLIC)
    M.connect_material_property(nrm, 'RGB', P.MP_NORMAL)
    finish(m, nanite, inst)
    for n, (a, tint, rough, metal, metres, wear, grime, var, worn) in SURFACES.items():
        args = dict(RoughBase=rough, Metal=metal, Scale=metres, Wear=wear, Grime=grime, Var=var, WearMetal=0 if n in ('Tile', 'Rock') else 1)
        maps = {'Color': tx[a, 'Color'], 'Normal': tx[a, 'NormalDX'], 'Rough': tx[a, 'Roughness']}
        colours = {'Tint': lin(tint), 'WearCol': lin(worn)}
        instance(n, m, args, colours, maps)
        instance('Ship_' + n, m, dict(args, NoiseScale=.22, Wear=wear * .55, Grime=grime * 1.1), colours, maps)   # seen from far away
        instance('Room_' + n, m, dict(args, NoiseScale=.6, Wear=wear * .30, Grime=grime * .8), colours, maps)      # looked after indoors

    m = material('M_Glow', unlit=True)
    c = code(m, 'return Tint*Strength;', [('Tint', vector(m, 'Tint', (1, 1, 1, 1)), 'RGB'), ('Strength', scalar(m, 'Strength', 5, 200), '')])
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    finish(m, nanite, inst)
    for n, v in {**GLOWS, **EFFECTS}.items():
        instance(n, m, {'Strength': v[3]}, {'Tint': lin(v[:3])})

    m = material('M_Screen')
    img = sample(m, 'Image', screen, ST.SAMPLERTYPE_COLOR, add(m, u.MaterialExpressionTextureCoordinate, -1200))
    c = code(m, 'return Image*Strength;', [('Image', img, 'RGB'), ('Strength', scalar(m, 'Strength', 7, 300), '')])
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    for value, prop, y in ((.22, P.MP_ROUGHNESS, 400), (.004, P.MP_BASE_COLOR, 500), (.12, P.MP_SPECULAR, 600)):
        k = add(m, u.MaterialExpressionConstant, -300, y)
        k.set_editor_property('r', value)
        M.connect_material_property(k, '', prop)
    finish(m)

    additive = u.BlendMode.BLEND_ADDITIVE
    cam, nor, tim = u.MaterialExpressionCameraVectorWS, u.MaterialExpressionPixelNormalWS, u.MaterialExpressionTime
    hash_fn = 'struct H{float h(float3 p){p=frac(p*.1031);p+=dot(p,p.zyx+31.32);return frac((p.x+p.y)*p.z);}float n(float3 p){float3 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(lerp(h(i),h(i+float3(1,0,0)),f.x),lerp(h(i+float3(0,1,0)),h(i+float3(1,1,0)),f.x),f.y),lerp(lerp(h(i+float3(0,0,1)),h(i+float3(1,0,1)),f.x),lerp(h(i+float3(0,1,1)),h(i+float3(1,1,1)),f.x),f.y),f.z);}float f(float3 p){return n(p)*.5+n(p*2.1)*.27+n(p*4.3)*.15+n(p*8.7)*.08;}};H K;'

    def flame(name):
        m = material(name, unlit=True, blend=additive, two_sided=True)
        text = hash_fn + '''float t=saturate(-L.x/1000.); float e=abs(dot(normalize(N),normalize(V)));
float core=pow(e,3.2), body=pow(e,1.4); float fl=K.f(float3(L.x*.004+Time*9,L.yz*.02));
float dia=pow(saturate(.5+.5*cos(t*34.)),6)*exp(-t*3.2)*.9; float fade=pow(1-t,1.7)*smoothstep(0,.02,t+.01);
return (Tint*body*(.35+.9*fl)*2.2+lerp(Tint,1,.75)*core*(1.6+dia*5))*fade*Strength*(.15+Power);'''
        c = code(m, text, [('L', add(m, u.MaterialExpressionLocalPosition, -900, 0), ''), ('N', add(m, nor, -900, 120), ''), ('V', add(m, cam, -900, 240), ''), ('Time', add(m, tim, -900, 360), ''),
                           ('Tint', vector(m, 'Tint', (.10, .32, 1, 1), 480), 'RGB'), ('Power', scalar(m, 'Power', 1, 640), ''), ('Strength', scalar(m, 'Strength', 7, 740), '')])
        M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
        return finish(m)
    f = flame('M_Flame')
    instance('FlameRaider', f, {'Power': .9, 'Strength': 6}, {'Tint': (1, .10, .03, 1)})

    m = material('M_Burst', unlit=True, blend=additive)
    text = hash_fn + '''float e=abs(dot(normalize(N),normalize(V))); float q=K.f(normalize(N)*3.2+Age*1.6); float hot=exp(-Age*7.);
float cloud=saturate((q-.25-Age*.45)*3.)*pow(e,1.1); float ring=pow(1-e,4.)*saturate(1-Age*1.5)*.6;
return (lerp(Tint*float3(1,.55,.4),Tint,saturate(q*1.6-.3))*cloud*(5*(1-Age)*(1-Age))+lerp(Tint,1,.45)*pow(e,2.5)*hot*16+Tint*ring)*(1-Age)*2.;'''
    c = code(m, text, [('N', add(m, nor, -900, 0), ''), ('V', add(m, cam, -900, 120), ''), ('Age', scalar(m, 'Age', 0, 240), ''), ('Tint', vector(m, 'Tint', (1, .5, .2, 1), 340), 'RGB')])
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    finish(m)

    def halo(name, text, tint, strength):
        m = material(name, unlit=True, blend=additive)
        c = code(m, hash_fn + text, [('N', add(m, nor, -900, 0), ''), ('V', add(m, cam, -900, 120), ''), ('Time', add(m, tim, -900, 240), ''),
                                     ('Tint', vector(m, 'Tint', tint, 340), 'RGB'), ('Strength', scalar(m, 'Strength', strength, 500), '')])
        M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
        return finish(m)
    g = halo('M_Halo', 'float e=abs(dot(normalize(N),normalize(V))); return Tint*Strength*(pow(e,5)*.9+pow(e,40)*6);', (1, .2, .12, 1), 8)
    instance('Telegraph', g, {'Strength': 9}, {'Tint': (1, .10, .08, 1)})
    # An impact parameter view of the sphere: b is how far from the centre the line of sight passes.
    halo('M_PlumbHalo', '''float e=abs(dot(normalize(N),normalize(V))); float b=sqrt(saturate(1-e*e)); float3 d=normalize(N);
float swirl=K.f(float3(d.xy*3.+Time*.05,d.z*9.-Time*.2)); float ring=exp(-pow((b-.17)/.018,2))*5.+exp(-pow((b-.23)/.05,2))*.7;
float glow=pow(saturate(1-b),5)*.55*(.5+swirl); return (Tint*glow+lerp(Tint,1,.55)*ring*(.6+swirl))*Strength*smoothstep(.10,.16,b);''', (1, .50, .20, 1), 5)
    m = material('M_PlumbCore', unlit=True)
    c = code(m, 'float e=abs(dot(normalize(N),normalize(V))); return float3(1,.55,.25)*pow(1-e,6)*9;', [('N', add(m, nor, -900, 0), ''), ('V', add(m, cam, -900, 120), '')])
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    finish(m)
    m = material('M_Sun', unlit=True)
    c = code(m, 'float e=abs(dot(normalize(N),normalize(V))); return float3(1,.90,.76)*(.45+.55*pow(e,.5))*900;', [('N', add(m, nor, -900, 0), ''), ('V', add(m, cam, -900, 120), '')])
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    finish(m)

    m = material('M_SkyPaint', unlit=True)
    pins = [('UV', add(m, u.MaterialExpressionTextureCoordinate, -900, -200), '')]
    for i, (k, v) in enumerate((('Seed', 12), ('Obs', (4.5, 1.5, -.25, 1)), ('Arms', 4), ('Dust', 1), ('Peak', 4.2), ('Haze', .14), ('GasGain', .12), ('NebDir', (.4, .9, .16, 1)), ('NebRad', .42),
                                ('NebIn', (.28, .60, .69, 1)), ('NebOut', (.90, .24, .27, 1)), ('Neb2Dir', (-.6, -.5, .3, 1)), ('Neb2Rad', 0), ('NebGain', .05))):
        pins.append((k, vector(m, k, v, 120 * i), 'RGB') if isinstance(v, tuple) else (k, scalar(m, k, v, 120 * i), ''))
    c = code(m, open(f'{SKY}/SeededSky.hlsl').read(), pins)
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    finish(m)

    m = material('M_PlanetPaint', unlit=True)
    pins = [('UV', add(m, u.MaterialExpressionTextureCoordinate, -900, -200), '')]
    for i, (k, v) in enumerate((('Pass', 0), ('Seed', 5), ('Sea', .5), ('Ice', 1), ('Clouds', .5), ('City', 1), ('Deep', (.006, .022, .055, 1)), ('Shallow', (.02, .13, .15, 1)),
                                ('Lush', (.045, .075, .022, 1)), ('Arid', (.26, .17, .085, 1)), ('Rock', (.12, .10, .085, 1)))):
        pins.append((k, vector(m, k, v, 120 * i), 'RGB') if isinstance(v, tuple) else (k, scalar(m, k, v, 120 * i), ''))
    c = code(m, open(f'{SKY}/PlanetPaint.hlsl').read(), pins)
    M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR)
    finish(m)

    black = texture(f'{W}/screens/black.png', 'T_Black', False, colour)

    def traced(name, file, extra):
        m = material(name, unlit=True, blend=u.BlendMode.BLEND_ALPHA_COMPOSITE, two_sided=name == 'M_Ring')
        m.set_editor_property('disable_depth_test', False)
        local = add(m, u.MaterialExpressionLocalPosition, -1500, 0)
        size = scalar(m, 'Size', 1, 60)
        big = add(m, u.MaterialExpressionMultiply, -1200, 0)
        M.connect_material_expressions(local, '', big, 'A')
        M.connect_material_expressions(size, '', big, 'B')
        pins = [('L', big, ''), ('Eye', vector(m, 'Eye', (-2, 0, 0, 1), 200), 'RGB'), ('SunDir', vector(m, 'SunDir', (1, 0, 0, 1), 320), 'RGB'), ('SunPower', scalar(m, 'SunPower', 17, 440), '')] + extra(m)
        c = code(m, open(f'{SKY}/{file}').read(), pins, 3, ('Alpha',))
        M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR) or M.connect_material_property(c, 'return', P.MP_EMISSIVE_COLOR)
        M.connect_material_property(c, 'Alpha', P.MP_OPACITY)
        finish(m)

    def planet_pins(m):
        out = []
        for i, k in enumerate(('Surf', 'Aux')):
            e = add(m, u.MaterialExpressionTextureObjectParameter, -900, 600 + 200 * i)
            e.set_editor_property('parameter_name', k)
            e.set_editor_property('texture', black)
            e.set_editor_property('sampler_type', ST.SAMPLERTYPE_LINEAR_COLOR)
            out.append((k, e, ''))
        out.append(('AirColor', vector(m, 'AirColor', (.18, .42, 1, 1), 1000), 'RGB'))
        for i, (k, v) in enumerate((('Air', .0065), ('AirDensity', 11), ('Lights', 1.1), ('RingOn', 1))):
            out.append((k, scalar(m, k, v, 1100 + 100 * i), ''))
        return out
    traced('M_Planet', 'Planet.hlsl', planet_pins)
    traced('M_Ring', 'Ring.hlsl', lambda m: [('Tint', vector(m, 'Tint', (.62, .55, .47, 1), 600), 'RGB'), ('Seed', scalar(m, 'Seed', 3, 720), '')])

    # The dome turns with the sky, so directions are read in its own space.
    m = material('M_SkySeeded', unlit=True, two_sided=True)
    m.set_editor_property('is_sky', True)
    local = add(m, u.MaterialExpressionLocalPosition, -1500, 600)
    stars = code(m, open(f'{SKY}/Stars.hlsl').read().replace('-normalize(V)', 'normalize(V)'), [('V', local, ''), ('Seed', scalar(m, 'Seed', 12, 100), ''), ('StarGain', scalar(m, 'StarGain', .34, 200), '')])
    where = code(m, 'float3 d=normalize(V); return float2(atan2(d.y,-d.x)/6.2831853+.5, acos(clamp(d.z,-1,1))/3.14159265);', [('V', local, '')], 2)
    gas = sample(m, 'Gas', screen, ST.SAMPLERTYPE_COLOR, where, 600, mip0=True)
    black = texture(f'{W}/screens/black.png', 'T_Black', False, colour)
    gas.set_editor_property('texture', black)
    gas.set_editor_property('sampler_type', ST.SAMPLERTYPE_LINEAR_COLOR)
    both = add(m, u.MaterialExpressionAdd, -150, 200)
    M.connect_material_expressions(stars, '', both, 'A')
    M.connect_material_expressions(gas, 'RGB', both, 'B')
    M.connect_material_property(both, '', P.MP_EMISSIVE_COLOR)
    finish(m)
    u.log('KESTREL materials done')


def mesh_options(normals=True):
    o = u.FbxImportUI()
    o.import_mesh, o.import_as_skeletal, o.import_materials, o.import_textures = True, False, False, False
    o.mesh_type_to_import, o.automated_import_should_detect_type = u.FBXImportType.FBXIT_STATIC_MESH, False
    d = o.static_mesh_import_data
    d.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    d.vertex_color_import_option = u.VertexColorImportOption.REPLACE
    d.combine_meshes, d.auto_generate_collision, d.generate_lightmap_u_vs, d.build_nanite = False, False, False, True
    return o


def dress(a, look=''):
    """Point every material slot at the matching asset."""
    name = a.get_name()
    special = {'Ring': 'M_Ring', 'Flame': 'M_Flame', 'Shot': 'MI_ShotPlayer', 'Glow': 'M_Halo', 'Mote': 'MI_Dust'}
    slots = list(a.static_materials)
    for slot in slots:
        k = str(slot.material_slot_name)
        path = f"{D}/Materials/{special.get(k, 'MI_' + (look if k in SURFACES else '') + k)}"
        if k.startswith('Screen_'):
            path = D + '/Materials/M_Screen'
        if E.does_asset_exist(path):
            slot.set_editor_property('material_interface', u.load_asset(path))
        else:
            u.log_warning(f'KESTREL no material for {name} slot {k}')
    a.set_editor_property('static_materials', slots)   # all at once: each change rebuilds the mesh


def import_meshes(fbx, dest, look='', walkable=False):
    for a in bring_in(f'{W}/fbx/{fbx}.fbx', dest, '', mesh_options()):
        if not isinstance(a, u.StaticMesh):
            continue
        name = a.get_name()
        dress(a, look)
        plain = name.endswith('_Text') or name.startswith(('SM_Flame', 'SM_Glow', 'SM_Shot', 'SM_Mote', 'SM_Ring', 'SM_Screen'))
        ns = a.get_editor_property('nanite_settings')
        ns.enabled = not plain
        if walkable:
            a.get_editor_property('body_setup').set_editor_property('collision_trace_flag', u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            ns.fallback_percent_triangles = 1.0   # feet collide with the full shape
        a.set_editor_property('nanite_settings', ns)
        E.save_loaded_asset(a)
        b = a.get_bounding_box()
        u.log(f'KESTREL mesh {name} size {(b.max.x-b.min.x)/100:.1f} x {(b.max.y-b.min.y)/100:.1f} x {(b.max.z-b.min.z)/100:.1f} m')


def dress_all():
    """Point existing meshes at their materials again, without importing them."""
    for path in E.list_assets(D + '/Meshes') + E.list_assets(D + '/Interior'):
        a = u.load_asset(path)
        if isinstance(a, u.StaticMesh):
            dress(a, 'Ship_' if a.get_name().startswith('SM_Kestrel') else 'Room_' if a.get_name().startswith('SM_Int_') else '')
            E.save_loaded_asset(a, False)
    u.log('KESTREL meshes dressed')


def build_sounds():
    for file in sorted(os.listdir(f'{W}/sounds')):
        if file.endswith('.wav'):
            a = bring_in(f'{W}/sounds/{file}', D + '/Sounds', file[:-4])[0]
            a.set_editor_property('looping', file[:-4] in ('S_Engine', 'S_Room'))
            E.save_loaded_asset(a)
    u.log('KESTREL sounds done')


def build_map():
    path = D + '/Maps/L_Site'
    if E.does_asset_exist(path):
        E.delete_asset(path)
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    levels.new_level(path)
    u.get_editor_subsystem(u.EditorActorSubsystem).spawn_actor_from_class(u.PlayerStart, u.Vector(0, 0, 0))
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_world_settings()
    world.set_editor_property('default_game_mode', u.load_class(None, '/Script/Spacewar.SwSiteGameMode'))
    world.set_editor_property('global_gravity_set', True)
    world.set_editor_property('global_gravity_z', -980.0)
    world.set_editor_property('force_no_precomputed_lighting', True)
    levels.save_current_level()
    u.log('KESTREL map done')


if 'materials' in PARTS:
    build_materials()
if 'fx' in PARTS:
    import_meshes('SM_Fx', D + '/Meshes')
if 'meshes' in PARTS:
    import_meshes('SM_Kestrel', D + '/Meshes', look='Ship_')
    import_meshes('SM_Raider', D + '/Meshes')
    import_meshes('SM_Console', D + '/Meshes')
    import_meshes('SM_Fx', D + '/Meshes')
if 'interior' in PARTS:
    import_meshes('SM_Interior', D + '/Interior', look='Room_', walkable=True)
if 'dress' in PARTS:
    dress_all()
if 'sounds' in PARTS:
    build_sounds()
if 'map' in PARTS:
    build_map()
u.log('KESTREL all done')
