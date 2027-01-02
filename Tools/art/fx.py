"""Small shared shapes: engine flame, shot, glow sphere, dust mote and four asteroid rocks."""
import sys,os,math; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,bmesh; from mathutils import Vector,noise; import mats
out=sys.argv[sys.argv.index('--')+1]; bpy.ops.wm.read_factory_settings(use_empty=True)
def link(name,bm,mat):
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); me.materials.append(bpy.data.materials.get(mat) or bpy.data.materials.new(mat)); me.polygons.foreach_set('use_smooth',[True]*len(me.polygons))
    o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); return o
def spin(name,prof,mat,n=40):
    bm=bmesh.new(); R=[[bm.verts.new((x,r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n))) for i in range(n)] for x,r in prof]
    for a,b in zip(R,R[1:]):
        for i in range(n): bm.faces.new((a[i],a[(i+1)%n],b[(i+1)%n],b[i]))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); link(name,bm,mat)
spin('SM_Flame',[(-10*(i/40),(.94*(1-(i/40))**.72*(1+.035*math.sin(i*.72)*(1-i/40)))*(.97+.03*min(1,i/3))+.01) for i in range(41)],'Flame',48)   # a clean taper: the shock pattern is light, not shape
spin('SM_Shot',[(.5,.0),(.47,.05),(.3,.09),(-.3,.07),(-.5,.0)],'Shot',16)
bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=128,v_segments=64,radius=1); link('SM_Glow',bm,'Glow')
bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=1,radius=.5); link('SM_Mote',bm,'Mote')
bm=bmesh.new(); n=256; R=[[bm.verts.new((r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n),0)) for i in range(n)] for r in (1.375,1.7,2.0,2.355)]   # planetary ring, in planet radii
for a,b in zip(R,R[1:]):
    for i in range(n): bm.faces.new((a[i],b[i],b[(i+1)%n],a[(i+1)%n]))
link('SM_Ring',bm,'Ring')
for k in range(4):
    bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=6,radius=1); off=Vector((k*17.3,k*5.1,-k*9.7)); sx=Vector((1,.92,.88))
    for v in bm.verts:
        d=v.co.normalized(); h=noise.fractal(d*1.1+off,1,2.1,3)*.30
        for c in range(9):                                             # craters
            q=noise.random_unit_vector() if False else Vector((math.sin(c*2.4+k),math.cos(c*1.7+k*2),math.sin(c*3.1+k*.7))).normalized(); a=(d-q).length; r=.22+.16*((c*37+k*11)%7)/7
            if a<r*1.35: t=a/r; h+=-.13*r*3*(1-t*t) if t<1 else .05*(1-(t-1)/.35)
        h+=abs(noise.fractal(d*3.3+off,1,2.0,4))*-.09+noise.fractal(d*14+off,1,2.0,4)*.016; p=d*(1+h); v.co=Vector((p.x*sx.x,p.y*sx.y,p.z*sx.z))
    mid=sorted(v.co.length for v in bm.verts)[len(bm.verts)//2]                 # the median surface is the ball the game collides with
    for v in bm.verts: v.co/=mid
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); o=link(f'SM_Rock_{k+1}',bm,'Rock'); uv=o.data.uv_layers.new(name='UVMap')
    for p in o.data.polygons:
        n=p.normal; ax=max(range(3),key=lambda i:abs(n[i]))
        for li in p.loop_indices: q=o.data.vertices[o.data.loops[li].vertex_index].co; uv.data[li].uv=((q.y,q.z) if ax==0 else (q.x,q.z) if ax==1 else (q.x,q.y))
bpy.ops.wm.save_as_mainfile(filepath=out+'/fx.blend'); print('FX OK')
