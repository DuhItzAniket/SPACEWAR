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
    // Gullies that run down a slope. across: direction along the hillside. Returns height -1..1 and its slope.
    // Each corner of the grid carries its own wave, blended, so neighbouring gullies meet and branch.
    float4 Gully(float3 p, float3 across)
    {
        float3 i = floor(p), f = p - i, u = f * f * (3 - 2 * f); int3 q = int3(i); float v = 0, s = 0;
        uint4 h = asuint(q.x + int4(0, 1, 0, 1)) * 0x8DA6B343u ^ asuint(q.y + int4(0, 0, 1, 1)) * 0xD8163841u; float4 w = float4((1 - u.x) * (1 - u.y), u.x * (1 - u.y), (1 - u.x) * u.y, u.x * u.y);
        float4 along = float4(f.x, f.x - 1, f.x, f.x - 1) * across.x + float4(f.y, f.y, f.y - 1, f.y - 1) * across.y;
        [unroll] for (int z = 0; z < 2; z++)
        {
            uint4 k = h ^ asuint(q.z + z) * 0xCB1AB31Fu; k ^= k >> 15; k *= 0x2C1B3C6Du; k ^= k >> 13; k *= 0x297A2D39u;
            float4 a = along + (f.z - z) * across.z + float4(k >> 16) / 65536., x = frac(a) - .5, y = frac(a + .25) - .5, sn = x * (16 * abs(x) - 8), cs = y * (16 * abs(y) - 8), m = w * (z ? u.z : 1 - u.z); v += dot(m, cs); s += dot(m, sn);
        }
        return float4(v, -s * 6.2831853 * across);
    }
    // Round heaps of uneven size packed side by side and melted into each other, like cumulus from above: height about -1..1 and
    // its slope. Each heap ends before the next row of the grid begins, so there are no seams between cells.
    float4 Heaps(float3 p)
    {
        p = float3(dot(p, float3(.36, .48, -.8)), dot(p, float3(-.8, .6, 0)), dot(p, float3(.48, .64, .6))); // the grid leans, so its rows do not show
        float3 i = floor(p), f = p - i; int3 q = int3(i); float sum = 1e-4; float3 to = 0;
        uint4 h = asuint(q.x + int4(0, 1, 0, 1)) * 0x8DA6B343u ^ asuint(q.y + int4(0, 0, 1, 1)) * 0xD8163841u;
        [unroll] for (int z = 0; z < 2; z++)
        {
            uint4 k = h ^ asuint(q.z + z) * 0xCB1AB31Fu; k ^= k >> 15; k *= 0x2C1B3C6Du; k ^= k >> 13; k *= 0x297A2D39u; k ^= k >> 16;
            float4 x = float4(0, 1, 0, 1) + (float4(k & 255u) / 255 - .5) * .6 - f.x, y = float4(0, 0, 1, 1) + (float4((k >> 8) & 255u) / 255 - .5) * .6 - f.y, w = z + (float4((k >> 16) & 255u) / 255 - .5) * .6 - f.z;
            float4 tall = .3 + .7 * float4(k >> 24) / 255, b = max(1 - (x * x + y * y + w * w) * 2.04, 0) * tall, c = b * b * b; sum += dot(c, b); c *= tall; to += float3(dot(c, x), dot(c, y), dot(c, w));
        }
        float v = sqrt(sqrt(sum)); to *= 4.08 / (v * v * v) * 2.6;
        return float4(v * 2.6 - 1.25, to.x * float3(.36, .48, -.8) + to.y * float3(-.8, .6, 0) + to.z * float3(.48, .64, .6));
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

    float Hash(float p) { return frac(sin(p * 127.1) * 43758.5453); }
    float Line(float p) { float i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(Hash(i), Hash(i + 1), f); }
    // Ring thickness (optical depth seen from straight above) at distance r. fw blurs the finest bands away.
    float2 Ring(float r, float fw, float seed)
    {
        float u = (r - 1.38) / .97; if (u <= 0 || u >= 1) return 0;
        float f = .5 * Line(r * 22 + seed) + .3 * lerp(.5, Line(r * 71 + seed), saturate(1.5 - fw * 71)) + .2 * lerp(.5, Line(r * 240 + seed), saturate(1.5 - fw * 240));
        f += .16 * (Line(r * 900 + seed) - .5) * saturate(1.5 - fw * 900) + .12 * (Line(r * 3700 + seed) - .5) * saturate(1.5 - fw * 3700);
        float e = max(fw * .6, .006), gap = smoothstep(.02, .02 + e * 2.5, abs(u - .62)) * smoothstep(.006, .006 + e, abs(u - .86));
        return float2(saturate(f * 1.5 - .18) * smoothstep(0, .05, u) * smoothstep(1, .95, u) * gap, f);
    }
};
FDetail D;
