// Paints one world onto a longitude/latitude map. Own work. Planet.hlsl adds everything finer than about 25 km itself.
// Pass 0: colour of the land, sea or not. Pass 1: height above the sea, cloud field, mountains (above a half) or cities (below).
// A render target keeps no negative numbers, and the height needs its precision at the shore: it is stored as a power of two.
// The top row of pass 0 is at the pole and carries the world's own numbers: deep sea, shallow sea, rock, (ice, sea level, seed).
// WORLD: the kind of world, as in Planet.hlsl. Giants, moons, rust and ice are painted by their own files.
#ifndef WORLD
#define WORLD 0
#endif
#if WORLD == 2
#include "PaintRust.hlsl"
#elif WORLD == 3
#include "PaintIce.hlsl"
#elif WORLD == 4
#include "PaintGas.hlsl"
#elif WORLD == 5
#include "PaintMoon.hlsl"
#else
struct FP {
  // precise: neighbouring cells must come to the very same number at their shared corner. Left free, the compiler sorts the sums
  // differently for each of them, and now and then a cloud or a coast is cut off along a straight line.
  float h(float3 c){ precise float3 p=c; p=frac(p*.1031); precise float s=dot(p,p.zyx+31.32); p+=s; precise float v=(p.x+p.y)*p.z; return frac(v); }
  float n(float3 p){ float3 i=floor(p),f=p-i; f=f*f*f*(f*(f*6-15)+10); return lerp(lerp(lerp(h(i),h(i+float3(1,0,0)),f.x),lerp(h(i+float3(0,1,0)),h(i+float3(1,1,0)),f.x),f.y),lerp(lerp(h(i+float3(0,0,1)),h(i+float3(1,0,1)),f.x),lerp(h(i+float3(0,1,1)),h(i+float3(1,1,1)),f.x),f.y),f.z); }
  float fbm(float3 p,int o,float g){ float a=.5,t=0,w=0; for(int i=0;i<o;i++){ t+=a*n(p); w+=a; a*=g; p=float3(1.62*p.x+1.18*p.y+3.1,-1.18*p.x+1.62*p.y+1.7,2.01*p.z+5.3); } return t/w; }
  float ridge(float3 p,int o){ float a=.5,t=0,w=0,k=1; for(int i=0;i<o;i++){ float v=1-abs(2*n(p)-1); v*=v; t+=a*v*k; w+=a; k=saturate(v*1.6); a*=.52; p=float3(1.62*p.x+1.18*p.y+3.1,-1.18*p.x+1.62*p.y+1.7,2.01*p.z+5.3); } return t/w; }
  float3 warp(float3 p,float s,float a){ return p+a*(float3(fbm(p*s+11,4,.5),fbm(p*s+37,4,.5),fbm(p*s+71,4,.5))-.5); }
};
if(Pass<.5&&UV.y<1./2048){ return UV.x<.25?Deep:UV.x<.5?Shallow:UV.x<.75?Rock:float3(Ice,Sea,Seed); }
FP K; float lon=(UV.x-.5)*6.2831853,lat=(.5-UV.y)*3.14159265; float3 d=float3(-cos(lat)*cos(lon),cos(lat)*sin(lon),sin(lat)); float3 s=d+Seed*float3(.731,1.37,.417);
// land: big plates, broken coasts, mountain chains along a second warped field
float3 w=K.warp(s,1.3,.75); float plates=K.fbm(w*1.55,8,.54); float coast=K.fbm(s*9,5,.55)-.5; float land=plates+coast*.09; float sea=Sea;
float above=saturate((land-sea)/(1-sea)*2.6); float chains=K.ridge(K.warp(s,2.1,.5)*3.1,7); float belt=smoothstep(.42,.66,K.fbm(s*1.9+40,5,.5)); float peaks=chains*belt*smoothstep(0,.25,above); float height=above*.35+peaks*.85;
if(Pass>.5){
  // clouds: trade-wind bands, swirling storms and fine break-up
  float3 c=d; for(int k=0;k<5;k++){ float3 q=normalize(float3(sin(Seed*3.1+k*2.4),cos(Seed*1.7+k*4.1),.55*sin(Seed+k*1.9))); float a=acos(clamp(dot(d,q),-1,1)),r=.20+.13*K.h(q*9+k); float t=3.0*exp(-a*a/(r*r))*(q.z>0?1:-1); c=c*cos(t)+cross(q,c)*sin(t)+q*dot(q,c)*(1-cos(t)); }
  c+=Seed*float3(.731,1.37,.417); float3 cw=K.warp(c*float3(1,1,1.7),2.0,.85); float band=.10*cos(lat*6.0)-.08*abs(sin(lat)); float cl=(K.fbm(cw*2.4,7,.70)-.5)*1.55+.5+band+(Clouds-.5)*.55; cl+=.09*(K.fbm(c*float3(1,1,1.5)*110,3,.6)-.5);
  float city=step(0,land-sea)*(1-smoothstep(.10,.5,height))*smoothstep(.54,.70,K.fbm(s*6+90,5,.5))*smoothstep(.30,.85,K.fbm(s*60,3,.5))*(1-smoothstep(.75,.95,abs(d.z)))*City*(1-smoothstep(.02,.10,peaks));
  return float3(exp2((land-sea)*20),max(cl,0),.5+.5*(peaks>.02?peaks:-city)); }
float cold=smoothstep(.62,.92,abs(d.z)+height*.35+coast*.25-.12*(1-Ice)*4); float dry=saturate(K.fbm(s*2.7+60,6,.55)*1.9-.55+ .35*(1-abs(abs(d.z)-.38)*3)); float t2=K.fbm(s*17,5,.6);
#if WORLD == 1
dry=saturate(dry*1.15-.34); // plants cover nearly all of a garden world
#endif

float3 ground=lerp(Lush,Arid,dry)*(.62+.75*t2); return lerp(ground,float3(.80,.85,.90)*(.85+.25*t2),cold*Ice);
#endif
