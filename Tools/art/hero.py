import sys,os,math,time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy; from shipkit import *; import mats; t0=time.time()
A=sys.argv[sys.argv.index('--')+1:]; out=A[0]
bpy.ops.wm.read_factory_settings(use_empty=True); mats.NG=.10; mats.NC=.22; mats.SOOT=1; mats.make()
mats.flat('Glass',(.010,.014,.020),.03); mats.flat('GlowDrive',(.42,.70,1),.3,0,34); mats.flat('GlowWin',(1,.78,.48),.3,0,9); mats.flat('GlowHeat',(1,.17,.015),.4,0,1.7); mats.flat('GlowGreen',(.1,1,.3),.3,0,20)
B=Ship(21); Rn=B.rng
K=[(50,0,-.5,.25,.14,.12,2),(44,0,-.35,3.0,1.15,.9,1.75),(35,0,-.1,6.2,2.6,1.8,1.72),(22,0,.1,9.4,4.4,3.5,1.75),(8,0,.3,11.8,5.4,4.65,2.15),(-8,0,.4,13.4,5.65,4.95,2.35),(-24,0,.4,13.6,5.1,4.6,2.4),(-37,0,.4,12.2,4.0,3.5,2.6),(-42,0,.4,11.4,3.3,2.9,2.8)]   # belly sized so both decks fit: see fit.py
H=body(K); HM=Surf(H.f,1,True)
def fu(S,x,v=.25):
    a,b=0.,1.
    for _ in range(40):
        m=(a+b)/2
        if S.p(m,v).x>x: a=m
        else: b=m
    return (a+b)/2
def fv(S,u,y,top=True):
    best=min((i/400 for i in range(401)),key=lambda q:abs(S.p(u,(q*.25) if top else -q*.25).y-y)); return best*.25 if top else -best*.25
B.skin(H,'Dark',140,120)
def brk(a,b,n,j=.25):
    q=[a+(b-a)*i/n for i in range(n+1)]; w=(b-a)/n
    return [q[0]]+[v+Rn.uniform(-j,j)*w for v in q[1:-1]]+[q[-1]]
def skip(c,u,v):
    x,y,z=c
    if 13<x<28.3 and z>0 and y<2.85: return True                       # canopy well
    if x<13.2 and y<3.0 and z>2: return True                            # spine bed
    if -34<x<30 and abs(v)<.011: return True                          # side service trench
    if -33<x<-12 and .125<v<.185: return True                         # radiator beds
    if -36<x<12 and .206<v<.222: return True                          # dorsal trench
    return False
def pick(c,u,v):
    x,y,z=c
    if z<-.2 and v<-.05: return 'Grey' if Rn.random()<.72 else 'Dark'
    if x>41: return 'Grey'
    if 8<x<10.4 and v>.02: return 'Ochre'
    r=Rn.random()
    if x<-31 and r<.55: return 'Grey'
    return 'Grey' if r<.022 else ('Bone' if r<.30 else 'White')
B.plating(HM,brk(.006,.994,46),brk(-.25,-.011,13)+brk(.011,.25,15),'White',pick,.085,skip,bev=.045,gap=.045,cell=.6)
# trenches full of machinery
for i in range(64): B.both(lambda Q:B.greebles(Q,1.0,.55,4),B.frame(H,fu(H,29-.98*i,0),0,.02))
for i in range(46): B.both(lambda Q:B.greebles(Q,1.0,.8,4),B.frame(H,fu(H,11-1.0*i),.214,.02))
for o,m,r in((.0035,'Ochre',.07),(-.004,'Bare',.09)):
    P=[H.p(fu(H,29-3*i,0),o,.10) for i in range(21)]; B.pipe(P,r,m,n=10); B.pipe([(p.x,-p.y,p.z) for p in P],r,m,n=10)
# radiators: slats over a hot bed
for i in range(38):
    x=-12.6-.53*i; u=fu(H,x,.155)
    for v in(.139,.154,.169): B.both(lambda Q:(B.box(.30,1.25,.03,'GlowHeat',Q@T((0,0,.0)),0),B.box(.34,1.30,.05,'Bare',Q@T((.02,0,.13))@R(38,'Y'),.012)),B.frame(H,u,v,.02))
