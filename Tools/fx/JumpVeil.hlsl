// Everything of the jump that lies between the camera and the far background: the drive winding up around the
// hull, the flash, grains of dust in the passage and the wave of dust on arrival. It reads the scene depth, so
// the ship hides what is behind it. All places are metres in ship axes, +X toward the bow.
float3 o = C * Reach * .01, d = normalize(L - C);
float wall = length(L - C) * Reach * .01 * min(SceneZ / max(PixelZ, 1), 1e5);      // how far away the scene is here
float pix = max(length(fwidth(d)), 2e-4);
float open = Inside > .5 ? smoothstep(30, 45, wall) : 1;      // indoors only the windows show any of this
float empty = smoothstep(260, 420, wall);
float3 sum = 0; float cover = 0;
float ang = atan2(length(d.yz), d.x);
float2 spoke = d.yz / max(length(d.yz), 1e-5);

[branch] if (Spool > .001)
{
    float hard = Spool * Spool;
    // The background sinks away, most of all behind the ship.
    cover = empty * saturate(hard * lerp(.72, .97, smoothstep(.35, 1.6, ang)));
    // Stars ahead stretch toward the edge of the picture.
    float rho = log(max(tan(min(ang, 3.0) * .5), 1e-4)) - Phase * .035;
    float around = atan2(spoke.y, spoke.x) / 6.2831853 + .5;
    float stretch = .015 + .85 * hard * Spool, sky = 0; float3 tone = 0;
    [loop] for (int i = 0; i < 4; i++)
    {
        float lanes = 46 + 31 * i, size = .30 + .05 * i, lane = around * lanes + i * .37, cell = rho / size + i * 3.1;
        [unroll] for (int j = 0; j < 4; j++)
        {
            float2 id = float2(floor(lane), floor(cell) - j);
            float3 r = K.h3(float3(fmod(id.x + lanes, lanes), id.y, i * 7 + 3)), e3 = K.h3(r * 517);
            if (e3.x > .55) { continue; }
            float along = (cell - id.y - r.y * .9) * size;                         // from the star's own place outward
            float beside = (lane - id.x - .2 - .6 * r.x) / lanes * 6.2831853 * sin(ang);
            float body = along < 0 ? exp(-along * along / (pix * pix * 1.4) * ang * ang) : exp(-along / stretch * 2.6) * step(along, size * 3);
            float power = pow(max(r.z, .03), -1.25) * .085;
            float v = body * K.thread(beside, pix * .75, pix * .75) * power;
            sky += v; tone += v * lerp(float3(1, .72, .45), float3(.62, .78, 1), r.y);
        }
    }
    sum += empty * tone * hard * 2.4 * (1 - smoothstep(.75, 1.3, ang)) * lerp(1, Aim * 1.4, .35 + .4 * exp(-ang * 5));
    // Light collects ahead: a glow around the star you go to, and a soft cap of it that settles over the bow.
    float wob = K.n(float3(spoke * 1.3, Phase * .5)), wide = .016 + .05 * hard;
    sum += empty * Aim * lerp(1, Aim, .5) * hard * Spool * ((7 + 2 * wob) * wide * wide / (ang * ang + wide * wide) + .9 * exp(-ang * 5));
    float3 spot = float3(58, 0, 1.5) - o; float s = dot(spot, d), miss = length((spot - d * s) * float3(.5, 1, 1.4));
    sum += open * (s > 0 ? smoothstep(-16, 10, wall - s) : 0) * hard * Spool * Aim * 2.6 * exp(-miss * .20) * (1 + .4 * wob);
    // Threads of light on three skins around the hull. Their lines meet at the bow, as water would leave it.
    [loop] for (int e = 0; e < 3; e++)
    {
        float3 axes = float3(64, 50, 17) * (1 + .22 * e + .55 * (1 - Spool) * (1 + .5 * e));
        float3 oo = o / axes, dd = d / axes; float A = dot(dd, dd), B = dot(oo, dd), D = B * B - A * (dot(oo, oo) - 1);
        if (D <= 0) { continue; }
        [unroll] for (int f = 0; f < 2; f++)
        {
            float t = (-B + (f ? 1 : -1) * sqrt(D)) / A;
            if (t < 2 || t > wall) { continue; }
            float3 u = oo + dd * t; float2 q = u.yz / max(length(u.yz), 1e-4);
            float px = pix * t / (length(u.yz) * axes.y * .6 + 3), id = e * 9.1 + 2;
            float wind = K.n(float3(q * 1.3, u.x * .5 - Phase * .06) + id);
            q = K.turn(q, wind * .22 + .10 * u.x);
            float hair = K.n(float3(q * (10 + 4 * e), u.x * .16 + id));
            float run = K.n(float3(q * 3.1, u.x * 1.5 - Phase * .55) + id * 3);         // creeps toward the bow
            float fade = smoothstep(1, .93, abs(u.x)) * smoothstep(-1.0, .5, u.x + 1.3 * Spool - .8);
            float v = K.thread(hair - .08, .022, px * (10 + 4 * e) * .7) * smoothstep(.02, .55, run) * (4.5 + 5 * saturate(u.x));
            v += .05 * exp(-abs(hair - .08) * 14) * smoothstep(0, .6, run);
            sum += open * v * fade * hard * lerp(Aim, 1, .25) * (1 - .25 * e) * (f ? 1 : .4);
        }
    }
    // The same lines run over the plates of the hull itself.
    if (wall < 260 && Inside < .5)
    {
        float3 h = o + d * wall; float wide = 15 + .42 * max(48 - h.x, 0);
        float px = pix * wall / wide * 13;
        float skin = K.n(float3(h.y / wide * 13, h.z * .07, h.x * .010 + 4)), run = K.n(float3(h.y / wide * 2.2, h.z * .1, h.x * .035 - Phase * .55));
        float v = (K.thread(skin, .022, px) + .05 * exp(-abs(skin) * 11)) * smoothstep(-.1, .45, run);
        sum += lerp(Aim, 1, .2) * v * hard * 9;
    }
}

