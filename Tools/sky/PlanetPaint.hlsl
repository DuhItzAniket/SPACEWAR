// Paints one world onto a longitude/latitude map. Own work. Pass 0: colour. Pass 1: height, cloud, water and city masks.
struct FP {
  float h(float3 p){ p=frac(p*.1031); p+=dot(p,p.zyx+31.32); return frac((p.x+p.y)*p.z); }
  float n(float3 p){ float3 i=floor(p),f=p-i; f=f*f*f*(f*(f*6-15)+10); return lerp(lerp(lerp(h(i),h(i+float3(1,0,0)),f.x),lerp(h(i+float3(0,1,0)),h(i+float3(1,1,0)),f.x),f.y),lerp(lerp(h(i+float3(0,0,1)),h(i+float3(1,0,1)),f.x),lerp(h(i+float3(0,1,1)),h(i+float3(1,1,1)),f.x),f.y),f.z); }
  float fbm(float3 p,int o,float g){ float a=.5,t=0,w=0; for(int i=0;i<o;i++){ t+=a*n(p); w+=a; a*=g; p=float3(1.62*p.x+1.18*p.y+3.1,-1.18*p.x+1.62*p.y+1.7,2.01*p.z+5.3); } return t/w; }
  float ridge(float3 p,int o){ float a=.5,t=0,w=0,k=1; for(int i=0;i<o;i++){ float v=1-abs(2*n(p)-1); v*=v; t+=a*v*k; w+=a; k=saturate(v*1.6); a*=.52; p=float3(1.62*p.x+1.18*p.y+3.1,-1.18*p.x+1.62*p.y+1.7,2.01*p.z+5.3); } return t/w; }
  float3 warp(float3 p,float s,float a){ return p+a*(float3(fbm(p*s+11,4,.5),fbm(p*s+37,4,.5),fbm(p*s+71,4,.5))-.5); }
};
FP K; float lon=(UV.x-.5)*6.2831853,lat=(.5-UV.y)*3.14159265; float3 d=float3(-cos(lat)*cos(lon),cos(lat)*sin(lon),sin(lat)); float3 s=d+Seed*float3(.731,1.37,.417);
// land: big plates, broken coasts, mountain chains along a second warped field
float3 w=K.warp(s,1.3,.75); float plates=K.fbm(w*1.55,9,.54); float coast=K.fbm(s*9,6,.55)-.5; float land=plates+coast*.09; float sea=Sea;
float above=saturate((land-sea)/(1-sea)*2.6); float chains=K.ridge(K.warp(s,2.1,.5)*3.1,9); float belt=smoothstep(.42,.66,K.fbm(s*1.9+40,5,.5)); float height=above>0?above*.35+chains*belt*smoothstep(0,.25,above)*.85:0;
float rough=K.fbm(s*42,5,.6)-.5; height+=rough*.07*step(.0001,above);
// clouds: trade-wind bands, swirling storms and fine break-up
float3 c=d; for(int k=0;k<5;k++){ float3 q=normalize(float3(sin(Seed*3.1+k*2.4),cos(Seed*1.7+k*4.1),.55*sin(Seed+k*1.9))); float a=acos(clamp(dot(d,q),-1,1)),r=.20+.13*K.h(q*9+k); float t=3.0*exp(-a*a/(r*r))*(q.z>0?1:-1); c=c*cos(t)+cross(q,c)*sin(t)+q*dot(q,c)*(1-cos(t)); }
c+=Seed*float3(.731,1.37,.417); float3 cw=K.warp(c*float3(1,1,1.7),2.0,.85); float band=.10*cos(lat*6.0)-.08*abs(sin(lat)); float cl=K.fbm(cw*2.4,9,.57)+band+(Clouds-.5)*.55; float cloud=smoothstep(.50,.72,cl); cloud*=.72+.5*K.fbm(s*26,5,.6);
if(Pass>.5){ float city=step(.0001,above)*(1-smoothstep(.10,.5,height))*smoothstep(.56,.70,K.fbm(s*6+90,5,.5))*pow(K.n(s*190),3.)*2.4*(1-smoothstep(.75,.95,abs(d.z)))*City; return float3(saturate(height),saturate(cloud),above>0?saturate(city)*.45+.5:.0); }
float cold=smoothstep(.62,.92,abs(d.z)+height*.35+coast*.25-.12*(1-Ice)*4); float dry=saturate(K.fbm(s*2.7+60,6,.55)*1.9-.55+ .35*(1-abs(abs(d.z)-.38)*3)); float t2=K.fbm(s*17,6,.6);
float shelf=smoothstep(sea-.12,sea,land); float3 ocean=lerp(Deep,Shallow,shelf*shelf*shelf*.9); float3 ground=lerp(Lush,Arid,dry)*(.62+.75*t2); ground=lerp(ground,Rock*(.55+.8*t2),smoothstep(.34,.62,height)); ground=lerp(ground,float3(.86,.89,.92),smoothstep(.62,.80,height+rough*.3)*Ice);
float3 o=above>0?ground:ocean; o=lerp(o,float3(.80,.85,.90)*(.85+.25*t2),cold*Ice); return o;
