// WORLD says which kind of world this is built for, as in StarSystem.h: 0 ocean, 1 red garden, 2 rust, 3 ice, 4 gas giant, 5 moon.
#ifndef WORLD
#define WORLD 0
#endif
#include "PlanetDetail.hlsl"
// A full-size planet with its air, traced per pixel, good from thousands of kilometres away down to the cloud tops.
// Everything is in planet radii and in the site's axes. Way: direction of sight. Eye: camera from the planet's centre.
// Alt: height of the camera, passed on its own because 1 + Alt loses what matters when you are low.
// Large shapes come from the painted maps, everything finer is added here and fades out before it gets smaller than a pixel.
struct FPlanet
{
    FDetail D;
    Texture2D Surf, Aux, Land, Puff; SamplerState Smp, Tri; float H; float3 Beta, Bounced;
    float2 UV(float3 n) { return float2(atan2(n.y, -n.x) / 6.2831853 + .5, .5 - atan2(n.z, length(n.xy)) / 3.14159265); }
    // Distances to a sphere e above the ground. Written so that nothing is lost when the camera is close to it.
    float2 Hit(float b, float alt, float e)
    {
        float c = (alt - e) * (2 + alt + e), q = b * b - c; if (q < 0) return float2(1e9, -1e9);
        q = sqrt(q); float k = b < 0 ? -b + q : -b - q, o = c / k; return b < 0 ? float2(o, k) : float2(k, o);
    }
    void Weights(float f, out float4 w, out float4 d)
    {
        float g = 1 - f; w = float4(g * g * g, 4 + f * f * (3 * f - 6), 4 + g * g * (3 * g - 6), f * f * f) / 6;
        d = float4(-g * g, f * (3 * f - 4), -g * (3 * g - 4), f * f) * .5;
    }
    // Smooth reading of the second map with its slopes, by hand: a texture unit's own filter shows steps this close up.
    // E, N: east and south, a and b: the slopes that way.
    void Smooth(float3 n, out float3 v, out float3 a, out float3 b, out float3 E, out float3 N)
    {
        float2 p = UV(n) * float2(4096, 2048) - .5; p.y = clamp(p.y, 2, 2044); int2 i = int2(floor(p)); float2 f = p - i; float4 wx, wy, dx, dy;
        Weights(f.x, wx, dx); Weights(f.y, wy, dy);
        v = 0; a = 0; b = 0;
        [unroll] for (int y = 0; y < 4; y++)
        {
            float3 r = 0, s = 0;
            [unroll] for (int x = 0; x < 4; x++) { float3 t = Aux.Load(int3((i.x + x - 1) & 4095, i.y + y - 1, 0)).rgb; r += t * wx[x]; s += t * dx[x]; }
            v += r * wy[y]; a += s * wy[y]; b += r * dy[y];
        }
        float c = max(length(n.xy), .002); E = float3(n.y, -n.x, 0) / c; N = cross(n, E); // N points to the south, like the rows of the map
        N *= N.z > 0 ? -1 : 1; a *= 651.899 / c; b *= 651.899;
    }
    void Shapes(float3 n, out float3 v, out float3 gx, out float3 gy, out float3 gz)
    {
        float3 a, b, E, N; Smooth(n, v, a, b, E, N);
        v.x = max(v.x, 1e-4); float part = 1 / (13.862944 * v.x); // unpacked as PlanetPaint.hlsl packed them; an empty map must not give infinities
        v.x = log2(v.x) / 20; a.x *= part; b.x *= part; v.z = v.z * 2 - 1; a.z *= 2; b.z *= 2;
        gx = E * a.x + N * b.x; gy = E * a.y + N * b.y; gz = E * a.z + N * b.z;
    }
    // The same smooth reading without slopes, from four filtered samples.
    float3 Soft(Texture2D Map, float3 n)
    {
        float2 p = UV(n) * float2(4096, 2048) - .5; p.y = clamp(p.y, 2, 2044); float2 i = floor(p), f = p - i; float4 wx, wy, d; Weights(f.x, wx, d);
        Weights(f.y, wy, d);
        float2 a = float2(wx.x + wx.y, wy.x + wy.y), u = (i + float2(wx.y, wy.y) / a - .5) / float2(4096, 2048), v = (i + 1.5 + float2(wx.w, wy.w) / (1 - a)) / float2(4096, 2048);
        return lerp(lerp(Map.SampleLevel(Smp, v, 0).rgb, Map.SampleLevel(Smp, float2(u.x, v.y), 0).rgb, a.x), lerp(Map.SampleLevel(Smp, float2(v.x, u.y), 0).rgb, Map.SampleLevel(Smp, u, 0).rgb, a.x), a.y);
    }
    // How many vertical air masses lie between a point and the sun (Chapman's function, approximated).
    float Mass(float e, float m)
    {
        float x = (1 + e) / H, c = sqrt(1.5707963 * x), up = c / ((c - 1) * abs(m) + 1); if (m >= 0) return up;
        float s = sqrt(saturate(1 - m * m)); return min(2 * c * exp(min(x * (1 - s), 30)) - up, 1e5);
    }
    float3 Sunlight(float e, float m)
    {
        float a = exp(-e / H) * H * Mass(e, m); // the last part below is ozone: blue dusk
        return exp(-min(a * (Beta * 1.06 + Beta.zzz * float3(.055, .16, .008)), 60));
    }
    // The cloud field: painted weather carried on with finer and finer cloud from T_PlanetPuff. Cloud stands where it is above a half.
    // wide: width of what is looked at, smaller things are averaged. Kind: how much of it is heaps, sheets and streaks.
    // Lean, Bump: clusters of some 50 km, where there is a little more cloud or less, and where it is smooth or lumpy.
    float3 Kind; float Lean, Bump;
    float Field(float3 p, float z, float wide, bool fine, out float grain, out float veil)
    {
        float3 shift = 0; grain = 0; // the small lumps move sideways with height, or a tower's walls would show upright streaks
        if (fine) { float3 r = D.Tile(Puff, Tri, p.yzx + float3(1, .7, -.8) * z, 140, wide).rgb - .5; shift = r * .00012; grain = dot(r, Kind) * .13; }
        float4 q = D.Tile(Puff, Tri, p + shift, 40, max(wide, .00003)); grain += dot(q.rgb, Kind) - .5;
        float cl = Aux.SampleLevel(Smp, UV(p + (q.rgb - .5) * .0008), 0).g, room = .30 + .70 * smoothstep(.28, .52, cl); grain *= Bump; veil = cl + (q.b - .5) * .16 + Lean;
        return cl + (Lean + grain * (.15 + .11 * Kind.x)) * room * (1 - .4 * smoothstep(.56, .8, cl));
    }
    // Height of the cloud tops above the cloud base: heaps tower up to 13 km, sheets stay thin.
    float Tall(float cl) { float x = max(cl - .5, 0); return lerp(.00028 * (1 - exp(-9 * x)) + .0006 * x, .0011 * (1 - exp(-6 * x)) + .0022 * x, Kind.x); }
    // The eroded picture T_PlanetLand (slopes, height, how much water runs there) laid on the ground with f patches per radius.
    // Returns height 0..1 and water, and the slope in space. Ridge reads the height again a little way off.
    float4 At; float3 A1, B1, A2, B2; float Mix, Freq;
    float2 Relief(float3 n, float f, float wide, out float3 G)
    {
        D.Lay(n * f, At, A1, B1, A2, B2, Mix); At *= .83; Freq = f * .83; float lod = log2(max(wide * Freq * 2048, 1));
        float4 q = Land.SampleLevel(Tri, At.xy, lod); q.xy = (q.xy - .502) * 2.5; G = A1 * q.x + B1 * q.y;
        [branch] if (Mix > 0) { float4 r = Land.SampleLevel(Tri, At.zw, lod); r.xy = (r.xy - .502) * 2.5; G = lerp(G, A2 * r.x + B2 * r.y, Mix); q = lerp(q, r, Mix); }
        return q.zw;
    }
    float Ridge(float3 d, float wide)
    {
        float lod = log2(max(wide * Freq * 2048, 1)), h = Land.SampleLevel(Tri, At.xy + float2(dot(d, A1), dot(d, B1)) * Freq, lod).z;
        [branch] if (Mix > 0) h = lerp(h, Land.SampleLevel(Tri, At.zw + float2(dot(d, A2), dot(d, B2)) * Freq, lod).z, Mix); return h;
    }
    // THE CHARACTER OF THE LAND is decided here and nowhere else: x how strong the relief is, y mesas, z dunes, w how far valleys are
    // filled up to river plains. base: painted colour. A new kind of world changes these four numbers.
    float4 Character(float3 n, float peaks, float3 base, float snow)
    {
        float mount = smoothstep(.02, .45, peaks), arid = smoothstep(1.1, 1.6, base.r / max(base.g, .01)) * (1 - snow), where = D.Noise(n * 11 + 3).x;
        return float4(lerp(.45, 1.5, mount), arid * smoothstep(.05, .3, -where), arid * smoothstep(.1, .3, where) * (1 - smoothstep(0, .1, mount)), 1 - mount * .8);
    }
    // Height at a distance along the line of sight.
    float Rise(float b, float alt, float t) { float e = alt * (2 + alt) + t * (2 * b + t); return e / (1 + sqrt(1 + e)); }
    float Cover(float cl, float range, out float thick) { thick = max(cl - .5, 0) / range; return 1 - exp(-thick * (thick * 5 + 1.1)); }
    // The air along the line of sight: blue scattered light, a little haze low down, light that has bounced more than once.
    void Through(float3 o, float3 rd, float3 S, float b, float alt, float t0, float t1, out float3 T, out float3 I)
    {
        const int N = WORLD < 2 ? 12 : 8; float dt = (t1 - t0) / N, mu = dot(rd, S), ph = .0596831 * (1 + mu * mu), gm = .76, mie = .0795775 * (1 - gm * gm) / pow(max(1 + gm * gm - 2 * gm * mu, 1e-3), 1.5);
        T = 1; I = 0;
        [loop] for (int i = 0; i < N; i++)
        {
            float t = t0 + (i + .5) * dt, e = (alt * (2 + alt) + t * (2 * b + t)); e = e / (1 + sqrt(1 + e));
            float m = dot(o + rd * t, S) / (1 + e), den = exp(-e / H), dust = exp(-e / (H * .3)) * .05 * Beta.z;
            float3 sun = Sunlight(max(e, 0), m), br = Beta * den, ext = exp(-(br * 1.05 + dust) * dt); float more = .036 * smoothstep(-.12, .35, m);
            I += T * (1 - ext) * (sun * (br * ph + dust * mie * .8) / max(br * 1.05 + dust, 1e-6) + more * Bounced); T *= ext;
        }
    }
    // How much sun the ring lets through on its way to this place: sharp bands close to it, blurred by the width of the sun farther away.
    float RingShade(float3 n, float3 S, float seed)
    {
        float tt = abs(S.z) > .001 ? -n.z / S.z : -1; if (tt <= 0) return 1;
        float2 k = D.Ring(length(n.xy + S.xy * tt), tt * .0045, seed); return exp(-(1.9 * k.x * k.x + .35 * k.x) / max(abs(S.z), .08));
    }
};
FPlanet K; K.Surf = Surf; K.Aux = Aux; K.Land = Land; K.Puff = Puff; K.Tri = View.SharedTrilinearWrappedSampler; K.Smp = View.MaterialTextureBilinearWrapedSampler; K.H = Air; K.Beta = AirColor * AirDensity;
#if WORLD < 2
K.Bounced = float3(.75, .88, 1);
#else
K.Bounced = lerp(1, AirColor / max(max(AirColor.x, AirColor.y), max(AirColor.z, 1e-3)), .7);
#endif
float3 rd = normalize(Way), S = normalize(SunDir), up = normalize(Eye), o = up * (1 + Alt); float b = dot(o, rd), pix = max(length(ddx(rd)), length(ddy(rd)));
float top = Air * 9.5; float2 a = K.Hit(b, Alt, top); if (a.y <= 0 || a.x > 1e8) { Alpha = 0; return 0; }
float2 g = K.Hit(b, Alt, 0); bool ground = g.x > 0 && g.x < 1e8;
#if WORLD == 4
#include "PlanetGas.hlsl"
#elif WORLD == 2 || WORLD == 3 || WORLD == 5
#include "PlanetGround.hlsl"
#else
// Clouds. Near the planet they are a slab with real heights, followed along the line of sight until it runs into one. From about
// 600 km up the slab has sunk into a flat layer at its middle height, which looks the same from there and costs less.
float lift = 1 - smoothstep(.05, .1, Alt), base = lerp(.0009, .0002, lift), high = .0021 * lift; float2 h = K.Hit(b, Alt, base), hh = K.Hit(b, Alt, base + high);
bool meets = h.y > 0 && h.x < 1e8, sky = Alt > base + high && hh.y > 0 && hh.x < 1e8; float tc = meets ? h.x : hh.x, cover = 0, cl = 0, grain = 0, zc = 0, veil = 0, dummy;
float3 n = normalize(o + rd * (ground ? g.x : tc)), nc = n; float facing = saturate(-dot(n, rd)), fw = (ground ? g.x : tc) * pix / pow(max(facing, .03), .6), fc = tc * pix / pow(max(facing, .12), .4);
float3 kind = D.Noise(n * 4.3 + 7).xyz; float heap = smoothstep(-.10, .12, kind.x), wisp = smoothstep(.2, 1.2, kind.y) * (1 - heap); K.Kind = float3(heap, 1 - heap - wisp, wisp);
// From far off the pictures would show their repeats: there plain noise takes over, which has none. mottle: its light and dark.
float away = smoothstep(.00005, .00022, fc), mottle = 0; K.Lean = 0; K.Bump = 0;
[branch] if (away < 1) { float3 big = D.Tile(Puff, K.Tri, n, 8.3, fc).rgb; K.Lean = (big.r - .5) * .17 * (1 - away); K.Bump = lerp(.45, 1.35, big.g) * (1 - away); }
[branch] if (away > 0)
{
    float4 u = D.Noise(n * 425); float k = D.Seen(425, fc * 1.1); mottle = away * (.65 * u.x * k + .35 * D.Noise(n * 1060 + u.yzw * .1).x * D.Seen(1060, fc * 1.1));
    K.Lean += mottle * .046; mottle -= away * .22 * k * dot(u.yzw, S - n * dot(n, S));
}
float range = lerp(.2, lerp(.11, .05, K.Kind.x) * (1 - .4 * D.Seen(6000, fc)), D.Seen(1300, fc)), thick = 0;
[branch] if (sky)
{
    float ta = hh.x, tz = meets ? h.x : hh.y, most = max(max(K.Aux.SampleLevel(K.Smp, K.UV(o + rd * ta), 0).g, K.Aux.SampleLevel(K.Smp, K.UV(o + rd * tz), 0).g), K.Aux.SampleLevel(K.Smp, K.UV(o + rd * (ta + tz) * .5), 0).g);
    [branch] if (most > .34)
    {
        bool hit = meets; tc = tz;
        [branch] if (lift > 0)
        {
            const int N = 10; float dt = (tz - ta) / N, was = -1, t = ta, d = -1, wide = max(fc, dt * .12); hit = false;
            [loop] for (int i = 1; i <= N; i++)
            {
                t = ta + dt * i; float z = K.Rise(b, Alt, t); d = base + lift * K.Tall(K.Field(o + rd * t, z, wide, false, dummy, dummy)) - z; if (d > 0) break; was = d;
            }
            [branch] if (d > 0)
            {
                hit = true; float lo = t - dt, hi = t, dl = was < -.5 ? -high * .1 : was, dh = d;
                [loop] for (int j = 0; j < 3; j++)
                {
                    t = lerp(lo, hi, clamp(dl / (dl - dh), .1, .9)); float z = K.Rise(b, Alt, t); d = base + lift * K.Tall(K.Field(o + rd * t, z, lerp(wide, fc, saturate(j * .5)), j > 0, dummy, dummy)) - z;
                    if (d > 0) { hi = t; dh = d; } else { lo = t; dl = d; }
                }
                tc = t;
            }
            else hit = meets;
        }
        if (hit)
        {
            nc = normalize(o + rd * tc); zc = K.Rise(b, Alt, tc); cl = K.Field(nc, zc, fc, true, grain, veil); cover = min(K.Cover(cl, range, thick) * 1.02, 1) * smoothstep(0, .06, facing + (ground ? .05 : .1));
            cover = max(cover, .30 * smoothstep(.40, .60, veil) * smoothstep(0, .06, facing + .05) * D.Seen(1300, fc)); // thin haze between the heaps
            zc = .0002 + max(zc - base, 0) + (1 - lift) * K.Tall(cl);
        }
    }
}
// The air between the eye and whatever is seen.
float t0 = max(a.x, 0), t1 = ground ? lerp(g.x, tc, cover * (1 - away * .7)) : a.y; float mu = dot(rd, S); float3 T, I; K.Through(o, rd, S, b, Alt, t0, t1, T, I);
#if WORLD < 2
// A faint green line of glowing air, 90 km up, all round the night side.
{
    float3 s = float3(.0136, .0153, .0176), l; float m = dot(o + rd * max(-b, 0), S);
    [unroll] for (int i = 0; i < 3; i++)
    {
        float2 h = K.Hit(b, Alt, s[i]); l[i] = h.y > 0 && h.x < 1e8 ? min(h.y, ground ? g.x : 1e8) - max(h.x, 0) : 0;
    }
    I += float3(.30, .95, .34) * (max(l.y - l.x, 0) + .6 * max(l.z - l.y, 0)) * .035 * (1 - smoothstep(-.25, -.02, m)) / SunTint;
}
#endif
if (!ground && cover <= 0) { Alpha = saturate(1 - dot(T, .3333)); return I * SunPower * SunTint; }
float3 C = 0; float m = dot(n, S); float3 flat = S - n * m; float fl = length(flat); flat /= max(fl, 1e-4);
float3 sunHere = K.Sunlight(0, m), sunHigh = K.Sunlight(max(zc, .0009), dot(nc, S)); float3 dome = float3(.30, .55, 1) * .16 * smoothstep(-.14, .4, m);
if (RingOn > .5) { float dim = K.RingShade(n, S, RingSeed); sunHere *= dim; sunHigh *= dim; }
// Shade from cloud, for whichever of the two is seen here: the cloud itself, or the ground below. Steps toward the sun, short ones first.
float through = 0, shade = 0;
{
    bool on = cover > .5; float3 q = on ? nc : n; float climb = max(dot(q, S), .05) / max(fl, .05), z = on ? zc : .0002, d0 = on ? 0 : z / climb, far = min((.0019 - z) / climb, .01), sum = 0, first = 0;
    [branch] if (m > -.1 && (on || K.Aux.SampleLevel(K.Smp, K.UV(n + flat * (d0 + far * .2)), 0).g + away * .1 > .34)) [loop] for (int i = 0; i < 5; i++)
    {
        float s = (i + .5) / 5, d = far * s * s, leg = far * (i * 2 + 1) / 25., c = K.Field(q + flat * (d0 + (i || on ? d : 0)), z + d * climb, max(fw, leg * .3), on && i < 2, dummy, dummy);
        if (i == 0 && !on) first = K.Cover(c, range, dummy);
        sum += saturate((.0002 + K.Tall(c) - z - d * climb) / (.00005 + d * .25)) * leg;
    }
    through = 1 - exp(-sum * 2200); shade = 1 - (1 - first) * (1 - through);
}
if (ground && cover < 1)
{
    float3 v, gf, gc, gz; K.Shapes(n, v, gf, gc, gz);
    float ice = Surf.Load(int3(3500, 0, 0)).r;
    float3 deep = Surf.Load(int3(500, 0, 0)).rgb, shallow = Surf.Load(int3(1500, 0, 0)).rgb, rock = Surf.Load(int3(2500, 0, 0)).rgb;
    // The eroded picture: wide valleys between ranges, then gullies a few kilometres long. It also cuts the coast into bays.
    float rough = .55 + .6 * D.Noise(n * 17).x; float3 G2, G; float2 e2 = K.Relief(n, 210, fw, G2), e = K.Relief(n, 30, fw, G);
    float s = ((e.x - .10) * .035 + (e2.x - .10) * .006) * smoothstep(.022, .010, abs(v.x));
    float land = v.x + s, edge = max(length(gf) * fw, 2e-5), dry = smoothstep(-edge, edge, land); float3 col = 0;
    float night = 1 - smoothstep(-.16, .03, m); float peaks = max(v.z, 0), mark = 0;
    if (dry < 1)
    {
        float shelf = saturate(1 + land / .12); float3 sea = lerp(deep, shallow, pow(shelf, 16) * (.55 + .5 * rough));
        float cold = smoothstep(.80, .86, abs(n.z) + s * 2.) * ice; sea = lerp(sea, float3(.70, .76, .80), cold);
        // Glitter off the waves, rougher where the wind blows and smoother in slicks.
        float3 hv = normalize(S - rd);
        float nh = clamp(dot(n, hv), .2, 1), tan2 = (1 - nh * nh) / max(nh * nh, 1e-3), wind = .034, fres = .02 + .98 * pow(1 - saturate(dot(hv, S)), 5);
        [branch] if (tan2 < .25)
        {
            float w1 = D.Noise(n * 60).x, w2 = D.Noise(n * 420 + w1).x * D.Seen(420, fw), w3 = D.Noise(n * 3100 + w2 * 2).x * D.Seen(3100, fw);
            wind = .024 * exp2(w1 * .9 + w2 * .7 + w3 * .5);
        }
        float glint = fres * exp(-tan2 / wind) / (3.14159 * wind * nh * nh * nh * nh) / (4 * max(facing, .12)) * smoothstep(-.02, .1, m); glint /= 1 + glint * .5;
        float mirror = .02 + .6 * pow(1 - facing, 5);
        col = sea * (sunHere * saturate(m) * (1 - shade * .85) + dome) / 3.14159 * (1 - mirror) + dome * mirror * .25 + sunHere * glint * (1 - cold) * (1 - shade) * ((1 - cover) * (1 - cover)) * 2; // thin cloud dims the glitter below it as well
    }
    if (dry > 0)
    {
        float3 base = K.Soft(Surf, n), flatG = gz * .0012 + gf * .002; flatG -= n * dot(flatG, n); float snow = smoothstep(.35, .6, min(base.r, base.b)); base *= lerp(float3(1.35, 1.25, .95), float3(1, 1.01, 1.03), snow);
        float4 pa = D.Noise(n * 23 + 20), look = K.Character(n, peaks, base, snow); float mount = smoothstep(.02, .45, peaks), cut = smoothstep(.16, .62, e.y);
        // Mesas: the same valleys cut through hard beds of rock, so the slopes become steps with cliffs between flat benches.
        float bed = e.x * 9 + pa.x, edge2 = frac(bed) - .5, cliff = lerp(1, .25 + 3.2 * exp(-edge2 * edge2 * 40), look.y * D.Seen(700, fw));
        float fill = lerp(1, smoothstep(.035, .10, e.x), look.w); G = G * (look.x * cliff * fill) + G2 * (.8 * look.x * (.3 + .7 * fill)) + flatG;
        float sand = 0;
        [branch] if (look.z * D.Seen(900, fw) > 0)
        {
            float3 ta = normalize(cross(n, float3(.3, .2, 1))), tb = cross(n, ta); const float hop = .000012; float d0 = D.Tile(Puff, K.Tri, n, 40, fw).a;
            sand = look.z * D.Seen(900, fw); G = lerp(G, flatG + G * .3 + (ta * (D.Tile(Puff, K.Tri, n + ta * hop, 40, fw).a - d0) + tb * (D.Tile(Puff, K.Tri, n + tb * hop, 40, fw).a - d0)) * (.00004 / hop), sand); cut *= 1 - sand; base *= 1 + (d0 - .4) * .25 * sand;
        }
        // Shadows thrown by the ranges: a few steps toward the sun over the same picture.
        float sunny = 1; [branch] if (m > -.02 && m < .85 && look.x * D.Seen(160, fw) > .1)
        {
            float climb = max(m, .03) / max(fl, .05), tall = .0006 * look.x * (1 - sand), far = min(.35 * tall / climb, .004);
            [loop] for (int i = 0; i < 5; i++)
            {
                float d = far * (i + 1) * (i + 1) / 25.; sunny = min(sunny, 1 - saturate(((K.Ridge(flat * d, max(fw, d * .12)) - e.x) * tall - d * climb) * 5e4 / (1 + d * 3e3)));
            }
            sunny = lerp(1, sunny, D.Seen(160, fw));
        }
        float3 nb = normalize(n - G); float tilt = length(G), high = saturate(peaks + (e.x - .1) * 1.1 * mount), patchy = pa.x * .25 + (e2.x - .1) * 1.5;
        // What the ground is made of: broad streaks and stains of other soil and growth, and finer ones in them.
        float3 p = n + pa.yzw * .0012, soil = D.Tile(Puff, K.Tri, p, 7.3, fw).rgb - .5, clod = D.Tile(Puff, K.Tri, p.yzx, 47, fw).rgb - .5;
        patchy += (soil.b * .9 + soil.g * .5) * (.8 - .6 * away) + (clod.g * .5 + clod.b * .5) * .55;
        base *= (1 + .5 * patchy * (1 - .7 * snow)) * (1 - .25 * cut * (1 - snow));
        #if WORLD == 1
        const float3 growth = float3(.52, .30, .50); // red and violet plants darken the wet valleys
#else
        const float3 growth = float3(.42, .68, .46);
#endif
        base = lerp(base, base * growth, saturate(.15 + cut * .9 - patchy) * .8 * (1 - mount * .6) * (1 - snow) * (1 - look.y));
        base = lerp(base, lerp(rock * float3(1.9, 1.78, 1.2), float3(.31, .24, .13), .4 + .5 * patchy), smoothstep(.25, .7, high * .7 + tilt * .8) * (1 - snow));
        base = lerp(base, float3(.80, .84, .88), smoothstep(.56, .68, high + .22 * smoothstep(.45, .8, abs(n.z))) * ice * (1 - .75 * smoothstep(.45, .8, tilt)));
        float3 l = base / 3.14159 * (sunHere * saturate(dot(nb, S)) * smoothstep(-.02, .08, m) * sunny * (1 - shade * .85) + dome * (.55 + .45 * saturate(dot(nb, n))) * (1 - .35 * cut * look.x));
        float town = saturate(-v.z);
        if (night > 0 && town > .01)
        {
            // City lights: bright centres with suburbs, towns and villages strung along roads, and streets once you are close enough.
            float3 w = n + D.Noise(n * 330).yzw * .00022; float r1 = D.Noise(w * 210 + 3).x, r2 = D.Noise(w * 560 + 8).x, w1 = .045 + fw * 210, w2 = .05 + fw * 560;
            float road = .5 * (.045 / w1) * exp(-r1 * r1 / (w1 * w1)) + .22 * (.05 / w2) * exp(-r2 * r2 / (w2 * w2)) * D.Seen(300, fw);
            float big = D.Towns(w * 130, 55), mid = D.Towns(w * 430 + 3, 30), low = lerp(.12, D.Towns(w * 1700 + 7, 22), D.Seen(900, fw));
            float speck = lerp(1, .25 + 6 * D.Towns(w * 6200 + 1, 26), D.Seen(4000, fw));
            float3 di = floor(n * 190), dn = normalize(di + .5), ax = normalize(float3(D.Hash(di.x + di.y * 3.1), D.Hash(di.y + di.z * 5.3), D.Hash(di.z + di.x * 7.7)) - .5), e1 = normalize(cross(dn, ax)), e2 = cross(dn, e1);
            float fq = 7000; float2 c = float2(dot(n, e1), dot(n, e2)) * fq, ic = floor(c + .5), lc = abs(c - ic);
            float wl = .07 + fw * fq * .6, d2 = D.Hash(ic.x + di.x), d3 = D.Hash(ic.y + di.y + 31);
            float2 ln = saturate(1.3 - lc / wl) * float2(d2 * d2, d3 * d3) * .07 / wl * 2;
            float street = lerp(1, .36 + 1.9 * max(ln.x, ln.y) + 5 * D.Towns(w * 5200 + 1, 26), D.Seen(fq * .7, fw));
            mark = town * (3.6 * big * street + 1.5 * mid * street + (.45 * low + road * (.35 + mid)) * speck + .012);
        }
        l += lerp(float3(1, .58, .24), float3(1, .84, .62), saturate(mark * .35)) * mark * night * Lights * .30 / SunTint;
        col = lerp(col, l, dry);
    }
    C = col + deep * .004;
}
// Light on the clouds: how they lean to the sun, how much cloud the sun has to get through to reach this place, and how much sky they see.
float3 C2 = 0;
[branch] if (cover > 0)
{
    float ms = dot(nc, S), rc = max(fc * 2.5, .00008), z0 = K.Tall(cl), up1 = z0, up2 = z0;
    [branch] if (away < 1) { up1 = K.Tall(K.Field(nc, zc, max(fc * 5, .00016), false, dummy, dummy)); up2 = K.Tall(K.Field(nc, zc, max(fc * 10, .0010), false, dummy, dummy)); }
    float lean2 = (K.Tall(K.Field(nc + flat * rc, zc, fc, true, dummy, dummy)) - z0) / rc, z1 = zc - .0002; lean2 /= 1 + abs(lean2) * .35;
    float front = (ms - fl * lean2) / sqrt(1 + lean2 * lean2), lit = lerp(saturate(ms), saturate(front * .75 + .25 * ms + .1), .75) * (1 - through * .75);
    float open = clamp(.72 + (z1 - up1) * 1400 + (z1 - up2) * 450, .25, 1.15) * clamp(1 + grain * lerp(1.6, .9, smoothstep(.00002, .00007, fc)) + K.Lean * (1 - away) * 3 + mottle * .5 - away * .12, .4, 1.25), rim = pow(saturate(mu), 5) * exp(-thick * .6) * 1.6;
    lit *= 1 - away * .42 * saturate(.35 + fl);
    C2 = (sunHigh * ((lit * (.18 + .62 * open) + rim * saturate(ms * 5)) * lerp(.66, .98, saturate(thick * .5)) + .12 * saturate(ms * 3) * open) + lerp(dome, dot(dome, .3333), .4) * 1.5 * open) / 3.14159 + .0045 * float3(.45, .7, .85);
}
C = lerp(C, C2, cover);
Alpha = ground ? 1 : saturate(1 - dot(T, .3333) * (1 - cover)); return (C * T * (ground ? 1 : cover) + I) * SunPower * SunTint;
#endif
