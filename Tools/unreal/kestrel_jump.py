"""Materials for the jump between stars: M_JumpStar, M_JumpVeil, M_JumpTunnel and M_JumpAmbient. SwJumpView.cpp draws with them.

Called by import_kestrel.py as kestrel_jump.build(globals()). The shading lives in Tools/fx/Jump*.hlsl. Another
content folder can be given for tests, which leaves /Game/Kestrel alone.
"""
import os
import unreal as u

FX = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'fx')

# name: (blend, drawn from inside, needs depth, parameters with their defaults). The names must match SwJumpView.cpp.
WHITE = (1, 1, 1, 1)
LOOKS = {
    'Star': ('ADDITIVE', False, False, (('Tint', WHITE), ('Glow', 1))),
    'Veil': ('ALPHA_COMPOSITE', True, True, (('From', WHITE), ('To', WHITE), ('Aim', WHITE), ('FlashTint', WHITE), ('Reach', 500), ('Spool', 0), ('Phase', 0), ('Flash', 0),
                                             ('Grain', 0), ('Travel', 0), ('Mix', 0), ('Shock', 0), ('Inside', 0))),
    'Tunnel': ('ALPHA_COMPOSITE', True, False, (('From', WHITE), ('To', WHITE), ('Bend', (0, 0, 0, 1)), ('Reach', 600), ('Travel', 0), ('Age', 0), ('Mix', 0), ('Grow', 0),
                                                ('Open', 0), ('Seed', 0), ('Power', 1))),
    'Ambient': (None, False, False, (('From', WHITE), ('To', WHITE), ('Reach', 720), ('Travel', 0), ('Mix', 0), ('Seed', 0), ('Power', 1))),
}


def text(name):
    parts = [] if name == 'Star' else ['JumpKit.hlsl']
    head = 'float2 Spot = Parameters.SvPosition.xy; float Frame = View.StateFrameIndexMod8;\n' if name == 'Veil' else ''
    for part in parts + [f'Jump{name}.hlsl']:
        with open(os.path.join(FX, part), encoding='utf-8') as f:
            head += f.read()
    return head


def eye(k, m):
    """The camera in the mesh's own space."""
    turn = k['add'](m, u.MaterialExpressionTransformPosition, -1200, -300)
    turn.set_editor_property('transform_source_type', u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    turn.set_editor_property('transform_type', u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    k['M'].connect_material_expressions(k['add'](m, u.MaterialExpressionCameraPositionWS, -1500, -300), '', turn, '')
    return turn


def build(k, folder=None):
    """k: globals() of import_kestrel.py. folder: content folder to use instead of the importer's own."""
    add, M, P = k['add'], k['M'], k['P']
    usual = k['D']
    k['D'] = folder or usual
    try:
        for name, (blend, around, deep, values) in LOOKS.items():
            m = k['material']('M_Jump' + name, unlit=True, blend=getattr(u.BlendMode, 'BLEND_' + blend) if blend else None, two_sided=True)
            m.set_editor_property('disable_depth_test', deep)    # the veil compares depths by itself
            m.set_editor_property('is_sky', name == 'Ambient')   # seen by the sky light, which lights the ship with it
            pins = [('L', add(m, u.MaterialExpressionLocalPosition, -900, -200), '')]
            if around:
                pins.append(('C', eye(k, m), ''))
            if deep:
                pins += [('SceneZ', add(m, u.MaterialExpressionSceneDepth, -900, -120), ''), ('PixelZ', add(m, u.MaterialExpressionPixelDepth, -900, -60), '')]
            for i, (pin, v) in enumerate(values):
                pins.append((pin, k['vector'](m, pin, v, 120 * i), 'RGB') if isinstance(v, tuple) else (pin, k['scalar'](m, pin, v, 120 * i), ''))
            see_through = blend == 'ALPHA_COMPOSITE'
            c = k['code'](m, text(name), pins, 3, ('Alpha',) if see_through else ())
            if not (M.connect_material_property(c, '', P.MP_EMISSIVE_COLOR) or M.connect_material_property(c, 'return', P.MP_EMISSIVE_COLOR)):
                u.log_error(f'KESTREL could not finish M_Jump{name}')
            if see_through:
                M.connect_material_property(c, 'Alpha', P.MP_OPACITY)
            k['finish'](m)
    finally:
        k['D'] = usual
    u.log(f'KESTREL {len(LOOKS)} jump materials done')
