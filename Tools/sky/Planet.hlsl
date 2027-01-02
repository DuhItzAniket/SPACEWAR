#include "PlanetDetail.hlsl"
// A full-size planet with its air, traced per pixel, good from thousands of kilometres away down to the cloud tops.
// Everything is in planet radii and in the site's axes. Way: direction of sight. Eye: camera from the planet's centre.
// Alt: height of the camera, passed on its own because 1 + Alt loses what matters when you are low.
// Large shapes come from the painted maps, everything finer is added here and fades out before it gets smaller than a pixel.
struct FPlanet
{
    FDetail D;
    Texture2D Surf, Aux; SamplerState Smp; float H; float3 Beta;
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
    void Shapes(float3 n, out float3 v, out float3 gx, out float3 gy, out float3 gz)
    {
        float2 p = UV(n) * float2(4096, 2048) - .5; p.y = clamp(p.y, 2, 2044); int2 i = int2(floor(p)); float2 f = p - i; float4 wx, wy, dx, dy;
        Weights(f.x, wx, dx); Weights(f.y, wy, dy);
        v = 0; float3 a = 0, b = 0;
        [unroll] for (int y = 0; y < 4; y++)
        {
            float3 r = 0, s = 0;
            [unroll] for (int x = 0; x < 4; x++) { float3 t = Aux.Load(int3((i.x + x - 1) & 4095, i.y + y - 1, 0)).rgb; r += t * wx[x]; s += t * dx[x]; }
            v += r * wy[y]; a += s * wy[y]; b += r * dy[y];
        }
        float c = max(length(n.xy), .002); float3 E = float3(n.y, -n.x, 0) / c, N = cross(n, E); // N points to the south, like the rows of the map
        N *= N.z > 0 ? -1 : 1; a *= 651.899 / c; b *= 651.899;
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
    // The storms turn the weather: the same turning as in PlanetPaint.hlsl, so fine cloud is drawn out along the painted streaks.
    float3 Turned(float3 d, float seed, inout float3 w)
    {
        float3 c = d, w0 = w; [loop] for (int k = 0; k < 5; k++)
        {
            float3 q = normalize(float3(sin(seed * 3.1 + k * 2.4), cos(seed * 1.7 + k * 4.1), .55 * sin(seed + k * 1.9))), h = frac((q * 9 + k) * .1031);
            h += dot(h, h.zyx + 31.32);
            float z = dot(d, q), a = acos(clamp(z, -.99999, .99999)), r = .20 + .13 * frac((h.x + h.y) * h.z), x = a / r; if (x > 3) continue;
            float t = 3 * exp(-x * x) * (q.z > 0 ? 1 : -1), dt = t * 2 * x / r * dot(w0, q) / sqrt(max(1 - z * z, 1e-6)), s, o; sincos(t, s, o);
            c = c * o + cross(q, c) * s + q * dot(q, c) * (1 - o);
            w = w * o + cross(q, w) * s + q * dot(q, w) * (1 - o) + cross(q, c) * dt; // w is carried along: where that direction points after the turn
        }
        return c;
    }
    // Carries the painted cloud field cl on with finer and finer cloud. slope: how it changes toward the sun.
    // c, w: the place and the sun's direction in turned space, which draws the widest pattern out along the winds. Everything
    // smaller sits at the true place n: turned space is sheared, and would pull small heaps into ribs and feathers.
    float Cloud(float3 c, float3 n, float cl, float heap, float fw, int most, float3 w, float3 sun, inout float slope, out float grain)
    {
        float f = 170, a = lerp(.040, .046, heap), s = 0, ds = 0, calm = 1.15, room = (.30 + .70 * smoothstep(.28, .52, cl)) * (1 - .45 * smoothstep(.54, .72, cl) * D.Seen(1300, fw)); grain = 0;
        if (cl < .395) return cl; // clear sky, nothing to add
        float k = D.Seen(f, fw * 1.4); if (k <= 0) return cl;
        const float3 flat = float3(1, 1, 1.5); float4 u = D.Noise(c * flat * f);
        s = a * k * u.x; ds = a * k * f * calm * dot(u.yzw, w * flat); float3 p = n; a *= (1 + .7 * heap * u.x) * lerp(.56, .58, heap);
        [loop] for (int i = 1; i < most; i++)
        {
            f *= 2.5; calm *= i < 3 ? .5 : .68; k = D.Seen(f, fw * 1.1); if (k <= 0) break;
            float h = i > 2 && i < 6 ? heap : 0; u = 0;
            if (h < 1)
            {
                // Heaped cloud: noise folded at zero makes lumps of all shapes with narrow clefts between them, and on these sit round tops.
                u = D.Noise(p * f + i * 3.7); if (i < 4) p += cross(n, u.yzw) * (lerp(.016, .014, heap) / f);
                float r = sqrt(u.x * u.x + .035); u = lerp(u, float4(2.7 * r - .88, 2.7 * u.x / r * u.yzw), heap * (i == 2 ? .4 : .85)) * (1 - h);
            }
            if (h > 0) u += D.Heaps(p * f * .7 + i * 5.1) * float4(1, .7, .7, .7) * h;
            s += a * k * u.x; ds += a * k * f * calm * dot(u.yzw, sun);
            a *= lerp(i > 1 ? .64 : .56, .58, heap) * (1 + .45 * heap * u.x);
        }
        slope += ds * room; grain = s; return cl + s * room;
    }
    // Height of the cloud tops above the cloud base.
    float Top(float cl) { float x = max(cl - .5, 0); return .0065 * x / (1 + 2.5 * x); }
    float Cover(float cl, float range, out float thick) { thick = max(cl - .5, 0) / range; return 1 - exp(-thick * (thick * 5 + 1.1)); }
};
FPlanet K; K.Surf = Surf; K.Aux = Aux; K.Smp = View.MaterialTextureBilinearWrapedSampler; K.H = Air; K.Beta = AirColor * AirDensity;
float3 rd = normalize(Way), S = normalize(SunDir), up = normalize(Eye), o = up * (1 + Alt); float b = dot(o, rd), pix = max(length(ddx(rd)), length(ddy(rd)));
float top = Air * 9.5; float2 a = K.Hit(b, Alt, top); if (a.y <= 0 || a.x > 1e8) { Alpha = 0; return 0; }
float2 g = K.Hit(b, Alt, 0); bool ground = g.x > 0 && g.x < 1e8; float t0 = max(a.x, 0), t1 = ground ? g.x : a.y;
// The air along the line of sight: blue scattered light, a little haze low down, light that has bounced more than once.
const int N = 12;
float dt = (t1 - t0) / N, mu = dot(rd, S), ph = .0596831 * (1 + mu * mu), gm = .76, mie = .0795775 * (1 - gm * gm) / pow(max(1 + gm * gm - 2 * gm * mu, 1e-3), 1.5);
float3 T = 1, I = 0;
[loop] for (int i = 0; i < N; i++)
{
    float t = t0 + (i + .5) * dt, e = (Alt * (2 + Alt) + t * (2 * b + t)); e = e / (1 + sqrt(1 + e));
    float m = dot(o + rd * t, S) / (1 + e), den = exp(-e / Air), low = exp(-e / (Air * .3)) * .05 * K.Beta.z;
    float3 sun = K.Sunlight(max(e, 0), m), br = K.Beta * den, ext = exp(-(br * 1.05 + low) * dt); float more = .036 * smoothstep(-.12, .35, m);
    I += T * (1 - ext) * (sun * (br * ph + low * mie * .8) / max(br * 1.05 + low, 1e-6) + more * float3(.75, .88, 1)); T *= ext;
}
// A faint green line of glowing air, 90 km up, all round the night side.
{
    float3 s = float3(.0136, .0153, .0176), l; float m = dot(o + rd * max(-b, 0), S);
    [unroll] for (int i = 0; i < 3; i++)
    {
        float2 h = K.Hit(b, Alt, s[i]); l[i] = h.y > 0 && h.x < 1e8 ? min(h.y, ground ? g.x : 1e8) - max(h.x, 0) : 0;
    }
    I += float3(.30, .95, .34) * (max(l.y - l.x, 0) + .6 * max(l.z - l.y, 0)) * .035 * (1 - smoothstep(-.25, -.02, m));
}
// Clouds float 5 km up, so the horizon and the ground below them shift as they should.
const float deck = .0009; float2 h = K.Hit(b, Alt, deck); float tc = h.x > 0 ? h.x : h.y; bool sky = h.y > 0 && h.x < 1e8 && (Alt > deck);
if (!ground && !sky) { Alpha = saturate(1 - dot(T, .3333)); return I * SunPower; }
float3 C = 0; float cover = 0; float3 n = normalize(o + rd * (ground ? g.x : tc)), nc = sky ? normalize(o + rd * tc) : n;
float facing = saturate(-dot(n, rd)), fw = (ground ? g.x : tc) * pix / pow(max(facing, .03), .6);
float3 v, gf, gc, gz; K.Shapes(nc, v, gf, gc, gz); float3 v0 = v; float m = dot(n, S); float3 flat = S - n * m; float fl = length(flat); flat /= max(fl, 1e-4);
float3 sunHere = K.Sunlight(0, m), sunHigh = K.Sunlight(deck * 1.5, dot(nc, S)); float3 dome = float3(.30, .55, 1) * .16 * smoothstep(-.14, .4, m);
float lean = min(fl / max(m, .09), 7), reach = .00036 * lean, range = .2, slope = dot(gc, flat), thick = 0, grain = 0, shade = 0, dark = 0, dummy = 0, st;
float cl = v.y, around = cl + slope * reach;
[branch] if (max(cl, around) > .37) // clear sky needs none of this
{
    float3 to = flat, turned = K.Turned(nc, Surf.Load(int3(3500, 0, 0)).b, to); float heap = smoothstep(-.02, .10, D.Noise(turned * 4.3 + 7).x);
    range = lerp(.2, lerp(.11, .05, heap) * (1 - .4 * D.Seen(6000, fw)), D.Seen(1300, fw));
    cl = K.Cloud(turned, nc, cl, heap, fw, 7, to, flat, slope, grain); cover = min(K.Cover(cl, range, thick) * 1.02, 1) * smoothstep(0, .06, facing + (ground ? .05 : 0));
    // One more look toward the sun gives the ground its shadows and the clouds their dark sides. Cloud is higher up, so there it is a nearer one.
    float on = smoothstep(.35, .8, cover), high = lerp(.00036, .00014, on); reach = lean * high; float3 sp = normalize(lerp(n, nc, on) + flat * reach);
    float c2 = K.Cloud(turned + (sp - nc) + (to - flat) * reach, sp, K.Soft(Aux, sp).g, heap, max(fw * 2, reach * .2), 5, to, flat, dummy, st);
    shade = K.Cover(c2, range, st); dark = smoothstep(-.00005, .00018, K.Top(c2) - K.Top(cl) - high);
}
// The ring's shadow: sharp bands close to it, blurred by the width of the sun farther away.
float tt = abs(S.z) > .001 ? -n.z / S.z : -1;
if (RingOn > .5 && tt > 0)
{
    float2 k = D.Ring(length(n.xy + S.xy * tt), tt * .0045, RingSeed);
    float dim = exp(-(1.9 * k.x * k.x + .35 * k.x) / max(abs(S.z), .08)); sunHere *= dim; sunHigh *= dim;
}
if (ground && cover < 1)
{
    if (sky && dot(n - nc, n - nc) > 4e-8) { float3 g2; K.Shapes(n, v, gf, g2, gz); }
    float ice = Surf.Load(int3(3500, 0, 0)).r;
    float3 deep = Surf.Load(int3(500, 0, 0)).rgb, shallow = Surf.Load(int3(1500, 0, 0)).rgb, rock = Surf.Load(int3(2500, 0, 0)).rgb;
    // Coast: the painted land field carried on with finer and finer bays.
    float f = 230, amp = .0062, s = 0, rough = .55 + .6 * D.Noise(n * 17).x; float3 p = n;
    [branch] if (abs(v.x) < .022) [loop] for (int i = 0; i < 7; i++)
    {
        float k = D.Seen(f, fw); if (k <= 0) break;
        s += amp * k * D.Noise(p * f + 5.1).x; f *= 2.5; amp *= .38 + .09 * rough;
    }
    s *= smoothstep(.022, .014, abs(v.x));
    float land = v.x + s * rough, edge = max(length(gf) * fw, 2e-5), dry = smoothstep(-edge, edge, land); float3 col = 0;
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
        // Relief: rolling ground first, then gullies that run down whatever slope is already there and so branch like real valleys.
        float mount = smoothstep(.02, .45, peaks), fr = 120, e = 0, cut = 0, sum = 0, aw = 1, a1 = lerp(.022, .045, mount), a2 = lerp(.022, .105, mount);
        float3 G = gz * .0012 + gf * .002; G -= n * dot(G, n);
        [branch] if (night < 1) [loop] for (int i = 0; i < 6; i++)
        {
            float k = D.Seen(fr, fw); if (k <= 0 || (i > 3 && mount < .1)) break; float4 q = D.Noise(n * fr + 9.3 * i); q.yzw -= n * dot(q.yzw, n);
            e += q.x * k * exp2(-i); G += q.yzw * (k * a1); a1 *= .76;
            if (i > 0)
            {
                float gl = length(G), f2 = fr * 1.3, w = D.Seen(f2, fw * .8) * gl / (gl + .09);
                q = D.Gully(n * f2 + q.yzw * .05 + 3.7 * i, cross(n, G) / max(gl, 1e-4));
                cut += q.x * w * aw; sum += aw; G += q.yzw * (w * a2 * (1 + .8 * q.x)); aw *= .64; a2 *= .82;
            }
            fr *= 2.5;
        }
        cut *= lerp(.5, 1, mount) / max(sum, .5); float3 nb = normalize(n - G * 1.2); float tilt = length(G);
        float3 base = K.Soft(Surf, n); float snow = smoothstep(.35, .6, min(base.r, base.b)); base *= lerp(float3(1.35, 1.25, .95), float3(1, 1.01, 1.03), snow);
        float4 pa = D.Noise(n * 23 + 20), pb = D.Noise(n * 190 + pa.yzw * .35), pc = D.Noise(n * 900 + pb.yzw * .35) * D.Seen(800, fw);
        float patchy = pa.x * .32 + pb.x * D.Seen(190, fw) * .34 + pc.x * .4, high = saturate(peaks + e * .16 * mount + cut * .10);
        base *= (1 + .5 * patchy * (1 - .7 * snow)) * (1 + .45 * cut);
        base = lerp(base, base * float3(.42, .68, .46), saturate(.25 - cut * 1.6 - patchy * 1.3 + pc.x * .5) * .8 * (1 - mount * .8) * (1 - snow));
        base = lerp(base, lerp(rock * float3(1.9, 1.78, 1.2), float3(.31, .24, .13), .4 + .5 * patchy) * (.9 + .6 * cut), smoothstep(.12, .42, high + tilt * .12));
        base = lerp(base, float3(.80, .84, .88), smoothstep(.56, .68, high + .22 * smoothstep(.45, .8, abs(n.z))) * ice * (1 - .75 * smoothstep(.45, .8, tilt)));
        float3 l = base / 3.14159 * (sunHere * saturate(dot(nb, S)) * smoothstep(-.02, .08, m) * (1 - shade * .85) + dome * (.6 + .4 * saturate(dot(nb, n))));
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
        l += lerp(float3(1, .58, .24), float3(1, .84, .62), saturate(mark * .35)) * mark * night * Lights * .30;
        col = lerp(col, l, dry);
    }
    C = col + deep * .004;
}
// Light on the clouds: bright where they lean to the sun, grey where others stand in the way. From far off one even shade does for
// all the heaps that are too small to be seen.
float close = D.Seen(3000, fw), side = saturate(.35 + fl), relief = -(slope + 1.2 * dot(gc, flat)) * lerp(.0080 * (.35 + .65 * fl), .0052 * (.2 + .8 * fl) / max(m, .3), close);
relief = relief / (1 + abs(relief)); float deepc = saturate(thick * .45) * .45 + smoothstep(.49, .90, v0.y) * .62;
float lit = saturate(m * .92 + .08 * smoothstep(-.1, .1, m)) * (1 + relief * .85) * lerp(1 - .62 * shade * side, (1 - .57 * side * (1 - .35 * fl)) * (1 - .65 * dark), close) * clamp(1 + grain * lerp(5.5, 9, close), .5, 1.3);
float3 white = (1.08 * sunHigh * max(lit, 0) * lerp(.62, 1.04, deepc) + lerp(dome, dot(dome, .3333), .3 * close) * (.9 + grain * 4 * close)) / 3.14159 + .0045 * float3(.45, .7, .85);
C = lerp(C, white, cover);
Alpha = ground ? 1 : saturate(1 - dot(T, .3333) * (1 - cover)); return (C * T * (ground ? 1 : cover) + I) * SunPower;
