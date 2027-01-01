"""Three ship silhouettes for the owner to choose from. X forward, Y left, Z up, metres."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,math; from mathutils import Vector,Matrix; import mats
which=sys.argv[sys.argv.index('--')+2]; out=sys.argv[sys.argv.index('--')+1]
bpy.ops.wm.read_factory_settings(use_empty=True)
def hullmat(name,tint,rough,pl=5.2,ph=2.3,metal=0,lines=1.0):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; N=nt.nodes; L=nt.links; b=N['Principled BSDF']
    tc=N.new('ShaderNodeTexCoord'); br=N.new('ShaderNodeTexBrick'); br.inputs['Scale'].default_value=1; br.inputs['Brick Width'].default_value=pl; br.inputs['Row Height'].default_value=ph; br.inputs['Mortar Size'].default_value=.045; br.inputs['Mortar Smooth'].default_value=.2; br.offset=.37; br.squash=.6; br.squash_frequency=3
    br.inputs['Color1'].default_value=(.80,)*3+(1,); br.inputs['Color2'].default_value=(1.08,)*3+(1,); br.inputs['Mortar'].default_value=(.25,)*3+(1,)
    L.new(tc.outputs['Object'],br.inputs['Vector'])
    n=N.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=.16; n.inputs['Detail'].default_value=9; n.inputs['Roughness'].default_value=.65; mp=N.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(.35,1.4,1.4); L.new(tc.outputs['Object'],mp.inputs[0]); L.new(mp.outputs[0],n.inputs['Vector'])
    r=N.new('ShaderNodeMapRange'); r.inputs[1].default_value=.35; r.inputs[2].default_value=.7; r.inputs[3].default_value=1.06; r.inputs[4].default_value=.72; L.new(n.outputs[0],r.inputs[0])
    v=N.new('ShaderNodeVectorMath'); v.operation='MULTIPLY'; v.inputs[0].default_value=mats.lin(tint)[:3]; L.new(br.outputs['Color'],v.inputs[1]); w=N.new('ShaderNodeVectorMath'); w.operation='SCALE'; L.new(v.outputs[0],w.inputs[0]); L.new(r.outputs[0],w.inputs['Scale']); L.new(w.outputs[0],b.inputs['Base Color'])
    bp=N.new('ShaderNodeBump'); bp.invert=True; bp.inputs['Distance'].default_value=.10*lines; bp.inputs['Strength'].default_value=.8; L.new(br.outputs['Fac'],bp.inputs['Height']); L.new(bp.outputs[0],b.inputs['Normal'])
    b.inputs['Roughness'].default_value=rough; b.inputs['Metallic'].default_value=metal; return m
WH=hullmat('Hull',(.80,.79,.76),.46); GR=hullmat('Graphite',(.17,.18,.20),.42,3.4,1.6); OC=hullmat('Ochre',(.78,.41,.09),.45,6,3); MT=hullmat('Metal',(.46,.45,.43),.30,2.2,1.2,1)
GL=mats.flat('Glass',(.012,.016,.022),.04); EN=mats.flat('Drive',(.45,.72,1),.3,0,26); WN=mats.flat('Window',(1,.80,.50),.3,0,7); HT=mats.flat('Heat',(1,.30,.05),.4,0,3.2)
OB=[]
def mesh(name,v,f,mat,sharp=32,mirror=False):
    me=bpy.data.meshes.new(name); me.from_pydata([tuple(p) for p in v],[],f); me.update(); import bmesh
    bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-4); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me); bm.free()
    me.polygons.foreach_set('use_smooth',[True]*len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(sharp)); me.materials.append(mat)
    o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); OB.append(o)
    if mirror: q=o.modifiers.new('m','MIRROR'); q.use_axis=(False,True,False)
    return o
def cr(K,t):
    """monotone-ish Catmull-Rom through key tuples"""
    n=len(K)-1; x=t*n; i=min(int(x),n-1); u=x-i; p=[K[max(i-1,0)],K[i],K[i+1],K[min(i+2,n)]]
    return [.5*((2*b)+(c-a)*u+(2*a-5*b+4*c-d)*u*u+(3*b-a-3*c+d)*u**3) for a,b,c,d in zip(*p)]
def ring(y0,z0,w,t,b,e,n):
    P=[]
    for i in range(n):
        a=2*math.pi*(i+.5)/n; c,s=math.cos(a),math.sin(a); P.append((y0+w*math.copysign(abs(c)**(2/e),c),z0+(t if s>0 else b)*math.copysign(abs(s)**(2/e),s)))
    return P
def loft(name,K,mat,n=64,m=90,mirror=False,sharp=32,caps=True):
    """K: (x, yc, zc, halfwidth, top, bottom, exponent)"""
    v=[];f=[]
    for j in range(m+1):
        x,y,z,w,t,b,e=cr(K,j/m); v+=[(x,a,c) for a,c in ring(y,z,max(w,.02),max(t,.02),max(b,.02),max(e,.8),n)]
    for j in range(m):
        for i in range(n): f.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    if caps: f+=[tuple(range(n)),tuple(range(m*n,(m+1)*n))]
    return mesh(name,v,f,mat,sharp,mirror)
def wing(name,S,mat,mirror=True):
    """S: list of (x_leading, y, z, chord, thickness); flat-faceted section"""
    sec=[(0,0),(.10,.55),(.34,1),(.68,.78),(1,.10),(1,-.10),(.68,-.6),(.34,-.8),(.10,-.45)]; v=[];f=[];n=len(sec)
    for x,y,z,c,t in S: v+=[(x-c*a,y,z+t*.5*b) for a,b in sec]
    for j in range(len(S)-1):
        for i in range(n): f.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    f+=[tuple(range(n)),tuple(range((len(S)-1)*n,len(S)*n))]; return mesh(name,v,f,mat,20,mirror)
def nozzle(x,y,z,r,L=7,mirror=True,sq=1.0):
    P=[(L,.86),(L*.55,1.0),(0,1.04),(-L*.10,1.0),(-L*.34,.86),(-L*.345,.80),(-L*.10,.80),(L*.10,.62)]; n=48; v=[];f=[]
    for a,k in P: v+=[(x+a,y+r*k*math.cos(2*math.pi*i/n),z+r*k*sq*math.sin(2*math.pi*i/n)) for i in range(n)]
    for j in range(len(P)-1):
        for i in range(n): f.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    mesh('noz',v,f,MT,28,mirror); mesh('glow',[(x+L*.02,y+r*.66*math.cos(2*math.pi*i/n),z+r*.66*sq*math.sin(2*math.pi*i/n)) for i in range(n)],[tuple(range(n))],EN,30,mirror)
    for k in (.30,.52): 
        v=[];f=[]
        for a,q in((0,k),(-L*.14,k*1.05),(-L*.14,k*1.05+.06),(0,k+.06)): v+=[(x+a,y+r*q*math.cos(2*math.pi*i/n),z+r*q*sq*math.sin(2*math.pi*i/n)) for i in range(n)]
        for j in range(3):
            for i in range(n): f.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
        mesh('vane',v,f,MT,28,mirror)
def box(c,s,mat,mirror=True,rot=None):
    M=rot or Matrix(); v=[Vector(c)+M.to_3x3()@Vector((a*s[0]/2,b*s[1]/2,d*s[2]/2)) for a in(-1,1) for b in(-1,1) for d in(-1,1)]
    return mesh('box',v,[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)],mat,20,mirror)
def on(ob,x,y,top=True):
    bpy.context.view_layer.update(); h,p,n,_=ob.ray_cast(Vector((x,y,60 if top else -60)),Vector((0,0,-1 if top else 1))); return p,n
def side(ob,x,z):
    bpy.context.view_layer.update(); h,p,n,_=ob.ray_cast(Vector((x,80,z)),Vector((0,-1,0))); return p,n
def windows(ob,xs,z):
    for x in xs:
        p,n=side(ob,x,z); q=n.to_track_quat('Z','X').to_matrix().to_4x4(); box(p,(.34,1.0,.10),WN,True,q)
def turret(ob,x,y):
    p,n=on(ob,x,y); bpy.ops.mesh.primitive_uv_sphere_add(radius=1.25,location=p,segments=32,ring_count=16); o=bpy.context.object; o.data.materials.append(GR); bpy.ops.object.shade_smooth()
    for s in(-.35,.35): bpy.ops.mesh.primitive_cylinder_add(radius=.16,depth=5,location=p+Vector((2.6,s,.55)),rotation=(0,math.pi/2,0)); bpy.context.object.data.materials.append(MT)
if which=='A':   # STINGRAY: blended wing, smooth jet
    H=loft('hull',[(52,0,-.4,.3,.15,.15,2),(44,0,-.3,3.6,1.3,1.0,1.9),(30,0,0,7.6,3.5,2.2,1.9),(12,0,.3,11.5,5.4,3.2,2.0),(-8,0,.5,14,5.9,3.7,2.1),(-26,0,.5,14,5.0,3.6,2.3),(-40,0,.4,12.2,3.6,3.0,2.7)],WH)
    wing('wing',[(26,6,-.1,62,3.4),(8,14,-.1,45,2.6),(-12,26,.5,24,1.5),(-25,37,2.0,11,.8),(-31,42,4.8,6,.35)],WH); wing('edge',[(26.7,6.2,-.1,5,1.5),(8.7,14.4,-.1,4.4,1.1),(-11.3,26.4,.5,3.2,.7),(-24.3,37.4,2.0,2.2,.45)],GR)
    wing('fin',[(-19,10,4.0,19,1.1),(-29,15.5,12.5,9,.5)],WH); wing('fintip',[(-27.3,14.6,11.1,10.8,.66),(-29.2,15.6,12.7,9,.56)],OC)
    loft('canopy',[(37.5,0,1.9,.3,.2,.3,2),(33,0,2.5,2.3,1.5,1,2),(26,0,3.3,3.0,2.1,1,2.1),(19,0,4.5,2.2,1.1,1,2),(14,0,5.0,.4,.3,.3,2)],GL,48,50)
    loft('spine',[(15,0,4.9,1.0,.7,1,2.6),(0,0,5.7,2.3,1.5,1.5,3),(-20,0,5.2,2.6,1.6,1.5,3),(-38,0,3.5,2.0,.9,1,3)],GR,40,50)
    for y,r in((4.1,3.1),(10.0,2.5)): nozzle(-41,y,.5,r)
    loft('intake',[(20,10.2,-2.0,2.2,1.2,1.0,4),(6,11,-1.6,3.0,1.6,1.3,4),(-20,11,-1.2,3.0,1.6,1.4,3)],GR,40,40,True); windows(H,[24-2.4*i for i in range(13)],1.9)
    for i in range(4): p,n=on(H,-16-4*i,7.6); box(p,(2.6,3.2,.25),HT,True,n.to_track_quat('Z','X').to_matrix().to_4x4())
    turret(H,4,8); name='STINGRAY'
elif which=='B': # LANCE: interceptor scaled up
    H=loft('hull',[(58,0,0,.15,.12,.12,2),(48,0,.1,1.6,1.3,1.1,2),(34,0,.5,3.9,3.3,2.5,2.1),(16,0,.8,6.2,4.9,3.4,2.5),(-6,0,.8,7.6,5.1,3.8,2.9),(-28,0,.7,7.8,4.5,3.8,3.1),(-44,0,.6,6.6,3.4,3.3,3.2)],WH)
    loft('pod',[(25,9.0,-.6,1.6,2.3,2.3,5),(20,9.6,-.5,2.9,3.1,2.9,5),(-5,10.4,-.2,3.7,3.3,3.1,4),(-30,10.2,.1,3.8,3.3,3.2,3),(-45,9.4,.3,3.5,3.1,3.1,2.4)],GR,48,60,True); box((25.3,9.1,-.6),(.5,2.6,3.8),GL)
    wing('wing',[(18,11,-.2,50,1.9),(2,17,-.5,32,1.5),(-22,34,-1.8,13,.7),(-28,38,-2.2,7,.3)],WH); wing('stripe',[(-9.6,25.6,-1.05,22.2,1.28),(-14.4,29,-1.3,18.6,1.12)],OC)
    wing('canard',[(38,3.4,.5,11,.8),(28,13,1.5,4,.3)],GR); wing('tail',[(-22,9.6,2.8,22,1.1),(-36,16,17,8,.4)],WH); wing('tailtip',[(-33.2,14.7,14.2,10.9,.62),(-36.2,16.1,17.2,8,.46)],OC); wing('vent',[(-26,8.5,-2.5,17,.9),(-37,13,-9,6,.3)],GR)
    loft('canopy',[(43,0,1.5,.2,.2,.3,2),(38,0,2.1,1.6,1.3,1,2),(30,0,3.3,2.3,2.2,1,2),(21,0,4.5,2.0,1.6,1,2),(13,0,5.2,.4,.4,.4,2)],GL,48,50); loft('spine',[(14,0,5.0,.9,.7,1,2.4),(0,0,5.4,1.5,1.3,1.3,2.6),(-25,0,4.9,1.7,1.5,1.3,3),(-44,0,3.5,1.2,.9,1,3)],GR,40,50)
    nozzle(-46,9.4,.3,3.1); nozzle(-45,2.9,.5,2.7); windows(H,[14-2.3*i for i in range(4)],3.0)
    for i in range(5): box((-6-5*i,10.3,3.15),(3,3.4,.5),HT)
    turret(H,2,3.6); name='LANCE'
else:            # CRESCENT: freighter-rogue, forward-swept arms round a command neck
    H=loft('hull',[(20,0,.3,4,2.2,1.6,2),(12,0,.3,13,3.8,2.6,2.1),(0,0,.4,20,5.2,3.3,2.1),(-14,0,.4,21.5,5.3,3.5,2.2),(-26,0,.4,18,4.2,3.1,2.4),(-34,0,.4,13,3.0,2.5,2.8)],WH,80)
    A=[];  
    for i in range(15):
        u=i/14; a=math.radians(-58+128*u); A.append((-6+39*math.sin(a)+ (4*u),12+17*math.cos(a)*(1-.22*u),.3,(5.6*(1-u)**.7+.5),(3.0*(1-u)**.8+.25),(2.3*(1-u)**.8+.25)))
    n=40; v=[];f=[]
    for j,(x,y,z,w,t,b) in enumerate(A):
        p=Vector(A[min(j+1,14)][:2])-Vector(A[max(j-1,0)][:2]); p.normalize(); nx,ny=-p.y,p.x
        for a,c in ring(0,z,w,t,b,1.7,n): v.append((x+nx*a,y+ny*a,c))
    for j in range(14):
        for i in range(n): f.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
    f+=[tuple(range(n)),tuple(range(14*n,15*n))]; mesh('arm',v,f,WH,32,True)
    K=loft('neck',[(53,0,.9,.4,.4,.4,2),(48,0,1.0,3.0,2.0,1.6,2.2),(39,0,1.1,4.3,3.0,2.2,2.3),(26,0,.9,3.6,2.9,2.1,2.6),(10,0,1.3,5.0,4.2,2,2.6),(-10,0,2.6,6.0,4.4,2,2.6),(-32,0,1.6,4.6,3.0,2,2.8)],GR)
    loft('canopy',[(50.5,0,1.9,.3,.2,.3,2),(47,0,2.0,2.5,1.5,1,2),(41,0,2.6,3.3,2.1,1,2.2),(36,0,3.2,2.3,1.2,1,2),(33,0,3.4,.5,.4,.3,2)],GL,48,50)
    for y,r in((0,3.0),(6.9,2.5),(13,1.9)): nozzle(-35 if y<10 else -31.5,y,.3,r,6,y>0)
    wing('fin',[(-16,15,3.2,15,1.0),(-25,21,10,7,.45)],WH); wing('fintip',[(-23.4,20,8.9,8.3,.58),(-25.2,21.1,10.2,7,.5)],OC); windows(H,[7-2.5*i for i in range(9)],1.6); windows(K,[35-2.2*i for i in range(4)],2.0)
    for a in range(-3,4): 
        q=math.radians(a*15+180); p,nn=on(H,-9+14*math.cos(q),14*math.sin(q)) ; box(p,(2.4,2.6,.3),HT,False,nn.to_track_quat('Z','X').to_matrix().to_4x4())
    turret(H,2,11); name='CRESCENT'
bpy.context.view_layer.update(); pts=[o.matrix_world@Vector(c) for o in OB for c in o.bound_box]; print('SIZE',name,[round(max(p[i] for p in pts)-min(p[i] for p in pts),1) for i in range(3)])
mats.scene(sun=(46,0,128),strength=5,fill=.05,res=(1500,844),samples=72); sc=bpy.context.scene; sc.world.node_tree.nodes['Background'].inputs[0].default_value=(.30,.42,.62,1)
l=bpy.data.lights.new('rim','SUN'); l.energy=1.6; l.color=(.45,.68,1); l.angle=.3; o=bpy.data.objects.new('rim',l); sc.collection.objects.link(o); o.rotation_euler=(math.radians(-62),0,math.radians(20))
sc.render.film_transparent=False
if sys.argv[-1]!='noshot':
    mats.cam((88,62,36),(1,2,-1),42); mats.shot(f'{out}/ship_{which}_front.png')
    mats.cam((-86,52,30),(-4,1,0),42); mats.shot(f'{out}/ship_{which}_rear.png')
    c=mats.cam((4,0,200),(4,0,0),50); c.data.type='ORTHO'; c.data.ortho_scale=118; c.rotation_euler=(0,0,0); mats.shot(f'{out}/ship_{which}_top.png')
bpy.ops.wm.save_as_mainfile(filepath=f'{out}/ship_{which}.blend')
