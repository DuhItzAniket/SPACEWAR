// Planetary ring: fine bands, lit by the sun, shadowed by the planet and hidden where it passes behind.
struct FR { float h(float p){ return frac(sin(p*127.1)*43758.5453); } float n(float p){ float i=floor(p),f=frac(p); f=f*f*(3-2*f); return lerp(h(i),h(i+1),f); } };
FR K; float3 p=L/100.; float r=length(p.xy); float3 rd=normalize(p-Eye),S=normalize(SunDir); float b=dot(Eye,rd),q=b*b-dot(Eye,Eye)+1; if(q>0&&-b-sqrt(q)>0&&-b-sqrt(q)<length(p-Eye)){ Alpha=0; return 0; }
float u=(r-1.38)/(2.35-1.38); float f=.5*K.n(r*22+Seed)+.3*K.n(r*71+Seed)+.2*K.n(r*240+Seed); float gap=smoothstep(.02,.035,abs(u-.62))*smoothstep(.006,.012,abs(u-.86)); float dens=saturate(f*1.5-.18)*smoothstep(0,.05,u)*smoothstep(1,.95,u)*gap;
float along=dot(p,S); float off=length(p-S*along); float shade=along<0?smoothstep(.985,1.015,off):1; float fw=pow(saturate(dot(rd,S)),6); float lit=abs(S.z)*.75+.22+fw*1.2; Alpha=dens*.92; return Tint*(.55+.7*f)*lit*shade*SunPower/3.14159*Alpha;
