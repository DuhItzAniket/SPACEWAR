import bpy, os
NG=1.0
SOOT=0
NC=1.0
TEX=os.path.join(os.environ.get('SPACEWAR_ART_WORK','C:/SpaceWarArt'),'tex')   # four CC0 sets from ambientcg.com
def img(a,k,data):
    p=os.path.join(TEX,a,f'{a}_2K-JPG_{k}.jpg'); im=bpy.data.images.load(p,check_existing=True); im.colorspace_settings.name='Non-Color' if data else 'sRGB'; return im
def lin(c): return tuple(((x+.055)/1.055)**2.4 if x>.04045 else x/12.92 for x in c)+(1,)
def surf(name,tex,tint,rough,metal,scale=1.2,wear=.6,wearcol=(.62,.60,.57),grime=.5,var=.10,nstr=.6,wearmetal=1.0):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; N=nt.nodes; L=nt.links
    b=N['Principled BSDF']; A=N.new
    vc=A('ShaderNodeVertexColor'); vc.layer_name='Col'; sep=A('ShaderNodeSeparateColor'); L.new(vc.outputs[0],sep.inputs[0])
    uv=A('ShaderNodeUVMap'); mp=A('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(1/scale,)*3; L.new(uv.outputs[0],mp.inputs[0])
    def t(k,data):
        n=A('ShaderNodeTexImage'); n.image=img(tex,k,data); L.new(mp.outputs[0],n.inputs[0]); return n
    r=t('Roughness',1); nr=t('NormalGL',1); col=t('Color',0)
    def math(op,a,b_=None,clamp=False):
        n=A('ShaderNodeMath'); n.operation=op; n.use_clamp=clamp
        for i,x in enumerate((a,b_)):
            if x is None: continue
            if isinstance(x,(int,float)): n.inputs[i].default_value=x
            else: L.new(x,n.inputs[i])
        return n.outputs[0]
    geo=A('ShaderNodeNewGeometry')
    def noise(sc,det=6,rough_=.6,vec=None,stretch=None):
        n=A('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=sc; n.inputs['Detail'].default_value=det; n.inputs['Roughness'].default_value=rough_
        q=A('ShaderNodeMapping'); q.inputs['Scale'].default_value=stretch or (1,1,1); L.new(geo.outputs['Position'],q.inputs[0]); L.new(q.outputs[0],n.inputs['Vector']); return n.outputs[0]
    def ramp(x,a,b_): return math('DIVIDE',math('SUBTRACT',x,a),b_-a,True)
    # wear: bevel faces plus chips broken up by noise
    chips=ramp(noise(26*NC,8,.7),.50,.60); edge=math('MULTIPLY',sep.outputs[0],math('ADD',chips,.18,True))
    spots=math('MULTIPLY',ramp(noise(9*NC,9,.72),.665,.69),.8)
    W=math('MULTIPLY',math('MAXIMUM',edge,spots),wear,True)
    G=math('MULTIPLY',math('ADD',math('MULTIPLY',ramp(noise(1.6*NG,7,.62),.44,.72),.8),math('MULTIPLY',ramp(noise(3*NG,6,.6,stretch=(.45,5,3) if NG<1 else (6,.55,1)),.55,.75),.6)),grime,True)
    if SOOT:   # exhaust staining builds up toward the stern, broken into streaks along the airflow
        sx=A('ShaderNodeSeparateXYZ'); L.new(geo.outputs['Position'],sx.inputs[0]); aft=ramp(math('MULTIPLY',sx.outputs[0],-1),16,46)
        G=math('ADD',G,math('MULTIPLY',math('MULTIPLY',aft,ramp(noise(.55,8,.66,stretch=(.16,1.5,1.5)),.34,.70)),.62),True)
    bw=A('ShaderNodeRGBToBW'); L.new(col.outputs[0],bw.inputs[0])
    detail=math('ADD',math('MULTIPLY',math('SUBTRACT',bw.outputs[0],.5),.25),1.0)
    rv=math('ADD',math('MULTIPLY',math('SUBTRACT',sep.outputs[1],.5),var*2),1.0); k=math('MULTIPLY',rv,detail)
    base=A('ShaderNodeVectorMath'); base.operation='SCALE'; base.inputs[0].default_value=lin(tint)[:3]; L.new(k,base.inputs['Scale'])
    def mix(f,a,b_):
        n=A('ShaderNodeMix'); n.data_type='RGBA'; L.new(f,n.inputs[0]); 
        for i,x in ((6,a),(7,b_)):
            if isinstance(x,tuple): n.inputs[i].default_value=x
            else: L.new(x,n.inputs[i])
        return n.outputs[2]
    c=mix(G,base.outputs[0],tuple(x*.30 for x in lin(tint)[:3])[:3]+(1,)) ; c=mix(W,c,lin(wearcol)); L.new(c,b.inputs['Base Color'])
    rr=math('ADD',math('MULTIPLY',math('SUBTRACT',r.outputs[0],.5),.5),rough); rr=math('ADD',rr,math('MULTIPLY',G,.22)); rr=math('SUBTRACT',rr,math('MULTIPLY',W,.12)); L.new(math('MINIMUM',math('MAXIMUM',rr,.08),.95),b.inputs['Roughness'])
    L.new(math('MAXIMUM',math('MULTIPLY',W,wearmetal),metal),b.inputs['Metallic'])
    nm=A('ShaderNodeNormalMap'); nm.inputs[0].default_value=nstr; L.new(nr.outputs[0],nm.inputs[1])
    bp=A('ShaderNodeBump'); bp.invert=True; bp.inputs['Strength'].default_value=.35; bp.inputs['Distance'].default_value=.002; L.new(W,bp.inputs['Height']); L.new(nm.outputs[0],bp.inputs['Normal']); L.new(bp.outputs[0],b.inputs['Normal'])
    return m
def flat(name,c,rough=.5,metal=0,emit=0):
    m=bpy.data.materials.new(name); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=lin(c); b.inputs['Roughness'].default_value=rough; b.inputs['Metallic'].default_value=metal
    if emit: b.inputs['Emission Color'].default_value=lin(c); b.inputs['Emission Strength'].default_value=emit
    return m
def make():
    surf('White','Metal016',(.80,.79,.755),.52,0,1.4,.75,var=.07,grime=.45)
    surf('Bone','Metal016',(.69,.675,.63),.56,0,1.4,.75,var=.10,grime=.55)
    surf('Tile','Metal016',(.70,.69,.66),.66,0,1.0,.45,(.34,.33,.32),grime=.6,var=.16,wearmetal=0)
    surf('Grey','Metal027',(.33,.34,.355),.50,0,1.0,.7,grime=.4)
    surf('Dark','Metal027',(.115,.12,.13),.55,0,.8,.6,(.45,.44,.43),grime=.3)
    surf('Ochre','Metal016',(.72,.40,.10),.50,0,1.2,.8,grime=.5)
    surf('Red','Metal016',(.52,.085,.06),.48,0,1.2,.8,grime=.4)
    surf('Bare','Metal050C',(.72,.715,.70),.34,1,.7,.2,(.85,.84,.82),grime=.35)
    surf('Steel','Metal046B',(.30,.295,.29),.42,1,.8,.4,(.7,.69,.67),grime=.4)
    flat('Rubber',(.05,.05,.052),.72); flat('Stencil',(.08,.082,.088),.62); flat('StencilW',(.78,.78,.75),.6); flat('StencilR',(.62,.09,.06),.6)
    flat('Lamp',(1,.86,.66),.3,0,30); flat('GlowAmber',(1,.55,.16),.3,0,5); flat('GlowTeal',(.25,.95,.86),.3,0,4); flat('GlowRed',(1,.10,.05),.3,0,5)
def scene(sun=(50,0,-50),strength=4.5,fill=.02,res=(1600,900),samples=96):
    sc=bpy.context.scene; sc.render.engine='CYCLES'
    try:
        p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices()
        for d in p.devices: d.use=d.type!='CPU'
        sc.cycles.device='GPU'
    except Exception as e: print('gpu',e)
    sc.cycles.samples=samples; sc.cycles.use_denoising=True; sc.render.resolution_x,sc.render.resolution_y=res
    sc.view_settings.view_transform='AgX'; sc.view_settings.look='AgX - Medium High Contrast'
    import math
    l=bpy.data.lights.new('Sun','SUN'); l.energy=strength; l.angle=math.radians(.53); l.color=(1,.965,.91); o=bpy.data.objects.new('Sun',l); sc.collection.objects.link(o); o.rotation_euler=[math.radians(a) for a in sun]
    w=bpy.data.worlds.new('W'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.35,.55,1,1); w.node_tree.nodes['Background'].inputs[1].default_value=fill
def cam(loc,tgt,lens=50,f=None):
    from mathutils import Vector
    c=bpy.data.cameras.new('C'); c.lens=lens; o=bpy.data.objects.new('C',c); bpy.context.scene.collection.objects.link(o); o.location=loc
    o.rotation_euler=(Vector(tgt)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); bpy.context.scene.camera=o
    if f: c.dof.use_dof=True; c.dof.focus_distance=(Vector(tgt)-Vector(loc)).length; c.dof.aperture_fstop=f
    return o
def shot(path): bpy.context.scene.render.filepath=path; bpy.ops.render.render(write_still=True)
