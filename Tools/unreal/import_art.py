import unreal as u, glob, os
S=os.environ.get('SPACEWAR_ART_WORK','C:/SpaceWarArt'); D='/Game/Rebuild/ArtTest'
T=u.AssetToolsHelpers.get_asset_tools(); E=u.EditorAssetLibrary; M=u.MaterialEditingLibrary; P=u.MaterialProperty
def imp(f,dest,name,opt=None):
    if name and E.does_asset_exist(f'{dest}/{name}') and not f.endswith('.fbx'): return [u.load_asset(f'{dest}/{name}')]
    t=u.AssetImportTask(); t.filename=f; t.destination_path=dest; t.destination_name=name; t.automated=True; t.replace_existing=True; t.save=False
    if opt: t.options=opt
    T.import_asset_tasks([t]); return [u.load_asset(x) for x in t.imported_object_paths]
SETS=['Metal016','Metal027','Metal050C','Metal046B']; tx={}
for a in SETS:
    for k in ('Color','NormalDX','Roughness','Displacement'):
        o=imp(f'{S}/tex/{a}/{a}_2K-JPG_{k}.jpg',D+'/Textures',f'T_{a}_{k}')[0]
        o.set_editor_property('srgb',k=='Color'); o.set_editor_property('compression_settings',{'Color':u.TextureCompressionSettings.TC_DEFAULT,'NormalDX':u.TextureCompressionSettings.TC_NORMALMAP}.get(k,u.TextureCompressionSettings.TC_MASKS)); tx[a,k]=o; E.save_loaded_asset(o)
for n in('nav','ship','flight'): tx[n]=imp(f'{S}/art/out/{n}.png',D+'/Textures','T_Screen_'+n)[0]; E.save_loaded_asset(tx[n])
def newmat(n):
    p=f'{D}/Materials/{n}'
    if E.does_asset_exist(p): E.delete_asset(p)
    return T.create_asset(n,D+'/Materials',u.Material,u.MaterialFactoryNew())