[branch] if (Grain > .001)
{
    // Dust on its way past, each grain drawn as long as a camera shutter would draw it.
    float flat = max(length(d.yz), 1e-3), turn = atan2(spoke.y, spoke.x) / 6.2831853 + .5;
    [loop] for (int i = 0; i < 5; i++)
    {
        float rho = (Inside > .5 ? 27 : 5.5) * pow(Inside > .5 ? 1.45 : 1.75, i), t = rho / flat;
        float lanes = floor(30 + 9 * i), step1 = 46 + 16 * i;
        float lane = turn * lanes + i * .41, x = (o.x + d.x * t + Travel * .55) / step1;
        float2 id = float2(floor(lane), floor(x)); float3 r = K.h3(float3(fmod(id.x + lanes, lanes), fmod(id.y, 4096), i * 11 + 5));
        if (r.z > .42 || t > wall) { continue; }
        float beside = (lane - id.x - .15 - .7 * r.x) / lanes * 6.2831853 * rho, along = (x - id.y - .25 - .5 * r.y) * step1;
        float width = .035 + .05 * frac(r.z * 91), px = pix * t, len = (3.2 + 5 * r.x) * (Shock > 0 ? .05 + .7 * exp(-Shock * 1.6) : 1);
        float v = K.thread(beside, width, px * .8) * smoothstep(1, .2, abs(along) / len);
        sum += open * v * lerp(lerp(From, To, step(.5, lerp(r.y, Mix, .7))), 1, .35) * Grain * 6.5 * smoothstep(2.5, 9, t) * smoothstep(.10, .34, flat) * exp(-t / 300);
    }
}

[branch] if (Shock > 0 && Shock < 3.2)
{
    // The bow meets the quiet dust of the new system: a curved front, thin and hot at its edge, that rolls back
    // over the ship and frays. Only the part of the line of sight that can touch it is walked.
    float front = 125 - 235 * pow(Shock, .78), thick = 7 + 13 * Shock, bend = .0105 / (1 + Shock * .6);
    float2 ends = (float2(front - thick * 3.2, front + thick * .9 + bend * 3600) - o.x) / (abs(d.x) < .02 ? .02 : d.x);
    float t0 = max(min(ends.x, ends.y), Inside > .5 ? 14 : 4), t1 = min(min(max(ends.x, ends.y), t0 + 320), wall), walk = (t1 - t0) / 13;
    float jit = frac(52.9829189 * frac(dot(Spot, float2(.06711056, .00583715))) + Frame * .618), through = 1; float3 gain = 0;
    [loop] for (int i = 0; i < 13 && walk > 0; i++)
    {
        float t = t0 + (i + jit) * walk; float3 p = o + d * t; float r2 = dot(p.yz, p.yz);
        float where = p.x - front - r2 * bend, band = where > 0 ? exp(-where * where / (thick * thick * .12)) : exp(where / (thick * 1.25));
        band *= exp(-r2 / (1900 + 3200 * Shock));
        if (band < .01) { continue; }
        // The dust keeps its shape while the front passes through it, stretched along the way it is thrown.
        float3 m = float3(p.x * .0065 - front * .006, p.yz * .046);
        float a = K.n(m + 3), b = K.n(m * 2.9 + a * .9 + 7), c = sin(b * 9 + m.y * 11 + a * 5) * .5;
        float knot = saturate(.30 + a * .9 + b * .45 + c * .25), wisp = 1 - abs(b + .5 * c); wisp *= wisp;
        float thickness = band * knot * knot * (.25 + 1.5 * wisp * wisp) * .085, gone = 1 - exp(-thickness * walk);
        float hot = exp(-abs(where) / (thick * .35)) * (.4 + 1.3 * wisp * wisp);
        gain += through * gone * lerp(To * To, 1, .15 + .3 * hot) * (.35 + 1.6 * exp(-Shock * 1.5) + hot * 16 * exp(-Shock * 1.7));
        through *= 1 - gone;
    }
    float last = smoothstep(3.2, 1.5, Shock);
    sum += open * gain * last; cover = lerp(cover, 1, open * (1 - through) * last * .75);
}

// The flash comes from straight ahead: white in the middle, the ship dark against it, a moment later only colour.
float burst = Flash * Flash, blind = burst * Flash;
float3 white = lerp(FlashTint, 1, saturate(Flash * 1.1)) * (burst * (34 * exp(-ang * 5) + 9 * exp(-ang * 2.8)) + 9 * blind) + FlashTint * 1.6 * Flash * exp(-ang * 6);
sum += white * open * lerp(1, lerp(.25, 1, Flash), 1 - empty);
Alpha = saturate(max(cover, blind * open));
return max(sum, 0);
