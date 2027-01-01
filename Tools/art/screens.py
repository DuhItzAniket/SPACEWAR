# Original cockpit display art, drawn at 2x then reduced. Amber = flight, teal = navigation.
import sys,math,random
from PIL import Image,ImageDraw,ImageFont,ImageFilter
out=sys.argv[1]; A=(240,166,74); C=(88,214,200); D=(40,92,92); W=(214,226,222); BG=(5,10,12); RD=(236,84,62)
def F(s,b=False):
    import matplotlib; p=matplotlib.get_data_path()+'/fonts/ttf/'+('DejaVuSansMono-Bold.ttf' if b else 'DejaVuSansMono.ttf'); return ImageFont.truetype(p,s*2)
def new(w,h): i=Image.new('RGB',(w*2,h*2),BG); return i,ImageDraw.Draw(i)
def t(d,x,y,s,c=C,z=18,b=False,a='la'): d.text((x*2,y*2),s,fill=c,font=F(z,b),anchor=a)
def l(d,p,c=C,w=2): d.line([(x*2,y*2) for x,y in p],fill=c,width=w*2,joint='curve')
def save(i,n):
    g=i.filter(ImageFilter.GaussianBlur(10)); i=Image.blend(i,Image.eval(g,lambda v:min(255,int(v*2.2))),.22); i.resize((i.width//2,i.height//2),Image.LANCZOS).save(f'{out}/{n}.png')
# NAV: gravity well and predicted path
i,d=new(1200,720); cx,cy=560,380
for k in range(1,9):
    r=40+k*k*6.2; d.ellipse([(cx-r)*2,(cy-r*.62)*2,(cx+r)*2,(cy+r*.62)*2],outline=tuple(int(v*(.25+.5/k)) for v in C),width=2)
for a in range(0,360,15): x,y=math.cos(math.radians(a)),math.sin(math.radians(a))*.62; l(d,[(cx+x*52,cy+y*52),(cx+x*430,cy+y*430)],(14,36,38),1)
d.ellipse([(cx-15)*2,(cy-15)*2,(cx+15)*2,(cy+15)*2],fill=(0,0,0),outline=A,width=5)
P=[]; x,y,vx,vy=-470,-120,2.15,.62
for n in range(900):
    r=max(18,math.hypot(x,y/.62)); g=900/r**3; vx-=x*g; vy-=y*g; x+=vx; y+=vy; P.append((cx+x,cy+y))
    if abs(x)>620 or abs(y)>380: break
l(d,P[:60],A,4)
for a in range(60,len(P)-6,10): l(d,P[a:a+6],A,3)
px,py=P[60]; d.polygon([(px*2+22,py*2),(px*2-14,py*2-14),(px*2-6,py*2),(px*2-14,py*2+14)],fill=W)
t(d,28,22,'NAV',C,26,True); t(d,100,28,'LOCAL FRAME  /  WELL DEPTH',D,16); t(d,1172,24,'T+ 00:14:22',W,20,a='ra')
for n,(a,b) in enumerate((('PERI','1.52 km'),('V PERI','486 m/s'),('EXIT V','+ 264 m/s'),('TIDE','0.7 g'))): t(d,960,520+n*44,a,D,18); t(d,1172,520+n*44,b,A if n==2 else W,21,a='ra')
t(d,cx+30,cy+18,'PLUMB',A,17); t(d,px-30,py-34,'YOU',W,16); save(i,'nav')
# SHIP systems
i,d=new(900,720); t(d,28,22,'SHIP',A,26,True); t(d,872,26,'ALL STATIONS',D,16,a='ra')
hull=[(140,300),(250,250),(560,250),(650,280),(770,300),(770,360),(650,380),(560,410),(250,410),(140,360),(140,300)]; l(d,hull,C,3)
for x in(250,345,450,560,650): l(d,[(x,256),(x,404)],D,2)
for (a,b,c,e,col) in((258,262,338,325,C),(258,335,338,398,D),(353,262,442,398,C),(458,262,552,325,A),(458,335,552,398,C),(568,272,642,388,C)): d.rectangle([a*2,b*2,c*2,e*2],outline=col,width=3); d.rectangle([a*2+8,b*2+8,c*2-8,e*2-8],fill=tuple(v//7 for v in col))
t(d,505,284,'HEAT',A,15,a='ma'); t(d,397,322,'CORE',C,15,a='ma')
for n,(nm,v,c) in enumerate((('REACTOR',.82,C),('BUS A',.74,C),('BUS B',.71,C),('RADIATOR',.58,A),('CABIN O2',.97,C))):
    y=470+n*46; t(d,60,y,nm,W,18); d.rectangle([250*2,(y+4)*2,760*2,(y+20)*2],outline=D,width=2)
    for k in range(int(v*50)): d.rectangle([(254+k*10.1)*2,(y+8)*2,(261+k*10.1)*2,(y+16)*2],fill=c)
    t(d,860,y,'%d'%(v*100),c,19,True,'ra')
save(i,'ship')
# FLIGHT attitude
i,d=new(900,720); cx,cy=450,360; d.ellipse([(cx-230)*2,(cy-230)*2,(cx+230)*2,(cy+230)*2],outline=D,width=4)
ro=math.radians(-14)
def rr(x,y): return (cx+x*math.cos(ro)-y*math.sin(ro),cy+x*math.sin(ro)+y*math.cos(ro))
for k in range(-3,4):
    w=150 if k==0 else 70; y=k*58+20; l(d,[rr(-w,y),rr(-30,y)],A if k==0 else C,4 if k==0 else 2); l(d,[rr(30,y),rr(w,y)],A if k==0 else C,4 if k==0 else 2)
    if k: q=rr(w+26,y); t(d,q[0],q[1],str(-k*10),D,15,a='mm')
for a in range(0,360,10): x,y=math.cos(math.radians(a)),math.sin(math.radians(a)); q=245 if a%30 else 258; l(d,[(cx+x*232,cy+y*232),(cx+x*q,cy+y*q)],C,2)
l(d,[(cx-60,cy),(cx-22,cy),(cx,cy+18),(cx+22,cy),(cx+60,cy)],W,5)
t(d,28,22,'FLIGHT',A,26,True); t(d,872,26,'ASSIST',C,18,True,a='ra')
for x,h,v,f in((70,'V REL','312',.62),(830,'RANGE','4.1',.38)):
    d.rectangle([(x-22)*2,150*2,(x+22)*2,570*2],outline=D,width=2); d.rectangle([(x-16)*2,(564-408*f)*2,(x+16)*2,564*2],fill=tuple(c//2 for c in C)); t(d,x,118,h,D,16,a='mm'); t(d,x,604,v,W,28,True,'mm'); t(d,x,636,'m/s' if x<400 else 'km',D,15,a='mm')
t(d,cx,668,'HDG 144   PIT +06   ROL -14',W,19,a='mm'); save(i,'flight')
