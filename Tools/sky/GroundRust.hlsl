// What dry ground looks like: dust on the flats, dark sand in dunes, bare rock in beds on the walls, worn valleys, craters.
float rough = saturate(v.z), rift = saturate(-v.z), wall, steep; float3 L1, L2, L3; float4 q1 = Q.Laid(Land, n, 30, fw, L1), q2 = Q.Laid(Land, n.zxy, 230, fw, L2), q3 = Q.Laid(Crater, n, 52, fw, L3); L2 = L2.yzx;
float few = (1 - .8 * rift) * Shape.z; G = G * 1.5 + L1 * 1.9 * max(rough, .35) * (1 - rift) + L2 * (.45 + .9 * rough + .8 * rift) * .8 + L3 * .85 * few;
[branch] if (D.Seen(700 * 20, fw) > 0) { float3 L4; float4 q4 = Q.Laid(Crater, n.yzx, 700, fw, L4); G += L4.zxy * .55 * few * D.Seen(700 * 20, fw); col *= 1 + (q4.w - .36) * .5 * few; }
// The canyon walls: as steep as the picture of the valleys makes them, in beds of harder and softer rock.
float cut = 0; [branch] if (rift > .02)
{
    cut = Q.Cut(rift, q1.z, wall); float c = rift + (q1.z - .22) * -.9 * smoothstep(0, .25, rift) * (1 - .6 * rift), x = saturate((c - .20) / .16), y = saturate((c - .50) / .16); float3 w = gz * -1 - L1 * 1800 * smoothstep(0, .25, rift) * (1 - .6 * rift);
    w *= -.0017 * 37.5 * (.62 * x * (1 - x) + .38 * y * (1 - y)); G += w / (1 + .85 * length(w));
}
G -= n * dot(G, n); steep = length(G); float here = Q.Raise(exp2(v.x * 20)) - .0017 * cut, soil = (D.Tile(Puff, K.Tri, n, 11, fw).b - .5) * (1 - smoothstep(.0001, .0005, fw)), clod = D.Tile(Puff, K.Tri, n.yzx, 90, fw).g - .5, dark = saturate(1 - dot(col, 1) * 1.9);
// Dunes: long ridges where dark sand has gathered, on plains and on canyon floors.
float sand = saturate(dark * 1.4 + smoothstep(.62, .9, cut) * .8 - rough * 1.6 - steep * 1.5) * D.Seen(900, fw); [branch] if (sand > .02)
{
    float3 ta = normalize(cross(n, float3(.3, .2, 1))), tb = cross(n, ta); const float hop = .000012; float d0 = D.Tile(Puff, K.Tri, n, 40, fw).a, d1 = D.Tile(Puff, K.Tri, n + ta * hop, 40, fw).a - d0, d2 = D.Tile(Puff, K.Tri, n + tb * hop, 40, fw).a - d0;
    G = lerp(G, G * .4 + (ta * d1 + tb * d2) * (.00005 / hop), sand); col *= 1 + (d0 - .4) * .5 * sand;
}
float3 nb = normalize(n - G); float beds = .5 + .5 * sin(here * 42000 + soil * 5) * .6 + .5 * sin(here * 15000 + 2) * .4, bare = smoothstep(.24, .7, steep) * D.Seen(300, fw);
col *= 1 + soil * .55 + clod * .34; col *= (1 - .55 * saturate(q1.w - .22) * (1 - rift)); col *= lerp(1, .80 + .35 * q1.z * 3, .5 * rough); col = lerp(col, rock * lerp(.75, 1.9, beds), bare * .8); col = lerp(col, col * .62, smoothstep(.7, 1, cut) * (1 - bare) * .6);
col *= 1 + (q3.w - .36) * .9 * few; col = lerp(col, float3(.66, .66, .67), smoothstep(.55, .9, q1.z) * smoothstep(.55, .8, abs(n.z)) * .5);
sky = K.Bounced * .9 * AirDensity * Air * smoothstep(-.14, .4, m) * (1 - .4 * cut);
[branch] if (Lights > 0 && m < .03)
{
    // Few towns, in the canyons and on the plains, far apart.
    float3 w = n + D.Noise(n * 330).yzw * .0002; float town = smoothstep(.25, .5, D.Noise(n * 7 + 40).x + .25 * D.Noise(n * 31).x + rift * .4) * (1 - rough), speck = lerp(1, .3 + 6 * D.Towns(w * 5200 + 1, 26), D.Seen(3600, fw));
    lights = lerp(float3(1, .60, .28), float3(1, .86, .68), .4) * town * (1.8 * D.Towns(w * 150, 60) + .5 * D.Towns(w * 520 + 3, 34)) * speck * (1 - smoothstep(-.16, .03, m)) * Lights * .30 / SunTint * 3.14159 / 3.14159;
}
