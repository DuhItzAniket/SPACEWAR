import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,math; from hs import *; import mats
bpy.ops.wm.read_factory_settings(use_empty=True); mats.make()
out=sys.argv[sys.argv.index('--')+1]; q=sys.argv[-1]=='fast'
mats.surf('Panel','Metal027',(.20,.205,.215),.58,0,.5,.55,(.50,.49,.48),grime=.22,nstr=.8); mats.surf('Frame','Metal016',(.52,.525,.51),.50,0,.9,.7,grime=.4,var=.04)
mats.flat('Pad',(.045,.045,.048),.82); mats.flat('Key',(.13,.135,.14),.55); mats.flat('GlassBlk',(.01,.012,.014),.08)
B=Builder(11); SCR=[]
def screen(M,w,h,img,st=2.6):
    me=bpy.data.meshes.new('scr_'+img); a,b=w/2,h/2; me.from_pydata([(-a,-b,0),(a,-b,0),(a,b,0),(-a,b,0)],[],[(0,1,2,3)])
    u=me.uv_layers.new(name='UVMap'); [setattr(u.data[i],'uv',c) for i,c in enumerate(((0,0),(1,0),(1,1),(0,1)))]
    m=bpy.data.materials.new('Screen_'+img); m.use_nodes=True; nt=m.node_tree; p=nt.nodes['Principled BSDF']; t=nt.nodes.new('ShaderNodeTexImage'); t.image=bpy.data.images.load(f'{out}/{img}.png'); nt.links.new(t.outputs[0],p.inputs['Emission Color']); p.inputs['Emission Strength'].default_value=st; p.inputs['Base Color'].default_value=(.004,.005,.006,1); p.inputs['Roughness'].default_value=.12
    me.materials.append(m); o=bpy.data.objects.new('SM_Screen_'+img,me); o.matrix_world=M; bpy.context.scene.collection.objects.link(o); SCR.append(o)
def oct_(w,h,c): a,b=w/2,h/2; return [(-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),(a-c,b),(-a+c,b),(-a,b-c),(-a,-b+c)]
def mfd(M,w,h,img,keys=6):
    """display unit: cast bezel, recessed glass, rocker keys round the edge"""
    B.cham(w+.085,h+.085,.022,0,.012,'Panel',M,.003); B.ring(oct_(w+.072,h+.072,.018),oct_(w+.006,h+.006,.006),.012,.026,'Dark',M)
    screen(M@T((0,0,.0145)),w,h,img)
    for i in range(keys):
        for sy in(-1,1): B.box(.021,.010,.005,'Key',M@T((-w/2+w*(i+.5)/keys,sy*(h/2+.019),.0255)),.0016); B.box(.010,.0012,.0003,'StencilW',M@T((-w/2+w*(i+.5)/keys,sy*(h/2+.019),.0305)),0)
    for sx in(-1,1):
        for sy in(-1,1): B.bolt(sx*(w/2+.022),sy*(h/2+.022),.0262,'Steel',.0042,M)
    knob(M@T((w/2+.020,0,.0255)),.0095)
def knob(M,r=.014,lab=None,pt=None):
    h=r*1.15; n=36; bm=bmesh.new(); lay=bm.faces.layers.int.new('e'); L=[]
    for z,k,fl in((0,1.0,0),(h*.18,1.0,0),(h*.2,.93,1),(h*.86,.90,1),(h,.80,0)):
        L.append([bm.verts.new(((r*k*(1-.055*(i%3==0)*fl))*math.cos(2*math.pi*i/n),(r*k*(1-.055*(i%3==0)*fl))*math.sin(2*math.pi*i/n),z)) for i in range(n)])
    for li,(a,b) in enumerate(zip(L,L[1:])):
        for j in range(n): f=bm.faces.new((a[j],a[(j+1)%n],b[(j+1)%n],b[j])); f[lay]=1 if li==3 else 0
    bm.faces.new(L[-1]); Q=M@R(pt if pt is not None else B.rng.uniform(-120,120)); B.cyl(r*1.28,.0016,'Steel',M,32,.0006); B.add(bm,'Key',Q@T((0,0,.0016)))
    B.box(r*.13,r*.62,.0006,'StencilW',Q@T((0,r*.42,h+.0014)),0)
    for a in range(-135,136,45): B.box(.0009,.0034,.0003,'StencilW',M@R(a)@T((0,r*1.55,.0002)),0)
    if lab: B.text(lab,.0062,'StencilW',M@T((0,-r*1.95,0)),.0003)
