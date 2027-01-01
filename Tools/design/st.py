import math as m
def sup(a,b,e): # superellipse area w/ half axes
    n=2000;s=0
    for i in range(n):
        x=(i+.5)/n; s+=(1-x**e)**(1/e)/n
    return 4*a*b*s
K=[(50,.25,.14,.12,2),(44,3.0,1.15,.9,1.75),(35,6.2,2.6,1.7,1.72),(22,9.4,4.3,2.6,1.75),(8,11.8,5.3,3.3,1.85),(-8,13.4,5.5,3.6,1.95),(-24,13.6,4.9,3.5,2.1),(-37,12.2,3.8,3.0,2.5),(-42,11.4,3.2,2.7,2.8)]
A=[(x,sup(w,(t+b)/2,e)) for x,w,t,b,e in K]; hull=sum((A[i][0]-A[i+1][0])*(A[i][1]+A[i+1][1])/2 for i in range(len(A)-1))
W=[(6.5,70,5.0),(11,58,3.6),(16,44.5,2.5),(25,27,1.5),(34.5,13.5,.8),(40.5,7,.42),(42.6,4.6,.26)]
wing=2*sum((W[i+1][0]-W[i][0])*(W[i][1]*W[i][2]+W[i+1][1]*W[i+1][2])/2*.68 for i in range(1,len(W)-1))
nac=2*35*sup(3,1.85,3.2); ship=hull+wing+nac
print('ship m3 hull',round(hull),'wing',round(wing),'nac',round(nac),'total',round(ship))
SL=96
for r in(100,1000): print(r,'x volume -> x length',round(r**(1/3),2),'=',round(SL*r**(1/3)),'m')
L=9600; keel=L*900*450*.75; hw,hh=1200,2100
arc=lambda a,b:(m.pi*(3*(a+b)-m.sqrt((3*a+b)*(a+3*b))))/4
ra=arc(hw,hh); ribs=44*ra*90*140*.6
print('length ratio',L/SL,'keel km3',keel/1e9,'ribs km3',round(ribs/1e9,2),'total vs ship',round((keel+ribs)/ship),'rib arc',round(ra))
print('envelope km3',round(L*m.pi*hw*hh/2/1e9,1))
def deg(s,d): return 2*m.degrees(m.atan(s/2/d))
ppd=1920/2/m.tan(m.radians(30))  # px per rad centre, 60 deg
for D in(4,25,60,600,1000,2000): print('at km',D,'deg',round(deg(9.6,D),2),'px',round(2*ppd*m.tan(m.radians(deg(9.6,D)/2))),'height deg',round(deg(2.1,D),2),'m/px',round(D*1e3/ppd,2),'player ship px',round(96/(D*1e3/ppd),1))
mu=3.6e8
for D in(40e3,300e3,2000e3): print('tide m/s2 across station at km',D/1e3,2*mu*9600/D**3)
R=7574e3;a=14e6;GM=1.8*3.986e14;T=2*m.pi*m.sqrt(a**3/GM); print('period h',T/3600,'deg/min',360/(T/60),'2000km along orbit deg',m.degrees(2e6/a),'eclipse-free beta >',m.degrees(m.asin(R/a)),'planet deg',2*m.degrees(m.asin(R/a)))
# cruise
def cr(D,drop):
    rem=D;t=0
    while rem>drop: v=min((a-R)/3,rem/2); rem-=v*.01; t+=.01
    return t+7
print('cruise 2000 km s',round(cr(2e6,25e3),1),'1AU-ish to station',end=' ')
AU=1.496e11;rem=AU;s=6.4e6;t=0
while rem>25e3: v=min(s/3 if s<1e11 else 1e99,rem/2,300*2.998e8); rem-=v*.005; s+=v*.005;t+=.005
print(round(t+7,1))
# approach, accel 35 main, retro also 35 (flip) ; side thrust retro 18
def leg(d,v0,v1,a,vm):
    vp=min(vm,m.sqrt((2*a*d+v0*v0+v1*v1)/2)); d1=(vp*vp-v0*v0)/2/a; d2=(vp*vp-v1*v1)/2/a; return (vp-v0)/a+(vp-v1)/a+max(0,d-d1-d2)/vp,vp
