// One of the three stars within reach: a sharp point and the soft glow a good lens gives a bright light.
// L runs over the quad, which is four degrees to each side.
float2 p = L.yz * .02; float r = length(p); if (r >= 1) { return 0; }
float px = max(length(fwidth(p)) * .5, 1e-5), w = px * 1.05 + .0011;
float rim = (1 - r) * (1 - r);
float core = exp(-r * r / (w * w)), halo = .00011 / (r * r + .00016) + .0032 * exp(-r * 7.5);
return (lerp(Tint, 1, .55) * core * 130 + Tint * Tint * halo * 22 * rim) * Glow;
