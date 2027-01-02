// A small rocket motor in vacuum: a blinding throat, then gas that flares wide because nothing
// pushes back, and is gone a few metres later. L.y runs from the nozzle (-50) downstream (+50).
struct H { float h(float p) { p = frac(p * .1031); p *= p + 33.33; p *= p + p; return frac(p); } };
H K;
float t = saturate(L.y * .01 + .5), x = abs(L.z) * .02;
float f0 = K.h(floor(Time * 90) + Seed * 17), f1 = K.h(floor(Time * 90) + 1 + Seed * 17);
float flick = .82 + .30 * lerp(f0, f1, frac(Time * 90));
float3 tint = float3(R, G, B);
float bell = .07 + .80 * pow(t, .62);
float soft = pow(saturate(1 - x / bell), 1.6) * pow(1 - t, 2.6) * (.07 / (.07 + t));
float neck = .060 + .05 * t;
float core = exp(-x * x / (neck * neck)) * pow(1 - t, 5);
return (tint * soft * 12 + lerp(tint, float3(1, 1, 1), .7) * core * 60) * flick * Power * smoothstep(0, .015, t);
