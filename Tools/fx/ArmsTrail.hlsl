// Rocket exhaust in vacuum: it leaves as hot gas and fine dust, spreads at once and thins away.
// Nothing holds it together, so it never billows; only sunlight on the dust keeps it visible.
// L.y runs from the older end (A0) to the younger end (A1), ages in seconds. Alpha is how much it hides.
struct H
{
    float h(float2 p) { float3 q = frac(float3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
    float n(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + 1), f.x), f.y); }
};
H K;
Alpha = 0;
float u = saturate(L.y * .01 + .5);
float a = max(lerp(A0, A1, u), 0), s = lerp(S0, S1, u);
float z = L.z * .02 / max(lerp(W0, W1, u), .001);
if (abs(z) >= 1 || a >= 2.5) return float3(0, 0, 0);

float column = pow(1 - z * z, 1.6);                                  // a tube of gas seen from the side
float strand = K.n(float2(s * .035, z * 3.2)) * .6 + K.n(float2(s * .11 + 7, z * 6.5)) * .4;
float torn = lerp(1, smoothstep(.22, .74, strand) * 1.35, saturate(a * 1.6));
float thin = .30 / (.30 + 1.9 * a) * exp(-a * .55) * smoothstep(2.5, 1.3, a);
float dens = column * torn * thin * Fade;

float lit = .62 + .38 * z * Side;                                    // brighter toward the sun
float3 dust = float3(.90, .94, 1) * lit * dens * 2.6;
float3 glow = Heat * column * exp(-a * 26) * 7 * Fade;
Alpha = saturate(dens * .42);
return dust + glow;
