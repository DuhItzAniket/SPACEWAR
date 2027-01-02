// The passage: starlight smeared along a long bent throat. Six layers of light at different distances, all
// passing at the same speed, so the near ones race by and the far ones drift. Ahead is a dark mouth with the
// destination star in it. L and C: this pixel and the camera in the mesh's own space; Reach: metres per mesh metre.
float3 o = C * Reach * .01, d = normalize(L - C);
float pix = max(length(fwidth(d)), 2e-4);
float3 way = normalize(float3(1, Bend.xy));
float side = dot(d, way), off = length(cross(way, d)), ang = atan2(off, side);
float3 across = d - way * side;
float2 spoke = across.yz / max(length(across.yz), 1e-5);
float mouth = .070 + .012 * sin(Age * .31);                   // radius of the dark mouth, radians
float hole = mouth * .9 * smoothstep(0, .12, Open) + pow(Open, 6) * 3.3;
float3 sum = 0; float rays = 0;
static const float Radius[6] = {92, 138, 215, 350, 590, 1050};
static const float Bright[6] = {.85, .95, 1.0, 1.0, .95, .9};
[loop] for (int i = 0; i < 6; i++)
{
    // Where this line of sight meets the layer. The throat bends, so the answer is improved in a few rounds.
    float R = Radius[i], a = max(dot(d.yz, d.yz), 1e-5), b = dot(o.yz, d.yz);
    float t = (sqrt(b * b + a * (R * R - dot(o.yz, o.yz))) - b) / a;
    float x = 0; float2 q = 0;
    [unroll] for (int k = 0; k < 3; k++)
    {
        t = min(t, 40000);
        x = o.x + d.x * t;
        q = o.yz + d.yz * t - Bend.xy * (x * abs(x) / (abs(x) + 700));
        if (k < 2) { t *= clamp(R / max(length(q), 1), .6, 1.7); }
    }
    float far = exp(-max(x, 0) / 9000) * smoothstep(mouth * .85, mouth * 1.9 + .05, ang);
    if (far < .004) { continue; }
    q /= max(length(q), 1);
    float px = pix * t / R;                                   // a pixel, in radians around the throat
    float s = (x + Travel) / max(.55, R / 260), id = i * 17.3 + Seed;     // strands are longer further out
    q = K.turn(q, (i % 2 ? -.30 : .24) * x / (900 + abs(x) * .25) + Age * (i % 2 ? .010 : -.014) + id);
    float slow = .34 * sin(dot(q, float2(2.1, 1.3)) + s / 1100 + id) + .26 * sin(dot(q, float2(-1.1, 2.7)) - s / 1750 + id * 2.1);
    q = K.turn(q, slow * .60);
    float veil = K.n(float3(q * 1.9 + 5, s / 2100) + id);
    float silk = K.n(float3(q * 8.5, s / 3600 + veil * .35) + id);
    float fibre = K.n(float3(q * 34, s / 5200 + silk * .5) + id) * saturate(1.6 - px * 26);
    // Sheets: thin curtains, bright along the fold and falling off to one side only.
    float fold = silk + .22 * veil;
    float curtain = fold > 0 ? exp(-fold * 8) : exp(fold * lerp(13, 24, i * .2));
    float lit = smoothstep(-.10, .55, veil);
    float grain = .5 + .55 * sin(silk * 14 + fibre * 3 + id);
    float sheet = curtain * (.10 + 1.15 * grain * grain * (.55 + .9 * saturate(.5 + fibre))) * lit * lerp(.75, 1.2, i * .2);
    // Threads: a few hard lines of light, each only for part of its way.
    float w = .020, span = K.n(float3(q * 4.2, s / 900) + id * 1.7), swell = .30 + 1.1 * smoothstep(-.7, 1.2, sin((x + Travel) / 1150 + id) + .6 * sin((x + Travel) / 2170 + id * 2.3));
    float line1 = K.thread(silk - .30 - .10 * slow, w * .55, px * 8.5) * smoothstep(.05, .5, span);
    float line2 = K.thread(fibre - .12, w * 1.5, px * 34) * smoothstep(.22, .62, span + .25 * veil);
    // Each strand still belongs to one of the two stars; the new one takes over.
    float own = smoothstep(-.25, .25, Mix * 1.5 - .75 + .55 * slow + .35 * silk);
    float3 star = lerp(From, To, own), deep = star * lerp(1, star, .55);
    float facing = saturate(1.15 - ang * .9) ;
    float3 tint = K.shift(clamp(1.15 - ang * 2.3, -.7, .9));
    // At the far end the long lines break up into dashes, then points.
    float dots = Open > 0 ? lerp(1, 2.2 * smoothstep(.10, .45, K.n(float3(q * 21, s / lerp(260, 30, Open)) + id)), saturate(Open * 3)) : 1;
    dots *= lerp(1, .15 + .17 * i, Open); line1 *= dots; line2 *= dots; sheet *= (1 - Open) * (1 - Open);
    rays += silk * .5 + fibre * .5;
    sum += swell * (deep * tint * sheet * 1.0 + star * lerp(tint, 1, .45) * (line1 * 9 + line2 * 4.5)) * Bright[i] * far * (.55 + .45 * facing);
}
// Light that went round the mouth more than once: a thin uneven ring.
float rim = ang / mouth, wob = K.n(float3(spoke * 1.3, Age * .22 + Seed)), lop = .5 + .5 * dot(spoke, float2(cos(Age * .17 + Seed), sin(Age * .17 + Seed)));
float3 mixed = lerp(From, To, saturate(Mix * 1.2));
float uneven = saturate(.10 + lop * lop * lop * (.75 + .8 * wob) + .22 * pow(1 - lop, 6)), e1 = (rim - 1.06 - .07 * wob) / (.018 + .055 * uneven);
float ring = exp(-e1 * e1) * (.03 + 1.5 * uneven * uneven) + .14 * exp(-abs(rim - 1.06) * (rim > 1.06 ? 2.2 : 9)) * (.2 + 1.2 * uneven);
sum += lerp(mixed, 1, .25) * K.shift(.75) * ring * 5.5 * (1 - smoothstep(0, .25, Open));
// The star ahead: a point at first, then a small disc, with the glow any lens would give it.
float size = lerp(.0007, .0075, Grow * Grow), near1 = ang / max(size, pix * .7);
float disc = exp(-pow(near1, 4)), glow = size * size / (ang * ang + size * size * 1.5);
float3 ahead = lerp(To, 1, .35) * disc * (30 + 130 * Grow) + To * glow * (4 + 10 * Grow) + To * (.002 + .016 * Grow) / (ang + .02) * exp(-ang * 22);
// Opening: the mouth widens until nothing of the throat is left. Its edge drags the last light with it.
float edge = (ang - hole * (1 + .10 * wob * (1 - Open))) / (.012 + .16 * Open);
Alpha = Open > 0 ? saturate(.5 + edge) : 1;
float lip = Open > 0 ? exp(-max(edge, 0) * 1.5) * saturate(.5 + edge * 4) * smoothstep(0, .12, Open) * (1 - smoothstep(.55, .95, Open)) : 0;
sum += lerp(To, 1, .3) * K.shift(.5) * lip * (.2 + 2.2 * uneven + 3.5 * pow(saturate(.35 + rays * .45), 3));
return max((sum * Alpha + ahead * (1 - .8 * smoothstep(.55, 1, Open))) * Power, 0);
