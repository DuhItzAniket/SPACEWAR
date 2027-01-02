// What a slug at 4 km/s leaves behind: metal stripped off the rails, ionised, in a line as thin as
// wire. It is there at once, then breaks into knots and goes dark within half a second.
// Same quad layout as the laser. Age is counted from the shot; further along the line it is younger.
struct H
{
    float h(float p) { p = frac(p * .1031); p *= p + 33.33; p *= p + p; return frac(p); }
    float n(float p) { float i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(h(i), h(i + 1), f); }
};
H K;
float u = saturate(L.y * .01 + .5);
float s = lerp(S0, S1, u);
float a = max(Age - s / 4000., 0);
float w = max(lerp(W0, W1, u), .001);
float z = L.z * .02 / w;

// Knots are counted in screen-sized steps near the gun and in metres further out.
float c = s * Knots + Seed * 91;
float knot = K.n(c) * .55 + K.n(c * 2.7) * .30 + K.n(c * 6.1) * .15;
float drift = (K.n(c * .6 + 40) - .5) * 1.5 * saturate(a * 2.4);
z -= drift;
float x = abs(z);
float left = smoothstep(a * 2.3 - .30, a * 2.3 + .06, knot);

float thin = .045 + a * .22;
float core = exp(-x * x / (thin * thin));
float halo = pow(saturate(1 - x), 4);
float hot = exp(-a * 15);
float cool = exp(-a * 6.5) * saturate((.52 - a) * 6);
float3 light = lerp(Tint, float3(1, 1, 1), .75) * core * 130 * hot + Tint * core * 15 * cool + Tint * halo * (2.4 * hot + .28 * cool);
return light * left * Power * saturate((1 - abs(L.z) * .02) * 8);
