#include "PaintRock.hlsl"
// Paints a frozen world, somewhere between two kinds. One is a cracked shell over a hidden ocean: pale plains crossed by long
// bands and ridges with rusty salts, and jumbled ground where the shell broke up. The other is snow, glaciers, bare mountains
// and wide plains of blue ice swept clean by the wind. Own work.
// Pass 0: colour. Pass 1: height (times 50, as a power of two), thin cloud, and above a half mountains, below a half deep snow.
// Top row of pass 0: deep ice, clear ice, rock, (ice, blue share, seed). Shape: cracked shell, cracks, rust, mountains.
if (Pass < .5 && UV.y < 1. / 2048) return UV.x < .25 ? Deep : UV.x < .5 ? Shallow : UV.x < .75 ? Rock : float3(Ice, Sea, Seed);
FRock M; M.D = D; M.S = floor(Seed * 7); float lon = (UV.x - .5) * 6.2831853, lat = (.5 - UV.y) * 3.14159265; float3 n = float3(-cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat)), s = n + Seed * float3(.731, 1.37, .417);
float3 bent = float3(M.Fbm(s * 1.6, 5), M.Fbm(s * 1.6 + 9, 5), M.Fbm(s * 1.6 + 17, 5)); float shell = smoothstep(.25, .65, Shape.x), broad = M.Fbm(s * 1.1 + bent * .5, 7), fine = M.Fbm(s * 7 + bent, 7), z = .0006 * broad + .0003 * fine, dust = 0;
float blue = smoothstep(-.10, .16, M.Fbm(s * 1.5 + bent * .8 + 30, 8) + (Sea - .50) * 2.2) * (1 - .25 * shell);
// Mountains along winding chains, drowned in ice up to their shoulders.
float chain = pow(saturate(1 - abs(M.Fbm(s * 1.3 + bent * .5 + 60, 6)) * 4.2), 1.6) * smoothstep(-.1, .2, M.Fbm(s * .9 + 70, 4) + .25 * (Shape.w - .5)), mount = saturate(chain * 1.35) * (1 - shell * .92) * (.5 + .5 * Shape.w); z += mount * (.0007 + .0007 * M.Fbm(s * 15, 6)); blue *= 1 - .8 * mount;
M.Craters(n, 9, .05, .35, z, dust); M.Craters(n, 31, .05, .5, z, dust);
// Long cracks around the globe. Each is a circle on the sphere, bent a little, and comes and goes along its way.
float stain = 0, line1 = 0, band = 0; float3 wavy = normalize(n + bent * .22 + .014 * float3(M.Fbm(s * 9, 4), M.Fbm(s * 9 + 5, 4), M.Fbm(s * 9 + 11, 4)));
const int Cracks = int(lerp(14, 70, shell) * (.6 + .6 * Shape.y));
[loop] for (int i = 0; i < Cracks; i++)
{
    float3 r = M.Rand(float3(i, 61, M.S)), q = normalize(M.Rand(float3(i, 67, M.S + 2)) * 2 - 1 + 1e-3); float at = (r.x - .5) * 1.3, off = dot(wavy, q) - at; float w = lerp(.0014, .0075, pow(r.y, 4)) * (.7 + .6 * D.Noise(n * 6 + i * 3.3).x); if (abs(off) > w * 9) continue;
    float on = smoothstep(.0, .25, D.Noise(n * 1.3 + i * 7.1).x + .28 * r.z + .1), a = abs(off) / w, core = exp(-a * a * .5) * on, side = exp(-pow((a - 1.9) / .9, 2)) * on; bool wide = r.y > .86;
    stain = max(stain, (wide ? .55 : 1) * max(core * .8, side * .9) * (.5 + .6 * saturate(.5 + M.Fbm(n * 11 + i, 4)))); line1 = max(line1, core); z += w * .05 * (side - .8 * core) * on; if (wide) band = max(band, smoothstep(2.4, 1.6, a) * on);
}
// Where the shell melted through and froze again: brown, blotched, jumbled ground.
float jumble = shell * smoothstep(.04, .22, M.Fbm(s * 2.1 + bent * .8 + 90, 8)); stain = max(stain * lerp(.35, 1, shell), jumble * (.45 + .5 * saturate(.5 + M.Fbm(s * 19, 5))));
if (Pass > .5)
{
    float3 c = n; [loop] for (int k = 0; k < 4; k++) { float3 q = normalize(M.Rand(float3(k, 55, M.S)) * 2 - 1); float a = acos(clamp(dot(n, q), -1, 1)), t = 2.4 * exp(-a * a / .06) * (q.z > 0 ? 1 : -1); c = c * cos(t) + cross(q, c) * sin(t) + q * dot(q, c) * (1 - cos(t)); }
    c = c * float3(1, 1, 1.9) + Seed; float3 w = float3(M.Fbm(c * 1.7, 5), M.Fbm(c * 1.7 + 9, 5), M.Fbm(c * 1.7 + 17, 5)); float cloud = .5 + .60 * M.Fbm(c * 1.9 + w * .9, 8) + (Clouds - .5) * .55;
    float snow = (1 - blue) * (1 - .6 * shell) * (1 - mount); return float3(exp2(clamp(z * 50, -.6, .6) * 20), saturate(cloud), mount > .02 ? .5 + .5 * mount : .5 - .5 * saturate(snow));
}
float tint = .5 + .5 * clamp(M.Fbm(s * 3.4 + bent * 2 + 20, 8) * 1.6, -1, 1); float3 plain = lerp(Lush, Arid, tint), clean = lerp(Shallow, Lush, .35 + .4 * tint), rust = lerp(float3(.34, .17, .085), float3(.42, .27, .16), tint);
float3 col = lerp(plain, clean, blue * .9); col = lerp(col, Deep * 1.25, blue * smoothstep(-.08, .25, fine + .5 * broad) * (.85 - .45 * shell)); col = lerp(col, Rock * 2, mount * smoothstep(.35, .8, mount + fine) * .5); col = lerp(col, rust, saturate(stain) * (.35 + .6 * Shape.z) * lerp(.22, 1, shell)); col = lerp(col, lerp(Shallow, Deep, .5), line1 * (1 - shell) * .7);
col = lerp(col, lerp(Arid, rust, .22), band * .5); col = lerp(col, Arid, smoothstep(.80, .97, abs(n.z) + .06 * fine) * .6 * (1 - .5 * shell)); col *= 1 + clamp(z * 130, -.10, .10); col = lerp(col, Arid, saturate(dust * .5));
return max(col, .01);