# canopy
CK=[(28.5,0,3.05,.25,.2,.5,2),(25.5,0,3.3,1.75,1.0,1,2),(21.5,0,3.75,2.65,1.75,1.1,2.1),(17,0,4.15,2.7,1.65,1.1,2.1),(13.2,0,4.6,1.8,.95,1.1,2.2)]; CN=body(CK); CM=Surf(CN.f,1,True); B.skin(CN,'Glass',60,64)
for u in(.10,.30,.50,.70,.90): B.plate(CM,u-.012,u+.012,.0,.25,'Grey',.07,0,.02,.3)
for v in(.075,.165,.245): B.plate(CM,.03,.97,v-.006,v+.006,'Grey',.08,0,.02,.5)
B.plate(CM,.01,.99,-.03,.018,'Grey',.13,0,.03,.5)
# dorsal spine with its own plating and collar blocks
SK=[(14.2,0,4.6,1.3,.75,1,2.6),(10,0,5.0,2.2,1.3,1.3,2.8),(0,0,5.3,2.6,1.6,1.5,2.9),(-16,0,5.1,2.7,1.75,1.5,2.9),(-32,0,4.0,2.4,1.4,1.5,3),(-41,0,3.1,1.9,.9,1.5,3)]; SP=body(SK); SM=Surf(SP.f,1,True); B.skin(SP,'Dark',70,64)
B.plating(SM,brk(.01,.99,26),brk(.0,.25,6),'Grey',lambda c,u,v:None if Rn.random()<.09 else ('Dark' if Rn.random()<.10 else 'Grey'),.07,bev=.035,gap=.04,cell=.5)
for x in(9,-3,-15,-27): M=SP.p(fu(SP,x),.25); B.cham(1.5,3.1,.3,-.5,.42,'Dark',T(M),.06); B.cham(.9,2.2,.2,.42,.62,'Steel',T(M),.04); [B.bolt(a,b,.42,'Bare',.06,T(M)) for a in(-.55,.55) for b in(-1.2,0,1.2)]
# wings ---------------------------------------------------------------------
W=foil([(30,6.5,-.15,70,5.0),(20,11.0,-.2,58,3.6),(7,16,-.2,44.5,2.5),(-10,25,.3,27,1.5),(-23,34.5,1.6,13.5,.8),(-29.5,40.5,3.9,7,.42),(-31.5,42.6,6.4,4.6,.26)]); B.skin(W,'Dark',90,90)
def wp(c,u,v):
    if .60<u<.655: return 'Ochre'
    if v>.5: return 'Grey' if Rn.random()<.75 else 'Dark'
    r=Rn.random(); return 'Grey' if r<.025 or u<.24 and r<.10 else ('Bone' if r<.28 else 'White')
us=brk(.14,.985,26); B.plating(W,us,brk(.075,.452,12),'White',wp,.075,lambda c,u,v:c.y<9.5,bev=.04,gap=.04,cell=.7); B.plating(W,us,brk(.548,.925,9),'Grey',wp,.07,lambda c,u,v:c.y<9.5,bev=.04,gap=.04,cell=.8)
B.plating(W,brk(.10,.99,22),[.452,.5,.548],'Grey',lambda c,u,v:'Grey',.10,bev=.03,gap=.03,cell=.3,merge=0,split=0)
for a,b in((.16,.34),(.35,.52),(.53,.66),(.67,.80)): B.plate(W,a,b,.022,.072,'Grey',.06,.06,.03,.6); B.plate(W,a,b,.928,.978,'Dark',.06,.06,.03,.6)
# fins
F=foil([(-16,8.5,3.2,23,1.6),(-20,10.6,6.4,18.5,1.1),(-26.5,14.2,12,12,.65),(-30,16,15,8.2,.4)]); B.skin(F,'Dark',50,70)
for lo,hi in((.06,.45),(.55,.94)): B.plating(F,brk(.02,.985,11),brk(lo,hi,7),'White',lambda c,u,v:'Ochre' if u>.84 else ('Bone' if Rn.random()<.25 else 'White'),.05,bev=.03,gap=.035,cell=.6)
B.plating(F,brk(.02,.985,9),[.45,.55],'Grey',None,.07,bev=.03,gap=.03,cell=.25,merge=0,split=0)
# intakes under the wing roots
def nac(K2,K3,y0):
    N=body(K2); NM=Surf(N.f,1,True); B.skin(NM,'Dark',60,60,caps=False); B.plating(NM,brk(.035,.985,16),brk(0,1,14),'Grey',lambda c,u,v:None if Rn.random()<.07 else('Dark' if Rn.random()<.12 else 'Grey'),.07,bev=.035,gap=.04,cell=.5)
    B.plating(NM,[0,.035],brk(0,1,18,.0),'Steel',None,.12,bev=.03,gap=.012,cell=.2,merge=0,split=0); I=body(K3); IM=Surf(I.f,-1,True); B.skin(IM,'Steel',20,60,caps=False)
    x,y,z=K3[-1][:3]; r=min(K3[-1][3],K3[-1][4])
    def fan(Q):
        B.lathe([(r*1.25,0),(0,0)],'Dark',Q,48); B.lathe([(r*.28,0),(r*.24,.5),(r*.1,.85),(0,.95)],'Bare',Q,40)
        for i in range(22): B.box(r*.95,.24,.05,'Steel',Q@R(i*360/22)@T((r*.66,0,.28))@R(34,'X'),.01)
        B.lathe([(r*1.0,.02),(r*.96,.03)],'GlowTeal',Q,48)
    B.both(fan,T((x+.1,y,z))@R(90,'Y'))
