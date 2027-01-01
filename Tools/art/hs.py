"""Small hard-surface construction kit for Blender. Z is outward, units are metres."""
import bpy, bmesh, math, random
from mathutils import Matrix, Vector
T=Matrix.Translation
def R(a,ax='Z'): return Matrix.Rotation(math.radians(a),4,ax)
class Builder:
    def __init__(s,seed=1):
        s.v=[];s.f=[];s.m=[];s.c=[];s.mats=[];s.rng=random.Random(seed)
    def mat(s,n):
        if n not in s.mats: s.mats.append(n)
        return s.mats.index(n)
    def add(s,bm,mat,M=Matrix(),rnd=None,dirt=0.0,free=True):
        rnd=s.rng.random() if rnd is None else rnd
        mi=s.mat(mat); lay=bm.faces.layers.int.get('e'); o=len(s.v); bm.verts.index_update()
        flip=M.determinant()<0
        for v in bm.verts: s.v.append(tuple(M@v.co))
        for f in bm.faces:
            idx=[o+v.index for v in f.verts]
            s.f.append(idx[::-1] if flip else idx); s.m.append(mi)
            s.c.append((1.0 if (lay and f[lay]) else 0.0,rnd,dirt,1.0))
        if free: bm.free()
    # --- primitives -------------------------------------------------------
    def prism(s,pts,z0,z1,mat,bevel=.006,seg=2,M=Matrix(),**k):
        bm=bmesh.new(); lay=bm.faces.layers.int.new('e')
        top=[bm.verts.new((x,y,z1)) for x,y in pts]; f=bm.faces.new(top)
        if f.normal.z<0 or sum(pts[i][0]*pts[(i+1)%len(pts)][1]-pts[(i+1)%len(pts)][0]*pts[i][1] for i in range(len(pts)))<0:
            f.normal_flip()
        ex=bmesh.ops.extrude_face_region(bm,geom=[f]); nv=[g for g in ex['geom'] if isinstance(g,bmesh.types.BMVert)]
        for v in nv: v.co.z=z0
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        if bevel>0:
            es=[e for e in bm.edges if not(abs(e.verts[0].co.z-z0)<1e-7 and abs(e.verts[1].co.z-z0)<1e-7)]
            r=bmesh.ops.bevel(bm,geom=es,offset=bevel,segments=seg,profile=.5,affect='EDGES',clamp_overlap=True)
            for q in r['faces']: q[lay]=1
        s.add(bm,mat,M,**k)
    def box(s,sx,sy,sz,mat,M=Matrix(),bevel=.004,**k):
        a,b=sx/2,sy/2; s.prism([(-a,-b),(a,-b),(a,b),(-a,b)],0,sz,mat,bevel,M=M,**k)
    def cham(s,sx,sy,c,z0,z1,mat,M=Matrix(),bevel=.005,**k):
        a,b=sx/2,sy/2; s.prism([(-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),(a-c,b),(-a+c,b),(-a,b-c),(-a,-b+c)],z0,z1,mat,bevel,M=M,**k)
    def ring(s,outer,inner,z0,z1,mat,M=Matrix(),**k):
        """frame between two loops with the same point count"""
        n=len(outer); bm=bmesh.new(); lay=bm.faces.layers.int.new('e'); b=.005
        def loop(p,z): return [bm.verts.new((x,y,z)) for x,y in p]
        def mix(p,q,t): return [(a[0]+(c[0]-a[0])*t,a[1]+(c[1]-a[1])*t) for a,c in zip(p,q)]
        w=(Vector(outer[0])-Vector(inner[0])).length; t=min(.3,b/w*1.4)
        L=[loop(outer,z0),loop(outer,z1-b),loop(mix(outer,inner,t),z1),loop(mix(outer,inner,1-t),z1),loop(inner,z1-b),loop(inner,z0)]
        for i in range(5):
            for j in range(n):
                f=bm.faces.new((L[i][j],L[i][(j+1)%n],L[i+1][(j+1)%n],L[i+1][j])); f[lay]=1 if i in(1,3) else 0
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        bm.normal_update()
        up=[f for f in bm.faces if abs(f.normal.z)>.9]
        if up and up[0].normal.z<0: bmesh.ops.reverse_faces(bm,faces=bm.faces)
        s.add(bm,mat,M,**k)
    def lathe(s,prof,mat,M=Matrix(),n=32,wear=(),**k):
        """prof: list of (radius,z), revolved about Z"""
        bm=bmesh.new(); lay=bm.faces.layers.int.new('e'); rings=[]
        for r,z in prof:
            rings.append([bm.verts.new((0,0,z))] if r<1e-6 else [bm.verts.new((r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n),z)) for i in range(n)])
        for i,(a,b) in enumerate(zip(rings,rings[1:])):
            for j in range(n):
                q=(j+1)%n
                vs=[a[0],b[q],b[j]] if len(a)==1 else ([a[j],a[q],b[0]] if len(b)==1 else [a[j],a[q],b[q],b[j]])
                f=bm.faces.new(vs); f[lay]=1 if i in wear else 0
        s.add(bm,mat,M,**k)
    def cyl(s,r,h,mat,M=Matrix(),n=24,b=.003,**k):
        b=min(b,r*.4,h*.4); s.lathe([(r,0),(r,h-b),(r-b,h),(0,h)],mat,M,n,wear=(1,),**k)
    def bolt(s,x,y,z,mat='Bare',r=.011,M=Matrix()):
        h=r*.62; hx=[(r*.52*math.cos(math.radians(60*i)),r*.52*math.sin(math.radians(60*i))) for i in range(6)]
        Q=M@T((x,y,z))@R(s.rng.uniform(0,60))
        s.lathe([(r*1.5,0),(r*1.5,r*.16),(r*1.02,r*.2),(r,h*.85),(r*.86,h),(r*.6,h),(r*.5,h*.35),(0,h*.35)],mat,Q,12,wear=(3,),dirt=.35)
    def pipe(s,pts,r,mat,M=Matrix(),n=14,bend=None,**k):
        """swept tube through 3D points with rounded corners"""
        P=[Vector(p) for p in pts]; bend=bend or r*3.2; path=[P[0]]
        for a,b,c in zip(P,P[1:],P[2:]):
            d1=(a-b).normalized(); d2=(c-b).normalized(); t=min(bend,(a-b).length*.45,(c-b).length*.45)
            p0=b+d1*t; p2=b+d2*t
            for i in range(7):
                u=i/6; path.append(p0*(1-u)**2+b*2*u*(1-u)+p2*u*u)
        path.append(P[-1]); bm=bmesh.new(); bm.faces.layers.int.new('e'); rings=[]
        tan=[(path[min(i+1,len(path)-1)]-path[max(i-1,0)]).normalized() for i in range(len(path))]
        nrm=tan[0].orthogonal().normalized()
        for p,t in zip(path,tan):
            nrm=(nrm-t*nrm.dot(t)).normalized(); bi=t.cross(nrm)
            rings.append([bm.verts.new(p+(nrm*math.cos(2*math.pi*i/n)+bi*math.sin(2*math.pi*i/n))*r) for i in range(n)])
        for a,b in zip(rings,rings[1:]):
            for j in range(n): bm.faces.new((a[j],a[(j+1)%n],b[(j+1)%n],b[j]))
        bm.faces.new(rings[0][::-1]); bm.faces.new(rings[-1]); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); s.add(bm,mat,M,**k)
    def text(s,txt,size,mat,M=Matrix(),h=.0006,align='CENTER'):
        cu=bpy.data.curves.new('t','FONT'); cu.body=txt; cu.size=size; cu.align_x=align; cu.align_y='CENTER'; cu.resolution_u=3
        cu.space_character=1.06
        ob=bpy.data.objects.new('t',cu); bpy.context.scene.collection.objects.link(ob); bpy.context.view_layer.update()
        me=bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        bm=bmesh.new(); bm.from_mesh(me); bm.faces.layers.int.new('e')
        bmesh.ops.triangulate(bm,faces=bm.faces)
        s.add(bm,mat,M@T((0,0,h)),rnd=.5); bpy.data.objects.remove(ob); bpy.data.meshes.remove(me)
    # --- output -----------------------------------------------------------
    def build(s,name,sharp=38,uvscale=1.0):
        """Lettering goes into its own mesh so Nanite never simplifies it."""
        t=[i for i,m in enumerate(s.m) if s.mats[m].startswith('Stencil')]
        if t and len(t)<len(s.m):
            k=set(t); o=Builder(); o.v,o.mats=s.v,s.mats; full=(s.f,s.m,s.c)
            o.f,o.m,o.c=[[q[i] for i in t] for q in full]; s.f,s.m,s.c=[[v for i,v in enumerate(q) if i not in k] for q in full]
            o._mesh(name+'_Text',sharp,uvscale)
        return s._mesh(name,sharp,uvscale)
    def _mesh(s,name,sharp,uvscale):
        used=sorted({i for f in s.f for i in f}); re={o:n for n,o in enumerate(used)}; s.v=[s.v[i] for i in used]; s.f=[[re[i] for i in f] for f in s.f]
        um=sorted(set(s.m)); rm={o:n for n,o in enumerate(um)}; s.mats=[s.mats[i] for i in um]; s.m=[rm[i] for i in s.m]
        me=bpy.data.meshes.new(name); me.from_pydata(s.v,[],s.f); me.validate(clean_customdata=False); me.update()
        for n in s.mats: me.materials.append(bpy.data.materials.get(n) or bpy.data.materials.new(n))
        me.polygons.foreach_set('material_index',s.m); me.polygons.foreach_set('use_smooth',[True]*len(me.polygons))
        ca=me.color_attributes.new('Col','BYTE_COLOR','CORNER'); uv=me.uv_layers.new(name='UVMap')
        for p in me.polygons:
            c=s.c[p.index]; n=p.normal; ax=max(range(3),key=lambda i:abs(n[i]))
            off=c[1]*7.31
            for li in p.loop_indices:
                ca.data[li].color=c; q=me.vertices[me.loops[li].vertex_index].co
                u=(q.y,q.z) if ax==0 else ((q.x,q.z) if ax==1 else (q.x,q.y))
                uv.data[li].uv=((u[0]+off)*uvscale,(u[1]+off*.37)*uvscale)
        me.set_sharp_from_angle(angle=math.radians(sharp))
        ob=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(ob)
        w=ob.modifiers.new('wn','WEIGHTED_NORMAL'); w.keep_sharp=True; w.weight=60
        return ob
