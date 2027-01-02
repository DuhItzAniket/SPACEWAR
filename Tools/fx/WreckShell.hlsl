// The first thin skin of gas from a reactor, seen as two crossings of a sphere (near and far side).
Alpha = 0;
float3 n = normalize(L), d = L / 100.0 - Eye; float near = length(d); d /= near;
float e = abs(dot(n, d)); float3 S = normalize(SunDir); float mu = dot(d, S);
float3 push = K.v(n * 2.2 + Seed * 9.1);
float lump = K.n(n * 2.6 + push * 1.4 + Seed * 5.3), fine = K.fold(n * 5.5 + push * 2.6 + Seed * 3.7);
float veil = smoothstep(.42, .80, lump) * (.12 + 1.5 * fine * fine);    // torn: nothing leaves a real reactor as a neat ball
float path = min(1 / max(e, .05), 3.2) * smoothstep(.02, .75, e);           // the limb is brighter: more gas in line
float3 lit = float3(.72, .86, 1.0) * SunPower * (.62 + .38 * mu * mu + .9 * pow(saturate(.5 + .5 * mu), 6)) * (.55 + .45 * dot(n, S));
float3 glow = K.fire(4.8 * exp(-Age * 3.0)) * 2.2;
return veil * path * Strength * (lit + glow) * smoothstep(.02, .5, near);
