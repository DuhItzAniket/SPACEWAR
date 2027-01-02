// A flash: a point far too bright for the camera, with the light it scatters in the gas around it.
Alpha = 0;
float2 q = L.yz / 50.0; float r = length(q); if (r >= 1) return 0;
float2 w = q / max(r, 1e-4);
float ray = K.n(float3(w * 1.7, Seed * 31.0)) * 1.3 + pow(K.n(float3(w * 9.0, Seed * 17.0)), 3) * .5;
float rim = (1 - r) * (1 - r);
float core = exp(-r * r * 420), halo = .0042 / (r * r + .0030) * rim;
return K.tone(Temp) * Strength * (core * 6 + halo * lerp(1, .35 + ray, saturate(r * 9) * Rays));
