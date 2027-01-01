"""Curved-surface starship kit: smooth lofts, real hull plating, engines, weapons. X forward, Y left, Z up, metres."""
import math,random
from mathutils import Vector,Matrix
from hs import Builder,T,R
def _raw(B,v,f,e,mat,rnd=None,dirt=0.,M=None):
    rnd=B.rng.random() if rnd is None else rnd; o=len(B.v); mi=B.mat(mat); B.v+=[tuple(M@Vector(p)) if M else tuple(p) for p in v]
    for q,w in zip(f,e): B.f.append([o+i for i in q]); B.m.append(mi); B.c.append((w,rnd,dirt,1.))
def cr(K,t):
    n=len(K)-1; x=max(0,min(.999999,t))*n; i=int(x); u=x-i; p=[K[max(i-1,0)],K[i],K[i+1],K[min(i+2,n)]]; out=[]
    for a,b,c,d in zip(*p):                      # monotone tangents: no bulging past the keys
        m1=0 if (b-a)*(c-b)<=0 else 2*(b-a)*(c-b)/((b-a)+(c-b)); m2=0 if (c-b)*(d-c)<=0 else 2*(c-b)*(d-c)/((c-b)+(d-c))
        if i==0: m1=c-b
        if i==n-1: m2=c-b
        out.append((2*u**3-3*u*u+1)*b+(u**3-2*u*u+u)*m1+(-2*u**3+3*u*u)*c+(u**3-u*u)*m2)
    return out
class Surf:
    """f(u,v)->Vector, u along the body 0..1, v round the section 0..1 (wraps)"""
    def __init__(s,f,flip=1,mirror=False): s.f=f; s.flip=flip; s.mirror=mirror
    def p(s,u,v,h=0.):
        q=s.f(u,v%1.); return q+s.n(u,v)*h if h else q
    def n(s,u,v):
        d=2e-3; a=s.f(min(u+d,1),v%1.)-s.f(max(u-d,0),v%1.); b=s.f(u,(v+d)%1.)-s.f(u,(v-d)%1.); c=a.cross(b)*s.flip; return c.normalized() if c.length>1e-9 else Vector((0,0,1))
def body(K,mirror=False):
    """K rows: x,y,z,half_width,top,bottom,exponent"""
    def f(u,v):
        x,y,z,w,t,b,e=cr(K,u); a=2*math.pi*v; c,s=math.cos(a),math.sin(a); e=max(e,.9)
        return Vector((x,y+max(w,.01)*math.copysign(abs(c)**(2/e),c),z+(max(t,.01) if s>0 else max(b,.01))*math.copysign(abs(s)**(2/e),s)))
    return Surf(f,1,mirror)
def foil(S,mirror=True,camber=.0):
    """S rows: x_leading,y,z,chord,thickness(m). v: 0 trailing edge, over the top, .5 nose, under, back"""
    def f(u,v):
        x,y,z,c,t=cr(S,u); k=.5*(1+math.cos(2*math.pi*v)); q=max(k,0)
        h=5*(.2969*math.sqrt(q)-.126*q-.3516*q*q+.2843*q**3-.1016*q**4)+.018*q; s=1 if v<.5 else -1
        # thickness acts along the local up of the panel, so upright fins work too
        d=.01; a=cr(S,min(u+d,1)); b=cr(S,max(u-d,0)); sp=Vector((0,a[1]-b[1],a[2]-b[2])); up=Vector((1,0,0)).cross(sp).normalized() if sp.length>1e-6 else Vector((0,0,1))
        return Vector((x-c*q,y,z))+up*(t*h*s)
    return Surf(f,-1,mirror)
