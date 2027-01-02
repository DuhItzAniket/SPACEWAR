// What the ground of a moon looks like: dust, craters inside craters down to the last few metres, and bare rock where it is steep.
float mare = saturate(v.z * .5 + .5), calm = 1 - .45 * mare, steep; float3 L1, L2, L3, L4; float t3 = .36, t4 = .36, t1 = Q.Laid(Crater, n, 9, fw, L1).w, t2 = Q.Laid(Crater, n, 131, fw, L2).w; G += (L1 * .62 + L2 * .8) * calm;
[branch] if (D.Seen(1900 * 20, fw) > 0) { t3 = Q.Laid(Crater, n.yzx, 1900, fw, L3).w; G += L3.zxy * .7 * D.Seen(1900 * 20, fw); }
[branch] if (D.Seen(27000 * 20, fw) > 0) { t4 = Q.Laid(Crater, n.zxy, 27000, fw, L4).w; G += L4.yzx * .6 * D.Seen(27000 * 20, fw); }
G -= n * dot(G, n); float3 nb = normalize(n - G); steep = length(G);
col *= (1 + (t1 - .36) * 1.5 * (1 - .4 * mare)) * (1 + (t2 - .36) * 1.1) * (1 + (t3 - .36) * .8) * (1 + (t4 - .36) * .6); col = lerp(col, rock, smoothstep(.45, .95, steep) * .55);