def toggle(M,up=True,lab=None,guard=False,lit=None):
    B.lathe([(.0078,0),(.0078,.0022),(.0070,.0028),(.0048,.0030),(.0046,.0062),(.0034,.0068),(0,.0068)],'Bare',M,6 if False else 20,wear=(1,))
    B.lathe([(.0019,0),(.0022,.006),(.0031,.015),(.0031,.018),(.0022,.0205),(0,.021)],'Bare',M@T((0,0,.005))@R(-24 if up else 24,'X'),16,wear=(3,))
    if guard:
        for x in(-.0115,.0115): B.prism([(-.016,0),(.016,0),(.012,.021),(-.010,.021)],0,.0018,'Red',.0006,M=M@T((x+(.0009),0,0))@R(90,'Z')@R(90,'X'))
        B.box(.0248,.019,.0018,'Red',M@T((0,.008,.021))@R(6,'X'),.0006)
    if lit: B.cyl(.0032,.0022,lit,M@T((0,.0185,0)),16,.0008); B.cyl(.0044,.0010,'Steel',M@T((0,.0185,0)),16,.0004)
    if lab: B.text(lab,.0060,'StencilW',M@T((0,-.0175,0)),.0003)
def key(M,lab,c='Key',lit=None,w=.026,h=.018):
    B.cham(w+.004,h+.004,.003,0,.0015,'Rubber',M,.0004); B.cham(w,h,.0026,.0015,.0075,c,M,.0013)
    if lit: B.box(w*.55,.0018,.0003,lit,M@T((0,-h*.27,.0075)),0)
    B.text(lab,.0056,'StencilW',M@T((0,.0015 if lit else 0,.0075)),.0003)
def sub(M,w,h,mat='Panel',t=None):
    B.cham(w,h,.008,0,.004,mat,M,.0014)
    for sx in(-1,1):
        for sy in(-1,1): B.bolt(sx*(w/2-.008),sy*(h/2-.008),.004,'Steel',.0030,M)
    if t: B.text(t,.0074,'StencilW',M@T((-w/2+.018,h/2-.011,.004)),.0003,'LEFT')
    return M@T((0,0,.004))
up=R(64,'X')
MC=T((0,0,.86))@up; ML=T((-.60,-.145,.86))@R(33)@up; MR=T((.60,-.145,.86))@R(-33)@up
for M,w in((MC,.72),(ML,.56),(MR,.56)): B.cham(w,.50,.02,-.03,0,'Frame',M,.006); [B.bolt(sx*(w/2-.016),y,0,'Steel',.0052,M) for sx in(-1,1) for y in(-.20,-.07,.07,.20)]
mfd(MC@T((0,.055,0)),.47,.282,'nav',8); mfd(ML@T((.01,.06,0)),.33,.264,'flight'); mfd(MR@T((-.01,.06,0)),.33,.264,'ship')
# strips beneath the displays
Q=sub(MC@T((0,-.172,0)),.66,.088,t='ENGINE'); 
for i,(l,u,g,c) in enumerate((('PUMP A',1,0,'GlowTeal'),('PUMP B',1,0,'GlowTeal'),('IGN',0,1,None),('MAIN',1,1,'GlowAmber'),('RCS',1,0,'GlowTeal'),('VENT',0,0,None))): toggle(Q@T((-.285+.042*i,-.006,0)),u,l,g,c)
for i,l in enumerate(('TRIM P','TRIM Y','TRIM R')): knob(Q@T((.010+.052*i,.002,0)),.0125,l)
for i,(l,c) in enumerate((('MATCH','GlowTeal'),('HOLD',None),('RETRO',None),('ORBIT',None))): key(Q@T((.172+.037*i,.012,0)),l,lit=c,w=.032,h=.020)
for i,(l,c) in enumerate((('ALT',None),('BURN','GlowAmber'),('CUT',None),('WARN',None))): key(Q@T((.172+.037*i,-.016,0)),l,'Red' if l=='CUT' else 'Key',c,w=.032,h=.020)
for M,ttl,labs in((ML,'POWER',('BUS A','BUS B','TIE','LTS','HTR')),(MR,'LIFE SUPPORT',('O2 1','O2 2','SCRUB','FAN','DUMP'))):
    Q=sub(M@T((0,-.172,0)),.50,.088,t=ttl)
    for i,l in enumerate(labs): toggle(Q@T((-.205+.040*i,-.006,0)),i!=2,l,l=='DUMP','GlowTeal' if i<2 else None)
    for i in range(2): knob(Q@T((.035+.056*i,0,0)),.0135,('DIM','MIX')[i])
    for i in range(3):
        for j in range(2): key(Q@T((.135+.034*i,.012-.027*j,0)),('1','2','3','4','5','6')[i+3*j],lit='GlowTeal' if (i,j)==(0,0) else None,w=.028,h=.019)
