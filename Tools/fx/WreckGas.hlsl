// Small gas: Kind 0 a puff, 1 rock dust, 2 a thin jet from a hole. One card turned to the eye, premultiplied.
// Sun is the direction to the sun in the card's own axes (x toward the eye). Gap is the depth to what lies behind.
Alpha = 0;
if (Density < .002) return 0;
float2 q = L.yz / 50.0; float S = Seed * 37.0; float soft = saturate(Gap / max(Size * .6, 1));
float mu = -Sun.x; float phase = .62 + .38 * mu * mu + .9 * pow(saturate(.5 + .5 * mu), 6);
if (Kind > 1.5)
{
    // Tilt is how much of the jet's length the eye sees: 1 from the side, 0 looking along it.
    float m = max(Tilt, .24); float h = .5 * Tilt + .24;
    float a = q.y * h + .5 * Tilt, b = q.x * .24;
    float s = a / m, w = .008 + .150 * saturate(s);
    float side = b / w, back = s < 0 ? a / .018 : 0;
    float flow = Clock * 5.5;
    float wisp = K.f(float3(side * 1.6 + S, s * 3.4 - flow, S * 1.7)) * .6 + K.n(float3(side * 4.2, s * 1.3 - flow * .7, S)) * .4;
    float col = exp(-side * side * 1.7 - back * back) * (.022 / (w + .004)) * pow(saturate(1 - s), 2.2) * (.25 + 1.9 * wisp * wisp) * lerp(2.4, 1, Tilt);
    float a1 = (1 - exp(-Density * col * 3.2)) * soft;
    float3 glow = K.fire(Heat * (1.15 - .60 * saturate(s)) * (.8 + .4 * wisp)) * 6.5;
    Alpha = a1;
    return a1 * (float3(.80, .90, 1.0) * SunPower * phase * 1.05 + glow);
}
float3 push = K.v(float3(q.x * 1.9, q.y * lerp(.9, 1.9, Kind), S)); float2 bent = q + push.xy * .5 * (1 - dot(q, q));
float r = length(bent); if (r >= 1 || dot(q, q) >= 1) return 0;                          // no puff has a round edge
float3 n = float3(sqrt(1 - r * r), bent);
float c, c1; float tail = lerp(1, smoothstep(-1.1, .9, bent.y + push.z), Kind < .5);
if (Kind > .5) { c = K.f(n * 3.1 + push + S); c1 = K.f(n * 3.1 + push + S + Sun * .42); }
else { c = c1 = K.fold(float3(bent.x * 2.8 + push.z * 1.3, bent.y * .7, S)) * .55 + .24; }   // drawn out along its flight (the card's z)
float edge = (1 - r * r); edge *= edge * edge * (1 - dot(q, q)) * tail;
float thick = Density * edge * (Kind > .5 ? pow(saturate(c * 1.8 - .34), 1.5) * 2.6 : pow(saturate(c * 2.0 - .42), 1.5) * 2.0);
float a2 = (1 - exp(-thick)) * soft;
float side2 = saturate(dot(n, Sun) * .5 + .5); float relief = saturate(1 + (c - c1) * 3.2);
float lit2 = Kind > .5 ? lerp(phase, side2 * side2 * 1.5 * relief, saturate(Density * .6)) : phase;
float3 tint = Kind > .5 ? float3(.50, .46, .41) : float3(.80, .90, 1.0);
float3 glow2 = K.fire(Heat * (.60 + .9 * c) * (1.1 - .35 * r)) * 6.5;
Alpha = a2;
return a2 * (tint * SunPower * lit2 + glow2);
