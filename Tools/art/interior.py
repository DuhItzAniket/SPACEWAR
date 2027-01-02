"""Walkable ship interior, first pass. Ship axes: X forward, Y left, Z up, metres; every object has its origin at 0,0,0.
blender -b --factory-startup -P interior.py -- OUT build|check|render [--tex DIR] [--console console.blend]
build writes interior.blend and lights.json; check walks the built meshes; render makes five eye-level previews."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,json,math,heapq
from hs import *
import mats
A=sys.argv[sys.argv.index('--')+1:]; OUT=A[0]; MODE=A[1] if len(A)>1 else 'build'
def opt(n,d=None): return A[A.index(n)+1] if n in A else d
CONSOLE=opt('--console'); TEXD=opt('--tex')
WT,PT=.14,.05          # wall thickness outside the clear room box, and the part of it taken by panels
LIGHTS=[]; OBJ={}
class Kit(Builder):
    def prism(s,pts,z0,z1,mat,bevel=.006,seg=1,M=Matrix(),**k): super().prism(pts,z0,z1,mat,bevel,seg,M=M,**k)   # single-step bevels keep the triangle count down
def new(name): OBJ[name]=Kit(len(OBJ)+3); return OBJ[name]
# ---------------------------------------------------------------- geometry helpers
def bx(B,x0,x1,y0,y1,z0,z1,mat,bv=.012,seg=1):
    x0,x1=sorted((x0,x1)); y0,y1=sorted((y0,y1)); a,b=(x1-x0)/2,(y1-y0)/2
    B.prism([(-a,-b),(a,-b),(a,b),(-a,b)],z0,z1,mat,min(bv,a*.4,b*.4,(z1-z0)*.4),seg,M=T(((x0+x1)/2,(y0+y1)/2,0)))
def beam(B,p,q,w,h,mat,bv=.015):
    p,q=Vector(p),Vector(q); d=(q-p); L=d.length; z=d/L; x=Vector((0,0,1)).cross(z)
    x=Vector((0,1,0)) if x.length<.05 else x.normalized(); y=z.cross(x)
    M=Matrix((x,y,z)).transposed().to_4x4(); M.translation=p
    B.box(w,h,L,mat,M,bv)
def tube(B,p,q,r,mat,n=12):
    p,q=Vector(p),Vector(q); M=(q-p).to_track_quat('Z','Y').to_matrix().to_4x4(); M.translation=p; B.cyl(r,(q-p).length,mat,M,n,min(.01,r*.3))
def side(ax,pos,n):
    """local (along, up, into the room) -> ship"""
    u=(0,1,0) if ax=='x' else (1,0,0); w=(n,0,0) if ax=='x' else (0,n,0); o=(pos,0,0) if ax=='x' else (0,pos,0)
    return Matrix([[u[i],(0,0,1)[i],w[i],o[i]] for i in range(3)]+[[0,0,0,1]])
def grid_slab(B,us,vs,t,M,solid,mat,back='Dark',edge=None):
    """one closed slab, front face at local z 0, made of flush cells so that it is perfectly flat; cells can be left out"""
    flip=M.determinant()<0; V={}
    def vid(i,j,k):
        if (i,j,k) not in V: V[i,j,k]=len(B.v); B.v.append(tuple(M@Vector((us[i],vs[j],-t*k))))
        return V[i,j,k]
    def f(ids,m,e=0.): B.f.append(ids[::-1] if flip else ids); B.m.append(B.mat(m)); B.c.append((e,rn,0.,1.))
    nu,nv=len(us)-1,len(vs)-1; S=[[solid((us[i]+us[i+1])/2,(vs[j]+vs[j+1])/2) for j in range(nv)] for i in range(nu)]
    at=lambda i,j: 0<=i<nu and 0<=j<nv and S[i][j]
    for i in range(nu):
        for j in range(nv):
            if not S[i][j]: continue
            rn=B.rng.random(); m=mat(i,j,(us[i]+us[i+1])/2,(vs[j]+vs[j+1])/2)
            f([vid(i,j,0),vid(i+1,j,0),vid(i+1,j+1,0),vid(i,j+1,0)],m); f([vid(i,j,1),vid(i,j+1,1),vid(i+1,j+1,1),vid(i+1,j,1)],back)
            if not at(i,j-1): f([vid(i,j,0),vid(i,j,1),vid(i+1,j,1),vid(i+1,j,0)],back)
            if not at(i,j+1): f([vid(i+1,j+1,0),vid(i+1,j+1,1),vid(i,j+1,1),vid(i,j+1,0)],back)
            if not at(i-1,j): f([vid(i,j+1,0),vid(i,j+1,1),vid(i,j,1),vid(i,j,0)],back)
            if not at(i+1,j): f([vid(i+1,j,0),vid(i+1,j,1),vid(i+1,j+1,1),vid(i+1,j+1,0)],back)
def inh(a,b,H): return any(h[0]<a<h[1] and h[2]<b<h[3] for h in H)
def cuts(a,b,step,gap,extra=()):
    """grid lines: plates of about `step`, with narrow seams, plus given lines"""
    n=max(1,round((b-a)/step)); L=[a,b]
    for i in range(1,n): c=a+(b-a)*i/n; L+=[c-gap/2,c+gap/2]
    L+=[e for e in extra if a<e<b]; L=sorted(L); R_=[L[0]]
    for v in L[1:]:
        if v-R_[-1]>.004: R_.append(v)
    R_[-1]=b; return R_
def deck(B,x0,x1,y0,y1,z,mat='Grey',seam='Dark',holes=(),up=True,step=1.2,zones=(),t=WT):
    """floor (up) or ceiling plate. holes and zones are x0,x1,y0,y1[,material]"""
    Q=list(holes)+list(zones); us=cuts(x0,x1,step,.018,[v for h in Q for v in h[:2]]); vs=cuts(y0,y1,step,.018,[v for h in Q for v in h[2:4]])
    def m(i,j,x,y):
        for q in zones:
            if q[0]<x<q[1] and q[2]<y<q[3]: return q[4]
        return seam if us[i+1]-us[i]<.02 or vs[j+1]-vs[j]<.02 else mat
    M=T((0,0,z)) if up else Matrix(((1,0,0,0),(0,1,0,0),(0,0,-1,z),(0,0,0,1)))
    grid_slab(B,us,vs,t,M,lambda x,y:not inh(x,y,holes),m)
def wall(B,ax,pos,n,a0,a1,z0,z1,S,holes=(),e0=WT,e1=WT,ribs=True,zlo=None,zhi=None,free=()):
    """structural slab with real openings, faced with separate bevelled panels. holes: a0,a1,z0,z1"""
    if ax=='y': e0,e1=min(e0,PT),min(e1,PT)     # the x walls own the corners
    M=side(ax,pos,n); H=list(holes); zb=z0-WT if zlo is None else zlo; zt=z1+WT if zhi is None else zhi
    HS=[(h[0],h[1],zb-1 if abs(h[2]-z0)<1e-6 else h[2],h[3]) for h in H]
    lines=lambda a,b,k:sorted({a,b}|{v for h in HS for v in h[k:k+2] if a+.003<v<b-.003})
    grid_slab(B,lines(a0-e0,a1+e1,0),lines(zb,zt,2),WT-PT,M@T((0,0,-PT)),lambda a,z:not inh(a,z,HS),lambda *q:'Dark')
    h=z1-z0; tiers=S.get('tiers') or [(0,.16,'Dark'),(.175,1.0,S['lo']),(1.015,1.11,S['trim']),(1.125,h-.46,S['hi']),(h-.445,h,S['lo'])]
    br=sorted({a0,a1}|{v for q in H for v in q[:2] if a0<v<a1}); cols=[]
    for a,b in zip(br,br[1:]):
        k=max(1,round((b-a)/1.25)); cols+=[(a+(b-a)*i/k,a+(b-a)*(i+1)/k) for i in range(k)]
    def piece(a,b,c,d,mt):
        if b-a<.03 or d-c<.03: return
        B.cham(b-a-.012,d-c,min(.03,(b-a)*.2,(d-c)*.2),-PT-.005,0,mt,M@T(((a+b)/2,(c+d)/2,0)),.008,)
        if mt==S['lo'] and .5<d-c<1 and b-a>.9 and B.rng.random()<.30:      # service vent, recess look
            B.cham((b-a)*.6,.30,.03,0,.014,'Panel',M@T(((a+b)/2,(c+d)/2,0)),.005)
            for i in range(4): B.box((b-a)*.5,.022,.012,'Steel',M@T(((a+b)/2,(c+d)/2-.09+.06*i,.012)),.004)
    for a,b in cols:
        for c,d,mt in tiers:
            seg=[(z0+c,z0+d)]
            for q in H:
                if q[0]<(a+b)/2<q[1]: seg=[s for (u,v) in seg for s in ((u,min(v,q[2])),(max(u,q[3]),v)) if s[1]-s[0]>.03]
            for u,v in seg: piece(a,b,u,v,mt)
        if S.get('glow') and not inh((a+b)/2,z1-.16,H): B.box(b-a-.10,.035,.014,S['glow'],M@T(((a+b)/2,z1-.16,-.002)),.004)
    if ribs:
        for a in {c for q in cols for c in q}:
            if a-a0<.3 or a1-a<.3 or any(q[0]-.32<a<q[1]+.32 for q in H) or any(q[0]-.1<a<q[1]+.1 for q in free): continue
            B.cham(.13,h,.02,0,.06,S['rib'],M@T((a,z0+h/2,0)),.01)
def ceil_ribs(B,x0,x1,y0,y1,z,S,along='x',step=1.6,d=.09,skip=()):
    a0,a1=(x0,x1) if along=='x' else (y0,y1); n=max(2,round((a1-a0)/step))
    for i in range(1,n):
        a=a0+(a1-a0)*i/n
        if any(s0<a<s1 for s0,s1 in skip): continue
        if along=='x': bx(B,a-.07,a+.07,y0,y1,z-d,z+.01,S['rib'],.015)
        else: bx(B,x0,x1,a-.07,a+.07,z-d,z+.01,S['rib'],.015)
def portal(B,ax,p0,p1,c,w,h,z,mat='Frame',glow='GlowWin',t=.16,ch=.15,sill='Steel'):
    """framed opening through both walls, p0<p1 are the two room faces; also fills the floor between the rooms"""
    M=side(ax,p0-.045,1) ; D=p1-p0+.09; a=w/2; o=a+t; k=ch
    pts=[(-o,0),(-a,0),(-a,h-k),(-a+k,h),(a-k,h),(a,h-k),(a,0),(o,0),(o,h+t-.14),(o-.14,h+t),(-o+.14,h+t),(-o,h+t-.14)]
    if not k: pts=[(-o,0),(-a,0),(-a,h),(a,h),(a,0),(o,0),(o,h+t),(-o,h+t)]
    B.prism(pts,0,D,mat,.012,1,M=M@T((c,z,0)))
    if sill:
        r=(p0+PT,p1-PT,c-a-.08,c+a+.08); r=r if ax=='x' else r[2:]+r[:2]; bx(B,*r,z-WT,z,sill,0)
    if glow:
        for w0 in(-.007,D-.005):
            for s in(-1,1): B.box(.03,h*.62,.012,glow,M@T((c+s*(a+t*.55),z+h*.5,w0)),.003)
def porthole(B,ax,pos,n,c,zc,w,h,r,mat='Frame',depth=None):
    """rounded open window: the ring hides the square opening in the wall slab"""
    def rr(w,h,r): return [(sx*(w/2-r)+r*math.cos(math.radians(a0+15*i)),sy*(h/2-r)+r*math.sin(math.radians(a0+15*i))) for sx,sy,a0 in((1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)) for i in range(7)]
    M=side(ax,pos,n)@T((c,zc,0)); B.ring(rr(w+.26,h+.26,r+.13),rr(w,h,r),-(depth or WT)-.005,.05,mat,M)
def rail(B,pts,h=1.05,mat='Steel',top='Frame',step=1.3,r=.022):
    P=[Vector(p) for p in pts]; done=[]
    for a,b in zip(P,P[1:]):
        n=max(1,round((b-a).length/step))
        for i in range(n+1):
            p=a.lerp(b,i/n)
            if any((p-q).length<.05 for q in done): continue
            done.append(p); bx(B,p.x-.022,p.x+.022,p.y-.022,p.y+.022,p.z,p.z+h-.01,mat,.006)
        for k in(.36,.70): tube(B,a+Vector((0,0,h*k)),b+Vector((0,0,h*k)),.014,mat,8)
        beam(B,a+Vector((0,0,h)),b+Vector((0,0,h)),.06,.045,top,.012)
def stairs(B,x0,d,y0,y1,z0,rise,n,tread,solid=True,mat='Grey',glow='GlowWin',last=0.,base=None):
    """n risers starting at x0, going in direction d. `last` is the depth of the top landing"""
    for i in range(n):
        a=x0+d*tread*i; b=a+d*(last if i==n-1 else tread); z=z0+rise*(i+1)
        if b==a: continue
        bx(B,a,b,y0,y1,(base if base is not None else z0) if solid else z-rise-.05,z,mat,.008)
        if glow: bx(B,a-d*.004,a+d*.01,y0+.12,y1-.12,z-.055,z-.035,glow,0)
    if not solid:
        e=x0+d*tread*(n-1)
        for y in(y0-.03,y1+.03): beam(B,(x0,y,z0+.08),(e,y,z0+rise*n-.10),.06,.26,'Frame')
def lamp(B,room,x,y,z,sx,sy,lm,col,glow='Lamp',n=(0,0,-1),body='Frame'):
    bx(B,x-sx/2-.05,x+sx/2+.05,y-sy/2-.05,y+sy/2+.05,z-.05,z+.01,body,.012); bx(B,x-sx/2,x+sx/2,y-sy/2,y+sy/2,z-.058,z-.04,glow,.003)
    light(room,x,y,z-.10,'rect',sx,sy,lm,col,n)
def light(room,x,y,z,ty,w,h,lm,col,d=(0,0,-1)):
    LIGHTS.append(dict(room=room,x=round(x,3),y=round(y,3),z=round(z,3),type=ty,w=w,h=h,lumens=lm,color=list(col),dir=list(d)))
def ball(B,r,mat,M,n=20): B.lathe([(r*math.sin(math.pi*i/10) if 0<i<10 else 0,-r*math.cos(math.pi*i/10)) for i in range(11)],mat,M,n)
def crate(B,x,y,z,sx,sy,sz,mat='Grey',trim='Dark'):
    bx(B,x-sx/2,x+sx/2,y-sy/2,y+sy/2,z,z+sz,mat,.025)
    for k in(.06,.82): bx(B,x-sx/2-.012,x+sx/2+.012,y-sy/2-.012,y+sy/2+.012,z+sz*k,z+sz*(k+.12),trim,.008)
    bx(B,x-.10,x+.10,y-sy/2-.03,y+sy/2+.03,z+sz*.42,z+sz*.56,'Steel',.006)
def screen(B,ax,pos,n,c,z,w,h,glow='GlowTeal',rows=4):
    """wall display: bezel, dark glass and a few lit bars, no text"""
    M=side(ax,pos,n)@T((c,z,0)); B.cham(w,h,.04,0,.05,'Panel',M,.01); B.cham(w-.10,h-.10,.03,.05,.055,'Key',M,.002)
    for i in range(rows):
        L=(w-.25)*(.35+.6*B.rng.random()); B.box(L,min(.03,h/rows*.3),.006,glow,M@T((-(w-.25)/2+L/2,-h/2+.12+(h-.24)*i/max(1,rows-1),.054)),.001)
def desk(B,x0,x1,y0,y1,z,h,face,glow='GlowTeal'):
    """console with a sloped lit top; `face` is the side the operator stands on: x+,x-,y+,y-"""
    bx(B,x0,x1,y0,y1,z,z+h-.28,'Panel',.02); L=(x1-x0,y1-y0); ax=face[0]; s=1 if face[1]=='+' else -1
    w,dp=(L[1],L[0]) if ax=='x' else L; cx,cy=(x0+x1)/2,(y0+y1)/2
    M=T((cx,cy,z+h-.28))@R({'y-':0,'y+':180,'x+':90,'x-':-90}[face]); d=dp/2
    B.prism([(-d,0),(d,0),(d,.42),(d-.10,.42),(-d,.10)],-w/2,w/2,'Frame',.012,1,M=M@Matrix(((0,0,1,0),(1,0,0,0),(0,1,0,0),(0,0,0,1))))
    a=math.atan2(.32,2*d-.10); Q=M@T((0,-d+(2*d-.10)/2,.26))@Matrix.Rotation(a,4,'X'); k=max(1,int(w/.75)); ln=math.hypot(.32,2*d-.10)
    for i in range(k):
        q=Q@T((-w/2+w*(i+.5)/k,0,0)); B.cham(w/k-.08,ln-.10,.02,-.02,.012,'Key',q,.004)
        for j in range(3): l=(w/k-.24)*(.4+.6*B.rng.random()); B.box(l,.018,.004,glow,q@T((-(w/k-.24)/2+l/2,-ln*.25+ln*.22*j,.012)),0)
def chair(B,x,y,z,seat,face=0,w=.52,mat='Pad',shell='Frame',arms=True):
    M=T((x,y,z))@R(face); B.cyl(.22,.035,'Steel',M,24,.01); B.cyl(.07,seat-.14,'Steel',M,16,.005); B.cham(.50,w,.06,seat-.16,seat-.09,shell,M,.015); B.cham(.50,w-.05,.07,seat-.09,seat,mat,M@T((.02,0,0)),.03)
    Q=M@T((-.20,0,seat-.05))@R(-11,'Y'); B.prism([(-w*.36,0),(w*.36,0),(w*.5,.16),(w*.5,.55),(w*.36,.74),(-w*.36,.74),(-w*.5,.55),(-w*.5,.16)],-.11,-.03,shell,.02,M=Q@Matrix(((0,0,1,0),(1,0,0,0),(0,1,0,0),(0,0,0,1)))); B.cham(.03,w*.5,.01,.14,.58,'Dark',Q@T((-.115,0,0)),.01); [B.box(.02,w*.4,.03,'Steel',Q@T((-.13,0,.22+.09*i)),.005) for i in range(4)]; B.cham(.10,w-.08,.03,.02,.70,mat,Q,.03); B.cham(.11,.28,.03,.74,.96,mat,Q@T((-.01,0,0)),.03); B.box(.03,.06,.2,'Steel',Q@T((-.06,0,.62)),.005)
    if arms:
        for s in(-1,1): B.cham(.34,.07,.02,seat+.16,seat+.20,mat,M@T((0,s*(w/2+.04),0)),.012); B.box(.05,.04,.30,'Steel',M@T((-.10,s*(w/2+.04),seat-.13)),.006)
def bunk(B,x0,x1,y0,y1,z,shell='Frame',pillow=1,blanket='Panel'):
    bx(B,x0,x1,y0,y1,z-.12,z,shell,.015); bx(B,x0+.04,x1-.04,y0+.05,y1-.04,z,z+.14,'Bone',.04,2)
    a=x1-.50 if pillow>0 else x0+.10; bx(B,a,a+.40,y0+.15,y1-.15,z+.13,z+.24,'White',.05,2); b=(x0+.10,x1-.75) if pillow>0 else (x0+.75,x1-.10); bx(B,*b,y0+.03,y1-.02,z+.06,z+.165,blanket,.03,2)
def gun(B,M,L=1.0):
    """long arm lying along local z, muzzle up"""
    B.box(.05,.09,L*.42,'Dark',M@T((0,0,L*.22)),.01); B.cyl(.018,L*.45,'Steel',M@T((0,.015,L*.60)),10); B.cyl(.03,L*.16,'Bare',M@T((0,.015,L*.52)),10); B.box(.045,.13,L*.24,'Panel',M,.02); B.box(.04,.16,.07,'Key',M@T((0,-.08,L*.38)),.01); B.box(.03,.03,.16,'Ochre',M@T((0,.065,L*.34)),.005)
W_=(1,.80,.58); COOL=(.78,.92,1); TEAL=(.35,.92,.88); AMB=(1,.62,.28); NEUT=(1,.93,.84)
def style(lo,hi,trim='Steel',rib='Frame',glow='GlowWin'): return dict(lo=lo,hi=hi,trim=trim,rib=rib,glow=glow)
# ---------------------------------------------------------------- rooms
def flight():
    B=new('SM_Int_FlightDeck'); S=style('Grey','Bone','Dark','Frame','GlowAmber'); x0,x1,z=14.9,20.5,1.9; zc=4.2; sl=2.80; hx=16.0
    deck(B,x0-.05,x1+.05,-2.05,2.05,z,'Grey'); deck(B,x0-.05,hx,-2.05,2.05,zc,'Panel',up=False)
    for s in(-1,1): wall(B,'y',2*s,-s,x0,hx,z,zc,S,ribs=False,e1=-.0); wall(B,'y',2*s,-s,hx,x1,z,sl,{**S,'glow':None,'tiers':[(0,.16,'Dark'),(.175,.90,'Grey')]},e0=0,zhi=sl,ribs=False)
    wall(B,'x',x0,1,-2,2,z,zc,S,[(-.73,.73,z,zc+WT)],ribs=False)
    wall(B,'x',x1,-1,-2,2,z,sl,{**S,'glow':None,'tiers':[(0,.16,'Dark'),(.175,.90,'Grey')]},zhi=sl,ribs=False); bx(B,x1+.10,x1+.26,-2.14,2.14,z-.14,sl+.02,'Dark')
    portal(B,'x',14.6,14.9,0,1.3,2.2,z,ch=0,glow='GlowAmber',t=.12); bx(B,14.6,14.9,-.85,.85,4.25,4.40,'Dark')
    # canopy: big open panes between heavy frames, leaning inwards
    M=side('x',hx-.02,1); B.prism([(-2.14,z-.05),(-1.92,z-.05),(-1.92,sl+.05),(-1.28,zc-.04),(1.28,zc-.04),(1.92,sl+.05),(1.92,z-.05),(2.14,z-.05),(2.14,zc+.14),(-2.14,zc+.14)],-.12,.10,'Frame',.012,M=M)
    bot=lambda x,s:(x,s*2.04,sl); top=lambda x,s:(x,s*1.34,zc+.03); fx,tx=x1+.08,20.30
    for s in(-1,1):
        beam(B,(hx-.05,s*2.04,sl),(fx+.07,s*2.04,sl),.20,.16,'Frame'); beam(B,top(hx-.05,s),top(tx+.08,s),.17,.15,'Frame')
        for x in(17.5,19.0): beam(B,bot(x,s),top(x,s),.11,.13,'Frame')
        beam(B,bot(fx,s),top(tx,s),.16,.16,'Frame'); beam(B,(fx,s*.95,sl),(tx,s*.66,zc+.03),.10,.10,'Frame')
        bx(B,hx+.15,x1-.1,s*1.945,s*1.975,sl-.13,sl-.10,'GlowAmber',0)
    beam(B,(fx,-2.1,sl),(fx,2.1,sl),.20,.16,'Frame')
    for x in(17.5,19.0,tx): beam(B,(x,-1.34,zc+.03),(x,1.34,zc+.03),.13,.14,'Frame')
    bx(B,17.62,x1+.04,-2.04,2.04,z,2.098,'Panel',.008); bx(B,17.612,17.63,-1.8,1.8,2.03,2.055,'GlowAmber',0)
    # pilot: the seated eye is at x 18.3, z 3.18
    chair(B,18.24,0,2.11,.29,0,.54,arms=False); chair(B,16.25,-1.32,z,.48,0,.50)
    desk(B,16.95,17.45,-1.95,-.98,z,1.02,'x-'); screen(B,'y',-2,1,16.2,2.45,.0+.8,.42,'GlowTeal',3)
    bx(B,15.2,17.4,1.62,1.99,z,2.62,'Panel',.02); [bx(B,15.3+.42*i,15.66+.42*i,1.60,1.64,2.0,2.5,'Key',.01) for i in range(5)]; [bx(B,15.34+.14*i,15.42+.14*i,1.70,1.86,2.615,2.64,('GlowTeal','Steel','GlowAmber','Steel')[i%4],.004) for i in range(14)]
    for s in(-1,1): bx(B,15.0,15.8,s*.98,s*1.9,zc-.05,zc+.01,'Frame',.015)
    lamp(B,'FlightDeck',15.45,0,zc,.35,1.2,1300,(1,.72,.42),'GlowAmber'); bx(B,17.43,17.57,-.5,.5,4.13,4.16,'GlowWin',.004); light('FlightDeck',17.5,0,4.10,'rect',.14,1.0,450,(1,.82,.62)); light('FlightDeck',19.3,0,3.95,'point',.3,.3,420,(.70,.82,1))
def nav():
    B=new('SM_Int_Nav'); S=style('Grey','Panel','Steel','Frame','GlowTeal'); x0,x1,y0,y1,z,zc=8.7,14.6,-3.4,3.4,.3,3.0; HT=(9.1,10.1,-3.1,-2.1); SW=(12.2,14.75,-.75,.75)
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Panel',holes=[HT],zones=[(8.65,12.5,-.62,-.56,'GlowTeal'),(8.65,12.5,.56,.62,'GlowTeal')]); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Grey',holes=[SW],up=False)
    wall(B,'y',y0,1,x0,x1,z,zc,S,free=[(11.1,13.2)]); wall(B,'y',y1,-1,x0,x1,z,zc,S); wall(B,'x',x0,1,y0,y1,z,zc,S,[(-.73,.73,z,z+2.43)],free=[(1.3,2.9)]); wall(B,'x',x1,-1,y0,y1,z,zc,S,[(-.74,.74,1.76,zc+WT)])
    for s in(-1,1): bx(B,12.06,14.74,s*.745,s*.89,zc-.03,4.29,'Bone',0); bx(B,12.4,14.4,s*.735,s*.76,3.95,3.99,'GlowWin',0)
    bx(B,12.06,12.215,-.74,.74,zc-.045,4.29,'Bone',0); bx(B,12.1,14.74,-.76,.76,4.15,4.29,'Panel',0)
    ceil_ribs(B,x0,x1,y0,y1,zc,S,skip=[(12.0,15)]); 
    stairs(B,12.5,1,-.74,.74,z,.2,8,.3,last=.05)
    for s in(-1,1):
        B.prism([(12.45,.3),(14.6,.3),(14.6,2.78),(12.45,1.30)],0,.08,'Frame',.015,1,M=side('y',s*.75,s)); beam(B,(12.42,s*.79,1.33),(14.58,s*.79,2.82),.10,.05,'Ochre')
        for i in range(3):
            a=s*(1.05+.74*i); bx(B,13.75,14.55,a,a+s*.70,z,2.45,'Dark',.02)
            for k in range(7): bx(B,13.735,13.76,a+s*.07,a+s*.63,.45+.27*k,.66+.27*k,'Panel',.006); bx(B,13.727,13.74,a+s*.10,a+s*(.16+.3*B.rng.random()),.54+.27*k,.56+.27*k,'GlowTeal',0)
    desk(B,11.2,13.1,-3.35,-2.75,z,1.1,'y+'); screen(B,'y',y0,1,12.1,2.0,1.7,.75,'GlowTeal',5); screen(B,'x',x0,1,2.1,1.8,1.5,.9,'GlowTeal',5)
    # star map table: a real brass-like orrery standing on a lit dish
    Q=T((10.75,2.1,z)); B.lathe([(.62,0),(.62,.08),(.40,.16),(.34,.55),(.66,.74),(.80,.78),(.82,.84),(.80,.90),(.70,.90)],'Frame',Q,48,wear=(6,)); B.lathe([(.70,.89),(0,.89)],'GlowTeal',Q,48); B.lathe([(.72,.895),(.66,.915),(.60,.895)],'Steel',Q,48)
    B.cyl(.022,.78,'Steel',Q@T((0,0,.88)),12); ball(B,.13,'GlowAmber',Q@T((0,0,1.62)),24)
    for i,(r,t,a) in enumerate(((.30,12,20),(.46,-10,140),(.62,7,250))):
        P=Q@T((0,0,1.32+.10*i))@R(t,'X'); B.pipe([(r*math.cos(k*math.pi/16),r*math.sin(k*math.pi/16),0) for k in range(33)],.008,'Bare',P,8); tube_M=P@R(a); B.box(r,.012,.012,'Steel',tube_M@T((r/2,0,-.006)),0); ball(B,.05,('GlowTeal','Ochre','Bone')[i],tube_M@T((r,0,0)),16)
    # hatch and ladder down to the workshop
    for r in((9.02,9.11,-3.18,-2.02),(10.09,10.18,-3.18,-2.02),(9.11,10.09,-3.18,-3.09),(9.11,10.09,-2.11,-2.02)): bx(B,*r,-.44,.315,'Ochre',.004)
    rail(B,[(9.0,-2.02,z),(9.0,-3.2,z),(10.2,-3.2,z),(10.2,-2.02,z)],step=.6)
    for x in(9.35,9.85): bx(B,x-.025,x+.025,-3.06,-3.01,-3.0,1.35,'Steel',.008)
    for i in range(13): tube(B,(9.35,-3.035,-2.72+.27*i),(9.85,-3.035,-2.72+.27*i),.016,'Bare',8)
    lamp(B,'Nav',10.6,0,zc,2.2,.28,1700,(.55,.90,1),'GlowTeal'); light('Nav',10.75,2.1,1.45,'point',.3,.3,700,TEAL); light('Nav',13.3,0,4.08,'rect',1.6,.8,500,W_)
def commons():
    B=new('SM_Int_Commons'); S=style('Bone','White','Ochre','Frame','GlowWin'); x0,x1,y0,y1,z,zc=0,8.4,-5,5,.3,3.0
    deck(B,-.05,8.45,-5.05,5.05,z,'Panel',zones=[(2.2,6.0,-1.55,1.55,'Grey')]); deck(B,-.05,5.45,5.05,7.75,z,'Grey',step=.9); deck(B,-.05,8.45,-5.05,5.05,zc,'Bone',up=False); deck(B,-.05,5.45,5.05,7.75,zc,'Bone',up=False)
    D=lambda c,w=1.3:(c-w/2-.08,c+w/2+.08,z,z+2.43)
    wall(B,'x',x1,-1,y0,y1,z,zc,S,[D(0)],free=[(-4.6,-1.2),(1.3,5)]); wall(B,'x',x0,1,y0,y1,z,zc,S,[D(4.1),D(-4.1),D(2.1)],e1=0); wall(B,'y',y0,1,x0,x1,z,zc,S,[D(2.2)]); wall(B,'y',y1,-1,5.45,x1,z,zc,S,e0=0)
    WN=(1.35,4.05,1.50,2.45); wall(B,'y',7.7,-1,0,5.4,z,zc,S,[WN],ribs=False); wall(B,'x',0,1,5.0,7.7,z,zc,S,e0=0,ribs=False); wall(B,'x',5.4,-1,5.0,7.7,z,zc,S,e0=-.0,ribs=False)
    porthole(B,'y',7.7,-1,2.7,1.975,2.66,.91,.30)
    # galley arch
    bx(B,-.03,.20,4.94,5.20,z,zc,'Frame',.02); bx(B,5.18,5.52,4.94,5.20,z,zc,'Frame',.02); bx(B,.2,5.18,4.96,5.18,2.66,zc+.01,'Frame',.02); bx(B,.4,5.0,4.95,4.97,2.72,2.76,'GlowWin',0)
    for c in(4.1,-4.1,2.1): portal(B,'x',-.3,0,c,1.3,2.35,z)
    portal(B,'x',8.4,8.7,0,1.3,2.35,z); portal(B,'y',-5.3,-5.0,2.2,1.3,2.35,z)
    ceil_ribs(B,x0,x1,y0,y1,zc,S,step=1.4,skip=[(2.2,6.0)])
    # lit ceiling recess above a round-ended table
    def oval(l,w,n=12): r=w/2; return [(l/2-r+r*math.cos(math.radians(-90+180*i/n)),r*math.sin(math.radians(-90+180*i/n))) for i in range(n+1)]+[(-l/2+r+r*math.cos(math.radians(90+180*i/n)),r*math.sin(math.radians(90+180*i/n))) for i in range(n+1)]
    C=T((4.1,0,0)); dn=Matrix.Scale(-1,4,(0,0,1)); B.ring(oval(3.9,2.3),oval(3.3,1.7),-.02,.14,'Frame',C@T((0,0,zc))@dn); B.prism(oval(3.32,1.72),0,.03,'Panel',0,1,M=C@T((0,0,zc-.03))); B.ring(oval(3.28,1.68),oval(3.10,1.50),-.01,.05,'GlowWin',C@T((0,0,zc-.03))@dn)
    bx(B,3.0,5.2,-.20,.20,zc-.075,zc-.02,'Lamp',.01); light('Commons',4.1,0,zc-.16,'rect',2.9,1.3,3600,W_)
    B.prism(oval(3.0,1.15),.70,.76,'Bone',.018,2,M=C@T((0,0,z))); B.prism(oval(2.86,1.01),.64,.70,'Dark',.01,1,M=C@T((0,0,z)))
    for x in(3.3,4.9): B.lathe([(.34,0),(.34,.04),(.12,.12),(.10,.55),(.28,.65)],'Steel',T((x,0,z)),28)
    for s in(-1,1): bx(B,3.0,5.2,s*.80,s*1.20,z+.40,z+.50,'Pad',.03,2); bx(B,3.0,5.2,s*.82,s*1.18,z+.34,z+.40,'Frame',.01); [bx(B,x-.05,x+.05,s*.85,s*1.15,z,z+.34,'Steel',.01) for x in(3.3,4.9)]
    for x,y in((3.5,.2),(4.5,-.25)): B.lathe([(.05,0),(.055,.10),(.045,.10),(.04,.01),(0,.01)],'Red',T((x,y,z+.76)),16)
    B.lathe([(.08,0),(.17,.07),(.16,.075),(.07,.015),(0,.015)],'Steel',T((4.05,.1,z+.76)),24)
    # lounge corner (port forward)
    bx(B,7.55,8.35,1.45,4.95,z,z+.28,'Frame',.02); bx(B,6.0,7.55,4.15,4.95,z,z+.28,'Frame',.02)
    for a,b in((1.48,2.60),(2.62,3.74),(3.76,4.93)): bx(B,7.56,8.16,a,b,z+.28,z+.46,'Pad',.05,2); bx(B,8.12,8.33,a,b,z+.42,z+.92,'Pad',.05,2)
    for a,b in((6.02,6.77),(6.79,7.54)): bx(B,a,b,4.17,4.75,z+.28,z+.46,'Pad',.05,2); bx(B,a,b,4.72,4.93,z+.42,z+.92,'Pad',.05,2)
    B.lathe([(.26,0),(.26,.03),(.05,.06),(.05,.34),(.42,.37),(.42,.41),(0,.41)],'Steel',T((6.65,3.15,z)),32)
    # ship status board and trophy shelf (starboard forward)
    screen(B,'x',x1,-1,-2.9,1.95,2.6,1.15,'GlowAmber',6); bx(B,7.85,8.38,-4.5,-1.3,z,z+.86,'Frame',.02); [bx(B,7.83,7.86,-4.44+.79*i,-3.72+.79*i,z+.1,z+.78,'Bone',.01) for i in range(4)]
    for y,m in((-4.1,'Ochre'),(-3.3,'Bare'),(-2.4,'Steel')): B.lathe([(.10,0),(.10,.03),(.03,.06),(.03,.14),(.10,.22),(.07,.30),(0,.33)],m,T((8.1,y,z+.86)),20)
    for i in range(5): bx(B,4.2+.62*i,4.78+.62*i,-4.98,-4.55,z,z+2.05,'Bone',.02); bx(B,4.68+.62*i,4.72+.62*i,-4.56,-4.53,z+.95,z+1.2,'Steel',.005)
    # galley
    bx(B,.95,5.35,7.10,7.68,z+.10,z+.88,'Frame',.015); bx(B,.95,5.35,7.20,7.68,z,z+.10,'Dark',.005); bx(B,.93,5.37,7.04,7.69,z+.88,z+.93,'Steel',.012)
    for i in range(7): bx(B,1.0+.62*i,1.58+.62*i,7.08,7.11,z+.16,z+.84,'Bone',.01); bx(B,1.15+.62*i,1.43+.62*i,7.055,7.085,z+.76,z+.785,'Bare',.005)
    for x in(4.3,4.75): B.lathe([(.15,0),(.15,.012),(.12,.014),(.11,.006),(0,.006)],'Dark',T((x,7.35,z+.928)),28); 
    B.lathe([(.12,0),(.13,.14),(.135,.15),(.12,.15),(.115,.02),(0,.02)],'Bare',T((4.3,7.35,z+.94)),24); B.pipe([(2.4,7.6,z+.93),(2.4,7.6,z+1.22),(2.4,7.38,z+1.22),(2.4,7.38,z+1.14)],.014,'Bare',n=10); bx(B,2.05,2.75,7.18,7.52,z+.925,z+.938,'Bare',.004)
    bx(B,.03,.88,6.55,7.68,z,z+2.25,'White',.03); bx(B,.875,.895,6.60,7.1,z+.1,z+2.1,'Bone',.008); bx(B,.875,.895,7.13,7.63,z+.1,z+2.1,'Bone',.008); [bx(B,.89,.93,y,y+.03,z+.9,z+1.5,'Steel',.006) for y in(7.04,7.16)]
    bx(B,4.55,5.38,7.30,7.69,z+1.45,z+2.2,'Bone',.02)
    lamp(B,'Commons',2.7,6.3,zc,2.4,.25,1500,W_); light('Commons',7.0,-3.0,2.55,'rect',.8,2.2,900,W_); lamp(B,'Commons',7.0,3.0,zc,.25,1.4,1,W_); LIGHTS.pop(); lamp(B,'Commons',7.0,-3.0,zc,.25,2.2,1,W_); LIGHTS.pop()
def airlock():
    B=new('SM_Int_Airlock'); S=style('Grey','White','Ochre','Steel','GlowTeal'); x0,x1,y0,y1,z,zc=0,5.2,-7.7,-5.3,.3,3.0
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Dark',step=.6,zones=[(1.4,3.0,-7.75,-7.45,'Ochre'),(1.4,3.0,-5.55,-5.25,'Ochre')]); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Grey',up=False)
    hole=(1.47,2.93,z,z+2.43); wall(B,'y',y1,-1,x0,x1,z,zc,S,[hole],ribs=False); wall(B,'y',y0,1,x0,x1,z,zc,S,[hole],ribs=False); wall(B,'x',x0,1,y0,y1,z,zc,S,ribs=False); wall(B,'x',x1,-1,y0,y1,z,zc,S,ribs=False)
    portal(B,'y',-7.90,-7.7,2.2,1.3,2.35,z-.0,glow='GlowRed',sill=None); bx(B,1.4,3.0,-7.95,-7.70,z-WT,z,'Steel',0)
    # closed outer door with one small open window
    M=side('y',-7.80,1); w=(1.98,2.42,1.55,2.05); grid_slab(B,[1.5,w[0],w[1],2.9],[z-.02,w[2],w[3],2.68],.11,M,lambda a,b:not inh(a,b,[w]),lambda *q:'White'); porthole(B,'y',-7.80,1,2.2,1.8,.40,.46,.12,depth=.11)
    for a,b in((.45,1.35),(2.22,2.6)): B.cham(1.14,b-a,.05,0,.03,'Bone',M@T((2.2,(a+b)/2,0)),.01)
    B.pipe([(.17*math.cos(k*math.pi/12),.17*math.sin(k*math.pi/12),.09) for k in range(25)],.016,'Ochre',M@T((2.2,1.0,0)),8); B.cyl(.045,.10,'Steel',M@T((2.2,1.0,.02)),14); [B.box(.33,.02,.02,'Steel',M@T((2.2,1.0,.08))@R(a),.004) for a in(0,90)]
    # hanging suits
    def suit(x,y,f):
        Q=T((x,y,z))@R(f); B.cham(.10,.62,.03,.05,2.15,'Panel',Q@T((-.13,0,0)),.02); B.cham(.24,.44,.08,1.02,1.60,'White',Q@T((.05,0,0)),.05); B.cham(.15,.34,.04,1.10,1.55,'Grey',Q@T((.20,0,0)),.02)
        B.lathe([(0,.0),(.11,.02),(.165,.10),(.165,.20),(.11,.30),(0,.33)],'White',Q@T((.06,0,1.62)),20); B.cham(.05,.20,.015,1.72,1.86,'Ochre',Q@T((.205,0,0)),.02)
        for s in(-1,1): B.pipe([(.05,s*.24,1.52),(.07,s*.30,1.2),(.12,s*.28,.90)],.065,'White',Q,10,bend=.1); B.pipe([(.05,s*.11,1.05),(.05,s*.12,.6),(.06,s*.12,.24)],.085,'White',Q,10,bend=.1); B.cham(.26,.14,.04,.13,.25,'Dark',Q@T((.10,s*.12,0)),.02)
    for y in(-7.25,-6.5,-5.75): suit(.20,y,0)
    suit(5.0,-7.2,180); suit(5.0,-6.5,180); bx(B,3.35,4.55,-7.68,-7.28,z+.40,z+.47,'Pad',.02); bx(B,3.4,4.5,-7.68,-7.33,z,z+.40,'Panel',.015)
    screen(B,'y',y1,-1,3.7,1.75,.8,.55,'GlowTeal',4); lamp(B,'Airlock',2.2,-6.5,zc,1.6,.25,1300,COOL); light('Airlock',2.2,-7.45,2.60,'rect',1.0,.05,120,(1,.25,.15),(0,0,-1)); bx(B,1.7,2.7,-7.66,-7.60,2.84,2.89,'GlowRed',.005)
def passage(port):
    s=1 if port else -1; B=new('SM_Int_PassPort' if port else 'SM_Int_PassStbd'); S=style('Bone','Pad','Ochre','Frame','GlowWin') if port else style('Grey','Grey','Ochre','Steel','GlowWin')
    x0,x1,z,zc=-13.3,-.3,.3,3.0; o=lambda a,b:tuple(sorted((a*s,b*s)))
    deck(B,x0-.05,x1+.05,*o(2.94,5.05),z,'Panel' if port else 'Grey',zones=[(x0-.05,x1+.05,*o(3.02,3.10),'Ochre')] if not port else ()); deck(B,x0-.05,x1+.05,*o(2.94,5.05),zc,'Bone' if port else 'Dark',up=False)
    D=lambda c,w=1.3:(c-w/2-.08,c+w/2+.08,z,z+2.43); H=[D(-3.35),D(-9.95)] if port else [D(-2.75),D(-10.95),(-9.75,-8.05,1.30,2.30)]
    wall(B,'y',5*s,-s,x0,x1,z,zc,S,H); e=dict(e0=0) if port else dict(e1=0)
    for p,n in((x0,1),(x1,-1)): wall(B,'x',p,n,*o(2.96,5),z,zc,S,[D(4.1*s)],ribs=False,**e)
    for c in((-3.35,-9.95) if port else (-2.75,-10.95)): portal(B,'y',*o(5.0,5.3),c,1.3,2.35,z)
    portal(B,'x',-13.6,-13.3,4.1*s,1.3,2.35,z); ceil_ribs(B,x0,x1,*o(2.96,5),zc,S,step=1.6)
    rail(B,[(-13.2,3.04*s,z),(-.4,3.04*s,z)])
    if port:
        for i in range(7): a=-8.85+.61*i; bx(B,a,a+.58,4.68,4.99,z,z+1.95,('Bone','White')[i%2],.02); bx(B,a+.08,a+.50,4.665,4.69,z+1.55,z+1.8,'Panel',.006); bx(B,a+.48,a+.51,4.65,4.69,z+.9,z+1.12,'Steel',.005)
        bx(B,-8.87,-4.56,4.66,4.99,z+1.95,z+2.02,'Frame',.01); [bx(B,a,b,4.62,4.99,z+.36,z+.46,'Pad',.03,2) for a,b in((-2.45,-.75),(-12.9,-10.95))]; [bx(B,a,b,4.68,4.99,z,z+.36,'Frame',.02) for a,b in((-2.40,-.80),(-12.85,-11.0))]
    else:
        for i,(m,r) in enumerate((('Ochre',.055),('Bare',.075),('Steel',.045))):
            zz=2.90-.02*i; y=-4.86+.17*i; B.pipe([(-13.25,y,zz-.08),(-.35,y,zz-.08)],r,m,n=10)
            for x in(-12,-8.6,-5.2,-1.4): bx(B,x-.03,x+.03,y-r-.02,y+r+.02,zz-.08-r-.02,zc,'Dark',.005)
        for y in(-3.62,-3.48): bx(B,-13.2,-.4,y-.02,y+.02,2.72,2.80,'Steel',.006)          # overhead ammunition rail
        for i in range(6): bx(B,-12.6+2.2*i,-12.5+2.2*i,-3.66,-3.44,2.79,zc,'Dark',.006)
        for x in(-4.6,-4.25,-3.9): B.cyl(.06,.30,'Ochre',T((x,-3.55,2.43)),14,.02); bx(B,x-.02,x+.02,-3.63,-3.47,2.70,2.74,'Dark',0)
        F=(-8.9,1.80); porthole(B,'y',-5,1,*F,1.60,.90,.18,depth=.27)
        for x in(-7.1,-6.0,-5.0): bx(B,x-.35,x+.35,-4.98,-4.80,z+.5,z+1.6,'Panel',.02); bx(B,x-.25,x-.05,-4.81,-4.79,z+1.35,z+1.45,'GlowAmber',.002)
    for x in(-10.2,-3.4): lamp(B,'PassPort' if port else 'PassStbd',x,3.95*s if port else -4.1,zc,2.2,.2,900,W_ if port else NEUT)
def captain():
    B=new('SM_Int_Captain'); S=style('Bone','Pad','Ochre','Frame','GlowWin'); x0,x1,y0,y1,z,zc=-6.3,-.3,5.3,8.3,.3,3.0
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Panel'); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Bone',up=False); W=(-2.35,-.95,1.52,2.28)
    wall(B,'y',y0,1,x0,x1,z,zc,S,[(-4.08,-2.62,z,z+2.43)]); wall(B,'y',y1,-1,x0,x1,z,zc,S,[W],ribs=False); wall(B,'x',x0,1,y0,y1,z,zc,S,ribs=False); wall(B,'x',x1,-1,y0,y1,z,zc,S,ribs=False); porthole(B,'y',y1,-1,-1.65,1.9,1.36,.72,.30)
    B.prism([(x0,0),(x1,0),(x1,.03),(x0,.03)],0,.64,'Bone',.01,1,M=T((0,8.3,2.56))@R(45,'X'))               # hull curve over the bunk
    bx(B,-3.05,-.32,7.15,8.28,z,z+.42,'Frame',.02); [bx(B,-2.95+.88*i,-2.15+.88*i,7.13,7.16,z+.08,z+.36,'Bone',.01) for i in range(3)]; bunk(B,-3.0,-.35,7.2,8.26,z+.50,pillow=1,blanket='Red')
    bx(B,-3.15,-3.05,7.10,8.28,z,z+1.05,'Frame',.015); bx(B,-2.9,-.5,8.20,8.26,z+.98,z+1.02,'GlowWin',.005)
    bx(B,-6.28,-5.55,6.3,8.1,z+.70,z+.76,'Bone',.015); bx(B,-6.28,-5.65,6.35,6.9,z,z+.70,'Frame',.015); bx(B,-6.28,-5.65,7.95,8.05,z,z+.70,'Frame',.01); chair(B,-5.05,7.35,z,.47,180); screen(B,'x',x0,1,7.25,1.55,1.1,.6,'GlowAmber',4); B.lathe([(.08,0),(.08,.02),(.015,.03),(.015,.32),(0,.32)],'Steel',T((-6.0,6.55,z+.76)),16); B.lathe([(.05,.14),(.13,0),(.12,0),(.04,.13)],'Ochre',T((-6.0,6.55,z+1.06)),20); B.lathe([(0,.04),(.05,.05),(0,.10)],'Lamp',T((-6.0,6.55,z+1.04)),12)
    bx(B,-6.28,-4.35,5.32,5.75,z,z+2.1,'Bone',.02); [bx(B,-6.24+.63*i,-5.66+.63*i,5.74,5.77,z+.1,z+2.0,'White',.01) for i in range(3)]
    bx(B,-2.3,-.32,5.32,5.66,z,z+.95,'Frame',.02); [bx(B,-2.2+.62*i,-1.62+.62*i,5.65,5.68,z+.1,z+.85,'Bone',.01) for i in range(3)]; B.cyl(.03,.16,'Bare',T((-1.3,5.49,z+.95)),16); ball(B,.14,'GlowTeal',T((-1.3,5.49,z+1.22)),24); B.lathe([(.14,0),(.14,.035),(.10,.05),(.10,.0)],'Bare',T((-1.3,5.49,z+.95)),20)
    bx(B,-5.2,-3.35,6.35,8.0,z,z+.010,'Red',.004)
    lamp(B,'Captain',-3.4,6.4,zc,1.6,.25,1400,W_); light('Captain',-1.7,7.95,1.45,'rect',2.2,.06,260,W_,(0,-1,0))
def crew():
    B=new('SM_Int_Crew'); S=style('Grey','Bone','Ochre','Frame','GlowWin'); x0,x1,y0,y1,z,zc=-13.3,-6.6,5.3,8.3,.3,3.0
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Grey'); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Panel',up=False); wall(B,'y',y0,1,x0,x1,z,zc,S,[(-10.68,-9.22,z,z+2.43)]); wall(B,'y',y1,-1,x0,x1,z,zc,S,[(-10.45,-9.45,1.5,2.2)],ribs=False); wall(B,'x',x0,1,y0,y1,z,zc,S,ribs=False); wall(B,'x',x1,-1,y0,y1,z,zc,S,ribs=False); porthole(B,'y',y1,-1,-9.95,1.85,.96,.66,.28)
    def stack(a,b,c,d,p,m,f):
        bx(B,a,b,c,d,z,z+.33,'Frame',.02); bunk(B,a+.02,b-.02,c,d,z+.45,pillow=p,blanket=m); bunk(B,a+.02,b-.02,c,d,z+1.52,pillow=p,blanket=m)
        for x in(a,b): bx(B,x-.05,x+.05,c-.02,d+.02,z,z+2.55,'Frame',.015)
        bx(B,a,b,c,d,z+2.45,z+2.55,'Frame',.015); fy=c-.03 if f<0 else d+.03
        for k in(.95,2.05): bx(B,a+.25,a+.9,fy-.01,fy+.01,z+k+.33,z+k+.36,'GlowWin',0)
        for i in range(9): bx(B,(b-.62)+.06*i,(b-.62)+.06*i+.05,fy-.015,fy+.02,z+1.70,z+2.45,'Red' if m=='Panel' else 'Panel',.012)
    stack(-13.2,-11.0,7.30,8.28,-1,'Panel',-1); stack(-8.85,-6.68,7.30,8.28,1,'Ochre',-1); stack(-13.2,-11.0,5.32,6.15,-1,'Ochre',1)
    bx(B,-10.9,-9.0,7.85,8.28,z,z+.45,'Frame',.02); bx(B,-10.9,-9.0,7.83,8.28,z+.45,z+.55,'Pad',.03,2)
    bx(B,-8.75,-6.62,5.32,6.12,z,zc-.02,'White',.02); bx(B,-8.2,-7.4,6.11,6.14,z+.02,z+2.05,'Bone',.015); bx(B,-7.55,-7.50,6.13,6.18,z+.95,z+1.15,'Steel',.006); bx(B,-8.1,-7.5,6.135,6.15,z+2.12,z+2.16,'GlowTeal',0)
    lamp(B,'Crew',-9.95,6.7,zc,4.2,.18,1300,W_); light('Crew',-12.1,6.75,1.6,'point',.1,.1,180,W_)
def armoury():
    B=new('SM_Int_Armoury'); S=style('Dark','Grey','Ochre','Steel','GlowAmber'); x0,x1,y0,y1,z,zc=-7.3,-.3,-8.3,-5.3,.3,3.0
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Dark',zones=[(-6.6,-1.8,-7.55,-7.47,'Ochre')]); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Dark',up=False); wall(B,'y',y1,-1,x0,x1,z,zc,S,[(-3.48,-2.02,z,z+2.43)]); wall(B,'y',y0,1,x0,x1,z,zc,S,ribs=False); wall(B,'x',x0,1,y0,y1,z,zc,S,ribs=False); wall(B,'x',x1,-1,y0,y1,z,zc,S,ribs=False); ceil_ribs(B,x0,x1,y0,y1,zc,S)
    for k in range(3):
        a=-6.4+1.55*k; bx(B,a,a+1.5,-8.28,-7.75,z,z+.42,'Panel',.02); bx(B,a,a+1.5,-8.28,-8.16,z+.42,z+2.3,'Panel',.01); [bx(B,x-.03,x+.03,-8.28,-7.78,z+.4,z+2.3,'Steel',.01) for x in(a+.045,a+1.455)]; bx(B,a,a+1.5,-8.28,-7.78,z+2.3,z+2.48,'Steel',.02); bx(B,a+.1,a+1.4,-7.86,-7.80,z+2.27,z+2.31,'Lamp',.004)
        for zz in(.95,1.55): bx(B,a+.05,a+1.45,-8.17,-8.02,z+zz,z+zz+.05,'Rubber',.008)
        for i in range(5): gun(B,T((a+.20+.275*i,-7.97,z+.46))@R(-4,'X'),1.25 if k!=1 else 1.5)
        for i in range(3): bx(B,a+.06+.47*i,a+.50+.47*i,-7.765,-7.74,z+.06,z+.36,'Dark',.01)
    Q=T((-1.05,-7.5,z)); B.cyl(.48,.10,'Ochre',Q,32,.02); B.cyl(.33,2.72,'Steel',Q,32); [B.cyl(.37,.09,'Frame',Q@T((0,0,k)),32,.02) for k in(.5,1.25,2.0,2.5)]; [B.cyl(.07,.34,'Ochre',Q@R(a)@T((.36,0,.72)),14,.03) for a in(70,100,130,160,190)]; B.cyl(.10,.02,'GlowAmber',Q@R(125)@T((.33,0,1.65))@R(90,'Y'),20)
    bx(B,-7.28,-6.6,-7.5,-5.4,z+.84,z+.92,'Steel',.015); bx(B,-7.28,-6.7,-7.4,-6.7,z,z+.84,'Panel',.02); bx(B,-7.28,-6.7,-6.1,-5.5,z,z+.84,'Panel',.02); gun(B,T((-6.95,-7.0,z+.97))@R(-90,'X')@R(90),1.1); B.cyl(.06,.16,'Red',T((-7.05,-5.7,z+.92)),14)
    [crate(B,-4.75+.0*i,-5.68,z+.52*i,.95,.62,.50,'Grey' if i else 'Ochre') for i in range(2)]; crate(B,-5.85,-5.68,z,.95,.62,.50)
    crate(B,-1.0,-5.72,z,1.1,.7,.55)
    lamp(B,'Armoury',-3.9,-6.7,zc,3.2,.22,1700,NEUT); light('Armoury',-4.1,-7.6,2.45,'rect',4.2,.1,500,AMB,(0,-.5,-1))
def med():
    B=new('SM_Int_Med'); S=style('White','White','Steel','Bone','GlowTeal'); x0,x1,y0,y1,z,zc=-13.3,-7.6,-8.3,-5.3,.3,3.0
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Bone','Grey'); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'White',up=False); wall(B,'y',y1,-1,x0,x1,z,zc,S,[(-11.68,-10.22,z,z+2.43),(-9.75,-8.05,1.30,2.30)],ribs=False); wall(B,'y',y0,1,x0,x1,z,zc,S,ribs=False); wall(B,'x',x0,1,y0,y1,z,zc,S,ribs=False); wall(B,'x',x1,-1,y0,y1,z,zc,S,ribs=False)
    porthole(B,'y',y1,-1,-8.9,1.80,1.60,.90,.18,depth=.02)
    # treatment bed under a scanner arch
    B.cham(.9,.5,.1,0,.50,'Frame',T((-9.5,-7.3,z)),.03); B.cham(2.1,.84,.14,.50,.62,'White',T((-9.5,-7.3,z)),.03); B.cham(2.0,.74,.12,.62,.72,'Pad',T((-9.5,-7.3,z)),.03); B.cham(.36,.5,.08,.72,.81,'White',T((-8.72,-7.3,z)),.03)
    a=[(1.0*math.cos(math.radians(t)),1.25+.80*math.sin(math.radians(t))) for t in range(0,181,15)]; i_=[(.84*math.cos(math.radians(t)),1.25+.66*math.sin(math.radians(t))) for t in range(0,181,15)]
    Mx=side('x',-9.35,1)@T((-7.3,z,0)); B.prism([(1.0,0)]+a+[(-1.0,0),(-.84,0)]+i_[::-1]+[(.84,0)],-.15,.15,'White',.02,1,M=Mx); B.prism([(.845*p[0]/.84,p[1]+.006) for p in i_]+[(.80*math.cos(math.radians(t)),1.25+.625*math.sin(math.radians(t))) for t in range(180,-1,-15)],-.03,.03,'GlowTeal',0,1,M=Mx)
    bx(B,-13.28,-12.75,-8.25,-5.4,z,z+.40,'Frame',.02)
    for k in range(4):                                                                                        # air plant: lit growing trays
        zz=z+.55+.50*k; bx(B,-13.28,-12.80,-8.2,-5.45,zz,zz+.10,'Bone',.015); bx(B,-13.20,-12.88,-8.1,-5.55,zz+.44 if k<3 else zz+.42,zz+.46 if k<3 else zz+.44,'GlowTeal',.003)
        for i in range(9): r=.07+.05*B.rng.random(); B.lathe([(.02,0),(r*.6,.05),(r,.13),(r*.7,.20),(0,.24)],'Grey',T((-13.03,-8.0+.29*i,zz+.09)),8)
    for y in(-8.2,-6.85,-5.45): bx(B,-13.28,-12.80,y-.025,y+.025,z+.4,z+2.55,'Steel',.008)
    bx(B,-12.5,-10.8,-8.28,-7.85,z,z+.9,'White',.02); bx(B,-12.52,-10.78,-8.28,-7.82,z+.9,z+.94,'Steel',.01); [bx(B,-12.45+.56*i,-11.95+.56*i,-7.86,-7.83,z+.1,z+.82,'Bone',.01) for i in range(3)]; bx(B,-12.5,-10.8,-8.28,-7.98,z+1.45,z+2.15,'White',.02)
    screen(B,'x',x1,-1,-7.3,1.75,1.1,.7,'GlowTeal',5); B.cyl(.20,.50,'Steel',T((-8.1,-6.1,z)),24,.02); B.cyl(.22,.08,'Pad',T((-8.1,-6.1,z+.50)),24,.03)
    lamp(B,'Med',-10.0,-6.5,zc,3.0,.3,2200,COOL,'Lamp',body='White'); light('Med',-9.35,-7.3,2.15,'rect',.2,.9,350,TEAL); light('Med',-12.6,-6.85,1.6,'rect',2.4,1.6,450,TEAL,(1,0,0))
RC=(-17.3,0.); SH=(-21.05,-18.8,3.0,4.42)   # reactor axis and the stair shaft through the gallery floor
def round_hole(B,z0,z1,r,half,mat,n=48):
    """closes a square opening in a deck down to a round one"""
    P=[]; 
    for i in range(n):
        a=2*math.pi*i/n; c,s=math.cos(a),math.sin(a); k=half/max(abs(c),abs(s)); P.append(((c*r,s*r),(c*k,s*k)))
    M=T((*RC,0)); o=len(B.v)
    for (a,b) in P:
        for (x,y),z in((a,z1),(b,z1),(b,z0),(a,z0)): B.v.append(tuple(M@Vector((x,y,z))))
    for i in range(n):
        j=(i+1)%n
        for u,v,m in((0,1,mat),(1,2,'Dark'),(2,3,'Dark'),(3,0,'Steel')): B.f.append([o+4*i+u,o+4*i+v,o+4*j+v,o+4*j+u]); B.m.append(B.mat(m)); B.c.append((0.,.5,0.,1.))
def gallery():
    B=new('SM_Int_DriveGallery'); S=style('Grey','Panel','Ochre','Frame','GlowAmber'); x0,x1,y0,y1,z,zc=-21,-13.6,-5,5,.3,3.0; h=2.0; sq=(RC[0]-h,RC[0]+h,-h,h)
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Grey',holes=[sq,SH]); round_hole(B,z-WT,z,1.93,h,'Ochre'); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Grey',up=False)
    D=lambda c:(c-.73,c+.73,z,z+2.43); wall(B,'x',x1,-1,y0,y1,z,zc,S,[D(4.1),D(-4.1)]); wall(B,'y',y0,1,x0,x1,z,zc,S,free=[(-19.1,-15.5)]); wall(B,'y',y1,-1,x0,x1,z,zc,S)
    wall(B,'x',x0,1,y0,y1,z,zc,S,[D(-1.2),(2.97,4.43,z,.93)],ribs=False)
    ceil_ribs(B,x0,x1,y0,y1,zc,S,skip=[(-19.0,-15.6)]); rail(B,[(RC[0]+2.03*math.cos(a*math.pi/8),2.03*math.sin(a*math.pi/8),z) for a in range(17)],step=.85)
    rail(B,[(-20.95,2.96,z),(-18.76,2.96,z),(-18.76,4.46,z),(-20.95,4.46,z)],step=1.1)
    desk(B,-19.3,-15.3,-4.95,-4.3,z,1.1,'y+','GlowTeal'); screen(B,'y',y0,1,-17.3,2.05,3.4,.8,'GlowTeal',5)
    bx(B,-17.9,-14.4,4.55,4.98,z,z+2.1,'Dark',.02); [bx(B,-17.84+.58*i,-17.32+.58*i,4.53,4.56,z+.1,z+2.0,'Panel',.012) for i in range(6)]; [bx(B,-17.74+.58*i,-17.50+.58*i,4.515,4.535,z+1.6,z+1.66,('GlowTeal','GlowAmber')[i%3==0],0) for i in range(6)]
    lamp(B,'DriveGallery',-20.2,-1.0,zc,.25,3.0,1100,AMB); lamp(B,'DriveGallery',-14.4,0,zc,.25,4.5,1200,NEUT); light('DriveGallery',RC[0]+1.45,0,1.6,'point',.5,.5,1100,(.30,.95,1))
def reactor():
    B=new('SM_Int_Reactor'); S=style('Dark','Grey','Ochre','Steel','GlowTeal'); x0,x1,y0,y1,z,zc=-21,-13.6,-5,5,-3.0,-.3; h=2.0; sq=(RC[0]-h,RC[0]+h,-h,h)
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Grey',step=1.0); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Grey',holes=[sq,SH],up=False)
    round_hole(B,zc,zc+WT,1.93,h,'Dark'); [B.lathe([(1.93,-.17),(1.98,-.17),(1.98,.16),(1.93,.16),(1.93,-.17)],'Ochre',T((*RC,0)),48)]
    wall(B,'x',x1,-1,y0,y1,z,zc,S,[(-3.98,-2.22,z,z+2.43)]); wall(B,'y',y0,1,x0,x1,z,zc,S); wall(B,'y',y1,-1,x0,x1,z,zc,S); wall(B,'x',x0,1,y0,y1,z,zc,S,[(2.97,4.43,-1.64,zc+WT)],ribs=False)
    portal(B,'x',-13.6,-13.3,-3.1,1.6,2.35,z,glow='GlowTeal')
    # lining of the stair shaft between the two decks
    for r in((-21.14,-18.72,2.90,3.01),(-21.14,-18.72,4.41,4.52),(-18.81,-18.70,3.01,4.41)): bx(B,*r,zc-.02,.20,'Ochre',0)
    for y0_,y1_ in((2.9,3.0),(4.42,4.52)): bx(B,-21.14,-21.03,y0_,y1_,zc,.9,'Dark',0)
    stairs(B,-18.6,-1,3.05,4.37,z,.1875,8,.3,last=.35)
    for y in(2.99,4.43): beam(B,(-18.5,y,-2.0),(-20.6,y,-.68),.05,.05,'Ochre'); [bx(B,x-.02,x+.02,y-.02,y+.02,-3.0,-2.0+(-18.5-x)*.6286,'Steel',.005) for x in(-18.52,-19.5,-20.58)]
    # reactor column, one piece over both decks, glowing core behind a cage
    Q=T((*RC,0)); B.lathe([(1.72,z),(1.72,z+.14),(1.60,z+.22),(1.60,z+.62),(1.45,z+.80),(1.12,z+.95),(1.12,z+.92),(0,z+.92)],'Frame',Q,48,wear=(1,3)); B.lathe([(.86,z+.9),(.86,2.55)],'GlowTeal',Q,40)
    B.lathe([(0,2.50),(1.12,2.50),(1.12,2.45),(1.4,2.62),(1.55,2.80),(1.55,2.99)],'Frame',Q,48)
    for i in range(8): B.cham(.16,.10,.02,z+.85,2.60,'Steel',Q@R(22.5+45*i)@T((1.07,0,0)),.015)
    for k in(-1.45,-.72,.05,1.05,1.85): B.lathe([(1.02,k-.07),(1.16,k-.07),(1.18,k),(1.16,k+.07),(1.02,k+.07),(1.02,k-.07)],'Bone' if k in(-.72,1.05) else 'Dark',Q,48)
    for i in range(12): B.box(.10,.28,.24,('Panel','Ochre')[i%3==0],Q@R(15+30*i)@T((1.60,0,z+.30)),.02)
    # coolant pipes overhead, pumps and shield generator clear of the walkway
    for y,m,r in((-1.0,'Bare',.10),(-.66,'Ochre',.06)): B.pipe([(RC[0]-1.15,y,zc-.20),(-20.0,y,zc-.20),(-20.0,-4.5,zc-.20),(-20.0,-4.5,-2.1)] if y<-.9 else [(RC[0]-1.15,y,zc-.18),(-19.6,y,zc-.18),(-19.6,-4.5,zc-.18),(-19.6,-4.5,-2.1)],r,m,n=12,bend=.3)
    for s in(.45,.85): B.pipe([(RC[0]+1.15,s,zc-.2),(-14.1,s,zc-.2),(-14.1,s,z+.5)],.07,'Steel',n=12,bend=.25); bx(B,-14.25,-13.65,s-.16,s+.16,z,z+.55,'Panel',.02)
    for x in(-20.0,-18.6,-17.2,-15.8): B.cham(.95,.75,.08,0,.18,'Dark',T((x,-4.55,z)),.02); B.lathe([(.34,.18),(.34,.75),(.28,.86),(.16,.90),(.16,1.0),(0,1.0)],'Grey',T((x,-4.55,z)),28); B.lathe([(.36,.45),(.36,.53)],'Ochre',T((x,-4.55,z)),28); B.cyl(.05,.012,'GlowTeal',T((x,-4.21,z+.66))@R(-90,'X'),14)
    B.pipe([(-20.0,-4.75,z+1.3),(-15.2,-4.75,z+1.3)],.07,'Bare',n=12); [B.pipe([(x,-4.55,z+.95),(x,-4.55,z+1.3),(x,-4.75,z+1.3)],.045,'Bare',n=10) for x in(-18.6,-17.2,-15.8)]
    for i in range(4): bx(B,-17.6+.85*i,-16.8+.85*i,4.5,4.98,z,z+1.9,'Panel',.02); bx(B,-17.5+.85*i,-16.9+.85*i,4.48,4.51,z+1.2,z+1.7,'Key',.01); bx(B,-17.45+.85*i,-17.1+.85*i,4.47,4.485,z+1.5,z+1.53,'GlowTeal',0)
    lamp(B,'Reactor',-14.5,-.2,zc,.25,2.2,1000,COOL); light('Reactor',RC[0],-1.35,-1.1,'point',.5,.5,1300,(.25,.95,1)); light('Reactor',RC[0],1.45,-1.1,'point',.5,.5,1300,(.25,.95,1))
def engine():
    B=new('SM_Int_Engine'); S=style('Dark','Grey','Ochre','Steel','GlowAmber'); x0,x1,y0,y1,z,zc=-30,-21.3,-4.4,4.4,-1.5,3.0
    S['tiers']=[(0,.18,'Dark'),(.195,1.1,'Dark'),(1.115,1.22,'Ochre'),(1.235,2.5,'Grey'),(2.515,2.62,'Steel'),(2.635,3.55,'Grey'),(3.565,4.5,'Dark')]
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Grey',step=1.1,zones=[(-28.3,-23.8,1.62,1.70,'Ochre'),(-28.3,-23.8,-1.70,-1.62,'Ochre')]); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Dark',up=False)
    wall(B,'x',x1,-1,y0,y1,z,zc,S,[(2.97,4.43,z,z+2.43),(-1.93,-.47,z+1.8-.14,z+1.8+2.43)],ribs=False); wall(B,'x',x0,1,y0,y1,z,zc,S,ribs=False); wall(B,'y',y0,1,x0,x1,z,zc,S); wall(B,'y',y1,-1,x0,x1,z,zc,S)
    portal(B,'x',x1,-21.0,3.7,1.3,2.35,z,glow='GlowAmber'); portal(B,'x',x1,-21.0,-1.2,1.3,2.35,.3,glow='GlowAmber'); ceil_ribs(B,x0,x1,y0,y1,zc,S,step=1.45,d=.18)
    # half flight up to the gallery
    bx(B,-21.55,-21.25,-1.87,-.53,.10,.30,'Grey',.005); stairs(B,-23.71,1,-1.85,-.55,z,.2,9,.27,solid=False,last=.0); bx(B,-21.56,-21.26,-1.85,-.55,-1.5,.10,'Panel',.02)
    for y in(-1.92,-.48): rail(B,[(-23.71,y,-1.3),(-21.55,y,.3),(-21.36,y,.3)],step=1.1)
    # two turbines either side of the walkway
    for s in(-1,1):
        Q=T((-28.5,s*3.05,z+1.42))@R(90,'Y'); B.lathe([(0,0),(.62,0),(.78,.10),(.86,.35),(1.06,.60),(1.10,1.0),(1.10,2.6),(1.0,2.8),(1.0,3.5),(1.10,3.65),(1.16,4.1),(1.05,4.25),(.92,4.25),(.90,3.95),(0,3.95)],'Grey',Q,48,wear=(3,9,10)); B.lathe([(.28,3.95),(.24,4.2),(.1,4.35),(0,4.38)],'Bare',Q,28)
        for i in range(18): B.box(.56,.10,.02,'Steel',Q@R(20*i)@T((.58,0,4.02))@R(28,'X'),.004)
        for k in(1.1,1.8,2.5): B.lathe([(1.08,k-.08),(1.17,k-.08),(1.17,k+.08),(1.08,k+.08)],'Frame',Q,48)
        B.lathe([(1.0,2.9),(1.03,2.92),(1.03,3.38),(1.0,3.4)],'GlowAmber',Q,48)
        for i in range(16): B.box(.07,.07,.62,'Dark',Q@R(22.5*i)@T((1.035,0,2.84)),.01)
        for x in(-27.6,-25.4): bx(B,x-.22,x+.22,s*2.2,s*3.9,z,z+.62,'Dark',.03)
        for i,(r,m) in enumerate(((.07,'Ochre'),(.09,'Bare'))): B.pipe([(-27.2+.5*i,s*3.05,z+2.5),(-27.2+.5*i,s*3.05,z+3.5-.2*i),(-27.2+.5*i,s*4.36,z+3.5-.2*i)],r,m,n=12,bend=.25)
        for x in(-29.3,-27.9,-26.5,-25.1,-23.7): M=side('y',s*4.4,-s); B.cham(.9,.34,.06,0,.05,'Frame',M@T((x,2.25,0)),.015); [B.box(.74,.035,.02,'GlowRed',M@T((x,2.15+.10*i,.045)),.004) for i in range(3)]
    # main drive: stacked rings around a bright core on the aft bulkhead
    Q=T((-30.0,0,z+2.15))@R(90,'Y'); B.lathe([(1.95,0),(1.95,.35),(1.80,.48),(1.55,.48),(1.50,.30),(1.20,.30),(1.15,.75),(1.0,.88),(.80,.88),(.74,.60)],'Frame',Q,64,wear=(1,6)); B.lathe([(.76,.60),(0,.60)],'GlowAmber',Q,48); B.lathe([(.30,.58),(.30,1.0),(.22,1.10),(0,1.10)],'Steel',Q,28); B.lathe([(1.50,.31),(1.20,.31)],'GlowRed',Q,64)
    for i in range(12): B.cham(.50,.20,.03,.28,.66,('Ochre' if i%3==0 else 'Dark'),Q@R(15+30*i)@T((1.52,0,0)),.02)
    for i in range(6): B.box(.50,.07,.09,'Steel',Q@R(60*i)@T((.52,0,.80)),.01)
    bx(B,-29.95,-28.95,-1.3,1.3,z,z+.30,'Dark',.03)
    desk(B,-22.45,-21.4,.35,2.35,z,1.1,'x-','GlowAmber')
    tube(B,(-29.8,0,zc-.35),(-21.4,0,zc-.35),.11,'Bare',16); [bx(B,x-.05,x+.05,-.16,.16,zc-.5,zc,'Dark',.01) for x in(-28.5,-25.6,-22.7)]
    for y in(-1.25,1.25): lamp(B,'Engine',-25.8,y,zc-.0,3.2,.28,2600,AMB,'GlowAmber') if y<0 else lamp(B,'Engine',-25.8,y,zc-.0,3.2,.28,2600,NEUT)
    light('Engine',-28.2,0,.65,'point',.8,.8,1800,(1,.60,.28))
def workshop():
    B=new('SM_Int_Workshop'); S=style('Grey','Bone','Ochre','Steel','GlowWin'); x0,x1,y0,y1,z,zc=.3,10.8,-3.4,3.4,-3.0,-.3
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Grey',zones=[(4.55,8.95,-1.30,-1.22,'Ochre'),(4.55,8.95,1.22,1.30,'Ochre')]); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Grey',holes=[(9.1,10.1,-3.1,-2.1)],up=False)
    wall(B,'x',x0,1,y0,y1,z,zc,S,[(-3.08,.08,z,z+2.43)]); wall(B,'x',x1,-1,y0,y1,z,zc,S); wall(B,'y',y0,1,x0,x1,z,zc,S); wall(B,'y',y1,-1,x0,x1,z,zc,S); portal(B,'x',0,.3,-1.5,3.0,2.35,z); ceil_ribs(B,x0,x1,y0,y1,zc,S,step=1.75,skip=[(9.0,10.2)])
    # long bench with a half-finished drone, gantry arm above it
    bx(B,5.0,8.5,-.65,.65,z+.84,z+.93,'Steel',.02); [bx(B,a,a+.9,-.55,.55,z,z+.84,'Panel',.02) for a in(5.1,7.5)]; bx(B,6.0,7.5,-.45,.45,z+.18,z+.24,'Dark',.01); [bx(B,a+.05+.0,a+.85,s*.55,s*.57,z+.08+.25*k,z+.29+.25*k,'Grey',.008) for a in(5.1,7.5) for k in range(3) for s in(-1,1)]
    Q=T((6.9,0,z+.93)); B.cyl(.20,.04,'Rubber',Q,24); B.lathe([(0,.04),(.16,.06),(.27,.16),(.27,.24),(.16,.33),(0,.35)],'White',Q,28,wear=(2,)); B.cyl(.075,.05,'GlowTeal',Q@T((-.24,0,.20))@R(-90,'Y'),20)
    for a in(45,135,225,315): B.box(.34,.04,.03,'Dark',Q@R(a)@T((.38,0,.2)),.006); B.lathe([(.16,0),(.18,.02),(.16,.05),(.14,.05),(.14,0),(.16,0)],'Frame',Q@R(a)@T((.62,0,.19)),20)
    bx(B,5.25,5.7,-.3,.3,z+.93,z+1.15,'Ochre',.02); B.cyl(.05,.25,'Red',T((7.9,.3,z+.93)),14); B.box(.4,.05,.04,'Bare',T((8.0,-.3,z+.93))@R(20),.008)
    for y in(-.9,.9): bx(B,4.4,9.0,y-.05,y+.05,zc-.20,zc-.08,'Ochre',.012); [bx(B,x-.04,x+.04,y-.04,y+.04,zc-.10,zc,'Dark',0) for x in(4.6,6.7,8.8)]
    bx(B,6.0,6.3,-1.0,1.0,zc-.30,zc-.19,'Frame',.02); bx(B,6.02,6.28,-.16,.16,zc-.52,zc-.29,'Panel',.02); beam(B,(6.15,0,zc-.45),(6.50,0,z+1.72),.09,.09,'Frame'); beam(B,(6.50,0,z+1.72),(6.35,0,z+1.45),.07,.07,'Ochre'); B.lathe([(.075,-.06),(.09,0),(.075,.06)],'Steel',T((6.5,-.0,z+1.72))@R(90,'X'),16)
    # wall tools, breakers, shelves
    bx(B,2.6,7.4,2.80,3.38,z+.84,z+.92,'Steel',.015); [bx(B,a,a+1.0,2.9,3.38,z,z+.84,'Panel',.02) for a in(2.65,4.5,6.35)]; bx(B,2.7,7.3,3.325,3.385,z+1.15,z+2.0,'Panel',.01)
    for i in range(13): L=.22+.35*B.rng.random(); bx(B,2.95+.34*i,2.99+.34*i,3.30,3.35,z+1.88-L,z+1.88,('Steel','Bare','Ochre')[i%3],.006); bx(B,2.92+.34*i,3.02+.34*i,3.29,3.35,z+1.80-L,z+1.90-L,'Dark',.008)
    bx(B,2.8,7.2,3.18,3.38,z+2.08,z+2.14,'Frame',.01); bx(B,2.9,7.1,3.22,3.28,z+2.06,z+2.085,'Lamp',0)
    for i in range(5): bx(B,2.4+.74*i,3.08+.74*i,-3.38,-3.05,z,z+2.0,'Dark',.02); bx(B,2.46+.74*i,3.02+.74*i,-3.06,-3.03,z+.9,z+1.9,'Panel',.012); [bx(B,2.55+.74*i,2.75+.74*i,-3.035,-3.015,z+1.0+.16*k,z+1.08+.16*k,('GlowAmber' if (i*3+k)%7==0 else 'Steel'),.004) for k in range(5)]
    for k in range(4): bx(B,10.2,10.78,-.9,3.0,z+.25+.55*k,z+.30+.55*k,'Steel',.01); [crate(B,10.48,-.5+.85*i,z+.30+.55*k,.44,.62,.30+.08*((i+k)%2),('Grey','Ochre','Bone')[(i*2+k)%3]) for i in range(4)]
    for y in(-.9,1.05,3.0): bx(B,10.185,10.25,y-.03,y+.03,z,z+2.2,'Frame',.008); bx(B,10.72,10.78,y-.03,y+.03,z,z+2.2,'Frame',.008)
    lamp(B,'Workshop',3.2,0,zc,.28,2.6,1700,NEUT); lamp(B,'Workshop',7.4,0,zc,1.8,.3,2200,NEUT); light('Workshop',5.0,3.25,z+2.0,'rect',4.0,.06,500,W_)
def hold():
    B=new('SM_Int_Hold'); S=style('Grey','Grey','Ochre','Steel','GlowWin'); x0,x1,y0,y1,z,zc,wt=-13.3,0,-5.2,5.2,-3.0,-.3,3.0; WL=(x0-.05,-.3,-2.94,2.94); rx0,rx1=-13.0,-5.6
    Z=[(rx0,rx1,1.88,2.0,'Ochre'),(rx0,rx1,-2.0,-1.88,'Ochre'),(rx0,rx0+.12,-2,2,'Ochre'),(rx1-.12,rx1,-2,2,'Ochre'),(rx0+.12,rx1-.12,-.02,.02,'Rubber'),(rx0+.12,rx1-.12,-1.88,1.88,'Steel')]
    deck(B,x0-.05,x1+.05,y0-.05,y1+.05,z,'Grey',zones=Z); deck(B,x0-.05,x1+.05,y0-.05,y1+.05,zc,'Grey',holes=[WL],up=False)
    wall(B,'y',y0,1,x0,x1,z,zc,S); wall(B,'y',y1,-1,x0,x1,z,zc,S); wall(B,'x',x1,-1,y0,y1,z,zc,S,[(-3.08,.08,z,z+2.43)]); wall(B,'x',x0,1,y0,y1,z,zc,S,[(-3.98,-2.22,z,z+2.43)])
    # the open well above
    N={**S,'glow':None,'tiers':[(0,.58,'Ochre'),(.595,1.6,'Grey'),(1.615,2.45,'Bone'),(2.465,3.3,'Dark')]}; wall(B,'x',x0,1,-2.92,2.92,zc,wt,N,e0=.02,e1=.02,zlo=zc+.02,ribs=False); wall(B,'x',-.3,-1,-2.92,2.92,zc,wt,N,[(1.37,2.83,.30-.14,.3+2.43)],e0=.02,e1=.02,zlo=zc+.02,ribs=False)
    deck(B,x0-.05,-.25,-2.94,2.94,wt,'Dark',up=False); ceil_ribs(B,x0,-.3,-2.94,2.94,wt,S,step=1.6,d=.16)
    for s in(-1,1): bx(B,x0-.02,-.28,s*2.86,s*2.94,zc-.10,.36,'Frame',.012); bx(B,x0+.2,-.5,s*2.845,s*2.865,-.02,.03,'GlowWin',0)
    bx(B,-.33,-.22,-2.85,2.85,zc-.10,zc+.05,'Frame',.01)
    for s in(-1,1): [bx(B,x-.11,x+.11,s*2.72,s*2.94,z,zc+.01,'Frame',.03) for x in((-13.15,-7.0) if s>0 else (-6.95,-.9))]
    stairs(B,-4.92,1,1.45,2.75,z,3.3/17,17,.27,solid=False,last=.35)
    for y in(1.42,2.78): rail(B,[(-4.92,y,z+.194),(-.6,y,.3)],step=1.1)
    # crane hanging at passage height
    for s in(-1,1): bx(B,x0+.1,-.45,s*2.35-.07,s*2.35+.07,2.55,2.75,'Ochre',.015); [bx(B,x-.05,x+.05,s*2.35-.05,s*2.35+.05,2.74,3.0,'Dark',0) for x in(-12.6,-9.3,-6,-2.6)]
    bx(B,-9.0,-8.3,-2.5,2.5,2.25,2.56,'Ochre',.03); bx(B,-9.1,-8.2,-.45,.45,1.92,2.30,'Panel',.03); [tube(B,(x,0,1.1),(x,0,1.95),.016,'Steel',8) for x in(-8.78,-8.52)]; B.cham(.42,.26,.05,.88,1.14,'Ochre',T((-8.65,0,0)),.02); B.pipe([(-8.65,0,.9),(-8.65,0,.74),(-8.55,0,.62),(-8.65,0,.52),(-8.77,0,.60)],.03,'Bare',n=12,bend=.06)
    # cargo along both sides, under the passages
    for x,y,sx,sy,sz,m in((-12.0,4.45,1.9,1.3,1.25,'Ochre'),(-9.8,4.45,1.9,1.3,1.25,'Grey'),(-7.9,4.5,1.3,1.2,.9,'Bone'),(-9.8,-4.5,1.9,1.2,1.25,'Grey'),(-7.7,-4.5,1.9,1.2,1.25,'Bone'),(-5.5,-4.55,1.6,1.1,.9,'Red')): crate(B,x,y,z,sx,sy,sz,m)
    crate(B,-9.9,4.5,z+1.25,1.3,1.0,.8,'Bone'); crate(B,-7.8,-4.55,z+1.25,1.2,.9,.8,'Ochre'); crate(B,-5.5,-4.55,z+.9,.9,.8,.6)
    for x in(-3.2,-2.4): B.lathe([(.32,0),(.34,.04),(.32,.28),(.34,.32),(.32,.60),(.34,.64),(.32,.95),(.28,.97),(0,.95)],('Red','Ochre')[x>-3],T((x,-4.75,z)),24)
    bx(B,-4.3,-.9,4.55,5.15,z,z+2.0,'Panel',.02); [bx(B,-4.22+.83*i,-3.48+.83*i,4.53,4.56,z+.1,z+1.9,'Grey',.015) for i in range(4)]
    for s in(-1,1): lamp(B,'Hold',-7.5,s*4.0,zc,4.0,.25,1800,NEUT)
    lamp(B,'Hold',-5.0,0,wt-.16,3.0,.5,4200,W_)
# ---------------------------------------------------------------- modes
def materials():
    if TEXD: mats.TEX=TEXD
    if os.path.isdir(mats.TEX):
        mats.make(); mats.surf('Panel','Metal027',(.20,.205,.215),.58,0,.5,.55,(.50,.49,.48),grime=.22,nstr=.8); mats.surf('Frame','Metal016',(.52,.525,.51),.50,0,.9,.7,grime=.4,var=.04)
        for n in('Lamp','GlowAmber','GlowTeal','GlowRed'): bpy.data.materials.remove(bpy.data.materials[n])
    else:
        for n,c,r,m in(('White',(.80,.79,.755),.52,0),('Bone',(.69,.675,.63),.56,0),('Grey',(.33,.34,.355),.5,0),('Dark',(.115,.12,.13),.55,0),('Ochre',(.72,.40,.10),.5,0),('Red',(.52,.085,.06),.48,0),('Bare',(.72,.715,.70),.34,1),('Steel',(.30,.295,.29),.42,1),('Panel',(.20,.205,.215),.58,0),('Frame',(.52,.525,.51),.5,0),('Rubber',(.05,.05,.052),.72,0)): mats.flat(n,c,r,m)
    mats.flat('Pad',(.13,.10,.085),.82); mats.flat('Key',(.05,.055,.06),.35)
    for n,c,e in(('Lamp',(1,.90,.74),9),('GlowWin',(1,.78,.48),5),('GlowAmber',(1,.55,.16),4),('GlowTeal',(.25,.95,.86),3),('GlowRed',(1,.10,.05),3)): mats.flat(n,c,.3,0,e)
def add_console():
    if not CONSOLE: return []
    with bpy.data.libraries.load(CONSOLE) as (a,b): b.objects=[n for n in a.objects if n.startswith('SM_')]
    for o in b.objects: bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    for o in b.objects: o.matrix_world=T((19.16,0,1.9))@R(-90)@o.matrix_world
    return list(b.objects)
def build():
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.system='METRIC'; materials()
    for f in(flight,nav,commons,airlock): f()
    passage(True); passage(False)
    for f in(captain,crew,armoury,med,gallery,workshop,hold,reactor,engine): f()
    tot=0; rep=[]
    for n,B in OBJ.items():
        o=B.build(n); t=sum(len(p.vertices)-2 for p in o.data.polygons); tot+=t; P=[v.co for v in o.data.vertices]; lo=[min(p[i] for p in P) for i in range(3)]; hi=[max(p[i] for p in P) for i in range(3)]
        rep.append(dict(name=n,tris=t,min=[round(v,2) for v in lo],max=[round(v,2) for v in hi],size=[round(b-a,2) for a,b in zip(lo,hi)],materials=[m.name for m in o.data.materials])); print('OBJ',n,rep[-1]['size'],t)
    print('TOTAL',tot,'lights',len(LIGHTS)); [L.update(lumens=round(L['lumens']*1.25,-1)) for L in LIGHTS]; json.dump(LIGHTS,open(OUT+'/lights.json','w'),indent=1); json.dump(rep,open(OUT+'/objects.json','w'),indent=1)
    bpy.ops.wm.save_as_mainfile(filepath=OUT+'/interior.blend')
ROOMS=[('Flight deck',14.9,20.5,-2,2,1.9,2.3,(16.6,.3)),('Nav',8.7,14.6,-3.4,3.4,.3,2.7,(10.6,0)),('Commons',0,8.4,-5,5,.3,2.7,(1.4,0)),('Galley',0,5.4,5,7.7,.3,2.7,(2.7,6.3)),('Airlock',0,5.2,-7.7,-5.3,.3,2.7,(2.2,-6.5)),('Port passage',-13.3,-.3,3.2,5,.3,2.7,(-7,3.9)),('Starboard passage',-13.3,-.3,-5,-3.2,.3,2.7,(-7,-3.9)),("Captain's cabin",-6.3,-.3,5.3,8.3,.3,2.7,(-3.4,6.5)),('Crew quarters',-13.3,-6.6,5.3,8.3,.3,2.7,(-10,6.7)),('Armoury',-7.3,-.3,-8.3,-5.3,.3,2.7,(-3,-6.7)),('Med bay',-13.3,-7.6,-8.3,-5.3,.3,2.7,(-11,-6.5)),('Drive gallery',-21,-13.6,-5,5,.3,2.7,(-20.1,-1.2)),('Workshop',.3,10.8,-3.4,3.4,-3,2.7,(4,-1.9)),('Hold',-13.3,0,-5.2,5.2,-3,2.7,(-7,0)),('Reactor hall',-21,-13.6,-5,5,-3,2.7,(-17,-3)),('Engine room',-30,-21.3,-4.4,4.4,-1.5,4.5,(-25,0))]
def check():
    from mathutils.bvhtree import BVHTree
    bpy.ops.wm.open_mainfile(filepath=OUT+'/interior.blend'); own=[o for o in bpy.data.objects if o.name.startswith('SM_Int_')]; con=add_console(); bpy.context.view_layer.update(); V=[];F=[];W=[]
    for o in own+con:
        k=len(V); M=o.matrix_world; V+=[M@v.co for v in o.data.vertices]
        for p in o.data.polygons: F.append([k+i for i in p.vertices]); W.append(o.name)
    t=BVHTree.FromPolygons(V,F); dn=Vector((0,0,-1)); up=Vector((0,0,1)); RAD,HT,STEP=.34,1.8,.35; ring=[Vector((math.cos(a*math.pi/8),math.sin(a*math.pi/8),0)) for a in range(16)]
    def ray(x,y,z): h=t.ray_cast(Vector((x,y,z+STEP+.005)),dn,2*STEP+.25); return h[0].z if h[0] is not None and h[1].z>.7 else None
    def floor(x,y,z):
        """height at which the rounded foot of the capsule comes to rest"""
        c=ray(x,y,z)
        if c is None: return None
        for r in(.12,.22,.30):
            for v in ring[::2]:
                q=ray(x+v.x*r,y+v.y*r,z)
                if q is not None: c=max(c,q-(RAD-math.sqrt(RAD*RAD-r*r)))
        return c
    wide=[False]
    def clear(x,y,z):
        if wide[0] and any(t.find_nearest(Vector((x,y,z+k)),.55)[0] is not None for k in(1.0,1.3)): return False
        for k in(STEP+RAD+.01,.85,1.0,1.15,1.3,HT-RAD):
            h=t.find_nearest(Vector((x,y,z+k)),RAD)
            if h[0] is not None and h[3]<RAD-.002: return False
        return not any(t.ray_cast(Vector((x,y,z+k)),d,RAD-.002)[0] is not None for k in(STEP+.02,.5) for d in ring)
    G=.2; x0,y0=17.2,0.; z0=floor(x0,y0,1.9); assert z0 is not None and clear(x0,y0,z0),'start blocked'
    st=(0,0,round(z0,2))
    def flood():
      D={st:0.}; Q=[(0.,st)]; prev={}; memo={}
      while Q:
          d,n=heapq.heappop(Q)
          if d>D[n]: continue
          for i,j in((1,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1),(-1,1),(-1,-1)):
              x,y=x0+(n[0]+i)*G,y0+(n[1]+j)*G; z=floor(x,y,n[2])
              if z is None or abs(z-n[2])>STEP: continue
              m=(n[0]+i,n[1]+j,round(z,2))
              if m not in memo: memo[m]=clear(x,y,z)
              if not memo[m]: continue
              if i and j:    # no corner cutting
                  if not clear(x-i*G/2,y-j*G/2,max(z,n[2])): continue
              e=d+math.sqrt(G*G*(i*i+j*j)+(z-n[2])**2)
              if e<D.get(m,1e9)-1e-9: D[m]=e; prev[m]=n; heapq.heappush(Q,(e,m))
      return D,prev,memo
    D,prev,memo=flood(); wide[0]=True; DW=flood()[0]; wide[0]=False
    res={}; holes={}
    if opt('--debug'):
        for n in D: print('CELL',round(x0+n[0]*G,1),round(n[1]*G,1),n[2])
        for m in memo:
            if not memo[m]: h=t.find_nearest(Vector((x0+m[0]*G,m[1]*G,m[2]+.9)),.6); print('BLOCK',round(x0+m[0]*G,1),round(m[1]*G,1),m[2],W[h[2]] if h[0] else None,[round(v,2) for v in h[0]] if h[0] else '')
    def near(x,y,z,r=.5,D=D): c=[(d,n) for n,d in D.items() if abs(n[2]-z)<.25 and math.hypot(x0+n[0]*G-x,y0+n[1]*G-y)<r]; return min(c) if c else None
    for n,a,b,c,d,z,h,p in ROOMS:
        q=near(*p,z); area=sum(1 for k in D if a<x0+k[0]*G<b and c<y0+k[1]*G<d and abs(k[2]-z)<.25)*G*G
        bad=[]; cnt=0; X=a+.05
        while X<b:
            Y=c+.05
            while Y<d:
                cnt+=1; hh=t.ray_cast(Vector((X+.0131,Y+.0077,z+h-.35)),dn,20)
                if hh[0] is None or hh[0].z<z-.02: bad.append((round(X,2),round(Y,2)))
                Y+=.1
            X+=.1
        res[n]=dict(reached=bool(q),reached_by_1m1_wide_body=bool(near(*p,z,.7,DW)),distance_m=round(q[0],1) if q else None,standable_m2=round(area,1)); holes[n]=dict(samples=cnt,below_floor=len(bad),box=[min(v[0] for v in bad),max(v[0] for v in bad),min(v[1] for v in bad),max(v[1] for v in bad)] if bad else None)
        print('ROOM',n,res[n],'| holes',holes[n])
    # narrowest place on the way from helm to engine room
    e=near(-25,0,-1.5); path=[]; n=e[1]
    while n in prev: path.append(n); n=prev[n]
    path.append(st); w=[]
    for k in path:
        p=Vector((x0+k[0]*G,y0+k[1]*G,k[2]+1.0)); best=9
        for a in range(18):
            v=Vector((math.cos(a*math.pi/18),math.sin(a*math.pi/18),0)); s=sum((t.ray_cast(p,q,5)[3] or 5) for q in(v,-v)); best=min(best,s)
        w.append((round(best,2),round(p.x,1),round(p.y,1)))
    STAIRS=[(12.4,14.9,-.8,.8),(-5.1,0,1.4,2.8),(-21.3,-18.4,3,4.4),(-23.9,-21,-1.95,-.45)]
    def onfloor(k):     # floors and stairs only, not the tops of crates and benches
        x,y=x0+k[0]*G,y0+k[1]*G; return any(a<x<b and c<y<d for a,b,c,d in STAIRS) or any(a<x<b and c<y<d and abs(k[2]-z)<.02 for _,a,b,c,d,z,h,p in ROOMS)
    hd=[(round((t.ray_cast(Vector((x0+k[0]*G,y0+k[1]*G,k[2]+.3)),up,9)[3] or 9)+.3+k[2]-(ray(x0+k[0]*G,y0+k[1]*G,k[2]) or k[2]),2),round(x0+k[0]*G,1),round(y0+k[1]*G,1)) for k in D if onfloor(k)]
    print('HELM-ENGINE',round(e[0],1),'narrowest',min(w),'lowest headroom anywhere walkable',min(hd)); print('PATH',[(round(x0+k[0]*G,1),round(k[1]*G,1),k[2]) for k in path[::-8]])
    # leaks: rays from eye points that reach open space, listed per room
    leak={}
    for n,a,b,c,d,z,h,p in ROOMS:
        o=Vector((p[0],p[1],z+1.5)); L=[]
        for i in range(6000):
            k=1-2*(i+.5)/6000; f=i*2.399963; r=math.sqrt(1-k*k); v=Vector((r*math.cos(f)+1e-7,r*math.sin(f)+1e-7,k+1e-7))
            if t.ray_cast(o,v,200)[0] is None:
                s=min(((b if v.x>0 else a)-o.x)/v.x,((d if v.y>0 else c)-o.y)/v.y,((z+h if v.z>0 else z)-o.z)/v.z); q=o+v*s; L.append([round(u,1) for u in q])
        leak[n]=len(L); print('OPEN',n,len(L),[[min(q[i] for q in L),max(q[i] for q in L)] for i in range(3)] if L else '')
    # visible coplanar faces that would flicker
    eyes=[Vector((x0+n[0]*G,y0+n[1]*G,n[2]+1.6)) for n in list(D)[::9]]
    def seen(p):      # can someone standing somewhere in the ship see this point?
        return any(t.ray_cast(p,(e-p).normalized(),(e-p).length)[0] is None for e in eyes if (e-p).length<9)
    zf={}
    for i,f in enumerate(F):
        if not W[i].startswith('SM_Int'): continue
        P=[V[k] for k in f]; c=sum(P,Vector())/len(P); nn=(P[1]-P[0]).cross(P[2]-P[0])
        if nn.length<1e-5: continue
        nn.normalize()
        for s in(c,c.lerp(P[0],.5),c.lerp(P[2],.5)):
            for q,m,k,dd in t.find_nearest_range(s,.0007):
                if k!=i and m.dot(nn)>.999:
                    if t.ray_cast(s+nn*.002,nn,.01)[0] is None and any(a-.16<s.x<b+.16 and c_-.16<s.y<d+.16 and z-.05<s.z<z+h+.05 and (s-Vector(((a+b)/2,(c_+d)/2,z+h/2))).dot(nn)<50 and seen(s+nn*.004) for _,a,b,c_,d,z,h,_p in ROOMS): key=(W[i],W[k]); zf.setdefault(key,set()).add(tuple(round(u,1) for u in s))
    print('ZFIGHT',{str(k):(len(v),sorted(v)[:5]) for k,v in zf.items()} or 'none')
    flip=0
    for n,a,b,c,d,z,h,p in ROOMS:
        o=Vector((p[0],p[1],z+1.5))
        for i in range(1500):
            k=1-2*(i+.5)/1500; f=i*2.399963; r=math.sqrt(1-k*k); v=Vector((r*math.cos(f)+1e-7,r*math.sin(f)+1e-7,k+1e-7)); q=t.ray_cast(o,v,200)
            if q[0] is not None and q[1].dot(v)>1e-4 and W[q[2]].startswith('SM_Int'): flip+=1; 
            if q[0] is not None and q[1].dot(v)>1e-4 and flip<12: print('BACKFACE',n,W[q[2]],[round(u,2) for u in q[0]])
    print('BACKFACES',flip,'of',1500*len(ROOMS)); json.dump(dict(rooms=res,holes=holes,helm_to_engine_m=round(e[0],1),narrowest=min(w),lowest_headroom=min(hd),open_rays=leak,backfaces=flip),open(OUT+'/check.json','w'),indent=1)
CAMS=dict(flightdeck=((15.5,.35,3.55),(20,-.1,3.05)),commons=((.5,-3.2,1.95),(6.5,1.6,1.25)),passage=((-1.0,4.15,1.95),(-9.5,-.6,.1)),reactor=((-13.9,-3.9,-1.35),(-18.2,.6,-1.5)),engine=((-22.75,.15,.15),(-29.0,.25,.25)),nav=((9.0,-1.2,1.95),(13,1.4,1.3)),hold=((-1.0,-3.2,-1.35),(-10,1.5,-.9)),med=((-12.3,-5.7,1.95),(-8.6,-7.6,1.1)),workshop=((1.0,-2.6,-1.35),(8,.8,-1.9)),captain=((-5.9,5.95,1.95),(-1.5,8,1.1)),crew=((-9.3,5.9,1.95),(-12.4,7.9,1.1)),armoury=((-1.9,-5.7,1.95),(-5.5,-8.2,1.2)),airlock=((4.3,-5.7,1.95),(1.2,-7.6,1.2)),gallery=((-14.1,-4.1,1.95),(-20,1.2,.9)),galley=((2.0,3.6,1.95),(3.0,7.7,1.3)),stbd=((-.8,-4.1,1.95),(-12,-4.0,1.4)),helm=((18.3,0,3.18),(20,0,2.95)))
def render():
    bpy.ops.wm.open_mainfile(filepath=OUT+'/interior.blend'); add_console(); names=opt('--cams','flightdeck,commons,passage,reactor,engine').split(',')
    mats.scene(strength=0,fill=0,res=(960,540),samples=int(opt('--spp','48'))); sc=bpy.context.scene; sc.cycles.max_bounces=6; sc.view_settings.exposure=float(opt('--ev','.9'))
    N=sc.world.node_tree; n=N.nodes.new('ShaderNodeTexVoronoi'); n.inputs['Scale'].default_value=90; c=N.nodes.new('ShaderNodeValToRGB'); c.color_ramp.elements[0].color=(2,2,2,1); c.color_ramp.elements[1].position=.06; c.color_ramp.elements[1].color=(.004,.006,.012,1); co=N.nodes.new('ShaderNodeTexCoord'); N.links.new(co.outputs['Generated'],n.inputs['Vector']); N.links.new(n.outputs['Distance'],c.inputs[0]); N.links.new(c.outputs[0],N.nodes['Background'].inputs[0]); N.nodes['Background'].inputs[1].default_value=1
    for L in json.load(open(OUT+'/lights.json')):
        d=bpy.data.lights.new('L','AREA' if L['type']=='rect' else 'POINT'); d.energy=L['lumens']/32; d.color=L['color']
        if L['type']=='rect': d.shape='RECTANGLE'; d.size,d.size_y=L['w'],L['h']
        else: d.shadow_soft_size=max(.05,L['w']/2)
        o=bpy.data.objects.new('L',d); sc.collection.objects.link(o); o.location=(L['x'],L['y'],L['z'])
        if L['type']=='rect':
            v=Vector(L['dir']).normalized(); o.rotation_euler=(v.to_track_quat('-Z','Y') if abs(v.z)<.9 else Matrix.Rotation(0 if v.z<0 else math.pi,3,'X').to_quaternion()).to_euler()
            if abs(v.z)<.9 and L['h']>L['w']: d.size,d.size_y=d.size_y,d.size
    for k in names: mats.cam(*CAMS[k],lens=18); mats.shot(f'{OUT}/view_{k}.png')
{'build':build,'check':check,'render':render}[MODE]()