class Ship(Builder):
    def skin(s,S,mat,nu=90,nv=72,h=0.,caps=True):
        v=[S.p(i/nu,j/nv,h) for i in range(nu+1) for j in range(nv)]; f=[];fl=S.flip
        for i in range(nu):
            for j in range(nv):
                q=[i*nv+j,(i+1)*nv+j,(i+1)*nv+(j+1)%nv,i*nv+(j+1)%nv]; f.append(q if fl>0 else q[::-1])
        if caps: f+=[list(range(nv))[::1 if fl>0 else -1],[nu*nv+j for j in range(nv)][::-1 if fl>0 else 1]]
        s.emit(v,f,[0]*len(f),mat,S.mirror,.5)
    def emit(s,v,f,e,mat,mirror=False,rnd=None,dirt=0.):
        rnd=s.rng.random() if rnd is None else rnd; _raw(s,v,f,e,mat,rnd,dirt)
        if mirror: _raw(s,[(p[0],-p[1],p[2]) for p in v],[q[::-1] for q in f],e,mat,rnd,dirt)
    def plate(s,S,u0,u1,v0,v1,mat,h=.07,gap=.03,bev=.022,cell=.55,rnd=None):
        uc,vc=(u0+u1)/2,(v0+v1)/2; d=.004; mu=(S.p(min(uc+d,1),vc)-S.p(max(uc-d,0),vc)).length/(2*d); mv=(S.p(uc,vc+d)-S.p(uc,vc-d)).length/(2*d)
        if mu<1e-3 or mv<1e-3: return
        gu,gv,bu,bv=gap/mu,gap/mv,bev/mu,bev/mv; a0,a1,b0,b1=u0+gu,u1-gu,v0+gv,v1-gv
        if a1-a0<4*bu or b1-b0<4*bv: return
        n=max(1,min(14,round((a1-a0)*mu/cell))); m=max(1,min(14,round((b1-b0)*mv/cell)))
        U=[a0]+[a0+bu+(a1-a0-2*bu)*i/n for i in range(n+1)]+[a1]; V=[b0]+[b0+bv+(b1-b0-2*bv)*j/m for j in range(m+1)]+[b1]; N,Mm=len(U),len(V)
        v=[];f=[];e=[]
        for i,u in enumerate(U):
            for j,w in enumerate(V): v.append(S.p(u,w,h-bev if i in(0,N-1) or j in(0,Mm-1) else h))
        fl=S.flip
        for i in range(N-1):
            for j in range(Mm-1):
                q=[i*Mm+j,(i+1)*Mm+j,(i+1)*Mm+j+1,i*Mm+j+1]; f.append(q if fl>0 else q[::-1]); e.append(1. if i in(0,N-2) or j in(0,Mm-2) else 0.)
        edge=[i*Mm for i in range(N)]+[(N-1)*Mm+j for j in range(1,Mm)]+[i*Mm+Mm-1 for i in range(N-2,-1,-1)]+[j for j in range(Mm-2,0,-1)]
        o=len(v); P=[(U[k//Mm],V[k%Mm]) for k in edge]; v+=[S.p(a,b,-.04) for a,b in P]; L=len(edge)
        for k in range(L):
            q=[edge[k],o+k,o+(k+1)%L,edge[(k+1)%L]]; f.append(q if fl>0 else q[::-1]); e.append(0.)
        s.emit(v,f,e,mat,S.mirror,rnd)
    def plating(s,S,us,vs,mat,pick=None,h=.07,skip=None,split=.28,merge=.3,**k):
        """irregular plates on a grid of u and v breaks; pick(u,v,point)->material or None to leave open"""
        nu,nv=len(us)-1,len(vs)-1; used=set()
        for i in range(nu):
            for j in range(nv):
                if (i,j) in used: continue
                i2,j2=i+1,j+1; r=s.rng.random()
                if r<merge and i+1<nu and (i+1,j) not in used: i2=i+2; used.add((i+1,j))
                elif r<merge*1.5 and j+1<nv and (i,j+1) not in used: j2=j+2; used.add((i,j+1))
                u0,u1,v0,v1=us[i],us[i2],vs[j],vs[j2]; c=S.p((u0+u1)/2,(v0+v1)/2)
                if skip and skip(c,(u0+u1)/2,(v0+v1)/2): continue
                m=pick(c,(u0+u1)/2,(v0+v1)/2) if pick else mat
                if m is None: continue
                hh=h*s.rng.choice((.7,1,1,1,1.5)); g=s.rng.random()
                if g<split:
                    if s.rng.random()<.5: q=u0+(u1-u0)*s.rng.uniform(.3,.7); s.plate(S,u0,q,v0,v1,m,hh,**k); s.plate(S,q,u1,v0,v1,m,hh*.8,**k)
                    else: q=v0+(v1-v0)*s.rng.uniform(.35,.65); s.plate(S,u0,u1,v0,q,m,hh,**k); s.plate(S,u0,u1,q,v1,m,hh*1.1,**k)
                else: s.plate(S,u0,u1,v0,v1,m,hh,**k)
    def frame(s,S,u,v,h=0.):
        """matrix with Z along the surface normal and X toward the nose"""
        p=S.p(u,v,h); n=S.n(u,v); x=Vector((1,0,0)); x=(x-n*x.dot(n)).normalized(); y=n.cross(x); return Matrix(((x.x,y.x,n.x,p.x),(x.y,y.y,n.y,p.y),(x.z,y.z,n.z,p.z),(0,0,0,1)))
    def both(s,fn,M,mirror=True):
        """run fn(matrix) and, when asked, a mirrored copy across the centre line"""
        fn(M)
        if mirror: fn(Matrix.Scale(-1,4,(0,1,0))@M)
    def greebles(s,M,w,d,n=10):
        for _ in range(n):
            x,y=s.rng.uniform(-w/2,w/2),s.rng.uniform(-d/2,d/2); a,b,c=s.rng.uniform(.12,.7),s.rng.uniform(.1,.4),s.rng.uniform(.05,.22); Q=M@T((x,y,-.02))
            k=s.rng.random()
            if k<.6: s.cham(a,b,.03,0,c,s.rng.choice(('Steel','Dark','Grey','Dark')),Q,.012)
            elif k<.8: s.pipe([(-a,0,c*.6),(a,0,c*.6)],.035,s.rng.choice(('Steel','Ochre','Bare')),Q,n=8)
            else: s.cyl(b*.5,c,'Steel',Q,16,.012)
    def engine(s,M,r,mirror=False):
        """bell aimed along local -Z ... placed so +Z is the exhaust direction"""
        def go(Q):
            s.lathe([(r*.80,-r*1.5),(r*1.02,-r*1.1),(r*1.06,-r*.1),(r*1.02,0),(r*.96,0),(r*.94,-r*.06)],'Grey',Q,72,wear=(2,3))
            s.lathe([(r*.94,-r*.02),(r*.985,r*.35),(r*.93,r*.80),(r*.90,r*.84),(r*.865,r*.80),(r*.90,r*.35),(r*.80,-r*.15),(r*.60,-r*.42),(r*.18,-r*.50),(0,-r*.50)],'Bare',Q,72,wear=(2,3))
            for i in range(36):
                W=Q@R(i*10); s.box(r*.055,r*.022,r*.86,'Steel',W@T((r*.965,0,-r*.02)),.006)
            for k in(.34,.58): s.lathe([(r*k,-r*.34),(r*(k+.02),-r*.02),(r*(k+.045),0),(r*(k+.05),-r*.34)],'Steel',Q,64,wear=(1,))
            for i in range(8): s.box(r*.72,r*.035,r*.26,'Steel',Q@R(i*45)@T((r*.46,0,-r*.36)),.005)
            s.lathe([(r*.80,-r*.20),(0,-r*.20)],'GlowDrive',Q,64); s.lathe([(r*.20,-r*.2),(r*.17,r*.05),(r*.08,r*.16),(0,r*.18)],'Steel',Q,40)
            for i in range(3): s.lathe([(r*1.06,0),(r*1.095,r*.02),(r*1.095,r*.09),(r*1.06,r*.11)],'Dark',Q@T((0,0,-r*(.95-.30*i))),72)
        s.both(go,M,mirror)
    # weapons ---------------------------------------------------------------
    def blaster(s,M,L=7.,r=.20,mirror=True):
        """long laser cannon pointing along local +X"""
        def go(Q):
            X=Q@R(90,'Y'); s.lathe([(0,-L*.16),(r*1.9,-L*.16),(r*2.3,-L*.12),(r*2.3,L*.13),(r*1.9,L*.17),(r*1.5,L*.18),(r*1.45,L*.30),(r*1.1,L*.32),(r*1.0,L*.78),(r*1.5,L*.80),(r*1.5,L*.97),(r*1.2,L),(r*.75,L),(r*.7,L*.9),(0,L*.9)],'Steel',X,28,wear=(1,3,9,10))
            for i in range(7): s.lathe([(r*1.02,0),(r*1.45,.02),(r*1.45,.10),(r*1.02,.12)],'Dark',X@T((0,0,L*(.36+.055*i))),28)
            for a in range(0,360,90): s.box(r*.5,r*.5,L*.42,'Bare',X@R(a+45)@T((r*1.25,0,L*.32)),.01)
            s.lathe([(r*.68,L*.905),(0,L*.905)],'GlowAmber',X,20); s.pipe([(-L*.1,0,-r*2),(L*.02,0,-r*2.9),(L*.22,0,-r*1.5)],r*.28,'Ochre',Q,n=10)
        s.both(go,M,mirror)
    def turret(s,M,k=1.,mirror=False,elev=8):
        """twin-barrel turret: ring, armoured house, barrels"""
        def go(Q0):
            Q=Q0@Matrix.Scale(k,4); s.lathe([(1.75,0),(1.75,.16),(1.62,.24),(1.45,.24),(1.40,.34),(0,.34)],'Dark',Q,64,wear=(1,)); [s.bolt(1.6*math.cos(a),1.6*math.sin(a),.23,'Bare',.05,Q) for a in [math.tau*i/20 for i in range(20)]]
            s.prism([(-1.15,-1.0),(.55,-1.12),(1.25,-.62),(1.25,.62),(.55,1.12),(-1.15,1.0),(-1.4,.6),(-1.4,-.6)],.34,1.05,'White',.10,3,M=Q); s.prism([(-.95,-.72),(.35,-.80),(.75,-.45),(.75,.45),(.35,.80),(-.95,.72)],1.05,1.38,'Grey',.08,3,M=Q)
            for y in(-.46,.46): s.blaster(Q@T((.9,y,.86))@R(-elev,'Y'),4.2,.115,False); s.box(.9,.34,.30,'Steel',Q@T((.95,y,.70))@R(-elev,'Y'),.04)
            s.cyl(.17,.20,'Steel',Q@T((-.5,.35,1.38)),20,.02); s.cyl(.10,.02,'GlowRed',Q@T((-.5,.35,1.58)),16,.005); s.box(.5,.25,.12,'Ochre',Q@T((-.55,-.30,1.38)),.02)
        s.both(go,M,mirror)
    def missiles(s,M,nx=4,ny=2,mirror=True):
        """recessed launch cells with warning trim"""
        def go(Q):
            w,d=nx*.78+.35,ny*.78+.35; s.cham(w,d,.12,0,.10,'Dark',Q,.02)
            for i in range(nx):
                for j in range(ny): P=Q@T(((i-(nx-1)/2)*.78,(j-(ny-1)/2)*.78,.10)); s.lathe([(.33,0),(.33,.05),(.30,.07),(.27,.07),(.26,-.10),(0,-.10)],'Steel',P,32,wear=(1,2)); s.lathe([(.22,-.09),(.16,.0),(.05,.05),(0,.055)],'Ochre' if (i+j)%3 else 'Red',P,24)
        s.both(go,M,mirror)
    def window(s,S,u,v,w=1.0,h=.34,mirror=True):
        M=s.frame(S,u,v,.05)
        s.both(lambda Q:(s.cham(w+.22,h+.22,.10,0,.07,'Dark',Q,.02),s.cham(w,h,.06,.07,.085,'GlowWin',Q,.005)),M,mirror)
