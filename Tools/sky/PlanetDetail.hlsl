// Shared by Planet.hlsl and Ring.hlsl (the importer pastes this text in where they say include). Own work.
// Lengths are planet radii. fw is the width of one pixel on the surface.
struct FDetail
{
    // Simplex noise, -1..1 in x, its slope in yzw. Four corners instead of eight, and no grid to be seen.
    float4 Noise(float3 p)
    {
        float3 i = floor(p + dot(p, 1. / 3)), a = p - i + dot(i, 1. / 6);
        float3 g = step(a.yzx, a.xyz), l = 1 - g, i1 = min(g.xyz, l.zxy), i2 = max(g.xyz, l.zxy);
        float3 b = a - i1 + 1. / 6, c = a - i2 + 1. / 3, d = a - .5;
        int3 q = int3(i);
        uint4 h = asuint(q.x + int4(0, i1.x, i2.x, 1)) * 0x8DA6B343u ^ asuint(q.y + int4(0, i1.y, i2.y, 1)) * 0xD8163841u ^ asuint(q.z + int4(0, i1.z, i2.z, 1)) * 0xCB1AB31Fu;
        h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 13; h *= 0x297A2D39u; h ^= h >> 16;
        float4 gx = float4(h & 1023u) / 511.5 - 1, gy = float4((h >> 10) & 1023u) / 511.5 - 1, gz = float4((h >> 20) & 1023u) / 511.5 - 1;
        float4 w = max(.5 - float4(dot(a, a), dot(b, b), dot(c, c), dot(d, d)), 0), w2 = w * w, w4 = w2 * w2;
        float4 t = float4(a.x, b.x, c.x, d.x) * gx + float4(a.y, b.y, c.y, d.y) * gy + float4(a.z, b.z, c.z, d.z) * gz, k = -8 * w2 * w * t;
        return 62 * float4(dot(w4, t), dot(w4, gx) + dot(k, float4(a.x, b.x, c.x, d.x)), dot(w4, gy) + dot(k, float4(a.y, b.y, c.y, d.y)), dot(w4, gz) + dot(k, float4(a.z, b.z, c.z, d.z)));
    }
    // Lays a square picture on the globe in patches, each turned and shifted its own way, so it never repeats. p: place times
    // patches per radius. Two patches meet at any place: uv of both, their sides A and B in space, and how much of the second one to take.
    void Lay(float3 p, out float4 uv, out float3 a1, out float3 b1, out float3 a2, out float3 b2, out float mix)
    {
        float3 i = floor(p + dot(p, 1. / 3)), a = p - i + dot(i, 1. / 6);
        float3 g = step(a.yzx, a.xyz), l = 1 - g, i1 = min(g.xyz, l.zxy), i2 = max(g.xyz, l.zxy), q0 = i, q1 = i, o0 = a, o1 = a; float w0 = 0, w1 = 0, w2 = 0;
        [unroll] for (int k = 0; k < 4; k++)
        {
            float3 c = k == 0 ? float3(0, 0, 0) : k == 1 ? i1 : k == 2 ? i2 : float3(1, 1, 1), o = a - c + k / 6.; float w = max(.6 - dot(o, o), 0); w *= w;
            if (w > w0) { w2 = w1; w1 = w0; q1 = q0; o1 = o0; w0 = w; q0 = i + c; o0 = o; } else if (w > w1) { w2 = w1; w1 = w; q1 = i + c; o1 = o; } else w2 = max(w2, w);
        }
        mix = saturate((w1 - w2) / max(w0 + w1 - 2 * w2, 1e-5)); mix = smoothstep(.22, .5, mix) * .5;
        Side(q0, p - o0, a1, b1, uv.xy); uv.xy += float2(dot(o0, a1), dot(o0, b1)); Side(q1, p - o1, a2, b2, uv.zw); uv.zw += float2(dot(o1, a2), dot(o1, b2));
    }
    // The same for pictures with real heights, which must not jump anywhere: all patches that meet here, each with its weight.
    void Patches(float3 p, out float4 w, out float3 q[4], out float3 o[4])
    {
        float3 i = floor(p + dot(p, 1. / 3)), a = p - i + dot(i, 1. / 6);
        float3 g = step(a.yzx, a.xyz), l = 1 - g; q[0] = 0; q[1] = min(g.xyz, l.zxy); q[2] = max(g.xyz, l.zxy); q[3] = 1;
        o[0] = a; o[1] = a - q[1] + 1. / 6; o[2] = a - q[2] + 1. / 3; o[3] = a - .5; q[0] += i; q[1] += i; q[2] += i; q[3] += i;
        w = max(1 - 2 * float4(dot(o[0], o[0]), dot(o[1], o[1]), dot(o[2], o[2]), dot(o[3], o[3])), 0); w *= w; w *= w; w *= w;
        w = max(w - max(max(w.x, w.y), max(w.z, w.w)) * .03, 0); w /= dot(w, 1);
    }
    void Side(float3 q, float3 at, out float3 a, out float3 b, out float2 shift)
    {
        int3 i = int3(q); uint h = asuint(i.x) * 0x8DA6B343u ^ asuint(i.y) * 0xD8163841u ^ asuint(i.z) * 0xCB1AB31Fu;
        h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 13; h *= 0x297A2D39u; h ^= h >> 16;
        float3 r = float3(h & 1023u, (h >> 10) & 1023u, (h >> 20) & 1023u) / 1023, n = normalize(at); a = normalize(cross(n, r - .5)); b = cross(n, a); shift = r.xy * 7;
    }
    // The six sides of a cube blown up into a ball: a cheap even map for patterns too fine for their repeats to be noticed.
    float2 Cube(float3 p, int k) { float3 q = k == 0 ? p.yzx : k == 1 ? p.zxy : p.xyz; float2 u = q.xy / q.z; return u * (1 - .2146 * u * u); }
    float4 Tile(Texture2D Map, SamplerState S, float3 p, float f, float wide)
    {
        float3 a = abs(p); int k = a.x > a.y ? (a.x > a.z ? 0 : 2) : (a.y > a.z ? 1 : 2), j = k == 0 ? (a.y > a.z ? 1 : 2) : k == 1 ? (a.x > a.z ? 0 : 2) : (a.x > a.y ? 0 : 1);
        float lod = log2(max(wide * f * 2048, 1)), gap = (k == 0 ? a.x : k == 1 ? a.y : a.z) - (j == 0 ? a.x : j == 1 ? a.y : a.z); float4 v = Map.SampleLevel(S, Cube(p, k) * f, lod);
        [branch] if (gap < .008) v = lerp(Map.SampleLevel(S, Cube(p, j) * f, lod), v, .5 + .5 * gap / .008);
        return v;
    }
    // Settlements of very unequal size: a few bright ones, many small ones.
    float Towns(float3 p, float tight)
    {
        float3 i = floor(p), f = p - i; int3 q = int3(i); float sum = 0;
        uint4 h = asuint(q.x + int4(0, 1, 0, 1)) * 0x8DA6B343u ^ asuint(q.y + int4(0, 0, 1, 1)) * 0xD8163841u;
        [unroll] for (int z = 0; z < 2; z++)
        {
            uint4 k = h ^ asuint(q.z + z) * 0xCB1AB31Fu; k ^= k >> 15; k *= 0x2C1B3C6Du; k ^= k >> 13; k *= 0x297A2D39u; k ^= k >> 16;
            float4 x = float4(0, 1, 0, 1) + (float4(k & 255u) / 255 - .5) * .5 - f.x, y = float4(0, 0, 1, 1) + (float4((k >> 8) & 255u) / 255 - .5) * .5 - f.y, w = z + (float4((k >> 16) & 255u) / 255 - .5) * .5 - f.z, r = float4(k >> 24) / 255;
            r *= r; r *= r; float4 d = x * x + y * y + w * w; sum += dot(r, (exp(-d * tight) + .12 * exp(-d * 9)) * saturate(2.4 - 4.3 * d));
        }
        return sum;
    }
    // How much of a pattern with this frequency may be shown: gone before it gets smaller than two pixels.
    float Seen(float f, float fw) { return saturate(1 / (f * fw) * .45 - 1); }

