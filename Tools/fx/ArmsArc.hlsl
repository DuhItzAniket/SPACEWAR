// Charge crawling over the rails: a broken, branching thread that jumps to a new path many times a
// second. L.y runs along the barrel, L.z away from it; both ends stay on the metal.
struct H
{
    float h(float2 p) { float3 q = frac(float3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
    float v(float2 p) { float i = floor(p.x), f = frac(p.x); return lerp(h(float2(i, p.y)), h(float2(i + 1, p.y)), f) - .5; }
    float path(float y, float s) { return v(float2(y * 3 + 9, s)) * .85 + v(float2(y * 8 + 9, s + 3)) * .42 + v(float2(y * 21 + 9, s + 7)) * .19 + v(float2(y * 52 + 9, s + 9)) * .09; }
};
H K;
float y = L.y * .02, z = L.z * .02;
float beat = Time * 27 + Seed * 5, jump = floor(beat), old = frac(beat);
float s = jump * 1.37 + Seed * 41;
float on = step(K.h(float2(jump, Seed * 9 + 2)), .25 + .70 * Power);
float pin = saturate((1 - abs(y)) * 2.2);
float a = z - K.path(y, s) * pin;
float fork = (K.h(float2(s, 5)) - .5) * 1.2, past = saturate(y - fork);
float b = z - (K.path(y, s) + K.path(y * 1.3, s + 20) * past * 2.2) * pin;
float wire = .00016 / (.00016 + a * a) + step(.001, past) * .5 * .00009 / (.00009 + b * b) * saturate(1 - past * 1.6);
float haze = .010 / (.010 + a * a);
float ends = smoothstep(1, .93, abs(y)) * saturate((1 - abs(z)) * 4);
return (lerp(Tint, float3(1, 1, 1), .7) * wire * 42 + Tint * haze * 1.1) * on * (1 - old * .65) * ends * (.25 + .75 * Power);
