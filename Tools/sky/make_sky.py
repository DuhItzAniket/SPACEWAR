# Procedural galaxy sky prototype: no survey data. Equirect linear HDR out.
import numpy as np, numba as nb, time, sys, imageio.v3 as iio
nb.set_num_threads(4)
W=int(sys.argv[1]); SEED=int(sys.argv[2]); OUT=sys.argv[3]; OB=[float(v) for v in sys.argv[4].split(',')]; H=W//2
@nb.njit(fastmath=True,inline='always')
def h3(x,y,z,s):
    n=(x*374761393+y*668265263+z*2147483647+s*1274126177)&0xffffffff
    n=((n^(n>>13))*1274126177)&0xffffffff
    return ((n^(n>>16))&0xffffff)/16777215.0
@nb.njit(fastmath=True)
def vn(x,y,z,s):
    i=int(np.floor(x));j=int(np.floor(y));k=int(np.floor(z))
    u=x-i;v=y-j;w=z-k
    u=u*u*u*(u*(u*6-15)+10);v=v*v*v*(v*(v*6-15)+10);w=w*w*w*(w*(w*6-15)+10)
    a=h3(i,j,k,s)*(1-u)+h3(i+1,j,k,s)*u; b=h3(i,j+1,k,s)*(1-u)+h3(i+1,j+1,k,s)*u
    c=h3(i,j,k+1,s)*(1-u)+h3(i+1,j,k+1,s)*u; d=h3(i,j+1,k+1,s)*(1-u)+h3(i+1,j+1,k+1,s)*u
    return (a*(1-v)+b*v)*(1-w)+(c*(1-v)+d*v)*w
@nb.njit(fastmath=True)
def fbm(x,y,z,o,s,ridge):
    a=.5;t=0.;n=0.
    for q in range(o):
        v=vn(x,y,z,s+q)
        if ridge: v=1-abs(2*v-1); v*=v
        t+=a*v;n+=a;a*=.62
        x,y,z=(1.62*x+1.18*y+3.1, -1.18*x+1.62*y+1.7, 2.01*z+5.3)
    return t/n
@nb.njit(fastmath=True)
def arm(x,y,s):
    R=np.sqrt(x*x+y*y)+1e-3; th=np.arctan2(y,x)
    p=4*(th-np.log(R/3.)/0.23)+s*.7
    c=.5+.5*np.cos(p); return c*c*c, R
@nb.njit(parallel=True,fastmath=True)
def render(W,H,s,ox,oy,oz):
    img=np.zeros((H,W,3),np.float32)
    N=190
    for j in nb.prange(H):
        b=(0.5-(j+.5)/H)*np.pi; cb=np.cos(b); dz=np.sin(b)
        for i in range(W):
            l=((i+.5)/W-.5)*2*np.pi
            dx=-cb*np.cos(l); dy=cb*np.sin(l)
            T0=T1=T2=1.; r=g=bl=0.
            jit=h3(i,j,7,s); t=.03
            ratio=(26./.03)**(1./N)
            for n in range(N):
                t1=t*ratio; ds=t1-t; tm=t+ds*jit; t=t1
                x=ox+dx*tm;y=oy+dy*tm;z=oz+dz*tm
                if abs(z)>3.: break
                A,R=arm(x,y,s)
                az=abs(z)
                old=np.exp(-R/2.9)*np.exp(-az/.24)*6.
                q=np.sqrt(x*x*.35+y*y+z*z*4.5); bulge=26.*np.exp(-q/.62)
                young=np.exp(-R/3.6)*np.exp(-az/.10)*A*7.
                dd=0.
                if az<.45:
                    wx=vn(x*1.7,y*1.7,z*3,s+50)-.5; wy=vn(x*1.7+9,y*1.7,z*3,s+51)-.5
                    oc=8 if tm<2.5 else 6
                    f=fbm((x+wx*.9)*2.6,(y+wy*.9)*2.6,z*3.6+wx*.8,oc,s+60,True)
                    lump=fbm(x*.9+3,y*.9,z*2.5,3,s+80,False)
                    hz=.075+.16*max(0.,lump-.42)*3
                    dd=max(0.,f-.33)**1.5*np.exp(-az/hz)*(.45+1.2*A)*max(0.,lump-.30)*np.exp(-(R-8.)/6.)*62.
                    young*=.25+2.2*lump*lump; old*=.55+.9*vn(x*6,y*6,z*14,s+97)
                    hii=max(0.,vn(x*3.1,y*3.1,z*9,s+90)-.80)*A*np.exp(-az/.06)*np.exp(-R/5.)*55*max(0.,f-.25)
                else: hii=0.
                r+=T0*ds*(old*1.00+bulge*1.00+young*.62+hii*1.0)
                g+=T1*ds*(old*.80+bulge*.76+young*.78+hii*.20)
                bl+=T2*ds*(old*.60+bulge*.50+young*1.05+hii*.34)
                k=dd*ds*1.15
                T0*=np.exp(-k*.75);T1*=np.exp(-k);T2*=np.exp(-k*1.32)
                if T0<.004: break
            img[j,i,0]=r;img[j,i,1]=g;img[j,i,2]=bl
    return img

