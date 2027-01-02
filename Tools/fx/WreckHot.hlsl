// Torn metal. Heat 1 is fresh from the blast and 0 is cold. Thin edges and ribs stay hot the longest.
float3 p = L * Grain + Seed * 13.0;
float big = K.f(p * .55), mid = K.f(p * 2.3 + 7.0), fine = K.n(p * 9.0);
float rim = saturate(lerp(1, smoothstep(.26, .58, length(L) / 100.0) * 1.15, Edge));
float keep = saturate(.35 + 1.25 * (big * .6 + mid * .4 - .28)) * lerp(.35, 1, rim);
float temp = .55 + 2.25 * pow(saturate(Heat), .8) * keep + .25 * Heat * (fine - .5);
return K.hot(temp) * 8 * (.55 + .9 * mid) * step(.001, Heat);
