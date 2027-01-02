// A planet and its air, traced per pixel on a slightly larger shell. Everything is in planet radii, in the sky's own axes.
struct FA { float2 hit(float3 o,float3 d,float r){ float b=dot(o,d),c=dot(o,o)-r*r,q=b*b-c; if(q<0) return float2(1e9,-1e9); q=sqrt(q); return float2(-b-q,-b+q); }
  float2 uv(float3 n){ return float2(atan2(n.y,-n.x)/6.2831853+.5,acos(clamp(n.z,-1,1))/3.14159265); } };
FA K; float3 rd=normalize(L/100.-Eye); float3 S=normalize(SunDir); float top=1+Air*6; float2 a=K.hit(Eye,rd,top); if(a.y<0||a.x>1e8){ Alpha=0; return 0; }
float2 g=K.hit(Eye,rd,1); bool ground=g.x>0&&g.x<1e8; float t0=max(a.x,0),t1=ground?g.x:a.y; const int N=14; float dt=(t1-t0)/N; float3 beta=AirColor*AirDensity; float3 T=1,I=0; float mu=dot(rd,S),ph=.75*(1+mu*mu),mie=.35*pow(saturate(.5+.5*mu),7)*3+.15;
for(int i=0;i<N;i++){ float3 p=Eye+rd*(t0+(i+.5)*dt); float r=length(p); float3 n=p/r; float den=exp(-(r-1)/Air),m=dot(n,S); float cz=max(m,-.3); float path=1/(max(cz,0)+.15*pow(max(1.6386-acos(clamp(cz,-1,1))+ .05,.02),1.25)*.45+.028); float lit=smoothstep(-.16-(r-1)*4,.05,m);
  float3 tau=beta*den*Air*path; float3 sun=exp(-tau)*lit; float3 ext=exp(-beta*den*dt); I+=T*(1-ext)*sun*(ph+mie*float3(1,.92,.8)); T*=ext; }
if(!ground){ Alpha=saturate(1-dot(T,.3333)); return I*SunPower; }
float3 n=Eye+rd*g.x; n=normalize(n); float2 uv=K.uv(n); float3 base=Texture2DSampleLevel(Surf,SurfSampler,uv,0).rgb; float3 x=Texture2DSampleLevel(Aux,AuxSampler,uv,0).rgb;
float3 E=normalize(float3(-n.y,n.x,1e-5)),U=cross(n,E); float px=1./4096; float hE=Texture2DSampleLevel(Aux,AuxSampler,K.uv(normalize(n+E*.0016)),0).r-Texture2DSampleLevel(Aux,AuxSampler,K.uv(normalize(n-E*.0016)),0).r,hN=Texture2DSampleLevel(Aux,AuxSampler,K.uv(normalize(n+U*.0016)),0).r-Texture2DSampleLevel(Aux,AuxSampler,K.uv(normalize(n-U*.0016)),0).r;
bool water=x.b<.25; float3 nb=water?n:normalize(n-(E*hE+U*hN)*1.5); float m=dot(n,S); float day=smoothstep(-.06,.16,m); float3 warm=exp(-beta*Air*.55/(max(m,0)+.05)); float diff=saturate(dot(nb,S))*day;
float cs=Texture2DSampleLevel(Aux,AuxSampler,K.uv(normalize(n+S*.010)),0).g; float c=x.g; float3 H=normalize(S-rd); float gl=water?(pow(saturate(dot(n,H)),420.)*1.1+pow(saturate(dot(n,H)),60.)*.10)*(1-c):0;
float3 col=base*diff*(1-.62*cs)+gl*day; float cE=Texture2DSampleLevel(Aux,AuxSampler,K.uv(normalize(n+S*.004)),0).g; float relief=saturate(1+(c-cE)*1.5); col=lerp(col,float3(.94,.95,.97)*saturate(m*1.05+.03)*day*relief,c*.94); col*=warm;
float3 tp=n*820.; float3 ti=floor(tp),tf=frac(tp)-.5; float th=frac(sin(dot(ti,float3(12.9898,78.233,37.719)))*43758.5453); float town=step(.62,th)*exp(-dot(tf,tf)*9.)*(.4+2.2*th*th); float night=1-smoothstep(-.14,.02,m); float city=water?0:saturate((x.b-.5)/.45); col+=float3(1,.66,.34)*city*(.06+town*1.6)*night*(1-c*.85)*Lights; if(RingOn>.5){ float tt=-n.z/ (abs(S.z)<1e-3?1e-3:S.z); float rr=length(n+S*tt); if(tt>0&&rr>1.38&&rr<2.35) col*=.45+.35*frac(rr*7); }
Alpha=1; return col*T*SunPower/3.14159+I*SunPower;
