import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,math; from hs import *; import mats
bpy.ops.wm.read_factory_settings(use_empty=True); mats.make()
B=Builder(7); g=.007
LO=[(-2,-.38),(.45,-.38),(.85,.02),(2,.02)]; HI=[(-2,-.02),(.30,-.02),(.70,.38),(2,.38)]
def path(P,x):
    for (a,b),(c,d) in zip(P,P[1:]):
        if a<=x<=c: return b+(d-b)*(x-a)/(c-a)
def col(x0,x1,P,y,mat,z=.05,up=True,bev=.007,**k):
    """plate between a channel edge and a straight line"""
    s=1 if up else -1; x0+=g;x1-=g
    e=[(x0,path(P,x0)+s*g)]+[(a,b+s*g) for a,b in P if x0<a<x1]+[(x1,path(P,x1)+s*g)]
    c=.05; yy=y-s*g
    pts=e+[(x1,yy-s*c),(x1-c,yy),(x0+c,yy),(x0,yy-s*c)]
    B.prism(pts,-.02,z,mat,bev,**k)
def bolts(x0,x1,y0,y1,z,step=.17,ins=.052,mat='Bare'):
    nx=max(1,round((x1-x0-2*ins)/step)); ny=max(1,round((y1-y0-2*ins)/step))
    for i in range(nx+1):
        for y in (y0+ins,y1-ins): B.bolt(x0+ins+(x1-x0-2*ins)*i/nx,y,z,mat,.0078)
    for j in range(1,ny):
        for x in (x0+ins,x1-ins): B.bolt(x,y0+ins+(y1-y0-2*ins)*j/ny,z,mat,.0078)
def plate(x0,x1,y0,y1,mat,z=.05,c=.05,b=True,**k):
    B.cham(x1-x0-2*g,y1-y0-2*g,c,-.02,z,mat,T(((x0+x1)/2,(y0+y1)/2,0)),.007,**k)
    if b: bolts(x0,x1,y0,y1,z)
# sub-structure
B.box(4.0,2.6,.06,'Dark',T((0,0,-.14)),.0)
for x in [-1.9+.38*i for i in range(11)]: B.box(.03,2.6,.05,'Steel',T((x,0,-.08)),.003)
# --- upper field
col(-2,-1.18,HI,.46,'White'); col(-1.18,-.20,HI,.46,'White'); col(-.20,1.02,HI,.72,'White',.056); col(1.02,2,HI,.72,'Grey',.044)
for x in (-1.9,-1.28,-1.08,-.30): B.bolt(x,.415,.05,r=.008); B.bolt(x,.035,.05,r=.008)
for x in (-.1,.25,.92): B.bolt(x,.68,.056)
plate(-.20,.62,.72,1.3,'White',.05); plate(.62,1.02,.72,1.3,'Ochre',.046,.03)
# hatch
hx,hy=-1.10,.88; W,H=1.8,.84
def oct_(w,h,c): a,b=w/2,h/2; return [(-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),(a-c,b),(-a+c,b),(-a,b-c),(-a,-b+c)]
Mh=T((hx,hy,0))
B.ring(oct_(W-2*g,H-2*g,.10),oct_(W-.26,H-.26,.085),-.02,.066,'White',Mh)
B.cham(W-.285,H-.285,.08,-.03,.030,'Grey',Mh,.010); B.cham(W-.62,H-.50,.05,.02,.046,'White',Mh,.008)
for i in range(18):
    a=i/18; P=oct_(W-.13,H-.13,.09); per=[(Vector(P[j]),Vector(P[(j+1)%8])) for j in range(8)]; tot=sum((q-p).length for p,q in per); d=a*tot
    for p,q in per:
        if d<=(q-p).length: u=p+(q-p)*(d/(q-p).length); B.bolt(u.x,u.y,.066,'Steel',.0105,Mh); break
        d-=(q-p).length
for sx in (-1,1):
    for sy in (-1,1):
        M=Mh@T((sx*.66,sy*.205,.030)); B.cham(.13,.085,.02,0,.022,'Steel',M,.004); B.box(.075,.022,.018,'Ochre',M@T((0,0,.022))@R(18*sx*sy),.004)
