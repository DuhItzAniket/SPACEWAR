// A ball of gas thrown outward in vacuum, marched through its real volume. Every part keeps the speed
// it got, so the pattern only grows: it stretches into rays, thins with size and is gone.
// Eye is the camera in ball radii. SceneZ and PixelZ stop the march at solid things inside the gas.
Alpha = 0;
float3 wall = L / 100.0, d = wall - Eye; float wide = length(d); d /= wide;
if (dot(wall, d) <= 0 || Density <= 0) return 0;      // draw the far side only, so it also works from inside
float b = dot(Eye, d), q = b * b - dot(Eye, Eye) + 1;
if (q <= 0) return 0;
q = sqrt(q); float t0 = max(-b - q, 0), t1 = min(-b + q, wide * SceneZ / PixelZ);
if (t1 <= t0) return 0;
float3 S = normalize(SunDir); float mu = dot(d, S);
float phase = .62 + .38 * mu * mu + .9 * pow(saturate(.5 + .5 * mu), 6);
const int N = 16; float dt = (t1 - t0) / N;
float t = t0 + dt * frac(52.9829 * frac(dot(Spot + Frame * 5.588, float2(.06711056, .00583715))));
float3 light = 0; float T = 1;
for (int i = 0; i < N; i++, t += dt)
{
    float3 p = Eye + d * t; float r = length(p); float3 n = p / max(r, 1e-3);
    float3 push = K.v(p * 2.1 + Seed * 7.13);                                         // parts that got more speed than their neighbours
    float reach = .26 + .74 * smoothstep(.20, .80, K.n(n * 2.7 + push * .9 + Seed * 3.1) * .6 + K.n(n * 7.3 + push * 1.6 + Seed) * .4);
    float x = r / reach;
    if (x >= 1) continue;
    float3 flow = lerp(p * 5.0 / (.62 + r), p * 3.3 / (.75 + r * .5), Dust) + push * lerp(2.1, .9, Dust) + Seed * 11.7;    // drawn out away from the centre
    float knot = Dust > .5 ? K.f(flow * 1.5) * .62 + K.fold(flow * 1.9) * .46 : K.fold(flow);
    float body = (1 - x) * (1 - x) * (1 + 2 * x) * lerp(1, smoothstep(0, .6, x) + .10, Age * .8);
    float dens = Density * body * pow(saturate(knot * 2.0 - .52), 2) * 5;
    float a = 1 - exp(-dens * dt); if (a < 1e-4) continue;
    float in1 = dot(p, S), out1 = sqrt(saturate(in1 * in1 + 1 - r * r)) - in1;
    float shade = exp(-Density * out1 * lerp(.30, .62, Dust) * (1 - .55 * x));
    float temp = Temp * (1.12 - .45 * x) * (.62 + .80 * knot);
    float3 glow = K.fire(temp) * 6.5;
    float3 lit = lerp(float3(.30, .36, .42), float3(.52, .48, .43), Dust) * SunPower * (shade * phase + .035);
    light += T * a * (glow + lit); T *= 1 - a;
    if (T < .01) break;
}
Alpha = 1 - T;
return light;
