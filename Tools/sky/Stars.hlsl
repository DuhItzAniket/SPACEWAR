// Sharp procedural stars on a cube grid: same seed, same stars, at any resolution.
struct FS { float3 h(float3 p){ p=frac(p*float3(.1031,.1030,.0973)); p+=dot(p,p.yxz+33.33); return frac((p.xxy+p.yxx)*p.zyx); } };
FS K; float3 d=-normalize(V),a=abs(d); float2 uv; float f; if(a.x>=a.y&&a.x>=a.z){uv=d.yz/a.x;f=d.x>0?0:1;}else if(a.y>=a.z){uv=d.xz/a.y;f=d.y>0?2:3;}else{uv=d.xy/a.z;f=d.z>0?4:5;}
float pix=max(length(fwidth(d)),1e-5); float3 C=0; static const float N[5]={14,38,95,210,420}; static const float B[5]={55,11,2.4,.62,.17}; static const float P[5]={.08,.15,.24,.28,.30};
for(int i=0;i<5;i++){ float2 g=(uv*.5+.5)*N[i]; float2 c=floor(g); float3 r=K.h(float3(c+f*977+i*131,Seed*.37+i*17.3)); float3 q=K.h(float3(c.yx+f*311+i*71,Seed*.91+5.1));
  float keep=P[i]*(.35+1.15*exp(-abs(d.z)*3.2)); if(r.z>keep) continue; float2 s=(c+.22+.56*r.xy)/N[i]*2-1; float3 sd; if(f<2)sd=float3(f==0?1:-1,s);else if(f<4)sd=float3(s.x,f==2?1:-1,s.y);else sd=float3(s,f==4?1:-1); sd=normalize(sd);
  float e=length(d-sd),m=B[i]*pow(max(q.x,.04),-.75)*.35,w=pix*(.62+.10*log2(1+m)); float t=lerp(.42,1.35,q.y*q.y*.55+q.y*.45); float3 col=lerp(float3(1,.62,.34),lerp(float3(1,.95,.88),float3(.62,.77,1),saturate((t-.85)*2)),saturate((t-.42)*2.4));
  C+=col*m*(exp(-e*e/(w*w))+.012*exp(-e/(w*5))); }
return C*StarGain;