nac([(21,11.2,-2.5,2.5,1.5,1.4,4.5),(17,11.5,-2.6,2.8,1.75,1.65,4),(4,12.2,-2.7,3.2,2.0,2.0,3.4),(-14,12.4,-2.4,3.2,2.0,2.1,2.9),(-34,11.0,-1.4,2.7,1.7,1.9,2.4)],[(21,11.2,-2.5,2.34,1.35,1.25,4.5),(18,11.4,-2.6,2.2,1.35,1.25,3.4),(14,11.7,-2.6,1.6,1.45,1.45,2.1)],11.2)
# engines
E=lambda x,y,z:T((x,y,z))@R(-90,'Y'); B.engine(E(-44,4.0,.5),3.0,True); B.engine(E(-43,9.7,.3),2.35,True); B.engine(E(-43.2,0,2.55),1.1)
for i in range(18): B.both(lambda Q:B.greebles(Q,1.6,1.6,5),T((-42,Rn.uniform(0,11),Rn.uniform(-2,2.8)))@R(-90,'Y'))
# weapons -------------------------------------------------------------------
M=lambda x,y,z:T((x,y,z))
for x,y,z in((33,3.1,-1.95),):                                                   # twin heavy cannon under the nose
    B.both(lambda Q:(B.prism([(-5,-.75),(3.6,-.55),(4.6,-.2),(4.6,.2),(3.6,.55),(-5,.75)],-.75,.6,'Grey',.12,3,M=Q),B.prism([(-4,-.5),(2.6,-.36),(2.6,.36),(-4,.5)],-.95,-.72,'Dark',.06,2,M=Q)),M(x,y,z)); B.blaster(M(x+2.2,y,z-.1),12.5,.34)
for u,L,r in((.475,9.5,.25),(.60,8.5,.22),(.735,7.0,.18)):                        # wing-edge laser blasters
    p=W.p(u,.5); B.both(lambda Q:(B.prism([(-4.2,-.42),(.6,-.42),(1.6,-.16),(1.6,.16),(.6,.42),(-4.2,.42),(-5.6,0)],-.50,.50,'Grey',.10,3,M=Q),B.cham(2.2,.5,.1,.5,.62,'Ochre',Q@T((-1.6,0,0)),.03)),M(*p)); B.blaster(M(p.x+.8,p.y,p.z),L,r)
u=fu(H,3,.15); B.turret(B.frame(H,u,fv(H,u,7.3),.06),1.15,True); u=fu(H,12,-.25); B.turret(B.frame(H,u,-.25,.06),1.2); u=fu(H,-18,-.25); B.turret(B.frame(H,u,-.25,.06),1.2)
B.turret(T(SP.p(fu(SP,-36),.25))@T((0,0,.1))@R(180),.62); u=fu(H,-37,.15); B.turret(B.frame(H,u,fv(H,u,8.6),.05)@R(150),.55,True)
for x in(-3.5,): u=fu(W,0,.3); u=.33; B.missiles(B.frame(W,u,.33,.08),5,2)
# windows, hatches, lights, antennas
for i in range(15):
    if i in(4,9): continue
    B.window(H,fu(H,25.5-2.15*i,.03),.034,1.05,.36)
