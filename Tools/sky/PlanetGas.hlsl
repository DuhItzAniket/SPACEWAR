// A giant planet: nothing but cloud, all the way down. The painted map says where the wind carried each cloud from, and real
// turbulence (T_PlanetSwirl), laid along that flow at ever finer scales, keeps resolving as the ship comes closer.
struct FTowers
{
    FDetail D; Texture2D Puff; SamplerState Tri; float Lack;
    // Height 0..1 of the white towers at a place. Lack: how little of them there is around here.
    float Height(float3 p, float wide, float z)
    {
        p += (D.Tile(Puff, Tri, p.zxy, 300, wide).rgb - .5) * z * .00016; // leans to and fro on the way up, or the walls would show upright streaks
        float4 at; float3 a1, b1, a2, b2; float mix; D.Lay(p * 120, at, a1, b1, a2, b2, mix); float lod = log2(max(wide * 120 * 2048, 1));
        float h = Puff.SampleLevel(Tri, at.xy, lod).r; [branch] if (mix > 0) h = lerp(h, Puff.SampleLevel(Tri, at.zw, lod).r, mix);
        h += (D.Tile(Puff, Tri, p.yzx, 760, wide).r - .5) * .24; [branch] if (wide < .00001) h += (D.Tile(Puff, Tri, p.zxy, 5300, wide).r - .5) * .09; h = saturate((h - Lack) * 1.35); return h * (1.35 - .35 * h) * (1 - Lack * .5);
    }
};
float t0 = max(a.x, 0), t1 = ground ? g.x : a.y; float3 T, I; K.Through(o, rd, S, b, Alt, t0, t1, T, I);
if (!ground) { Alpha = saturate(1 - dot(T, .3333)); return I * SunPower * SunTint; }
float3 n = normalize(o + rd * g.x), v, A, B, E, N; float facing = saturate(-dot(n, rd)), fw = g.x * pix / pow(max(facing, .05), .6), m = dot(n, S); K.Smooth(n, v, A, B, E, N);
float3 flat = S - n * m; float fl = length(flat); flat /= max(fl, 1e-4);
float3 dark = Surf.Load(int3(500, 0, 0)).rgb, pale = Surf.Load(int3(1500, 0, 0)).rgb, own = Surf.Load(int3(3500, 0, 0)).rgb; float torn = Shape.z;
float3 col = K.Soft(Surf, n); float polar = smoothstep(.86, .93, abs(n.z)), c = max(length(n.xy), .05), zone = saturate((v.z - .05) / .7), wild = .45 + .55 * torn, calm = lerp(1, .34, zone);
// Three or four layers of turbulence. u: longitude and latitude it came from, in turns; near the poles the picture is laid flat on top.
float2 u0 = K.UV(n), u = u0 + float2((v.x - .5) / (12.566371 * c), (.5 - v.y) / 6.2831853), toSun = float2(dot(flat, E) / (6.2831853 * c), dot(flat, N) / 3.14159265), w = 0; float tone = 0, hue = 0, lean = 0, bump = 0, fold = 0;
float2 flatU = n.xy * .5 + (v.xy - .5) * .25 + own.z; float2 flatSun = flat.xy * .5;
const float2 Many[2] = { float2(14, 17), float2(82, 74) }; const float Fine[2] = { 84, 560 }, Weight[4] = { .46, .38, .30, .22 }, Ease[4] = { 1, .75, .35, .1 };
[loop] for (int i = 0; i < 2; i++)
{
    float2 k = Many[i]; float lod = log2(max(fw * k.y * 652, 1)); if (lod > 9) break;
    lod = max(lod, 4.3 * saturate((8.2 - lod) * .25)); // drawn out filaments of a wide layer would look like the grain of wood: the next layer takes over
    float2 at = lerp(u0, u, i ? .6 : 1) * k + own.z * (i + 1) * .37 + w * .94, step1 = toSun * k; if (polar > .5) { at = flatU * k.y * .6 + w; step1 = flatSun * k.y * .6; }
    step1 *= .006 * exp2(max(lod - 3, 0)) / max(max(abs(step1.x), abs(step1.y)), 1e-5); // a short step toward the sun
    float4 q = Swirl.SampleLevel(K.Tri, at, lod), r = Swirl.SampleLevel(K.Tri, at + step1, lod); float f = Weight[i] * wild * lerp(1, calm, Ease[i]) * (i == 0 ? 1 - .5 * polar : 1);
    tone += (q.r - .5) * f; hue += (q.g - .5) * f; bump += (q.a - .5) * f; lean += (q.r + q.b * .8 - r.r - r.b * .8) * f * exp2(-max(lod - 3, 0) * .6); w = (q.rg - .5) * .5;
}
// The small eddies are young: the wind has not drawn them out yet. They lie in patches turned every way, so nothing repeats.
float3 carried = n + (E * w.x + N * w.y) * .002;
[loop] for (int i = 0; i < 2; i++)
{
    float lod = log2(max(fw * Fine[i] * 2048, 1)); if (lod > 9) break; lod = max(lod, i ? 0 : 2.6 * saturate((8.2 - lod) * .25));
    float4 at; float3 a1, b1, a2, b2; float mix; D.Lay(carried * Fine[i], at, a1, b1, a2, b2, mix); float far = .006 * exp2(max(lod - 3, 0));
    float4 q = Swirl.SampleLevel(K.Tri, at.xy, lod), r = Swirl.SampleLevel(K.Tri, at.xy + float2(dot(flat, a1), dot(flat, b1)) * far, lod);
    [branch] if (mix > 0) { q = lerp(q, Swirl.SampleLevel(K.Tri, at.zw, lod), mix); r = lerp(r, Swirl.SampleLevel(K.Tri, at.zw + float2(dot(flat, a2), dot(flat, b2)) * far, lod), mix); }
    float f = Weight[i + 2] * wild * lerp(1, calm, Ease[i + 2]); tone += (q.r - .5) * f; hue += (q.g - .5) * f; bump += (q.a - .5) * f; fold += i ? 0 : q.a - .5; lean += (q.r + q.b * .8 - r.r - r.b * .8) * f * exp2(-max(lod - 3, 0) * .6);
    carried += (a1 * (q.r - .5) + b1 * (q.g - .5)) * .0012;
}
// Seen from near by, the deck itself is billows of cloud, big and small.
float close = D.Seen(1500, fw); [branch] if (close > 0)
{
    float2 q = D.Tile(Puff, K.Tri, n, 95, max(fw, .00002)).rg, r = D.Tile(Puff, K.Tri, n + flat * max(fw * 2, .00008), 95, max(fw, .00002)).rg, q2 = D.Tile(Puff, K.Tri, n.zxy + .1 * carried, 610, fw).rg, r2 = D.Tile(Puff, K.Tri, (n + flat * max(fw * 2, .000012)).zxy + .1 * carried, 610, fw).rg;
    float2 soft = float2(.8, .2) * (.6 + .8 * saturate(fold + .5)); tone = tone * (1 - .15 * close) + (dot(q - .5, soft) * .15 + dot(q2 - .5, soft) * .10) * close; lean = lean * (1 - .3 * close) + (dot(q - r, soft) * .35 + dot(q2 - r2, soft) * .08) * close;
}
float3 warm = lerp(dark, pale, saturate(.5 + hue * 1.5)); col *= exp(tone * 1.15); col = lerp(col, warm * (dot(col, .3333) / max(dot(warm, .3333), .01)), saturate(abs(hue) * 1.3) * (1 - polar) * .7);
// Towers of fresh white cloud boil up where the deck is high and the wind folds: real heights, met along the line of sight.
float pop = 0, shade = 1, near = D.Seen(2400, fw) * smoothstep(-.10, -.04, m); [branch] if (near > 0)
{
    FTowers W; W.D = D; W.Puff = Puff; W.Tri = K.Tri; W.Lack = lerp(.74, .22, smoothstep(-.40, .40, fold * .45 + (zone - .5) * .3 + D.Noise(n * 26).x * .35 + D.Noise(n * 90).x * .22)) + .20 * (1 - min(torn, 1));
    {
        const float Tallest = .00030; float3 slide = (rd + n * facing) / max(facing, .12) * Tallest, p = n; float h = 0, top = 1, low = 1, over = 0; const int N = 8; bool hit = false;
        [loop] for (int i = 1; i <= N; i++) { low = 1 - (float)i / N; over = W.Height(n - slide * low, max(fw, length(slide) / N * .3), low) - low; if (over > 0) { hit = true; break; } top = low; }
        [branch] if (hit) { [loop] for (int i = 0; i < 3; i++) { float mid = (low + top) * .5; if (W.Height(n - slide * mid, max(fw, length(slide) / N * .1), mid) > mid) low = mid; else top = mid; } p = n - slide * (low + top) * .5; }
        h = W.Height(p, fw, low); pop = smoothstep(0, .34, h) * near; float climb = max(m, .06) / max(fl, .06), sum = 0;
        [loop] for (int i = 0; i < 4; i++) { float d = (i + .6) * (i + .6) * .00005; sum = max(sum, (W.Height(p + flat * d, max(fw, d * .25), h) - h) * Tallest - d * climb * .7); }
        shade = 1 - .62 * saturate(sum * 6000) * near; float side = W.Height(p + flat * max(fw * 3, .00003), fw * 1.5, h) - h; lean = lerp(lean * (1 - .5 * near), -side * 1.1, pop * .8);
        float3 crown = lerp(pale, max(max(pale.r, pale.g), pale.b), .55); col = lerp(col, lerp(lerp(col, crown, .16 + .3 * h), crown, zone * .8) * (.92 + .42 * h), pop * .9);
    }
}
// High wisps of frozen methane: bright streaks along the wind, above everything else, with a shadow beside them.
float wisp = 0; [branch] if (own.x > .2)
{
    float2 k = float2(5, 9); float belt = smoothstep(.50, .78, D.Line(asin(n.z) * 6.5 + own.z * 3) + .22 * D.Noise(n * float3(2.3, 2.3, 7) + own.z).x), lod = log2(max(fw * 9 * 652, 1)); float2 e = toSun * .004 / max(length(toSun), 1e-4);
    float q = Puff.SampleLevel(K.Tri, u * k + w * .05, lod).b + .18 * tone, r = Puff.SampleLevel(K.Tri, (u + e) * k + w * .05, lod).b + .18 * tone;
    wisp = belt * smoothstep(.56, .95, q + .10 * (Puff.SampleLevel(K.Tri, u * k * 9 + w * .3, log2(max(fw * 81 * 652, 1))).b - .5)) * own.x; col *= 1 - .35 * belt * smoothstep(.56, .95, r) * own.x * (1 - wisp);
}
float3 sun = K.Sunlight(0, m); if (RingOn > .5) sun *= K.RingShade(n, S, RingSeed);
float slope = dot(E * A.z + N * B.z, flat) * -.006; slope = slope / (1 + abs(slope) * 2) + lean * 1.5; float lit = saturate((m + fl * slope) / (1 + .4 * abs(slope))) * smoothstep(-.03, .05, m); lit = lerp(lit, saturate(m), .25);
float3 sky = K.Bounced * .05 * smoothstep(-.14, .4, m); lit *= shade; float3 C = col / 3.14159 * (sun * lit * (1 + .3 * bump) + sky); C = lerp(C, .90 / 3.14159 * (sun * lit + sky), wisp);
// The night side: storms far below light up the clouds from inside.
[branch] if (m < .02)
{
    float3 glow = 0; float3 pl = n * 21, ip = floor(pl);
    [loop] for (int j = 0; j < 8; j++)
    {
        float3 q = ip + float3(j & 1, (j >> 1) & 1, j >> 2); float h = D.Hash(dot(q, float3(1, 7.3, 57.7)) + own.z), h2 = D.Hash(h * 91 + 3), h3 = D.Hash(h * 57 + 11); if (h < .6) continue;
        float3 at = normalize(q + float3(h2, h3, h * 2 - 1) * .8 + .1); float t = View.GameTime * (.35 + .5 * h3) + h2 * 19, beat = D.Hash(floor(t) + h * 77), f = frac(t); if (beat < .945) continue;
        float d = length(n - at) * 21, flash = (exp(-f * 16) + .7 * exp(-abs(f - .11) * 50) + .5 * exp(-abs(f - .19) * 60)) * (.3 + beat);
        glow += float3(.62, .74, 1) * flash * (exp(-d * d * 30) + .22 * exp(-d * d * 7)) * saturate(1.4 - d);
    }
    C += glow * (.45 + 2.2 * max(tone + .22, 0)) * .055 * wild * smoothstep(.02, -.08, m) * Lights / SunTint;
}
C += col * .0006 / SunTint; Alpha = 1; return (C * T + I) * SunPower * SunTint;
