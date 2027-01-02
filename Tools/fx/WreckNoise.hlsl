// Put in front of the other wreck shaders: cheap 3D noise and the colour of hot matter.
struct WreckKit
{
    float4 h(float4 x, float4 y, float z)
    {
        x = frac(x * .1031); y = frac(y * .1031); z = frac(z * .1031);
        float4 m = x * (z + 31.32) + y * (y + 31.32) + z * (x + 31.32);
        return frac((x + y + m + m) * (z + m));
    }
    float n(float3 p)
    {
        float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
        float4 x = i.x + float4(0, 1, 0, 1), y = i.y + float4(0, 0, 1, 1);
        float4 a = lerp(h(x, y, i.z), h(x, y, i.z + 1), f.z);
        float2 b = lerp(a.xy, a.zw, f.y);
        return lerp(b.x, b.y, f.x);
    }
    float f(float3 p) { return n(p) * .55 + n(p * 2.17 + 5.3) * .29 + n(p * 4.6 + 11.7) * .16; }
    float3 v(float3 p) { return float3(n(p), n(p + 17.3), n(p + 41.9)) - .5; }          // a push in some direction, to fold patterns
    float fold(float3 p)                                                               // thin bright folds with dark gaps, like torn gas
    {
        float a = 1 - abs(n(p) * 2 - 1), b = 1 - abs(n(p * 2.3 + 5.3) * 2 - 1), c = 1 - abs(n(p * 5.1 + 11.7) * 2 - 1);
        return a * a * .52 + b * b * .31 + c * c * .17;
    }
    // Colour of matter at t thousand kelvin, brightness left out.
    float3 tone(float t)
    {
        float3 l = float3(.61, .55, .465), c = float3(11.84, 19.87, 46.0) * exp(-14.388 / (l * clamp(t, .7, 9)));
        return c / dot(c, float3(.2126, .7152, .0722));
    }
    // Light of hot metal. It falls more gently than nature's, so a cooling edge stays visible as long
    // as it would to a camera that adapts.
    float3 hot(float t) { return tone(t) * pow(max(t, 0) / 2.6, 5) * smoothstep(.62, 1.0, t); }
    // Light of hot gas: held below the point where everything turns white, and out before it looks like brown smoke.
    float3 fire(float t) { float b = t / 2.6; b *= b * b; return lerp(tone(t), 1, .38 * saturate(t - 1.3)) * b * b / (1 + b * b * .10) * smoothstep(1.1, 2.1, t); }
};
WreckKit K;
