#include "PaintRock.hlsl"
// Paints a world without air: billions of years of impacts, the largest of them flooded by dark lava. Own work.
// Pass 0: colour. Pass 1: height (times 50, as a power of two like the other worlds), fresh bright dust, lava plains.
// Top row of pass 0: lava, other lava, fresh rock, (frost, flood, seed). Shape: basins, young craters with rays, how rough.
if (Pass < .5 && UV.y < 1. / 2048) return UV.x < .25 ? Deep : UV.x < .5 ? Shallow : UV.x < .75 ? Rock : float3(Ice, Sea, Seed);
FRock M; M.D = D; M.S = floor(Seed * 7); float lon = (UV.x - .5) * 6.2831853, lat = (.5 - UV.y) * 3.14159265; float3 n = float3(-cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat)), s = n + Seed * float3(.731, 1.37, .417);
float rough = M.Fbm(s * 3.1, 7), z = rough * .0026 * Shape.z, dust = 0, mare = 0;
// Basins, dug by the largest rocks of all: wide, ringed by mountains, with a floor lava could fill later.
float3 bent = n + .10 * float3(M.Fbm(s * 2.3, 4), M.Fbm(s * 2.3 + 9, 4), M.Fbm(s * 2.3 + 17, 4)) + .03 * float3(M.Fbm(s * 9, 4), M.Fbm(s * 9 + 9, 4), M.Fbm(s * 9 + 17, 4)); float hollow = 0;
[loop] for (int i = 0; i < int(Shape.x); i++)
{
    float3 r = M.Rand(float3(i, 5, M.S)), c; c.z = (r.x * 2 - 1) * .85; float side = i == 0 ? .9 * r.y : 6.28 * r.y; c.xy = sqrt(1 - c.z * c.z) * float2(cos(side * 1.0 + M.S), sin(side + M.S)); // some together, some alone
    float a = .16 + .34 * r.z * r.z, d = length(bent - c) / a; if (d > 2) continue; float rim = exp(-pow((d - 1) / .11, 2)) + .45 * exp(-pow((d - 1.45) / .13, 2));
    hollow = max(hollow, 1 - smoothstep(.55, 1.08, d)); z += .0022 * rim * (.5 + .9 * abs(rough) * 2) - .0042 * (1 - smoothstep(.5, 1.05, d));
}
M.Craters(n, 2.6, .5, .8, z, dust); M.Craters(n, 5.3, .7, .9, z, dust); M.Craters(n, 11, .7, 1, z, dust);
float region = M.Fbm(s * 1.1 + 80, 4) * 1.5, level = lerp(-.0026, -.0006, Sea) + .0016 * region, pool = level - z + .0009 * M.Fbm(s * 5 + 40, 5); mare = smoothstep(0, .0003, pool) * smoothstep(.02, .35, hollow + smoothstep(.28, .55, region + .22 * Sea));
float before = dust; z = lerp(z, level + .00012 * M.Fbm(s * 14, 5) + .00010 * pow(1 - abs(D.Noise(s * 9).x), 8), mare); dust *= 1 - mare;
float few = 1 - .72 * mare; M.Craters(n + 3e-4, 23, .62 * few, 1, z, dust); M.Craters(n, 47, .62 * few, 1, z, dust); M.Craters(n, 97, .6 * few, 1, z, dust);
// A few young ones threw bright dust across half the world.
float ray = 0;
[loop] for (int i = 0; i < int(Shape.y); i++)
{
    float3 r = M.Rand(float3(i, 9, M.S + 3)), c; c.z = (r.x * 2 - 1) * .9; c.xy = sqrt(1 - c.z * c.z) * float2(cos(r.y * 6.2831), sin(r.y * 6.2831)); float a = .011 + .026 * r.z * r.z, d = length(n - c) / a; if (d > 42) continue;
    float3 u = normalize(cross(c, float3(.3, .5, .8))), v = cross(c, u); float2 o = float2(dot(n - c, u), dot(n - c, v)); float2 way = o / max(length(o), 1e-6);
    float streak = pow(saturate(.5 + .62 * D.Noise(float3(way * 2.6, i * 3 + .004 * d)).x), 3) + .8 * pow(saturate(.45 + .6 * D.Noise(float3(way * 7, i * 5 + .01 * d)).x), 4); streak *= .65 + .6 * D.Noise(float3(way * 22, d * .16)).x + .25 * D.Noise(n * 90).x;
    ray = max(ray, max(streak, 0) * pow(saturate(1 - d / (22 + 20 * r.x)), 1.6) * 1.5 * smoothstep(1, 2, d) + 1.1 * exp(-max(d - 1, 0) * .55) * smoothstep(.1, 1, d));
    if (d < 1) { float e = max(d - .5, 0) * 2; z = -a * .13 + a * .17 * e * e * (1.25 - .25 * e * e) + a * .05 * exp(-d * d * 70); mare *= smoothstep(.9, 1.1, d); } else if (d < 3) z += a * .035 * saturate((1 / (d * d * d) - .037) / .963);
}
if (Pass > .5) return float3(exp2(clamp(z * 50, -.6, .6) * 20), saturate(ray * .8 + dust), mare);
float tint = .5 + .5 * clamp(M.Fbm(s * 4 + 60, 6) * 1.6, -1, 1), kind = smoothstep(-.12, .12, D.Noise(s * 2.2 + 20).x + .2 * tint);
float3 col = lerp(lerp(Lush, Arid, tint * .8 + 40 * max(z, 0)), lerp(Deep, Shallow, kind) * (.86 + .28 * tint), mare); col = lerp(col, Rock, saturate(ray * .85 + dust * .35));
col = lerp(col, float3(.62, .65, .68), Ice * smoothstep(.86, .97, abs(n.z) + .10 * M.Fbm(s * 8, 5) - 12 * max(z, 0))); return max(col, .01);