for i in range(7): B.window(H,fu(H,8-2.15*i,-.03),-.036,.9,.30)
def hatch(Q,w,h,lab): B.cham(w+.35,h+.35,.25,0,.10,'Grey',Q,.03); B.cham(w,h,.18,.10,.15,'White',Q,.03); [B.bolt(sx*(w/2+.08),y,.10,'Bare',.045,Q) for sx in(-1,1) for y in(-h*.35,0,h*.35)]; B.pipe([(-.3,0,.15),(-.3,0,.30),(.3,0,.30),(.3,0,.15)],.035,'Ochre',Q,bend=.08); B.text(lab,.20,'Stencil',Q@T((0,h*.28,.15)))
for x,v,l in((16.4,.036,'CREW 1'),(5.6,.036,'CREW 2')): B.both(lambda Q:hatch(Q,1.3,1.9,l),B.frame(H,fu(H,x,.03),v,.05))
W2=Surf(lambda u,v:(lambda p:Vector((p.x,-p.y,p.z)))(W.f(u,v)),1); H2=Surf(lambda u,v:(lambda p:Vector((p.x,-p.y,p.z)))(H.f(u,v)),-1)
for Z in(W,W2): B.text('K-7',4.2,'Stencil',B.frame(Z,.50,.25,.13)@R(-90),.01)
for Z,a in((H,180),(H2,0)): B.text('KESTREL',1.25,'Stencil',B.frame(Z,fu(H,-9,.075),.075,.15)@R(a),.01); B.text('K-7   DEEP SURVEY',.42,'StencilR',B.frame(Z,fu(H,-9,.055),.0555,.15)@R(a),.01)
# one off-centre feature: starboard sensor blister
u=fu(H,27,.07); Q=B.frame(H2,u,.10,.0); B.lathe([(2.1,0),(2.1,.25),(1.9,.42),(1.55,.46),(1.5,.75),(1.15,1.15),(.6,1.38),(0,1.45)],'Grey',Q,56,wear=(1,2)); B.lathe([(.62,1.36),(.5,1.5),(0,1.56)],'Glass',Q,40); [B.bolt(1.98*math.cos(a),1.98*math.sin(a),.36,'Bare',.05,Q) for a in [math.tau*k/22 for k in range(22)]]
for s,m in((1,'GlowRed'),(-1,'GlowGreen')): p=W.p(.985,.5); B.cyl(.22,.25,m,T((p.x-.6,s*p.y,p.z))@R(s*-90,'X'),20,.06)
for x,y in((11.5,.9),(-9,1.1),(-22,-1.0)): q=SP.p(fu(SP,x),.25); B.lathe([(.16,0),(.10,.25),(.045,.5),(.025,3.4),(0,3.45)],'Steel',T((x,y,q.z)),12); B.cyl(.05,.05,'GlowRed',T((x,y,q.z+3.45)),10,.01)
q=SP.p(fu(SP,4),.25); B.lathe([(.6,0),(.6,.2),(.28,.3),(.22,.9),(.3,1.0),(1.25,1.45),(1.3,1.5),(1.2,1.5),(.3,1.12),(.05,1.9),(0,1.9)],'White',T((4,0,q.z))@R(0),40,wear=(6,7))
for x,v in((42.5,.10),(42.5,-.10),(-35,.10),(-35,-.10)):                          # thruster blocks
    def rcs(Q): B.cham(1.9,1.0,.18,-.05,.26,'Dark',Q,.05); [B.lathe([(.20,0),(.15,.06),(.20,.26),(.235,.28),(.19,.26),(.10,.08),(0,.06)],'Bare',Q@T((a,0,.24)),24,wear=(3,)) for a in(-.55,0,.55)]
    B.both(rcs,B.frame(H,fu(H,x,v),v,.05))
for i in range(70):                                                            # scattered fittings
    u,v=Rn.uniform(.08,.95),Rn.choice((Rn.uniform(.03,.12),Rn.uniform(-.22,-.03),Rn.uniform(.19,.205))); c=H.p(u,v)
    if skip(c,u,v): continue
    a,b=Rn.uniform(.25,.9),Rn.uniform(.18,.5); m=Rn.choice(('Grey','Bone','White','Dark')); B.both(lambda Q:(B.cham(a,b,.02,0,.05,m,Q,.012),[B.bolt(sx*(a/2-.05),sy*(b/2-.05),.05,'Bare',.018,Q) for sx in(-1,1) for sy in(-1,1)]),B.frame(H,u,v,.085)@R(Rn.choice((0,90))))
ob=B.build('SM_Kestrel',sharp=36); print('TRIS',sum(len(p.vertices)-2 for p in ob.data.polygons),'build s',round(time.time()-t0)); xs=[v.co for v in ob.data.vertices]; print('SIZE',[round(max(c[i] for c in xs)-min(c[i] for c in xs),1) for i in range(3)])
mats.scene(sun=(50,0,122),strength=5.2,fill=.035,res=(1920,1080),samples=int(A[1]) if len(A)>1 else 80); sc=bpy.context.scene
for e,c,rx,rz in((1.3,(.42,.66,1),-64,24),(.35,(1,.7,.45),120,-60)): l=bpy.data.lights.new('f','SUN'); l.energy=e; l.color=c; l.angle=.35; o=bpy.data.objects.new('f',l); sc.collection.objects.link(o); o.rotation_euler=(math.radians(rx),0,math.radians(rz))
bpy.ops.wm.save_as_mainfile(filepath=out+'/hero.blend')
V={'front':((80,48,24),(6,1,-1),44),'rear':((-82,46,26),(-8,0,0),46),'close':((52,20,11),(20,4,1.5),42),'side':((8,120,10),(3,0,1),50),'top':((-6,24,104),(-1,0,0),38),'low':((70,34,-20),(8,2,0),46)}
for n in (A[2].split(',') if len(A)>2 else V): mats.cam(*V[n]); mats.shot(f'{out}/hero_{n}.png')
print('total s',round(time.time()-t0))