m=newmat('M_HardSurface'); X=lambda c,x,y:M.create_material_expression(m,c,x,y)
def sp(n,v,y):
    e=X(u.MaterialExpressionScalarParameter,-1500,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',v); return e
def vp(n,v,y):
    e=X(u.MaterialExpressionVectorParameter,-1500,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',u.LinearColor(*v)); return e
uv=X(u.MaterialExpressionTextureCoordinate,-1900,0); sc=sp('Scale',1.0,100); dv=X(u.MaterialExpressionDivide,-1700,0); M.connect_material_expressions(uv,'',dv,'A'); M.connect_material_expressions(sc,'',dv,'B')
def ts(n,t,y,st,coord=dv):
    e=X(u.MaterialExpressionTextureSampleParameter2D,-1200,y); e.set_editor_property('parameter_name',n); e.set_editor_property('texture',t); e.set_editor_property('sampler_type',st); M.connect_material_expressions(coord,'',e,'UVs'); return e
ST=u.MaterialSamplerType
col=ts('Color',tx['Metal016','Color'],0,ST.SAMPLERTYPE_COLOR); nrm=ts('Normal',tx['Metal016','NormalDX'],250,ST.SAMPLERTYPE_NORMAL); rgh=ts('Rough',tx['Metal016','Roughness'],500,ST.SAMPLERTYPE_MASKS)
nsc=sp('NoiseScale',1,1400); nuv=X(u.MaterialExpressionMultiply,-1650,1300); M.connect_material_expressions(uv,'',nuv,'A'); M.connect_material_expressions(nsc,'',nuv,'B')
def nz(k,y):
    a=X(u.MaterialExpressionMultiply,-1450,y); a.set_editor_property('const_b',k); M.connect_material_expressions(nuv,'',a,'A'); return ts('Noise%d'%y,tx['Metal046B','Roughness'],y,ST.SAMPLERTYPE_MASKS,a)
n1=nz(.21,800); n2=nz(1.9,1050); n3=nz(6.3,1300); vc=X(u.MaterialExpressionVertexColor,-1200,1550)
par={'Tint':vp('Tint',(.6,.6,.58,1),1700),'WearCol':vp('WearCol',(.34,.32,.29,1),1900),'RoughBase':sp('RoughBase',.52,2100),'Metal':sp('Metal',0,2200),'Wear':sp('Wear',.7,2300),'Grime':sp('Grime',.45,2400),'Var':sp('Var',.07,2500),'WearMetal':sp('WearMetal',1,2600)}
code='''
float lum=dot(Col,float3(.33,.34,.33)); 
N1=(N1-0.3536)/0.0366*.16+.5; N2=(N2-0.3536)/0.0366*.16+.5; N3=(N3-0.3536)/0.0366*.16+.5;
float big=saturate((N1-.46)/.24), mid=N2, fine=N3;
float chips=saturate((mid*.62+fine*.38-.50)/.06);
float edge=EdgeMask*saturate(chips+.16);
float spots=saturate((mid*.55+N1*.45-.70)/.03)*.7;
float W=saturate(max(edge,spots)*Wear);
float G=saturate((big*.65+saturate((mid-.5)/.3)*.35)*Grime);
float3 b=Tint*(1+(Rnd-.5)*2*Var)*(1+(lum-.5)*.25);
b=lerp(b,Tint*.30,G); b=lerp(b,WearCol,W);
RoughOut=clamp(RoughBase+(Rgh-.5)*.5+G*.22-W*.12+(fine-.5)*.06,.09,.95);
MetalOut=saturate(max(W*WearMetal,Metal));
return b;'''
c=X(u.MaterialExpressionCustom,-500,600); c.set_editor_property('code',code); c.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
inp=[('Col',col,'RGB'),('Rgh',rgh,'R'),('N1',n1,'R'),('N2',n2,'R'),('N3',n3,'R'),('EdgeMask',vc,'R'),('Rnd',vc,'G')]+[(k,v,'') for k,v in par.items()]
L=[]
for k,_,_ in inp: i=u.CustomInput(); i.set_editor_property('input_name',k); L.append(i)
c.set_editor_property('inputs',L); O=[]
for k in('RoughOut','MetalOut'): o=u.CustomOutput(); o.set_editor_property('output_name',k); o.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT1); O.append(o)
c.set_editor_property('additional_outputs',O)
for k,e,o in inp:
    if not M.connect_material_expressions(e,o,c,k): u.log_error('LINK '+k)
ok=[M.connect_material_property(c,'return',P.MP_BASE_COLOR) or M.connect_material_property(c,'',P.MP_BASE_COLOR),M.connect_material_property(c,'RoughOut',P.MP_ROUGHNESS),M.connect_material_property(c,'MetalOut',P.MP_METALLIC),M.connect_material_property(nrm,'RGB',P.MP_NORMAL)]
u.log('ARTTEST links %s'%ok); M.set_base_material_usage(m,u.MaterialUsage.MATUSAGE_NANITE); M.recompile_material(m); E.save_loaded_asset(m)
g=newmat('M_Glow'); m=g; cc=vp('Tint',(1,1,1,1),0); st=sp('Strength',5,200); mu=X(u.MaterialExpressionMultiply,-300,0); M.connect_material_expressions(cc,'',mu,'A'); M.connect_material_expressions(st,'',mu,'B'); M.connect_material_property(mu,'',P.MP_EMISSIVE_COLOR); M.set_base_material_usage(g,u.MaterialUsage.MATUSAGE_NANITE); M.recompile_material(g); E.save_loaded_asset(g)
sm=newmat('M_Screen'); m=sm; t=ts('Image',tx['nav'],0,ST.SAMPLERTYPE_COLOR,X(u.MaterialExpressionTextureCoordinate,-1500,0)); st=sp('Strength',5,300); mu=X(u.MaterialExpressionMultiply,-300,0); M.connect_material_expressions(t,'RGB',mu,'A'); M.connect_material_expressions(st,'',mu,'B'); M.connect_material_property(mu,'',P.MP_EMISSIVE_COLOR)
k=X(u.MaterialExpressionConstant,-300,300); k.set_editor_property('r',.22); M.connect_material_property(k,'',P.MP_ROUGHNESS); k=X(u.MaterialExpressionConstant,-300,400); k.set_editor_property('r',.005); M.connect_material_property(k,'',P.MP_BASE_COLOR); M.set_base_material_usage(sm,u.MaterialUsage.MATUSAGE_NANITE); M.recompile_material(sm); E.save_loaded_asset(sm)
m=u.load_asset(D+'/Materials/M_HardSurface')
lin=lambda c:[((x+.055)/1.055)**2.4 if x>.04045 else x/12.92 for x in c]+[1]
SU={'Bone':('Metal016',(.69,.675,.63),.56,0,1.4,.75,.55,.1,(.62,.6,.57)),'Glass':('Metal027',(.03,.035,.045),.10,0,4,0,0,0,(.1,.1,.1)),'White':('Metal016',(.80,.79,.755),.52,0,1.4,.75,.45,.07,(.62,.60,.57)),'Tile':('Metal016',(.70,.69,.66),.66,0,1,.45,.6,.16,(.34,.33,.32)),'Grey':('Metal027',(.33,.34,.355),.5,0,1,.7,.4,.1,(.62,.6,.57)),'Dark':('Metal027',(.115,.12,.13),.55,0,.8,.6,.3,.1,(.45,.44,.43)),'Ochre':('Metal016',(.72,.40,.10),.5,0,1.2,.8,.5,.1,(.62,.6,.57)),'Red':('Metal016',(.52,.085,.06),.48,0,1.2,.8,.4,.1,(.62,.6,.57)),'Bare':('Metal050C',(.72,.715,.70),.34,1,.7,.2,.35,.1,(.85,.84,.82)),'Steel':('Metal046B',(.42,.415,.41),.42,1,.8,.4,.4,.1,(.7,.69,.67)),
'Panel':('Metal027',(.20,.205,.215),.58,0,.5,.55,.22,.1,(.5,.49,.48)),'Frame':('Metal016',(.52,.525,.51),.5,0,.9,.7,.4,.04,(.62,.6,.57)),
'Rubber':('Metal027',(.05,.05,.052),.74,0,.6,0,.1,0,(.1,.1,.1)),'Stencil':('Metal016',(.08,.082,.088),.62,0,1,0,.3,0,(.1,.1,.1)),'StencilW':('Metal016',(.78,.78,.75),.6,0,1,0,.1,0,(.1,.1,.1)),'StencilR':('Metal016',(.62,.09,.06),.6,0,1,0,.3,0,(.1,.1,.1)),'Pad':('Metal027',(.045,.045,.048),.84,0,.3,0,.1,0,(.1,.1,.1)),'Key':('Metal027',(.13,.135,.14),.56,0,.4,0,.1,0,(.1,.1,.1))}
GL={'Lamp':(1,.86,.66,30),'GlowAmber':(1,.55,.16,5),'GlowTeal':(.25,.95,.86,4),'GlowRed':(1,.1,.05,5)}; MI={}
def inst(n,parent):
    p=f'{D}/Materials/MI_{n}'
    if E.does_asset_exist(p): E.delete_asset(p)
    i=T.create_asset('MI_'+n,D+'/Materials',u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew()); M.set_material_instance_parent(i,parent); MI[n]=i; return i
for n,(a,c_,r,me,s,w,gr,va,wc) in SU.items():
    i=inst(n,m)
    for k,t in(('Color','Color'),('Normal','NormalDX'),('Rough','Roughness')): M.set_material_instance_texture_parameter_value(i,k,tx[a,t])
    for k,v in(('RoughBase',r),('Metal',me),('Scale',s),('Wear',w),('Grime',gr),('Var',va),('WearMetal',0 if n=='Tile' else 1)): M.set_material_instance_scalar_parameter_value(i,k,v)
    for k,v in(('Tint',c_),('WearCol',wc)): M.set_material_instance_vector_parameter_value(i,k,u.LinearColor(*lin(v)))
    E.save_loaded_asset(i)
    j=inst('Ship_'+n,i)
    for k,v in(('NoiseScale',.22),('Wear',w*.55),('Grime',gr*1.1)): M.set_material_instance_scalar_parameter_value(j,k,v)
    E.save_loaded_asset(j)
GL.update({'GlowDrive':(.42,.70,1,34),'GlowWin':(1,.78,.48,7),'GlowHeat':(1,.17,.015,3),'GlowGreen':(.1,1,.3,20)})
for n,v in GL.items(): i=inst(n,g); M.set_material_instance_vector_parameter_value(i,'Tint',u.LinearColor(*lin(v[:3]))); M.set_material_instance_scalar_parameter_value(i,'Strength',v[3]); E.save_loaded_asset(i)
for n in('nav','ship','flight'): i=inst('Screen_'+n,sm); M.set_material_instance_texture_parameter_value(i,'Image',tx[n]); E.save_loaded_asset(i)
MI['Planet']=MI['Grey']
o=u.FbxImportUI(); o.import_mesh=True; o.import_as_skeletal=False; o.import_materials=False; o.import_textures=False; o.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH; o.automated_import_should_detect_type=False
d=o.static_mesh_import_data; d.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS; d.vertex_color_import_option=u.VertexColorImportOption.REPLACE; d.combine_meshes=False; d.auto_generate_collision=False; d.generate_lightmap_u_vs=False; d.build_nanite=True
ME={}
for n in(('L_ShipFront','L_ShipRear') if os.environ.get('SHIP') else ('L_ArtPanel','L_ArtConsole')):
    if E.does_asset_exist(D+'/Maps/'+n): E.delete_asset(D+'/Maps/'+n)
E.delete_directory(D+'/Meshes') if not os.environ.get('SHIP') else None
for f in('SM_Kestrel',) if os.environ.get('SHIP') else ('SM_HullPanel','SM_Console'):
    for a in imp(f'{S}/art/fbx/{f}.fbx',D+'/Meshes','',o):
        if not isinstance(a,u.StaticMesh): continue
        nn=a.get_name(); ms=a.static_materials
        for i,x in enumerate(ms):
            k=str(x.material_slot_name)
            if 'Ship_'+k in MI and f=='SM_Kestrel': a.set_material(i,MI['Ship_'+k])
            elif k in MI: a.set_material(i,MI[k])
            else: u.log_warning('ARTTEST no material '+nn+' '+k)
        ns=a.get_editor_property('nanite_settings'); ns.enabled=not nn.endswith('_Text'); a.set_editor_property('nanite_settings',ns); E.save_loaded_asset(a); ME[nn]=a; b=a.get_bounding_box(); u.log('ARTTEST mesh %s slots %d size %s..%s nanite %s'%(nn,len(ms),b.min,b.max,ns.enabled))
LS=u.get_editor_subsystem(u.LevelEditorSubsystem); AS=u.get_editor_subsystem(u.EditorActorSubsystem)
def level(n,meshes,sun,rot,ev,lights,cam,tgt,fov,sky):
    p=f'{D}/Maps/{n}'
    if E.does_asset_exist(p): E.delete_asset(p)
    LS.new_level(p)
    for k in meshes: a=AS.spawn_actor_from_object(ME[k],u.Vector()); a.set_actor_label(k)
    l=AS.spawn_actor_from_class(u.DirectionalLight,u.Vector(0,0,500),rot); q=l.light_component; q.set_mobility(u.ComponentMobility.MOVABLE); q.set_intensity(sun); q.set_editor_property('light_source_angle',.53); q.set_light_color(u.LinearColor(1,.965,.91)); 
    f=AS.spawn_actor_from_class(u.DirectionalLight,u.Vector(0,0,500),u.Rotator(0,40,120)); q=f.light_component; q.set_mobility(u.ComponentMobility.MOVABLE); q.set_intensity(sun*sky); q.set_light_color(u.LinearColor(.45,.65,1)); q.set_cast_shadows(False)
    for loc,i,c_,r in lights:
        a=AS.spawn_actor_from_class(u.RectLight,u.Vector(*loc)); q=a.get_component_by_class(u.RectLightComponent); q.set_mobility(u.ComponentMobility.MOVABLE); q.set_editor_property('intensity_units',u.LightUnits.LUMENS); q.set_intensity(i); q.set_light_color(u.LinearColor(*c_)); q.set_source_width(r); q.set_source_height(r); q.set_attenuation_radius(600); q.set_editor_property('specular_scale',.15); a.set_actor_rotation(u.MathLibrary.find_look_at_rotation(u.Vector(*loc),u.Vector(0,0,85)),False)
    AS.spawn_actor_from_class(u.PlayerStart,u.Vector(0,0,-90000))
    v=AS.spawn_actor_from_class(u.PostProcessVolume,u.Vector()); v.unbound=True; s=v.settings
    for k,val in(('auto_exposure_method',u.AutoExposureMethod.AEM_HISTOGRAM),('auto_exposure_min_brightness',ev),('auto_exposure_max_brightness',ev),('auto_exposure_bias',0.),('bloom_intensity',.5),('bloom_method',u.BloomMethod.BM_FFT),('vignette_intensity',.3),('motion_blur_amount',0.)): s.set_editor_property('override_'+k,True); s.set_editor_property(k,val)
    v.settings=s
    c=AS.spawn_actor_from_class(u.CameraActor,u.Vector(*cam),u.MathLibrary.find_look_at_rotation(u.Vector(*cam),u.Vector(*tgt))); c.camera_component.set_field_of_view(fov); c.camera_component.set_editor_property('constrain_aspect_ratio',False); c.set_editor_property('auto_activate_for_player',u.AutoReceiveInput.PLAYER0)
    w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_world_settings(); w.set_editor_property('default_game_mode',u.GameModeBase); LS.save_current_level()
if not os.environ.get('SHIP'):
    # Blender (x,y,z) m maps to Unreal (x,-y,z) cm
    level('L_ArtPanel',['SM_HullPanel','SM_HullPanel_Text'],110000.,u.Rotator(0,-27,-38),14.3,[],(-150,390,290),(-2,8,0),46,.03)
    level('L_ArtConsole',['SM_Console','SM_Console_Text','SM_Screen_nav','SM_Screen_flight','SM_Screen_ship'],22.,u.Rotator(0,-32,62),1.2,[((0,90,195),60,(1,.8,.58),50),((-110,40,170),26,(.55,.75,1),40)],(0,86,128),(0,-2,90),74,.02)
else:
    sky=imp(S+'/ue/sky.exr',D+'/Textures','T_Sky')[0]; sky.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_HDR_COMPRESSED if hasattr(u.TextureCompressionSettings,'TC_HDR_COMPRESSED') else u.TextureCompressionSettings.TC_HDR); sky.set_editor_property('srgb',False); sky.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS); E.save_loaded_asset(sky)
    m=newmat('M_Sky'); m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('two_sided',True); m.set_editor_property('is_sky',True)
    cv=X(u.MaterialExpressionCameraVectorWS,-1200,0); cu=X(u.MaterialExpressionCustom,-900,0); cu.set_editor_property('code','float3 d=-normalize(V); return float2(atan2(d.y,-d.x)/6.2831853+.5, acos(clamp(d.z,-1,1))/3.14159265);'); cu.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2); q=u.CustomInput(); q.set_editor_property('input_name','V'); cu.set_editor_property('inputs',[q]); M.connect_material_expressions(cv,'',cu,'V')
    t=X(u.MaterialExpressionTextureSampleParameter2D,-600,0); t.set_editor_property('parameter_name','Sky'); t.set_editor_property('texture',sky); t.set_editor_property('sampler_type',ST.SAMPLERTYPE_LINEAR_COLOR); t.set_editor_property('mip_value_mode',u.TextureMipValueMode.TMVM_MIP_LEVEL); t.set_editor_property('const_mip_value',0); M.connect_material_expressions(cu,'',t,'UVs')
    st=sp('Brightness',2.2,300); mu=X(u.MaterialExpressionMultiply,-300,0); M.connect_material_expressions(t,'RGB',mu,'A'); M.connect_material_expressions(st,'',mu,'B'); M.connect_material_property(mu,'',P.MP_EMISSIVE_COLOR); M.recompile_material(m); E.save_loaded_asset(m)
    _spawn=AS.spawn_actor_from_class
    def shipmap(n,cam,tgt,fov,sunrot):
        level(n,['SM_Kestrel','SM_Kestrel_Text'],26.,sunrot,1.9,[],cam,tgt,fov,.07)
        a=AS.spawn_actor_from_object(u.load_asset('/Engine/EngineSky/SM_SkySphere') or u.load_asset('/Engine/BasicShapes/Sphere'),u.Vector()); a.set_actor_scale3d(u.Vector(60,60,60)); c=a.static_mesh_component; c.set_material(0,u.load_asset(D+'/Materials/M_Sky')); c.set_cast_shadow(False); c.set_mobility(u.ComponentMobility.MOVABLE)
        k=_spawn(u.SkyLight,u.Vector()); k.light_component.set_mobility(u.ComponentMobility.MOVABLE); k.light_component.set_intensity(1.6); k.light_component.set_editor_property('real_time_capture',True); LS.save_current_level()
    shipmap('L_ShipFront',(8000,-4800,2400),(600,-100,-100),45,u.Rotator(0,-38,-212))
    shipmap('L_ShipRear',(-8600,-5200,2700),(-700,0,0),44,u.Rotator(0,-34,128))
u.log('ARTTEST DONE')
