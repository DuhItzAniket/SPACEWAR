// A flying grain: hot metal or burning dust drawn as a streak, or (Ice) a flake that only mirrors sunlight.
float along = saturate(L.x / 100.0 + .5);
return Ice > .5 ? float3(.90, .95, 1.0) * Bright : K.hot(Temp) * Bright * along * (.25 + .75 * along);