    float Hash(float p) { precise float a = p * 127.1; precise float v = sin(a) * 43758.5453; return frac(v); } // precise: the same for both who ask for one corner
    float Line(float p) { float i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(Hash(i), Hash(i + 1), f); }
    // Ring thickness (optical depth seen from straight above) at distance r. fw blurs the finest bands away.
    float2 Ring(float r, float fw, float seed)
    {
        float u = (r - 1.38) / .97; if (u <= 0 || u >= 1) return 0;
        float f = .5 * Line(r * 22 + seed) + .3 * lerp(.5, Line(r * 71 + seed), saturate(1.5 - fw * 71)) + .2 * lerp(.5, Line(r * 240 + seed), saturate(1.5 - fw * 240));
        f += .16 * (Line(r * 900 + seed) - .5) * saturate(1.5 - fw * 900) + .12 * (Line(r * 3700 + seed) - .5) * saturate(1.5 - fw * 3700);
        // Other seeds move the two gaps, and some rings are thin. The home ring has seed 3.
        float2 own = abs(seed - 3) < .01 ? 0 : float2(Hash(seed), Hash(seed + .5)) - float2(.73, .65), at = float2(.62, .86) + own * float2(.2, .1);
        float e = max(fw * .6, .006), gap = smoothstep(.02, .02 + e * 2.5, abs(u - at.x)) * smoothstep(.006, .006 + e, abs(u - at.y));
        return float2(saturate(f * 1.5 - .18 - .45 * max(own.y, 0)) * smoothstep(0, .05, u) * smoothstep(1, .95, u) * gap, f);
    }
};
FDetail D;
