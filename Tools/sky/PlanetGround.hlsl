// Dry, frozen and airless worlds: the ground has real heights, followed along the line of sight and toward the sun, so
// canyon walls, crater rims and ridges hide what lies behind them and throw hard shadows. Craters, valleys and cracks come
// from repeating pictures laid over the painted map in turned patches, at ever finer scales.
struct FGround
{
    FPlanet K; Texture2D Land, Crater, Frost; float4 Shape; float Top, Low, Shift; // highest and lowest ground, in radii above the sphere
    // A picture laid over the ground with f pictures to one radius: its slopes, height and fourth layer.
    float4 Laid(Texture2D Map, float3 p, float f, float wide, out float3 G)
    {
        float4 w, sum = 0; float3 q[4], o[4]; float lod = log2(max(wide * f * 2048, 1)); G = 0; p *= f; K.D.Patches(p, w, q, o);
        [loop] for (int k = 0; k < 4; k++) [branch] if (w[k] > 0)
        {
            float3 a, b; float2 uv; K.D.Side(q[k], p - o[k], a, b, uv); float4 v = Map.SampleLevel(K.Tri, uv + float2(dot(o[k], a), dot(o[k], b)), lod); v.xy = (v.xy - .502) * 2.5;
            sum += v * w[k]; G += (a * v.x + b * v.y) * w[k];
        }
        return sum;
    }
    float Raise(float stored) { return log2(max(stored, 1e-5)) / 1000; }
    // How deep the canyon is here: its walls are cut where the eroded picture lets them, in two great steps.
    float Cut(float rift, float e, out float wall)
    {
        float c = rift + (e - .22) * -.9 * smoothstep(0, .25, rift) * (1 - .6 * rift), a = smoothstep(.20, .36, c), b = smoothstep(.50, .66, c); wall = 4 * (a * (1 - a) + b * (1 - b)); return a * .62 + b * .38;
    }
    // Height of the ground at n. z: where the ray is. If that is well clear of everything the pictures could add to the painted map,
    // the highest it could be is answer enough, and most looks along a ray are such.
#if WORLD == 2
    float Height(float3 n, float wide, bool fine, float z)
    {
        float3 v = fine ? K.Soft(K.Aux, n) : K.Aux.SampleLevel(K.Smp, K.UV(n), 0).rgb, G; float h = Raise(v.x), rough = v.z * 2 - 1, rift = saturate(-rough), wall;
        float most = .00047 * 1.9 * max(rough, .35) + (fine ? .0001 : 0); if (z > h + most * 1.5) return h + most;
        float e = Laid(Land, n, 30, wide, G).z; h += (e - .1) * .015 / 30 * 1.9 * max(rough, .35) * (1 - rift);
        [branch] if (rift > .02) h -= .0017 * Cut(rift, e, wall);
        [branch] if (fine) h += (Laid(Crater, n, 52, wide, G).z - .7) * .0194 / 52 * .85 * Shape.z;
        return clamp(h, Low, Top);
    }
#elif WORLD == 3
    float Height(float3 n, float wide, bool fine, float z)
    {
        float3 v = fine ? K.Soft(K.Aux, n) : K.Aux.SampleLevel(K.Smp, K.UV(n), 0).rgb, G; float h = Raise(v.x), rough = v.z * 2 - 1;
        float most = .00047 * 2.4 * max(rough, 0) + .00036 + (fine ? .00003 : 0); if (z > h + most * 1.5) return h + most;
        [branch] if (rough > .02) h += (Laid(Land, n, 30, wide, G).z - .06) * .015 / 30 * 2.4 * rough;
        h += (Laid(Frost, n, 15, wide, G).z - .5) * .0102 / 15 * lerp(.55, 1, Shape.x) * (1 - .8 * saturate(rough));
        [branch] if (fine) h += (Laid(Frost, n.yzx, 170, wide, G).z - .5) * .0102 / 170;
        return clamp(h, Low, Top);
    }
#else
    float Height(float3 n, float wide, bool fine, float z)
    {
        float3 G; float h = Raise(fine ? K.Soft(K.Aux, n).x : K.Aux.SampleLevel(K.Smp, K.UV(n), 0).x) - Shift, most = fine ? .00045 : .00041; if (z > h + most * 1.5) return min(h + most, Top);
        h += (Laid(Crater, n, 9, wide, G).z - .7) * .0194 / 9 * .62; [branch] if (fine) h += (Laid(Crater, n, 131, wide, G).z - .7) * .0194 / 131 * .8;
        return clamp(h, Low, Top);
    }
#endif
};
FGround Q; Q.K = K; Q.Land = Land; Q.Crater = Crater; Q.Frost = Frost; Q.Shape = Shape;
#if WORLD == 5
Q.Top = -1e-5; Q.Low = -.0118; Q.Shift = .0052; // the ship may come within a few hundred metres, so nothing stands higher than the sphere
#else
Q.Top = .0026; Q.Low = -.0035; Q.Shift = 0;
#endif
float lift = 1 - smoothstep(.10, .22, Alt), high = Q.Top * lift; float2 h = lift > 0 ? K.Hit(b, Alt, high) : g; bool seen = h.y > 0 && h.x < 1e8; float t = max(h.x, 0);
[branch] if (lift > 0 && seen)
{
    // Down from the highest ground, each time as far as no slope could have risen to meet the ray, or out again on the far side.
    float gap = 1, drop = 0, past = 1, was = 0, hop = 1; const int N = WORLD == 5 ? 20 : WORLD == 2 ? 10 : 8;
    [loop] for (int i = 0; i < N + (WORLD == 3 ? 1 : 2); i++)
    {
        float z = K.Rise(b, Alt, t); gap = z - lift * Q.Height(normalize(o + rd * t), max(t * pix, i < N ? abs(gap) * .15 : 0), i >= N, z / lift); drop = -(b + t); past = max(drop, 0) + .34 * sqrt(saturate(1 - drop * drop)) + .01;
        if (i > 0 && gap < .0015 && i < N) past = clamp((was - gap) / hop, past * .36, past); // near the ground: as fast as the last step came closer
        if (i < N - 1 && abs(gap) < t * pix * 1.6 + 3e-7) i = N - 1; was = gap; hop = gap / past; t += hop; if (abs(hop) < 1e-9) hop = 1e-9; if (t > h.y) break; // close enough: the last looks are at the fine heights
    }
    if (t > h.y || (drop < 0 && gap > t * pix * 4)) seen = false; // between two peaks on the horizon, and out into space
}
float3 n = normalize(o + rd * t); float facing = saturate(-dot(n, rd)), fw = t * pix / pow(max(facing, .04), .6), m = dot(n, S); float3 flat = S - n * m; float fl = length(flat); flat /= max(fl, 1e-4); float mu = dot(rd, S);
#if WORLD == 5
if (!seen) { Alpha = 0; return 0; }
#else
// One thin sheet of dust or ice crystals high above the ground. What it hides and what it shades is read from the painted map.
const float Sheet = WORLD == 2 ? .0032 : .0026; float2 k = K.Hit(b, Alt, Sheet); float cover = 0; float3 nc = n, veil = 0; float t1 = seen ? t : a.y;
float3 T, I; K.Through(o, rd, S, b, Alt, max(a.x, 0), t1, T, I);
[branch] if (Alt > Sheet && k.y > 0 && k.x < 1e8 && k.x < t1 + .02)
{
    nc = normalize(o + rd * k.x); float face = saturate(-dot(nc, rd)), fc = k.x * pix / pow(max(face, .1), .5), cl = Aux.SampleLevel(K.Smp, K.UV(nc), 0).g; [branch] if (cl > .3)
    {
        float4 q = D.Tile(Puff, K.Tri, nc, 9, fc), r = D.Tile(Puff, K.Tri, nc.yzx + (q.rgb - .5) * .004, 47, fc), p = D.Tile(Puff, K.Tri, nc.zxy, 260, fc); float body = (q.b - .5) * .16 + (q.r - .5) * .10 + (r.g - .5) * .09 + (r.b - .5) * .07 + (p.r - .5) * .05, distant = smoothstep(.00008, .0004, fc); body = lerp(body, .07 * D.Noise(nc * float3(38, 38, 70)).x, distant); // from far off the pictures would show their repeats
        cover = smoothstep(.40, .78, cl + body) * (1 - exp(-2.2 / max(face, .12) * .5)) * smoothstep(0, .05, face) * (WORLD == 2 ? .95 : .8); float ms = dot(nc, S); float3 sunC = K.Sunlight(Sheet, ms);
        veil = (sunC * (saturate(ms) * (.72 + body * 2.4) + .10 * saturate(ms * 4) + .5 * pow(saturate(mu), 6) * saturate(ms * 4)) + K.Bounced * .05 * smoothstep(-.14, .4, ms)) / 3.14159;
        veil *= WORLD == 2 ? lerp(Surf.Load(int3(1500, 0, 0)).rgb * float3(1.35, 1.38, 1.45), .78, smoothstep(.72, .9, abs(nc.z))) : float3(.86, .90, .95);
    }
}
if (!seen) { float all = dot(T, .3333) * (1 - cover); Alpha = saturate(1 - all); return (veil * cover * T + I) * SunPower * SunTint; }
#endif
float3 v, gf, gc, gz; K.Shapes(n, v, gf, gc, gz); float3 rock = Surf.Load(int3(2500, 0, 0)).rgb, col = K.Soft(Surf, n), G = gf / 50, sun = K.Sunlight(0, m), sky = 0, lights = 0; float shine = 0, through = 1;
#if WORLD != 5
// Shade from the sheet above, which lies to the sunny side of what it shades.
{ float3 up2 = n + flat * min(Sheet * fl / max(m, .06), .05); through = 1 - .75 * smoothstep(.40, .78, Aux.SampleLevel(K.Smp, K.UV(up2), 0).g + (D.Tile(Puff, K.Tri, up2, 9, fw).b - .5) * .16 * (1 - smoothstep(.00008, .0004, fw))); }
#endif
#if WORLD == 2
#include "GroundRust.hlsl"
#elif WORLD == 3
#include "GroundIce.hlsl"
#else
#include "GroundMoon.hlsl"
#endif
// Shadows: along the ground toward the sun, in growing steps. The sun is a disc, so they blur with distance, but only just.
float mu0 = saturate(dot(nb, S)) * smoothstep(-.006, .006 + .02 * (AirDensity > 0), m), sunny = 1; [branch] if (mu0 > 0 && m < .78)
{
    float climb = m / max(fl, .05), z0 = K.Rise(b, Alt, t) / max(lift, .01), h0 = max(Q.Height(n, fw, WORLD == 5, lift > 0 ? z0 : -1), lift > 0 ? z0 : -1), reach = clamp((Q.Top - Q.Low) * .55 / max(climb, .02), .0005, .2); const int N = WORLD == 5 ? 8 : WORLD == 2 ? 5 : 4;
    [loop] for (int i = 0; i < N; i++)
    {
        float s = (i + .7) / N, d = reach * s * s * s + fw; float3 p = normalize(n + flat * d); float ray = h0 + d * climb - d * d * .5, over = Q.Height(p, max(fw, d * .06), d < (WORLD == 5 ? .002 : .0003), ray + 2e-6) - ray; // the ground falls away with the curve of the world
        sunny = min(sunny, 1 - saturate(over / (d * .010 + 4e-6 + fw * .3) + .3));
    }
}
if (RingOn > .5) sun *= K.RingShade(n, S, RingSeed);
#if WORLD == 5
// Dust lit by the sun does not darken toward the edge, and shines back the way the light came.
float mu1 = max(dot(nb, -rd), .03), light = mu0 * 1.35 / (mu0 + mu1 + .02) * lerp(1, mu0, .25) * (.80 + .5 * pow(saturate(-mu), 6)) * sunny;
Alpha = 1; return col / 3.14159 * (sun * light * SunTint + .0009) * SunPower;
#else
float3 C = (col * (sun * mu0 * sunny * through + sky) + sun * shine * sunny * through) / 3.14159 + lights; C = lerp(C, veil, cover);
Alpha = 1; return (C * T + I) * SunPower * SunTint;
#endif