# glare shield with padded lip
for M,w in((MC,.80),(ML,.62),(MR,.62)):
    P=M@T((0,.262,0)); B.cham(w,.055,.012,-.06,.085,'Panel',P,.008); B.pipe([(-w/2+.012,-.004,.088),(w/2-.012,-.004,.088)],.021,'Pad',P,n=20)
    for i in range(int(w/.09)): B.box(.0016,.046,.046,'Key',P@T((-w/2+.05+.09*i,-.004,.066)),0)
    B.box(w*.8,.006,.003,'GlowAmber',P@T((0,-.0285,.030)),.001)
# lower shelf, centre pedestal
SH=T((0,-.19,.655))@R(16,'X'); B.cham(.86,.20,.02,-.03,0,'Frame',SH,.006)
Q=sub(SH@T((-.24,0,0)),.32,.165,t='COMMS')
for i in range(5):
    for j in range(3): key(Q@T((-.118+.034*i,.028-.027*j,0)),'%d'%(i+1+5*j),lit='GlowAmber' if (i,j)==(1,1) else None,w=.028,h=.020)
knob(Q@T((.088,.024,0)),.017,'VOL'); knob(Q@T((.088,-.036,0)),.017,'SQL')
Q=sub(SH@T((.24,0,0)),.32,.165,t='WEAPONS  /  SHIELD')
for i,l in enumerate(('SLUG','LANCE','ARM')): toggle(Q@T((-.115+.045*i,.014,0)),i!=2,l,i==2,'GlowRed' if i==2 else 'GlowTeal')
for i,l in enumerate(('F','A','P','S')): key(Q@T((-.118+.034*i,-.045,0)),l,lit='GlowTeal',w=.028,h=.020)
knob(Q@T((.085,-.002,0)),.026,'SHIELD BIAS',20)
# throttle quadrant
Z=SH@T((0,-.005,0)); sub(Z,.135,.185,'Dark')
for sx in(-1,1):
    B.box(.006,.13,.0012,'Rubber',Z@T((sx*.026,.0,.004)),0); G=Z@T((sx*.026,.012+.022*sx,.004))@R(-16,'X'); B.box(.007,.016,.085,'Bare',G,.0015)
    B.lathe([(0,-.021),(.0085,-.021),(.0125,-.017),(.0135,0),(.0125,.017),(.0085,.021),(0,.021)],'Pad' if sx<0 else 'Ochre',G@T((0,0,.094))@R(90,'Y'),28,wear=())
