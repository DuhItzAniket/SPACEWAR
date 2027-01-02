"""Hostile raider: a dark, forward-clawed hunter, 30 m long. Same axes as the Kestrel."""
import sys,os,math; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy; from shipkit import *; import mats
A=sys.argv[sys.argv.index('--')+1:]; out=A[0]
bpy.ops.wm.read_factory_settings(use_empty=True); mats.NG=.25; mats.NC=.5; mats.make()
mats.flat('Glass',(.02,.006,.005),.06); mats.flat('GlowDrive',(1,.30,.12),.3,0,30); mats.flat('GlowHeat',(1,.17,.015),.4,0,2)
B=Ship(5); Rn=B.rng
K=[(14,0,-.3,.2,.15,.15,2),(11,0,-.2,1.2,.6,.5,1.7),(6,0,0,2.3,1.35,.95,1.7),(0,0,.1,3.0,1.75,1.25,1.8),(-7,0,.1,3.1,1.6,1.3,2.1),(-12,0,.1,2.5,1.2,1.1,2.6)]
H=body(K); HM=Surf(H.f,1,True); B.skin(H,'Dark',70,72)
def brk(a,b,n,j=.25):
    w=(b-a)/n; return [a]+[a+w*i+Rn.uniform(-j,j)*w for i in range(1,n)]+[b]
B.plating(HM,brk(.02,.985,22),brk(-.25,-.02,7)+brk(.02,.25,7),'Dark',lambda c,u,v:None if Rn.random()<.06 or (c.x>1 and c.x<7.6 and c.y<1.0 and c.z>0) else ('Red' if -2<c.x<-.6 and v>.03 else ('Grey' if Rn.random()<.35 else 'Dark')),.05,bev=.022,gap=.025,cell=.3)
CN=body([(8.4,0,.75,.15,.15,.3,2),(6.4,0,1.0,.75,.5,.6,2),(3.6,0,1.35,.95,.75,.6,2.1),(.9,0,1.6,.5,.35,.5,2.2)]); B.skin(CN,'Glass',30,40); CM=Surf(CN.f,1,True)
for u in(.22,.5,.78): B.plate(CM,u-.02,u+.02,0,.25,'Steel',.04,0,.012,.2)
for S_,hi in (([(-1,2.3,.1,9,1.1),(0.5,5.0,-.2,7,.7),(5,8.6,-1.0,4.4,.42),(11.5,11.2,-2.0,2.2,.18)],1),):          # claws reach forward
    W=foil(S_); B.skin(W,'Dark',50,50)
    for a,b in((.06,.44),(.56,.94)): B.plating(W,brk(.05,.98,12),brk(a,b,5),'Grey',lambda c,u,v:'Red' if u>.86 else ('Dark' if Rn.random()<.6 else 'Grey'),.045,bev=.02,gap=.022,cell=.3)
F=foil([(-6,1.6,1.1,6,.5),(-9,3.0,4.6,2.6,.2)]); B.skin(F,'Dark',20,40); B.plating(F,brk(.05,.97,6),brk(.06,.44,4)+brk(.56,.94,4),'Grey',lambda c,u,v:'Red' if u>.8 else 'Dark',.04,bev=.02,gap=.02,cell=.3)
B.engine(T((-13.0,1.55,.15))@R(-90,'Y'),1.15,True)
for p,L,r in((W.p(.97,.5),4.2,.14),(Vector((7.5,1.9,-.75)),5.5,.17)):
    B.both(lambda Q:B.cham(1.8,.7,.1,-.25,.25,'Steel',Q,.04),T(p)); B.blaster(T(p),L,r)
for i in range(16): B.both(lambda Q:B.greebles(Q,.7,.35,3),B.frame(H,.18+.045*i,.0,.01))
for i in range(10): B.both(lambda Q:B.box(.10,.7,.02,'GlowHeat',Q,0),B.frame(H,.60+.03*i,.15,.06))
ob=B.build('SM_Raider',sharp=36); print('TRIS',sum(len(p.vertices)-2 for p in ob.data.polygons)); mats.scene(sun=(50,0,122),strength=5.2,fill=.05,res=(1280,720),samples=32)
l=bpy.data.lights.new('f','SUN'); l.energy=1.6; l.color=(.5,.7,1); o=bpy.data.objects.new('f',l); bpy.context.scene.collection.objects.link(o); o.rotation_euler=(math.radians(-60),0,.4)
bpy.ops.wm.save_as_mainfile(filepath=out+'/raider.blend')
if A[-1]!='noshot': mats.cam((27,17,9),(1,0,-.2),40); mats.shot(out+'/raider.png')