M=Mh@T((0,-.03,.046)); B.cham(.34,.15,.04,0,.004,'Dark',M,.002)
B.pipe([(-.13,0,0),(-.13,0,.062),(.13,0,.062),(.13,0,0)],.0125,'Ochre',M,bend=.03)
for x in(-.13,.13): B.cyl(.024,.008,'Steel',M@T((x,0,.002)))
B.text('CREW ACCESS 2',.062,'Stencil',Mh@T((0,.125,.046))); B.text('EQUALISE PRESSURE BEFORE OPENING',.021,'StencilR',Mh@T((0,.075,.046)))
for i in range(4): B.cyl(.020,.05,'Steel',Mh@T((-W/2+.2+.0,0,0))@T((0,-.15+.1*i,.045)),16)
# --- RCS block upper right
M=T((1.51,1.01,0)); B.cham(.98-2*g,.58-2*g,.06,-.02,.045,'Dark',M,.007); B.cham(.72,.40,.10,.045,.135,'Grey',M,.016); B.cham(.56,.27,.07,.135,.155,'Steel',M,.006)
for (x,y) in ((-.17,0),(.0,0),(.17,0)):
    Q=M@T((x,y,.15)); B.lathe([(.066,0),(.066,.018),(.050,.026),(.036,.032),(.040,.050),(.052,.085),(.062,.118),(.0655,.120),(.064,.123),(.060,.119),(.049,.085),(.034,.05),(.016,.03),(0,.028)],'Bare',Q,36,wear=(6,7,8),dirt=.3)
for x in (-.42,.42):
    for y in(-.22,.22): B.bolt(1.51+x,1.01+y,.045,'Bare',.016)
B.text('RCS 04',.052,'StencilW',M@T((-.25,-.168,.135)),align='LEFT'); B.text('HOT GAS  KEEP CLEAR 3 M',.024,'StencilW',M@T((.31,-.168,.135)),align='RIGHT')
# --- lower field
col(-.52,.62,LO,-.86,'White',.054,False); col(.62,2,LO,-.55,'White',.05,False)
for x in (-.42,.05,.52): B.bolt(x,-.82,.054)
for x in (.75,1.25,1.88): B.bolt(x,-.51,.05)
# brick-laid ceramic tiles, lower left
y=-.38-g; r=0; th=.148
while y-th>-1.3-.01:
    xs=[-2.0]; x=-2+( .11 if r%2 else .222)
    while x<-.53: xs.append(x); x+=.222
    xs.append(-.52)
    for a,b in zip(xs,xs[1:]):
        if b-a<.03: continue
        h=.046+B.rng.uniform(-.0022,.0022)
        B.cham(b-a-.006,th-.006,.008,-.02,h,'Tile' if B.rng.random()>.06 else 'Grey',T(((a+b)/2,y-th/2,0)),.0045)
    y-=th; r+=1
# louvre radiator
M=T((.05,-1.08,0)); B.ring(oct_(1.14-2*g,.44-2*g,.05),oct_(.96,.30,.03),-.02,.06,'Grey',M); B.box(1.0,.34,.01,'Dark',M@T((0,0,-.07)),0)
for i in range(11): B.box(.055,.33,.007,'Bare',M@T((-.42+.084*i,0,-.012))@R(52,'Y'),.002)
for x in(-.525,.525):
    for yy in(-.15,0,.15): B.bolt(.05+x,-1.08+yy,.06,'Steel',.012)
# lower right plates, stripe plate, flood light
plate(.62,1.30,-1.3,-.55,'White',.05,.06); plate(1.30,2,-1.3,-.98,'Ochre',.046,.04); plate(1.30,2,-.98,-.55,'Grey',.05,.04)
for i in range(6): B.prism([(1.42+.085*i,-1.235),(1.462+.085*i,-1.235),(1.522+.085*i,-1.045),(1.48+.085*i,-1.045)],.046,.0466,'Stencil',0)
M=T((1.65,-.765,.05)); B.cham(.30,.20,.03,0,.02,'Dark',M,.004); B.lathe([(.082,0),(.082,.050),(.076,.058),(.066,.058),(.062,.040),(0,.030)],'Steel',M@T((0,0,.02)),40,wear=(1,2)); B.cyl(.060,.004,'Lamp',M@T((0,0,.056)),32)
for a in range(0,360,45): B.box(.006,.02,.03,'Steel',M@T((0,0,.03))@R(a)@T((.086,0,0)),.001)
B.text('7',.34,'Stencil',T((.84,-.92,.05))); B.text('KESTREL',.072,'Stencil',T((1.10,-.80,.05))@R(0)); B.text('NO STEP',.040,'StencilR',T((1.10,-.90,.05))); B.text('PANEL 31-B',.026,'Stencil',T((1.10,-.96,.05)))
B.text('COOLANT  A / B',.040,'Stencil',T((-.08,-.56,.054))); B.prism([(.20,-.585),(.20,-.535),(.26,-.56)],.054,.0546,'Stencil',0)
B.text('FWD',.05,'Stencil',T((-1.72,.24,.05))); B.prism([(-1.60,.215),(-1.60,.265),(-1.53,.24)],.05,.0506,'Stencil',0)
# hand rail
for x in (-1.0,-.38): B.cyl(.030,.010,'Steel',T((x,.24,.05)),20); 
B.pipe([(-1.0,.24,.05),(-1.0,.24,.135),(-.38,.24,.135),(-.38,.24,.05)],.0155,'Ochre',bend=.045)
# --- channel services
def along(off,z): return [(-2.0,-.38+off,z),(.45-.4142*(off-.0)*0+ (.36-off)*0 -off*.4142,-.38+off,z),(.85-off*.4142,.02+off,z),(2.0,.02+off,z)]
B.pipe(along(.085,-.005),.033,'White',bend=.12); B.pipe(along(.165,.0),.024,'Bare',bend=.12); B.pipe(along(.225,-.01),.016,'Ochre',bend=.12)
for i,o in enumerate((.268,.285,.302)): B.pipe(along(o,-.03+.008*(i%2)),.0075,'Rubber',n=8,bend=.1)
for x in (-1.75,-1.2,-.62,-.1,1.15,1.72):
    y0=-.38 if x<.5 else .02; M=T((x,y0+.18,-.045)); B.box(.045,.31,.022,'Steel',M,.004)
    for o,rr in((-.095,.033),(-.015,.024),(.045,.016)): B.cyl(rr+.007,.034,'Steel',M@T((-.017,o,.040 if rr>.02 else .035))@R(90,'Y'),20)
    for o in(-.142,.135): B.bolt(x,y0+.18+o,-.023,'Bare',.010)