for i in range(9): B.box(.008 if i%4 else .014,.0009,.0003,'StencilW',Z@T((0,-.055+.0138*i,.0042)),0)
# side stick
K=T((.335,-.385,.64)); B.cham(.13,.15,.02,0,.018,'Panel',K,.004)
for i in range(5): B.lathe([(.043-.005*i,0),(.046-.005*i,.005),(.040-.005*i,.010)],'Rubber',K@T((0,0,.018+.009*i)),32)
B.pipe([(0,0,.055),(0,-.002,.10),(0,-.014,.150),(0,-.010,.205)],.0172,'Pad',K,n=24,bend=.05); B.cham(.042,.050,.010,0,.030,'Key',K@T((0,-.008,.195))@R(-12,'X'),.006); B.cyl(.0062,.008,'Red',K@T((-.010,.004,.226))@R(-12,'X'),20,.002); B.cyl(.0075,.005,'Steel',K@T((.009,-.012,.222))@R(-12,'X'),20,.0015); B.box(.010,.014,.022,'Red',K@T((0,.018,.165))@R(-20,'X'),.003)
# cables and conduits under the dash, canopy frame behind
for i,(x,m,r) in enumerate(((-.40,'Rubber',.011),(-.37,'Ochre',.007),(-.345,'Rubber',.008),(.39,'Rubber',.011),(.365,'Steel',.007))): B.pipe([(x,-.10,.66),(x,-.20,.56),(x*1.15,-.16,.42),(x*1.2,.05,.25)],r,m,bend=.07)
for x,a in((-.43,-17),(.43,17)): B.cham(.075,1.75,.02,0,.075,'Frame',T((x*1.02,.52,1.42))@R(a,'Y')@R(66,'X'),.009); 
B.cham(2.4,.12,.02,0,.08,'Frame',T((0,.86,2.10))@R(66,'X'),.009); B.cham(1.9,.55,.03,-.05,-.035,'Dark',MC@T((0,-.02,-.02)),.004); [B.cham(.16,.52,.02,-.06,-.012,'Panel',T((sx*.415,-.045,.86))@R(-sx*17)@up,.005) for sx in(-1,1)]; B.cham(2.3,.34,.02,-.02,0,'Panel',T((0,.20,1.075))@R(8,'X'),.006)
for x in [-.9+.15*i for i in range(13)]: B.bolt(x,.20-.12,1.066,'Steel',.006)
for s in(-1,1): B.cham(.09,1.3,.02,0,.08,'Frame',T((s*1.02,.02,1.45))@R(s*26,'Y')@R(70,'X'),.009); B.cham(.5,1.2,.03,0,.05,'Panel',T((s*1.0,-.35,.72))@R(-s*18,'Y'),.008)
B.box(3,3,.02,'Dark',T((0,0,.2)),0)
ob=B.build('SM_Console',uvscale=1.0); print('TRIS',sum(len(p.vertices)-2 for p in ob.data.polygons))
mats.scene(sun=(58,0,152),strength=5,fill=.06,samples=64 if q else 200)
def area(loc,tgt,e,c,sz):
    l=bpy.data.lights.new('a','AREA'); l.energy=e; l.color=c; l.size=sz; o=bpy.data.objects.new('a',l); bpy.context.scene.collection.objects.link(o); o.location=loc; o.rotation_euler=(Vector(tgt)-Vector(loc)).to_track_quat('-Z','Y').to_euler()
area((0,-.9,1.95),(0,0,.8),5,(1,.80,.58),.5); area((-1.1,-.4,1.7),(0,0,.8),2.2,(.55,.75,1),.4)
# planet outside
bpy.ops.mesh.primitive_uv_sphere_add(segments=128,ring_count=64,radius=60,location=(-34,120,-22)); bpy.ops.object.shade_smooth(); bpy.context.object.data.materials.append(mats.flat('Planet',(.28,.38,.50),.9))
bpy.ops.wm.save_as_mainfile(filepath=out+'/console.blend')
if sys.argv[-1]=='noshot': sys.exit(0)
mats.cam((0,-.86,1.28),(0,.02,.90),24); mats.shot(out+'/console_a.png')
mats.cam((-.34,-.52,1.02),(-.02,-.06,.78),38,f=4); mats.shot(out+'/console_b.png')
