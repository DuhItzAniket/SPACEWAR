import unreal as u, os
S=os.environ.get('SPACEWAR_ART_WORK','C:/SpaceWarArt'); D='/Game/Rebuild/ArtTest'; E=u.EditorAssetLibrary; M=u.MaterialEditingLibrary; T=u.AssetToolsHelpers.get_asset_tools(); P=u.MaterialProperty
def mat(n):
    p=f'{D}/Materials/{n}'
    if E.does_asset_exist(p): E.delete_asset(p)
    m=T.create_asset(n,D+'/Materials',u.Material,u.MaterialFactoryNew()); m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT); return m
def custom(m,code,ins):
    c=M.create_material_expression(m,u.MaterialExpressionCustom,-400,0); c.set_editor_property('code',open(f'{S}/seed/{code}').read()); c.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3); L=[]
    for n,_ in ins: i=u.CustomInput(); i.set_editor_property('input_name',n); L.append(i)
    c.set_editor_property('inputs',L); y=-400
    for n,v in ins:
        if isinstance(v,(int,float)): e=M.create_material_expression(m,u.MaterialExpressionScalarParameter,-900,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',float(v)); o=''
        elif isinstance(v,tuple): e=M.create_material_expression(m,u.MaterialExpressionVectorParameter,-900,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',u.LinearColor(*v,1)); o='RGB'
        else: e=M.create_material_expression(m,v,-900,y); o=''
        if not M.connect_material_expressions(e,o,c,n): u.log_error('SEED link '+n)
        y+=130
    return c
g=mat('M_SkyPaint'); c=custom(g,'SeededSky.hlsl',[('UV',u.MaterialExpressionTextureCoordinate),('Seed',12),('Obs',(4.5,1.5,-.25)),('Arms',4),('Dust',1),('Peak',4.2),('Haze',.14),('GasGain',.12),('NebDir',(.4,.9,.16)),('NebRad',.42),('NebIn',(.28,.60,.69)),('NebOut',(.90,.24,.27)),('Neb2Dir',(-.6,-.5,.3)),('Neb2Rad',0),('NebGain',.05)]); M.connect_material_property(c,'',P.MP_EMISSIVE_COLOR); M.recompile_material(g); E.save_loaded_asset(g)
s=mat('M_SkySeeded'); s.set_editor_property('two_sided',True); s.set_editor_property('is_sky',True)
st=custom(s,'Stars.hlsl',[('V',u.MaterialExpressionCameraVectorWS),('Seed',12),('StarGain',.5)])
cv=M.create_material_expression(s,u.MaterialExpressionCameraVectorWS,-1500,600); cu=M.create_material_expression(s,u.MaterialExpressionCustom,-1200,600); cu.set_editor_property('code','float3 d=-normalize(V); return float2(atan2(d.y,-d.x)/6.2831853+.5, acos(clamp(d.z,-1,1))/3.14159265);'); cu.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2); q=u.CustomInput(); q.set_editor_property('input_name','V'); cu.set_editor_property('inputs',[q]); M.connect_material_expressions(cv,'',cu,'V')
t=M.create_material_expression(s,u.MaterialExpressionTextureSampleParameter2D,-900,600); t.set_editor_property('parameter_name','Gas'); t.set_editor_property('texture',u.load_asset(D+'/Textures/T_Sky')); t.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); t.set_editor_property('mip_value_mode',u.TextureMipValueMode.TMVM_MIP_LEVEL); t.set_editor_property('const_mip_value',0); M.connect_material_expressions(cu,'',t,'UVs')
ad=M.create_material_expression(s,u.MaterialExpressionAdd,-150,200); M.connect_material_expressions(st,'',ad,'A'); M.connect_material_expressions(t,'RGB',ad,'B'); M.connect_material_property(ad,'',P.MP_EMISSIVE_COLOR); M.recompile_material(s); E.save_loaded_asset(s)
u.log('SEED DONE')
