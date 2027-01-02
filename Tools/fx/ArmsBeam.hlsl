// The laser. Vacuum shows no beam at all, so this is what a film would allow: a hair-thin core, a
// narrow glow, a nervous flicker and the odd dust grain catching the light.
// One quad is one stretch of the beam: L.y runs along it, L.z across it. W0/W1 are the glow's
// half width at both ends as a share of the quad, S0/S1 the distance from the muzzle in
// metres and Reach where a beam that meets nothing has faded out.
struct H
{
    float h(float p) { p = frac(p * .1031); p *= p + 33.33; p *= p + p; return frac(p); }
    float n(float p) { float i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(h(i), h(i + 1), f); }
};
H K;
float u = saturate(L.y * .01 + .5);
float s = lerp(S0, S1, u);
float z = L.z * .02 / max(lerp(W0, W1, u), .001);
float x = abs(z);
if (x >= 1) return float3(0, 0, 0);

float flick = .80 + .20 * K.n(Time * 47. + Seed * 31.) + .12 * (K.n(Time * 173. + Seed * 7.) - .5);
float flow = .90 + .20 * K.n(u * 9. + S0 * .37 - Time * 23.);
float core = exp(-x * x / (.075 * .075));
float body = exp(-x * x / (.20 * .20));
float halo = pow(1 - x, 2.6);

float3 light = lerp(Tint, float3(1, 1, 1), .82) * core * 60 + Tint * (body * 9 + halo * 1.5);

// Dust: each grain shines for a few hundredths of a second while it crosses the light.
float c = u * 26, id = floor(c) + floor(S0);
float beat = Time * 11 + K.h(id + .7) * 19, when = frac(beat);
float pick = K.h(id * 1.7 + floor(beat) * 3.1 + Seed * 5);
float across = (K.h(id * 2.3 + floor(beat)) - .5) * .9;
float2 g = float2((frac(c) - .5) / .055, (z - across) / .075);
light += lerp(Tint, float3(1, 1, 1), .5) * step(.90, pick) * exp(-dot(g, g)) * when * (1 - when) * 4 * 16;

float left = smoothstep(.60, .02, s / Reach);
return light * flick * flow * Power * smoothstep(0, .8, s) * left * left;