legs=[('25km -> gate 2km',23000,200,160,18,600),('gate-> bow 2 km',2000,160,160,18,160),('bow->turn in 3.2km (8 ribs)',3000,160,160,18,160),('slow to mouth',200,160,40,60,160),('mouth->berth 600 m',600,40,0,6,40)]
tot=0
for n,d,v0,v1,acc,vm in legs: t,vp=leg(d,v0,v1,acc,vm); tot+=t; print(n,round(t,1),'peak',round(vp),'cum',round(tot,1))
print('brake 160->40 at 18 m/s2 needs',(160**2-40**2)/2/18,'m; rib beat',400/160)
print('VAB volumes',1200*160*180/3.66e6,'hall 640x220x900 VAB',640*220*900/3.66e6,'mouth/span',640/85,'cradle',180*150*90)
# walk
j=4.5
for n,d in(('concourse end-end',1200),('walk part',300),('loop',620),('cockpit-airlock',22),('gangway+corridor',90)): print(n,round(d/j,1),'s')
def tram(d,v=60,a=2.0): 
    ta=v/a; return 2*ta+(d-v*ta)/v if d>v*ta else 2*m.sqrt(d/a)
for n,d in(('tram 1.2km',1200),('tram 3.2 km',3200)): print(n,round(tram(d),1))
print('lift 2050 m, 40 m/s, 2m/s2',round(tram(2050,40,2),1))
areas=dict(quay=120*16,cradle=330*4+900,gallery=200*24,market=2400,lantern=m.pi*20**2,quarters=500,chart=720,bilge=1200,tram=600); ta=sum(areas.values()); print({k:round(v) for k,v in areas.items()},round(ta),'x ship',round(ta/1100,1))
fl=keel/6; print('notional station floor km2 at 6 m/deck',fl/1e6,'walkable %',ta/fl*100)
surf=(900+2*450)*9600; print('visible keel surface km2',surf/1e6,'windows at 1 per 40 m2 on 45%',round(surf*.45/40))
# kit
ext=[('Rib segment 100x90x140',6,80,int(44*ra/100)),('Rib root / crown',3,250,88),('District plate 120x80',14,90,int(surf/9600*1.05)),('Terrace/tower block 60-200 m',10,70,900),('Equipment cluster 24 m',20,14,12000),('Close panel 8 m (lane+mouth)',12,10,6000),('Truss/crane/gantry 40-120',8,45,500),('Harbour mouth frame',1,900,1),('Berth and clamp set',3,160,24),('Buoy, lamp, antenna',10,6,1500),('Tram rail and car',4,35,420)]
inn=[('Great arch 160 m span',2,220,50),('Facade bay 12x6',12,25,1600),('Terrace, stair, bridge, rail',14,12,900),('Gallery/corridor bay 4 m (ship kit)',14,12,700),('Door set',4,40,60),('Shopfront/stall',6,60,24),('Props',30,8,1400),('Hero: clock lamp, hanging cutter mount, chart, lantern',5,300,5),('Distant town cards 60 m',6,20,300)]
ppl=[('Suited worker',3,30,60),('Civilian body+coat',6,25,40),('Far crowd figure',4,3,400)]
for nm,k in(('EXT',ext),('INT',inn),('PPL',ppl)):
    u=sum(v*t for _,v,t,_ in k)/1000; p=sum(t*c for _,v,t,c in k)/1000; c=sum(x[3] for x in k); print(nm,'unique M',u,'placed M',round(p),'instances',c,'variants',sum(x[1] for x in k),[(x[0],x[3]) for x in k][:5])
# memory
base=dict(rt=450,ups=120,vsm=320,nanite=576,tex=1300,nons=450,misc=250)
print('base no lumen',sum(base.values()),'+lightmap 120 + vlm 40 + crowd 60 + exterior masks 45',sum(base.values())+120+40+60+45)
tex=dict(ship=510,station=420,props=90,ships=40,planetdetail=50,people=90,fx=60); print('texture pool',sum(tex.values()))
def bc(px,bpp): return px*px*bpp*4/3/2**20
print('4k set BC7+BC5+BC7',3*bc(4096,1),'2k',3*bc(2048,1),'mask 8192 bc4',bc(8192,.5))
for n,x in(('approach cockpit',dict(cockpit_measured_native=9.2,station=1.6,planet_sky=1.4,traffic=.5,shadow=.8)),('cradle gallery',dict(nanite=2.8,shadow=1.6,ao=.6,lamps=1.6,skywin=.6,fx=.9,tsr=1.8,post=1.3,crowd=.3)),('long gallery',dict(nanite=3.0,shadow=1.5,ao=.7,lamps=1.4,skywin=1.0,fx=.6,tsr=1.8,post=1.3,crowd=1.1))): print(n,round(sum(x.values()),1),'spare',round(14.3-sum(x.values()),1))
