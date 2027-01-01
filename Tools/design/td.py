import math as m
mu=3.6e8
# fling: start 4km radial 330, optional lateral
def fling(vr,vt,t_on=None,mode='lat',dt=.01,a=35,boost=True,floor=600):
    x,y,vx,vy=4000.,0.,vr,vt;t=0;mx=0;rmin=1e9
    while t<400:
        r=m.hypot(x,y);mx=max(mx,r)
        if t>5:rmin=min(rmin,r)
        if r<floor:return ('lost',t,mx,rmin)
        ax,ay=-mu*x/r**3,-mu*y/r**3
        if t_on is not None and t>=t_on:
            A=60 if boost and t<t_on+4 else a
            ux,uy=x/r,y/r
            tx,ty=-uy,ux
            if x*vy-y*vx<0:tx,ty=-tx,-ty
            th=m.radians(mode);ax+=A*(m.cos(th)*tx+m.sin(th)*ux);ay+=A*(m.cos(th)*ty+m.sin(th)*uy)
            if t>t_on+60 :return('ok',t,mx,rmin)
        vx+=ax*dt;vy+=ay*dt;x+=vx*dt;y+=vy*dt;t+=dt
    return('ok',t,mx,rmin)
for vt in(0,20,40,60): print('fling vt',vt,fling(330,vt))
for vt in(0,20,40):
  for fl in(600,1500):
    best=None
    for t_on in [x*1. for x in range(60,118)]:
        if any(fling(330,vt,t_on,ang,dt=.02,floor=fl)[0]=='ok' for ang in(0,15,30,45,60)):best=t_on
    print('latest restart vt',vt,'floor',fl,best)
# state at times
x,v,t=4000.,330.,0
while x>600:
    for q in(80,90,95,100,105,110):
        if abs(t-q)<.005:print('t',q,'r',round(x),'v',round(v))
    v+=-mu/x**2*.01;x+=v*.01;t+=.01
# cruise
AU=1.496e11;c=2.998e8
for n,d in(('moon',4e8),('.3AU',.3*AU),('1AU',AU),('5AU',5*AU),('30AU',30*AU)):
    s=6.4e6;rem=d;t=0;dt=.005;pk=0
    while rem>7e3:
        v=min(s/3,rem/3,300*c);pk=max(pk,v/c);s+=v*dt;rem-=v*dt;t+=dt
    print(n,round(t+7,1),'pk c',round(pk,1))
# dodge, turn
for vb in(800,500):
  for a,need in((35,52),(60,52),(18,16)):
    tt=m.sqrt(2*need/a);print('slug',vb,'acc',a,'need',need,'t',round(tt,2),'min range',round(vb*tt))
for cap,al in((60,90),(45,45),(35,24.5)):
    w=m.radians(cap);print('turn',cap,al,90/cap+cap/al,'helm g',w*w*44/9.81,'tang g',m.radians(al)*44/9.81,'nose tip m/s',w*55)
print('thrust MN',1.9e6*35/1e6,1.9e6*60/1e6,'1g line',m.sqrt(mu/1))
for r in(2500,1500):print('tide104',2*mu*104/r**3)
R=7574e3;a=14e6;GM=1.8*3.986e14
print('planet deg',2*m.degrees(m.asin(R/a)),'hill km',a*(mu/(3*GM))**(1/3)/1e3,'period h',2*m.pi*m.sqrt(a**3/GM)/3600)
print('km/px 720p,1080p',(a-R)/1e3*2*m.tan(m.radians(30))/1280,(a-R)/1e3*2*m.tan(m.radians(30))/1920,'texel2048',m.pi/2*R/1e3/2048)
for D in(18e3,30e3,40e3):print('leg',D,2*m.sqrt(D/35),m.sqrt(D*35))
