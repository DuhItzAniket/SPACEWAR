// Shared by every jump shader: noise and the two colours of the passage. Pasted in front of each of them.
struct JumpKit
{
    float3 h3(float3 p) { p = frac(p * float3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return frac((p.xxy + p.yxx) * p.zyx); }
    // Gradient noise, about -1 to 1. Its zero lines are clean curves, which is what the threads are made of.
    // One whole-number hash per corner gives all three parts of the slope, which keeps six layers of it cheap.
    float g(uint k, float3 f) { k = (k ^ (k >> 15)) * 0x2C1B3C6Du; return dot(float3(k & 1023, (k >> 11) & 1023, k >> 22) * (2. / 1023) - 1, f); }
    float n(float3 p)
    {
        float3 i = floor(p), f = p - i, w = f * f * f * (f * (f * 6 - 15) + 10), e = f - 1;
        uint3 a = uint3(int3(i)) * uint3(0x8DA6B343u, 0xD8163841u, 0xCB1AB31Fu), b = a + uint3(0x8DA6B343u, 0xD8163841u, 0xCB1AB31Fu);
        uint p00 = a.y ^ a.z, p10 = b.y ^ a.z, p01 = a.y ^ b.z, p11 = b.y ^ b.z;
        float4 near1 = float4(g(a.x ^ p00, f), g(a.x ^ p10, float3(f.x, e.y, f.z)), g(a.x ^ p01, float3(f.xy, e.z)), g(a.x ^ p11, float3(f.x, e.yz)));
        float4 far1 = float4(g(b.x ^ p00, float3(e.x, f.yz)), g(b.x ^ p10, float3(e.xy, f.z)), g(b.x ^ p01, float3(e.x, f.y, e.z)), g(b.x ^ p11, e));
        float4 m = lerp(near1, far1, w.x); m.xy = lerp(m.xz, m.yw, w.y);
        return 1.5 * lerp(m.x, m.y, w.z);
    }
    float2 turn(float2 v, float a) { float s, c; sincos(a, s, c); return float2(v.x * c - v.y * s, v.x * s + v.y * c); }
    // Light from ahead arrives bluer, light from behind redder. side: 1 straight ahead, -1 straight behind.
    float3 shift(float side) { return side > 0 ? lerp(1, float3(.52, .78, 1.28), side) : lerp(1, float3(1.15, .66, .42), -side); }
    // A line of width w where v crosses zero; px is the size of a pixel in the same units. Thin lines dim instead of flickering.
    float thread(float v, float w, float px) { float s = max(w, px); v /= s; return exp(-v * v) * w / s; }
};
JumpKit K;
