// Short-lived light and gas on a square sprite. Kind: 0 flash or glow, 1 gas shell, 2 shield ripple,
// 3 metal that was white hot and is cooling. Age runs 0 to 1 over its life.
// The depth test is off; instead it fades against what is behind it, and Allow (metres) lets a spot
// still show when its centre sits a little inside the hull it is burning.
struct H
{
    float h(float3 p) { p = frac(p * .1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
    float n(float3 p)
    {
        float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
        return lerp(lerp(lerp(h(i), h(i + float3(1, 0, 0)), f.x), lerp(h(i + float3(0, 1, 0)), h(i + float3(1, 1, 0)), f.x), f.y),
                    lerp(lerp(h(i + float3(0, 0, 1)), h(i + float3(1, 0, 1)), f.x), lerp(h(i + float3(0, 1, 1)), h(i + float3(1, 1, 1)), f.x), f.y), f.z);
    }
    float f(float3 p) { return n(p) * .52 + n(p * 2.1 + 5) * .28 + n(p * 4.3 + 9) * .20; }
    float3 metal(float t) { t = saturate(t); return float3(pow(t, 1.1), pow(t, 2.5) * .78, pow(t, 5.) * .72); }
};
H K;
float2 p = L.yz * .02;
float r = length(p);
if (r >= 1) return float3(0, 0, 0);
float seen = saturate(((SceneZ - PixelZ) * .01 + Allow) / 1.6);
if (Kind > 2.5) seen *= saturate((Allow + 1.5 - (SceneZ - PixelZ) * .01) / 1.5);   // hot metal only where there is metal
if (seen <= 0) return float3(0, 0, 0);
float3 tint = float3(R, G, B), light = float3(0, 0, 0);
float rim = (1 - r * r) * (1 - r * r);

if (Kind < .5)
{
    // Light spilling inside a lens: a blinding point in an uneven glow, never a clean disc.
    float2 d = p / max(r, .0001);
    float spoke = K.n(float3(d * 1.9, Seed * 13)) * .7 + K.n(float3(d * 6., Seed * 13 + 4)) * .3;
    float ray = .82 + .42 * spoke;
    float q = r * r / (ray * ray);
    float near = .00032 / (.00032 + q), wide = .010 / (.010 + q);
    light = (tint * wide * wide * 1.7 + lerp(tint, float3(1, 1, 1), .85) * near * near * 6 + tint * .0030 / (.0030 + q) * .35) * rim;
}
else if (Kind < 1.5)
{
    // Every parcel flies straight out at its own speed: a thin bubble with streaks, no rolling smoke.
    float outer = .97, inner = lerp(.10, .66, saturate(Age * 3));
    float deep = sqrt(max(outer * outer - r * r, 0)), hollow = sqrt(max(inner * inner - r * r, 0));
    float2 d = p / max(r, .0001);
    float broad = K.n(float3(d * 1.7, Seed * 17)), fine = K.n(float3(d * 9., Seed * 17 + 3)), hair = K.n(float3(d * 27., Seed * 17 + r * 1.3));
    float jets = lerp(1, .30 + 1.3 * broad * (.75 + .5 * fine) * (.88 + .24 * hair), smoothstep(.04, .45, r));
    float soft = smoothstep(.97, .12 + .5 * broad, r);
    float dens = (deep - hollow) * soft * jets;
    float fade = (1 - Age) * (1 - Age) / (1 + 9 * Age);
    float side = .55 + .45 * dot(p, float2(SunY, SunZ));
    light = tint * (deep * soft * jets) * exp(-Age * 13) * 16 + float3(.90, .94, 1) * side * dens * fade * 2.6;
}
else if (Kind < 2.5)
{
    // The field takes the blow: strained light runs outward in broken threads, nothing burns.
    float bend = K.f(float3(p * 2.6, Seed * 11)) - .5;
    float q = r + bend * .24, front = .08 + .80 * sqrt(Age);
    float band = (q - front) / (.10 + .10 * Age);
    float web = abs(K.n(float3(p * 6.5, Seed * 11 + Age * 2.)) - .5) + abs(K.n(float3(p * 13., Seed * 7 - Age * 2.)) - .5) * .6;
    float thread = .012 / (.012 + web * web);
    float patchy = smoothstep(.30, .66, K.n(float3(p * 1.9 + 3, Seed * 19)));
    float lace = exp(-band * band) * (.10 + 1.5 * thread * patchy) + thread * .22 * saturate(front - q) * 2;
    float touch = .0035 / (.0035 + r * r) * exp(-Age * 6);
    light = (tint * lace * 4.2 + lerp(tint, float3(1, 1, 1), .5) * touch * 5) * (1 - Age) * (1 - Age) * rim;
}
else
{
    // A ragged pit: the middle stays hot longest, cracks and spatter around it go dark first.
    float rough = K.f(float3(p * 4.2, Seed * 23)), grit = K.n(float3(p * 19., Seed * 5));
    float q = r * (1.45 - .95 * rough);
    float t = (1.12 - Age * 1.0) * exp(-q * q * 17) * (.70 + .55 * grit) + .55 * (1 - Age) * smoothstep(.70, .86, grit) * exp(-r * r * 6);
    light = tint * K.metal(t) * 24 * smoothstep(1, .75, Age) * smoothstep(1, .6, r);
}
return light * Power * seen;
