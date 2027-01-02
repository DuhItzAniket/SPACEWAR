// What frozen ground looks like: snow with wind ridges, plates of ice with blue cracks between them, and bare peaks.
float rough = saturate(v.z), snow = saturate(-v.z), steep; float3 L0 = 0, L1, L2, L3; float4 q0 = 0, q1 = Q.Laid(Frost, n, 15, fw, L1), q2 = Q.Laid(Frost, n.yzx, 170, fw, L2), q3 = 0; L2 = L2.zxy; float shell = lerp(.55, 1, Shape.x), plain = 1 - .75 * snow;
[branch] if (rough > .02) { q0 = Q.Laid(Land, n, 30, fw, L0); G += L0 * 2.4 * rough; } G = G * 1.6 + L1 * 1.25 * shell * (1 - .8 * rough) * plain + L2 * .95 * (1 - .7 * rough) * plain;
[branch] if (D.Seen(2100 * 20, fw) > 0) { q3 = Q.Laid(Frost, n.zxy, 2100, fw, L3); G += L3.yzx * .6 * plain * D.Seen(2100 * 20, fw); }
// Wind ridges in the snow, all along one direction.
float ridge = (.2 + .8 * snow) * (1 - rough) * D.Seen(3000, fw); [branch] if (ridge > .15)
{
    float3 ta = normalize(cross(n, float3(.3, .2, 1))), tb = cross(n, ta); const float hop = .000004; float d0 = D.Tile(Puff, K.Tri, n, 150, fw).a; G += (ta * (D.Tile(Puff, K.Tri, n + ta * hop, 150, fw).a - d0) + tb * (D.Tile(Puff, K.Tri, n + tb * hop, 150, fw).a - d0)) * (.0000045 / hop) * ridge;
}
G -= n * dot(G, n); steep = length(G); float3 nb = normalize(n - G), deep = Surf.Load(int3(500, 0, 0)).rgb, clear = Surf.Load(int3(1500, 0, 0)).rgb; float soft = (D.Tile(Puff, K.Tri, n, 9, fw).b - .5) * (1 - smoothstep(.0001, .0005, fw)), drift = D.Tile(Puff, K.Tri, n.yzx, 63, fw).b - .5;
// Clear ice shows blue where the wind keeps it free of snow, deepest in the cracks.
float crack = saturate(q1.w * 1.25 * shell + q2.w * .6 + q3.w * .3) * plain * (1 - rough), painted = saturate(1 - dot(col, .3333) * 1.9), far = smoothstep(.0001, .0006, fw);
float glass = lerp(smoothstep(.22, .46, painted + (drift + soft) * .75 + (q1.z - .5) * .35), painted, far) * (1 - rough);
float3 snowy = lerp(col, float3(.50, .54, .58), .55 * (1 - Shape.x)) * (1 + soft * .35 + drift * .25 + (q1.z - .5) * .35), icy = lerp(clear, deep, saturate(.15 + .9 * crack - (q2.z - .5) * .8)) * (1 + drift * .5 + soft * .5); icy = lerp(icy, dot(icy, .3333), .18);
col = lerp(lerp(snowy, icy, glass), col * (1 + soft * .2), far); col = lerp(col, lerp(clear, deep, .6) * .8, crack * (.35 + .45 * glass));
col = lerp(col, rock * (.7 + 1.2 * q0.z), smoothstep(.55, .95, steep) * rough * .9);
// Bare ice mirrors the sun like a dull sea.
float3 hv = normalize(S - rd); float nh = saturate(dot(nb, hv)); shine = glass * (.02 + .98 * pow(1 - saturate(dot(hv, S)), 5)) * pow(nh, 220) * 18 * saturate(m * 6);
sky = K.Bounced * .9 * AirDensity * Air * smoothstep(-.14, .4, m) + float3(.30, .55, 1) * .02 * crack * saturate(m * 3);