for x,y0 in((-1.48,-.38),(.12,-.38),(1.42,.02)):
    M=T((x,y0+.12,-.03)); B.cham(.20,.17,.025,0,.075,'Grey',M,.007); B.cham(.13,.10,.012,.075,.083,'Dark',M,.003); B.cyl(.011,.008,'GlowTeal',M@T((.04,.02,.083)),16)
    for a in(-.082,.082):
        for b in(-.066,.066): B.bolt(x+a,y0+.12+b,.045,'Bare',.008)

def inset(x,y,w,h,z,mat='White',a=0,label=None):
    M=T((x,y,z))@R(a); B.cham(w,h,.018,0,.0008,'Rubber',M,0); B.cham(w-.009,h-.009,.016,0,.0042,mat,M,.0016)
    for sx in(-1,1):
        for sy in(-1,1):
            Q=M@T((sx*(w/2-.026),sy*(h/2-.026),.0042)); B.lathe([(.0088,0),(.0082,.0012),(.003,.0012),(0,.0004)],'Steel',Q,16,wear=(0,)); B.box(.012,.0016,.0006,'Rubber',Q@T((0,0,.0011))@R(B.rng.uniform(0,180)),0)
    if label: B.text(label,.017,'Stencil',M@T((0,0,.0042)))
inset(.32,.56,.46,.20,.056,label='AVIONICS BAY 3'); inset(-.72,-.02+.10,.20,.11,.05) if False else None
inset(.18,1.01,.42,.30,.05,label='LIDAR HEAD  2'); inset(.05,-.69,.40,.0001+.0,.054) if False else None
inset(1.45,-.28,.56,.26,.05,label='O2 FILL  /  21 MPa'); inset(.98,-1.14,.44,.16,.05,'Grey',label='GND PWR'); inset(1.55,.55,.50,.17,.044,'Dark')
# raised stiffener ribs and sensor dome
for x in(.95,1.03,1.11): B.cham(.030,.34,.012,.05,.058,'White',T((x,-.28,0)),.003)
B.lathe([(.060,0),(.060,.010),(.050,.016),(.046,.016),(.040,.034),(.022,.047),(0,.050)],'Dark',T((-.02,.24,.056)),40,wear=(1,2))
B.text('Sigma',.0001,'Stencil',T((9,9,-9))) if False else None
ob=B.build('SM_HullPanel')
print('TRIS',sum(len(p.vertices)-2 for p in ob.data.polygons))
out=sys.argv[sys.argv.index('--')+1]; q=sys.argv[-1]=='fast'
mats.scene(sun=(52,0,-58),samples=48 if q else 160,res=(1600,900))
bpy.ops.wm.save_as_mainfile(filepath=out+'/panel.blend')
if sys.argv[-1]=='noshot': sys.exit(0)
mats.cam((-1.5,-3.9,2.9),(-.02,-.08,0),42); mats.shot(out+'/panel_a.png')
mats.cam((1.9,-1.9,.95),(.75,.05,.02),45,f=5.6); mats.shot(out+'/panel_b.png')
