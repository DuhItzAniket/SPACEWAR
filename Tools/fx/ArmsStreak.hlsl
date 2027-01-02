// A glowing fragment or a tracer, drawn as the camera would catch it: a short streak with its head
// at +Y. Shape 0 is a spark that trails off, 1 a tracer with an even body.
float y = L.y * .02, x = abs(L.z) * .02;
float t = y * .5 + .5;
float taper = lerp(.16 + .84 * t * t, .55 + .45 * smoothstep(0, .6, t), Shape);
float across = exp(-x * x / (taper * taper * .11));
float run = lerp(pow(t, 2.2), smoothstep(0, .45, t), Shape) * smoothstep(1, .86, t);
float heart = exp(-x * x / (taper * taper * .022)) * run;
float edge = saturate((1 - x) * 5);
float3 c = float3(R, G, B);
float peak = max(c.r, max(c.g, c.b));
return (c * across * run + lerp(c, peak.xxx, .6) * heart * 1.2) * edge;
