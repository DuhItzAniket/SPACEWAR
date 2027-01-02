#include "PaintRock.hlsl"
// Paints a dry world of iron dust: old cratered highlands, smooth plains, shield volcanoes, a canyon system as long as a
// continent, polar ice, and dust storms. Own work.
// Pass 0: colour. Pass 1: height (times 50, as a power of two), dust in the air, and above a half worn ground, below a half canyon.
// Top row of pass 0: dark sand, bright dust, rock, (ice, plains, seed). Shape: canyons, volcanoes, craters, storms.
if (Pass < .5 && UV.y < 1. / 2048) return UV.x < .25 ? Deep : UV.x < .5 ? Arid : UV.x < .75 ? Rock : float3(Ice, Sea, Seed);
FRock M; M.D = D; M.S = floor(Seed * 7); float lon = (UV.x - .5) * 6.2831853, lat = (.5 - UV.y) * 3.14159265; float3 n = float3(-cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat)), s = n + Seed * float3(.731, 1.37, .417);
float3 bent = float3(M.Fbm(s * 1.7, 5), M.Fbm(s * 1.7 + 9, 5), M.Fbm(s * 1.7 + 17, 5));
float plates = M.Fbm(s * .9 + bent * .35, 7), old = smoothstep(-.12, .12, plates * 1.3 - (Sea - .435) * 4), fine = M.Fbm(s * 6 + bent, 7), worn = old * .55 + .25 * smoothstep(.05, .5, abs(fine));
float z = lerp(-.0008, .0003, old) + .00045 * fine * (.35 + old), dust = 0; float few = lerp(.10, 1, old) * Shape.z;
M.Craters(n, 5.3, .35 * few, .55, z, dust); M.Craters(n, 11, .45 * few, .6, z, dust); M.Craters(n + 3e-4, 23, .5 * few, .65, z, dust); M.Craters(n, 47, .5 * few, .7, z, dust); M.Craters(n, 97, .45 * few, .7, z, dust);
// The great canyon: one long rift with side branches, and smaller ones that end in nothing. Only its middle line is painted, its walls come later.
float rift = 0; float3 away = normalize(bent + n * .001);
[loop] for (int i = 0; i < 1 + int(Shape.x * 3); i++)
{
    float3 r = M.Rand(float3(i, 21, M.S)), q; q.z = .75 + .22 * r.x; q.xy = sqrt(1 - q.z * q.z) * float2(cos(r.y * 6.2831), sin(r.y * 6.2831)); if (i > 0) q = normalize(q.yzx + .4 * r);
    float3 from = normalize(cross(q, float3(r.z - .5, .3, r.x - .5))); float3 p = n + bent * .10 + .022 * float3(M.Fbm(s * 13, 5), M.Fbm(s * 13 + 5, 5), M.Fbm(s * 13 + 11, 5)); p = normalize(p); float along = atan2(dot(p, cross(q, from)), dot(p, from)), off = abs(dot(p, q));
    float half1 = (i == 0 ? .55 + .35 * Shape.x : .15 + .25 * r.z), ends = smoothstep(half1, half1 * .55, abs(along)); float width = (i == 0 ? .030 : .014) * ends * (.55 + .9 * saturate(.5 + M.Fbm(float3(along * 5, i * 7, Seed), 4)));
    float twin = abs(off - width * 2.1 * (.6 + .5 * sin(along * 9 + Seed))); float side = pow(1 - abs(D.Noise(s * 24 + bent * 4).x), 6) * smoothstep(width * 5, width * 1.5, off) * .8;
    rift = max(rift, saturate(1.15 - min(off, twin * 1.3) / max(width, 1e-4)) * ends); rift = max(rift, side * ends * step(.002, width));
}
// Shield volcanoes: gentle, huge, with a sunken crater on top and a cliff at their foot. They stand in groups.
float lava = 0, tops = 0; float3 group = normalize(M.Rand(float3(3, 33, M.S)) * 2 - 1); group = normalize(group * float3(1, 1, .5));
[loop] for (int i = 0; i < int(Shape.y); i++)
{
    float3 r = M.Rand(float3(i, 41, M.S)), c = normalize(group + (r - .5) * (i < 4 ? 1.0 : 3.0)); float a = .035 + .065 * r.z * r.z + (i == 0 ? .02 : 0), d = length(n - c) / a; d *= 1 + .16 * M.Fbm(n * 9 + i, 5); if (d > 1.6) continue;
    float cone = saturate(1 - d), up = (pow(cone, .8) * .024 + .006 * smoothstep(1, .93, d)) * a; float pit = .085 + .05 * r.x, hole = smoothstep(pit * 1.15, pit * .9, length(n - c - (r - .5) * a * .03) / a) + .5 * smoothstep(pit * .7, pit * .6, length(n - c - (r.zxy - .5) * a * .16) / a);
    float over = smoothstep(1.05, .85, d); z = lerp(z, max(z * .2, -.0003), over) + up * (1 + .05 * M.Fbm(float3(atan2(dot(n, cross(c, group.yzx)), dot(n, group.yzx)) * 6, d * 2, i), 4)) - hole * a * .0045; lava = max(lava, over); tops = max(tops, cone * over); worn = lerp(worn, .05, over * .9); rift *= 1 - over;
}
// Poles: layered ice cut by spiral valleys.
float polar = abs(n.z) + .035 * M.Fbm(s * 7, 6), turn = atan2(n.y, n.x), cap = smoothstep(.980 - .035 * Ice, .986 - .035 * Ice, polar) * smoothstep(.1, .3, Ice), frost = smoothstep(.90 - .09 * Ice, .985, polar + .03 * fine - z * 8) * .75 * smoothstep(0, .5, Ice);
float groove = pow(.5 + .5 * sin(turn * 3 + sqrt(saturate(1 - n.z * n.z)) * 130 + 9 * M.Fbm(s * 5, 6)), 9) * smoothstep(-.25, .15, M.Fbm(s * 11 + 3, 5)) * smoothstep(.02, .08, length(n.xy)); z += cap * (.0006 - .0005 * groove);
// Dust in the air: whole regions under a storm, and streaks.
if (Pass > .5)
{
    float3 c = n; [loop] for (int k = 0; k < 4; k++) { float3 q = normalize(M.Rand(float3(k, 55, M.S)) * 2 - 1); float a = acos(clamp(dot(n, q), -1, 1)), t = 2.2 * exp(-a * a / .07) * (q.z > 0 ? 1 : -1); c = c * cos(t) + cross(q, c) * sin(t) + q * dot(q, c) * (1 - cos(t)); }
    c = c * float3(1, 1, 1.8) + Seed; float3 w = float3(M.Fbm(c * 1.5, 5), M.Fbm(c * 1.5 + 9, 5), M.Fbm(c * 1.5 + 17, 5)); float storm = .5 + .62 * M.Fbm(c * 1.6 + w * .9, 8) + (Clouds - .5) * .55 + .05 * Shape.w - .30 * tops;
    return float3(exp2(clamp(z * 50, -.6, .6) * 20), saturate(storm), rift > .02 ? .5 - .5 * saturate(rift) : .5 + .5 * saturate(worn));
}
float3 wind = float3(1, 1, 2.6), blown = float3(M.Fbm(s * 1.25 * float3(1, 1, 1.5) + bent * .9 + 50, 9), M.Fbm(s * 6 * float3(1, 1, 1.8) + bent * 2 + 20, 7), M.Fbm(s * 24 * wind + 20, 5)); float sand = smoothstep(-.20, .20, blown.x * 1.15 + blown.y * .28 + blown.z * .10 + .12 * (1 - old) + .02);
float3 col = lerp(Lush, Arid, sand); col = lerp(col, Deep, smoothstep(.10, .34, -blown.x - .25 * blown.y) * .8); col *= .86 + .30 * (.5 + blown.y); col = lerp(col, Deep * 1.3, smoothstep(.35, .9, rift) * .45); col *= 1 + clamp(z * 90, -.12, .12); col = lerp(col, lerp(Rock, Arid, .45) * (.8 + .4 * sand), lava * .6); col *= 1 - .35 * lava * smoothstep(.80, .95, tops);
col = lerp(col, Arid * float3(1.10, 1.02, .92), saturate(dust * .8)); col = lerp(col, float3(.66, .66, .67) * (.9 + .2 * fine), max(frost * (.55 + .45 * smoothstep(-.2, .3, blown.y)), cap * (1 - .65 * groove)));
return max(col, .01);
