#include "PlanetDetail.hlsl"
// Shared by the painters of dry, frozen and airless worlds: soft noise and craters. Own work.
struct FRock
{
    FDetail D; float S;
    float3 Rand(float3 i) { int3 q = int3(i); uint h = asuint(q.x) * 0x8DA6B343u ^ asuint(q.y) * 0xD8163841u ^ asuint(q.z) * 0xCB1AB31Fu; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 13; h *= 0x297A2D39u; h ^= h >> 16; return float3(h & 1023u, (h >> 10) & 1023u, (h >> 20) & 1023u) / 1023; }
    float Fbm(float3 p, int o) { float a = .5, t = 0; for (int i = 0; i < o; i++) { t += a * D.Noise(p).x; a *= .5; p = p * 2.07 + 5.3; } return t; }
    // Every crater of about one size: height (in radii) added to z, old ones soft. some: how many of the cells have one.
    void Craters(float3 n, float f, float some, float depth, inout float z, inout float dust)
    {
        float3 p = n * f, ip = floor(p);
        [loop] for (int k = 0; k < 27; k++)
        {
            float3 q = ip + float3(k % 3, (k / 3) % 3, k / 9) - 1, r = Rand(q + S * 31), s = Rand(q * 3 + 71 + S * 17); if (s.x > some) continue;
            float3 c = q + .5 + (r - .5) * .8; float high = abs(length(c) - f); if (high > .5) continue;
            c = normalize(c); float a = (.10 + .36 * s.y * s.y * s.y) / f, d = length(n - c) / a; if (d > 3) continue;
            d *= 1 + .07 * D.Noise(n * f * 3 + r * 9).x; float fresh = s.z * s.z, large = smoothstep(.02, .06, a), flat1 = .6 * large, e = max(d - flat1, 0) / (1 - flat1);
            float deep = a * lerp(.26, .09, large) * (.25 + .75 * fresh) * depth, rim = deep * .30, bowl = e * e * (1.25 - .25 * e * e), h;
            if (d < 1) { h = -deep + (deep + rim) * bowl + large * deep * .5 * exp(-d * d * 60) * fresh; z = lerp(z, z * .35, large * fresh * (1 - bowl)); }
            else h = rim * saturate((1 / (d * d * d) - .037) / .963) * (1 + .5 * fresh * D.Noise(n / a * 2.4).x);
            z += h; dust += fresh * fresh * .35 * exp(-max(d - .8, 0) * 1.8) * step(.35, fresh);
        }
    }
};