@nb.njit(parallel=True,fastmath=True)
def nebula(W,H,s,cl,cb_,rad,kind):
    """local cloud at unit distance, radius rad (rad angle), lit by 3 embedded stars; returns rgb+transmittance"""
    out=np.zeros((H,W,4),np.float32); out[:,:,3]=1
    cx=-np.cos(cb_)*np.cos(cl);cy=np.cos(cb_)*np.sin(cl);cz=np.sin(cb_)
    st=np.array([[.10,.05,.0,1.],[-.28,.20,.12,.35],[.30,-.25,-.1,.3]])
    def_=0
    for j in nb.prange(H):
        b=(0.5-(j+.5)/H)*np.pi; cb=np.cos(b); dz=np.sin(b)
        for i in range(W):
            l=((i+.5)/W-.5)*2*np.pi
            dx=-cb*np.cos(l); dy=cb*np.sin(l)
            mu=dx*cx+dy*cy+dz*cz
            if mu<np.cos(rad*1.5): continue
            T=1.;r=g=bl=0.;N=110; ds=3.0/N; jt=h3(i,j,11,s)
            for n in range(N):
                t=1+rad*(-1.5+(n+jt)*ds)
                x=(dx*t-cx)/rad;y=(dy*t-cy)/rad;z=(dz*t-cz)/rad
                d2=x*x+y*y+z*z
                if d2>2.2: continue
                wx=fbm(x*1.3+5,y*1.3,z*1.3,4,s+10,False)-.5;wy=fbm(x*1.3,y*1.3+7,z*1.3,4,s+20,False)-.5;wz=fbm(x*1.3,y*1.3,z*1.3+9,4,s+30,False)-.5
                px=x+1.5*wx;py=y+1.5*wy;pz=z+1.5*wz
                f=fbm(px*1.2,py*1.2,pz*1.2,9,s+40,True)
                e2=(px*.75+.35*py)**2+(1.5*py-.3*px)**2+(1.25*pz)**2; lo=fbm(x*.9+2,y*.9,z*.9,3,s+70,False); env=max(0.,1-e2*(.35+3.2*max(0.,lo-.40)))*max(0.,1-(d2/2.2)**4)
                rho=max(0.,f*env-.27)**1.35*26.
                if rho<=0: continue
                # ionising light ~ 1/r^2 * shell falloff around each star
                E=0.
                for q in range(3):
                    a=(px-st[q,0])**2+(py-st[q,1])**2+(pz-st[q,2])**2
                    E+=st[q,3]/(.05+a)*np.exp(-a*1.1)
                e=rho*rho*E*ds*1.1
                # inner = O III teal, outer = H-alpha/S II, dust scatter = blue-white
                io=E/(E+6.5); io=io*io
                r+=T*e*(.90-.62*io); g+=T*e*(.24+.36*io); bl+=T*e*(.27+.42*io)
                T*=np.exp(-rho*ds*2.6)
                if T<.01: break
            out[j,i,0]=r;out[j,i,1]=g;out[j,i,2]=bl;out[j,i,3]=T
    return out
