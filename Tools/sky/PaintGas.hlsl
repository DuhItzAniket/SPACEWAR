#include "PlanetDetail.hlsl"
// Paints the clouds of a giant planet by stirring them: every point is followed back against the wind, through the jets that
// blow east and west, the eddies between them and the great storms, to the place its cloud came from. Own work.
// Pass 0: colour. Pass 1: where the cloud came from (east, north, in half radians, 0.5 is here), and how high the deck stands.
// Top row of pass 0: belts, zones, storms, (wisps, family, seed). Shape: bands from pole to pole, storms, how torn, size of the great storm.
if (Pass < .5 && UV.y < 1. / 2048) return UV.x < .25 ? Deep : UV.x < .5 ? Shallow : UV.x < .75 ? Arid : float3(Ice, Sea, Seed);
struct FGas
{
    FDetail D; float S, B;
    // 0 in the middle of a dark belt, 1 in the middle of a bright zone. Widths are uneven, north and south differ.
    float Warped(float l) { return l + (.75 * (D.Line(l * 3.1 + S * 1.7) - .5) + .35 * (D.Line(l * 7.7 + S * 2.9 + 9) - .5)) * 2.2 / B * smoothstep(.02, .2, abs(l)); }
    float Zone(float l) { float z = .5 + .5 * cos(Warped(l) * B); return smoothstep(.22, .78, z + .30 * (D.Line(l * 5.3 + S) - .5)); }
    float Wind(float l) { return sin(Warped(l) * B) * (.55 + .9 * D.Line(l * 4.1 + S * 4)) * (1 - .6 * smoothstep(.9, 1.3, abs(l))) + .8 * exp(-l * l / .012); }
    // Storm number i: its place, size (radians), and which way it turns.
    void Storm(int i, float big, out float3 c, out float r, out float w)
    {
        float a = D.Hash(i * 3.7 + S), b = D.Hash(i * 5.1 + S * 2), e = D.Hash(i * 7.3 + S * 3), l;
        if (i == 0 && big > 0) { l = (e < .7 ? -1 : 1) * (.30 + .18 * b); r = big; }
        else { l = (a * 2 - 1) * 1.05; l += sign(l) * .12; r = .012 + .036 * b * b * b + .010 * e; }
        float lon = a * 91.7 + i * 2.399; c = float3(cos(lon) * cos(l), sin(lon) * cos(l), sin(l)); w = l > 0 ? -1 : 1; if (i > 0 && e > .72) w = -w;
    }
};
FGas G; G.D = D; G.S = Seed; G.B = Shape.x; float torn = Shape.z; const int Storms = int(Shape.y) + 1;
float lon = (UV.x - .5) * 6.2831853, lat = (.5 - UV.y) * 3.14159265; float3 n = float3(-cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat)), p = n;
const int Steps = 44; float rough = step(.5, Pass); // the second map has to be smooth, much finer things are carried by it
 float polar = smoothstep(.85, 1.15, abs(lat));
[loop] for (int k = 0; k < Steps; k++)
{
    float l = asin(clamp(p.z, -1, 1)), c = max(length(p.xy), .01); float3 E = float3(p.y, -p.x, 0) / c, v = E * G.Wind(l) * .105 * c; // E: the way longitude grows on the map
    float stir = torn * lerp(lerp(.9, .30, G.Zone(l)), .9, polar); float3 squash = lerp(float3(1, 1, 2.3), 1, polar);
    float3 g1 = D.Noise(p * 7 * squash + Seed).yzw * squash, g2 = D.Noise(p * 19 * squash + Seed * 2).yzw * squash, g3 = D.Noise(p * 47 * squash + Seed * 3).yzw * squash;
    v += cross(p, g1 * .030 + g2 * .0155 * (1 - .4 * rough) + g3 * .0065 * (1 - rough)) * stir;
    [loop] for (int i = 0; i < Storms; i++)
    {
        float3 q; float r, w; G.Storm(i, Shape.w, q, r, w); float3 o = p - q; float far = dot(o, o); if (far > r * r * 30 || r <= 0) continue;
        float3 Eq = normalize(float3(q.y, -q.x, 0)), Nq = cross(Eq, q); Nq *= Nq.z < 0 ? -1 : 1; float x = dot(o, Eq) / 1.55, y = dot(o, Nq), a2 = (x * x + y * y) / (r * r);
        float ring = exp(-a2 * .8); v = lerp(v, 0, ring * .93); v += (Eq * y * 1.55 - Nq * x) * w * ring * 4.6;
    }
    p = normalize(p - v / Steps);
}
// Where it came from, in the map's own directions.
float cn = max(length(n.xy), .02); float3 En = float3(n.y, -n.x, 0) / cn, Nn = cross(En, n); Nn *= Nn.z < 0 ? -1 : 1; float3 from = p - n; float2 away = float2(dot(from, En), dot(from, Nn));
float l = asin(clamp(p.z, -1, 1)), zone = G.Zone(l), fine = .5 * D.Line(l * 46 + Seed) + .3 * D.Line(l * 120 + Seed * 2) + .2 * D.Line(l * 310 + Seed * 3);
float3 sq = float3(1, 1, 3); float cloudy = D.Noise(p * 5 * sq + 31 + Seed).x * .5 + D.Noise(p * 13 * sq + 7 + Seed).x * .3 + D.Noise(p * 37 * sq + 3).x * .2;
zone = saturate(zone + (fine - .5) * .55 + cloudy * .42 * torn); float high = zone;
float3 col = lerp(Deep, Shallow, zone), other = D.Line(l * 2.3 + Seed * 5) - .5; col *= 1 + other * float3(.16, .02, -.18); // neighbouring bands are not quite the same colour
float lane = exp(-pow((G.Zone(l) - .5) / .16, 2)) * smoothstep(.45, .9, D.Line(l * 9 + Seed * 7)); col = lerp(col, Rock, lane * .45 * (.4 + .6 * torn));
col = lerp(col, Lush * (.82 + .36 * fine + .30 * cloudy), smoothstep(.72, 1.15, abs(l) + .10 * cloudy) * .9);
[loop] for (int i = 0; i < Storms; i++)
{
    float3 q; float r, w; G.Storm(i, Shape.w, q, r, w); if (r <= 0) continue; float3 o = n - q; if (dot(o, o) > r * r * 12) continue;
    float3 Eq = normalize(float3(q.y, -q.x, 0)); float x = dot(o, Eq) / 1.55, y = length(o - Eq * dot(o, Eq)), a = sqrt(x * x + y * y) / r, kind = D.Hash(i * 11.3 + Seed);
    a += .10 * D.Noise(p * 30 + i).x; bool great = i == 0 && Shape.w > 0; float in1 = smoothstep(1.02, .72, a), rim = smoothstep(.75, .98, a) * smoothstep(1.5, 1.05, a);
    float3 heart = great ? Arid * (.85 + .35 * fine + .4 * cloudy) : kind < .68 ? Shallow * 1.10 : lerp(Deep, Rock, .5);
    col = lerp(col, heart, in1 * .92); col = lerp(col, great ? Shallow * 1.05 : lerp(Deep, Shallow, .35), rim * (great ? .8 : .45)); high = lerp(high, great ? 1.25 : kind < .68 ? 1.1 : .2, in1); high = lerp(high, .35, rim * .5);
}
if (Pass > .5) return float3(saturate(away * 2 + .5), saturate(high * .7 + .05));
return max(col, .002);
