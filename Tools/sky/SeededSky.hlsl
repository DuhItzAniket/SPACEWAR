// Paints one galaxy view, seen from Obs inside the disc, for the direction at UV. Own work; no survey data.
struct FSky {
  float h3(int x,int y,int z,int s){ uint n=(uint)x*374761393u+(uint)y*668265263u+(uint)z*2147483647u+(uint)s*1274126177u; n=(n^(n>>13))*1274126177u; return float((n^(n>>16))&0xffffffu)/16777215.0; }
  float vn(float3 p,int s){ int3 i=(int3)floor(p); float3 u=p-i; u=u*u*u*(u*(u*6-15)+10);
    float a=lerp(h3(i.x,i.y,i.z,s),h3(i.x+1,i.y,i.z,s),u.x),b=lerp(h3(i.x,i.y+1,i.z,s),h3(i.x+1,i.y+1,i.z,s),u.x),c=lerp(h3(i.x,i.y,i.z+1,s),h3(i.x+1,i.y,i.z+1,s),u.x),d=lerp(h3(i.x,i.y+1,i.z+1,s),h3(i.x+1,i.y+1,i.z+1,s),u.x);
    return lerp(lerp(a,b,u.y),lerp(c,d,u.y),u.z); }
  float fbm(float3 p,int o,int s,bool ridge){ float a=.5,t=0,n=0; for(int q=0;q<o;q++){ float v=vn(p,s+q); if(ridge){ v=1-abs(2*v-1); v*=v; } t+=a*v; n+=a; a*=.62; p=float3(1.62*p.x+1.18*p.y+3.1,-1.18*p.x+1.62*p.y+1.7,2.01*p.z+5.3); } return t/n; }
  float3 galaxy(float3 d,float3 O,int s,float2 px,float Arms,float Dust){
    float3 T=1,C=0; const int N=190; float jit=h3((int)px.x,(int)px.y,7,s),t=.03,ratio=pow(26./.03,1./N);
    [loop] for(int n=0;n<N;n++){ float t1=t*ratio,ds=t1-t,tm=t+ds*jit; t=t1; float3 p=O+d*tm; if(abs(p.z)>3) break;
      float R=length(p.xy)+1e-3,th=atan2(p.y,p.x),c=.5+.5*cos(Arms*(th-log(R/3.)/.23)+s*.7),A=c*c*c,az=abs(p.z);
      float old=exp(-R/2.9)*exp(-az/.24)*6.,q=sqrt(p.x*p.x*.35+p.y*p.y+p.z*p.z*4.5),bulge=26.*exp(-q/.62),young=exp(-R/3.6)*exp(-az/.10)*A*7.,dd=0,hii=0;
      [branch] if(az<.45){ float wx=vn(float3(p.xy*1.7,p.z*3),s+50)-.5,wy=vn(float3(p.x*1.7+9,p.y*1.7,p.z*3),s+51)-.5;
        float f=fbm(float3((p.x+wx*.9)*2.6,(p.y+wy*.9)*2.6,p.z*3.6+wx*.8),tm<2.5?8:6,s+60,true),l=fbm(float3(p.x*.9+3,p.y*.9,p.z*2.5),3,s+80,false),hz=.075+.48*max(0.,l-.42);
        dd=pow(max(0.,f-.33),1.5)*exp(-az/hz)*(.45+1.2*A)*max(0.,l-.30)*exp(-(R-8.)/6.)*62.*Dust; young*=.25+2.2*l*l; old*=.55+.9*vn(float3(p.xy*6,p.z*14),s+97);
        hii=max(0.,vn(float3(p.xy*3.1,p.z*9),s+90)-.80)*A*exp(-az/.06)*exp(-R/5.)*55*max(0.,f-.25); }
      C+=T*ds*(old*float3(1,.8,.6)+bulge*float3(1,.76,.5)+young*float3(.62,.78,1.05)+hii*float3(1,.2,.34)); T*=exp(-dd*ds*1.15*float3(.75,1,1.32)); if(T.x<.004) break; }
    return C; }
  float4 nebula(float3 d,float3 c,float rad,int s,float2 px,float3 In,float3 Out){
    if(rad<.01||dot(d,c)<cos(rad*1.5)) return float4(0,0,0,1); float T=1; float3 C=0; const int N=110; float ds=3./N,jt=h3((int)px.x,(int)px.y,11,s);
    [loop] for(int n=0;n<N;n++){ float t=1+rad*(-1.5+(n+jt)*ds); float3 p=(d*t-c)/rad; float d2=dot(p,p); if(d2>2.2) continue;
      float3 w=float3(fbm(p*1.3+float3(5,0,0),4,s+10,false),fbm(p*1.3+float3(0,7,0),4,s+20,false),fbm(p*1.3+float3(0,0,9),4,s+30,false))-.5,q=p+1.5*w; float f=fbm(q*1.2,9,s+40,true),lo=fbm(p*.9+float3(2,0,0),3,s+70,false);
      float e2=pow(q.x*.75+.35*q.y,2)+pow(1.5*q.y-.3*q.x,2)+pow(1.25*q.z,2),env=max(0.,1-e2*(.35+3.2*max(0.,lo-.40)))*max(0.,1-pow(d2/2.2,2)),rho=pow(max(0.,f*env-.27),1.35)*26.; if(rho<=0) continue;
      float E=0; float3 a=q-float3(.10,.05,0),b=q-float3(-.28,.20,.12),g=q-float3(.30,-.25,-.1); E+=exp(-dot(a,a)*1.1)/(.05+dot(a,a))+.35*exp(-dot(b,b)*1.1)/(.05+dot(b,b))+.3*exp(-dot(g,g)*1.1)/(.05+dot(g,g));
      float io=E/(E+6.5); io*=io; C+=T*rho*rho*E*ds*1.1*lerp(Out,In,io); T*=exp(-rho*ds*2.6); if(T<.01) break; }
    return float4(C,T); }
};
FSky K; float lon=(UV.x-.5)*6.2831853,lat=(.5-UV.y)*3.14159265; float3 d=float3(-cos(lat)*cos(lon),cos(lat)*sin(lon),sin(lat)); float2 px=UV*float2(4096,2048);
float3 g=K.galaxy(d,Obs,(int)Seed,px,Arms,Dust); float Y0=max(dot(g,float3(.2126,.7152,.0722)),1e-5); g*=max(Y0-Haze,Y0*.07)/Y0/Peak; float Y=dot(g,float3(.2126,.7152,.0722)); g*=pow(max(Y,1e-6),.55)*GasGain;
float4 a=K.nebula(d,normalize(NebDir),NebRad,(int)Seed+7,px,NebIn,NebOut); g=g*a.w+a.rgb*NebGain;
float4 b=K.nebula(d,normalize(Neb2Dir),Neb2Rad,(int)Seed+23,px,NebOut.bgr,NebIn.grb); g=g*b.w+b.rgb*NebGain*.7;
return g;
