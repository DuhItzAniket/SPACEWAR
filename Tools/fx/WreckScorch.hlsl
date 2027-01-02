// The cold look of torn metal: soot, bare scraped alloy and heat tint. Rough and Metal go out separately.
float3 p = L * Grain + Seed * 13.0;
float big = K.f(p * .55), mid = K.f(p * 2.3 + 7.0), fine = K.f(p * 11.0);
float soot = smoothstep(.34, .62, big * .55 + mid * .45), bare = smoothstep(.56, .70, mid * .5 + fine * .5) * (1 - soot * .8);
float3 col = lerp(float3(.19, .185, .18), float3(.030, .028, .027), soot);
float tint = smoothstep(.10, .0, abs(big - .47)); col = lerp(col, lerp(float3(.16, .10, .055), float3(.07, .085, .14), mid), tint * .45);
col = lerp(col, float3(.46, .45, .44), bare * .7);
RoughOut = clamp(.52 + soot * .34 - bare * .18 + (fine - .5) * .25, .2, .95);
MetalOut = saturate(.85 - soot * .6);
return col;