render(8,4,1,8.,0.,.02)
t=time.time(); im=render(W,H,SEED,*OB); print('render s',round(time.time()-t,1),'px',W*H)

t=time.time(); ne=nebula(W,H,SEED+7,1.15,.16,.42,0); print('neb s',round(time.time()-t,1))
lum=np.array([.2126,.7152,.0722])
fl=np.percentile(im@lum,3); im=np.maximum(im-fl*.93*im/ (im@lum)[...,None].clip(1e-6),0)
peak=np.percentile(im@lum,99.5); im=im/peak
Y0=(im@lum)[...,None]; im=im*np.maximum(Y0,1e-6)**.25            # contrast shaping
NEB=dict(red=None,teal=[[.10,.30,.35],[.35,.75,.55],[.30,.95,.95]],violet=[[.45,.20,.55],[.25,.25,.60],[.75,.40,1.1]],gold=[[1.1,.45,.10],[.65,.60,.15],[.20,.25,.30]])[sys.argv[6] if len(sys.argv)>6 else 'red']
gasgain=float(sys.argv[7]) if len(sys.argv)>7 else .6
im=im**1.25*gasgain                                   # keep deep space dark
m=ne[...,:3] if NEB is None else ne[...,:3]@np.array(NEB,np.float32).T; im=im*ne[...,3:4]+ m/np.percentile((m@lum)[(m@lum)>0],99.5)*1.1

# upscale the smooth gas, then draw every star at full output resolution
import os; os.environ['OPENCV_IO_ENABLE_OPENEXR']='1'; import cv2
OW=int(sys.argv[5]); OH=OW//2; k=8
pad=np.concatenate([im[:,-k:],im,im[:,:k]],1).astype(np.float32); sc=OW/W
gas=cv2.resize(pad,(int(pad.shape[1]*sc),OH),interpolation=cv2.INTER_CUBIC)[:,int(k*sc):int(k*sc)+OW].clip(0)
rng=np.random.default_rng(SEED); n=90000; mag=8.6+np.log10(rng.random(n))/.49
v=rng.normal(size=(n,3)); v/=np.linalg.norm(v,axis=1,keepdims=True); v[:,2]*=rng.choice([1,.35],n,p=[.5,.5]); v/=np.linalg.norm(v,axis=1,keepdims=True)
T=np.clip(rng.lognormal(np.log(6200),.38,n),3000,20000); w=np.array([610e-9,550e-9,465e-9]); c=w[None]**-5/(np.exp(1.4388e-2/(w[None]*T[:,None]))-1); col=c/c.sum(1,keepdims=True)*3
star=np.zeros((OH,OW,3),np.float32); fx=10**(-.4*(mag-6.5))*.05; cb=np.sqrt(1-v[:,2]**2).clip(.08)
for q in range(n):                                   # stretched with latitude so stars stay round on the sphere
    x=(np.arctan2(v[q,1],-v[q,0])/(2*np.pi)+.5)*OW; y=(.5-np.arcsin(v[q,2])/np.pi)*OH; r=.75+.28*np.log10(1+fx[q]*12); rx=r/cb[q]; a=int(rx*3)+1; b=int(r*3)+1
    X=np.arange(int(x)-a,int(x)+a+1); Y=np.arange(max(0,int(y)-b),min(OH,int(y)+b+1)); g=np.exp(-.5*((X+.5-x)/rx)**2)[None]*np.exp(-.5*((Y+.5-y)/r)**2)[:,None]
    star[np.ix_(Y,X%OW)]+=(g[...,None]*col[q]*fx[q]).astype(np.float32)
full=(gas*.10+star).astype(np.float32); print('max',full.max(),'median',np.median(full)); print('exr',cv2.imwrite(OUT+'.exr',full[...,::-1],[cv2.IMWRITE_EXR_TYPE,cv2.IMWRITE_EXR_TYPE_HALF]))
cv2.imwrite(OUT+'_preview.jpg',(np.clip(full[::4,::4,::-1]*2.2,0,1)**(1/2.2)*255).astype(np.uint8))
