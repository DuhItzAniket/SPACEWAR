// What the sky light sees during the passage: the same light as the tunnel, without the fine lines. It is
// hidden behind the tunnel, and lights the ship from the right sides.
float3 d = normalize(L); float ang = acos(clamp(d.x, -1, 1)); float2 q = d.yz / max(length(d.yz), .02);
float s = Travel / 900 + d.x * .4 + Seed;
float a = K.n(float3(q * 1.1, s)), b = K.n(float3(q * 1.7 + 4, s * 1.7));
float3 star = lerp(From, To, saturate(Mix * 1.5 - .25 + a * .5));
float3 tint = K.shift(clamp(1.0 - ang * .9, -.35, .8));
return max(star * lerp(1, star, .6) * tint * (.8 + 2.8 * smoothstep(-.1, .5, a) + 1.9 * smoothstep(.1, .5, b)) * lerp(1, .45, smoothstep(.9, 2.6, ang)) * Power, 0);
