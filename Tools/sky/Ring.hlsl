#include "PlanetDetail.hlsl"
// Planetary ring: fine bands, lit by the sun, shadowed by the planet and hidden where it passes behind.
// Way: direction of sight. Eye: camera from the planet's centre, in planet radii. Alt: its height above the ground.
// The plane is met by arithmetic, not read from the mesh, which stays exact while the camera passes through it.
float3 rd = normalize(Way), S = normalize(SunDir); float pixel = max(length(ddx(rd)), length(ddy(rd))), far = -Eye.z / (abs(rd.z) < 1e-7 ? 1e-7 : rd.z); if (far <= 0 || far > length(Eye) + 3) { Alpha = 0; return 0; }
float3 p = float3(Eye.xy + rd.xy * far, 0); float r = length(p.xy);
float b = dot(Eye, rd), q = b * b - dot(Eye, Eye) + 1; if (q > 0 && -b - sqrt(q) > 0 && -b - sqrt(q) < far) { Alpha = 0; return 0; }
float slant = max(abs(rd.z), .012), pix = far * pixel / slant, fw = far * pixel + pix * abs(dot(p.xy / r, rd.xy)); float2 k = D.Ring(r, fw, Seed);
// Close up the ring is countless pieces drawn out into clumps along their orbits.
float clump = 0, a = .5; float2 t = float2(r, atan2(p.y, p.x) * r * .16); float f = 220;
[loop] for (int i = 0; i < 9; i++) { float s = D.Seen(f, pix); if (s <= 0) break; clump += a * s * D.Noise(float3(t * f, i * 7.7)).x; f *= 2.13; a *= .80; }
float tau = 1.9 * k.x * k.x * saturate(1 + .9 * clump) + .35 * k.x; float cover = 1 - exp(-tau / slant);
// Nothing solid to fly into: the sheet thins out around the camera, so crossing it never cuts a hard edge.
cover *= smoothstep(.0002, .012, far) * smoothstep(0, .004, abs(Eye.z) + far * .15);
float along = dot(p, S), off = length(p - S * along), shade = along < 0 ? smoothstep(.988, 1.008, off) : 1;
bool lit = S.z * Eye.z > 0; float through = exp(-tau / max(abs(S.z), .05)); float fwd = pow(saturate(dot(rd, S)), 7);
float glow = lit ? .78 * (1 - exp(-tau * (1 / slant + 1 / max(abs(S.z), .05)))) / max(cover, .05) * .5 + .25 : through * .6 + .06;
// Where the line of sight skims the planet's air first, the ring sinks into the haze.
{ float al = Alt * (2 + Alt), skim = (al - b * b) * .5, c = sqrt(1.5707963 / Air), up = c / ((c - 1) * abs(b) / (1 + Alt) + 1), here = exp(-Alt / Air); float mass = b < 0 ? 2 * c * exp(-max(skim, 0) / Air) - up * here : up * here; cover *= exp(-max(mass, 0) * Air * AirDensity * dot(AirColor, float3(.35, .4, .25))); }
Alpha = cover; return Tint * (.34 + .55 * k.y) * (glow + fwd * 1.1 * through) * shade * SunPower * SunTint / 3.14159 * cover;
