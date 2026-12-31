// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Standalone DXC SM6 shader compile harness exercising all five SPACEWAR HLSL libraries
// including precomputed Bruneton-Neyret Transmittance LUT atmospheric scattering.

#include "ProceduralStarfield.usf"
#include "ProceduralPlanetSurface.usf"
#include "AtmosphericScattering.usf"
#include "BlackHoleLensing.usf"
#include "VolumetricNebula.usf"

Texture2D<float4> TransmittanceLUT : register(t0);
SamplerState TransmittanceLUTSampler : register(s0);

cbuffer HarnessParams : register(b0)
{
    float2 ScreenUV;
    float2 CenteredUV;
    float3 SurfaceNormal;
    float TimeSec;
    float3 ViewDir;
    float TemperatureK;
    float3 SunDir;
    float OpticalDepth;
};

float4 MainPS() : SV_Target0
{
    float3 nUnit = normalize(SurfaceNormal);
    float3 vDir = normalize(ViewDir);
    float3 sDir = normalize(SunDir);

    float3 starColor = SW_KelvinToLinearRGB(TemperatureK);
    float3 starRad = SW_EvaluateStarRadiance(CenteredUV, starColor, 1.2, TimeSec, 0.37, 1.0);

    FSWPlanetSurfaceOut planet = SW_EvaluatePlanetSurface(
        nUnit,
        float3(0.08, 0.18, 0.38),
        float3(0.45, 0.34, 0.22),
        12.5,
        0.22,
        0.48,
        0.35);

    float3 atmoAnalytical = SW_EvaluateAtmosphereRim(
        nUnit,
        vDir,
        sDir,
        float3(0.25, 0.55, 1.0),
        OpticalDepth,
        0.45);

    float ndotl = dot(nUnit, sDir);
    float ndotv = saturate(dot(nUnit, vDir));
    float2 sunLutUV = SW_ComputeTransmittanceLutUV(ndotl, 0.18);
    float2 viewLutUV = SW_ComputeTransmittanceLutUV(ndotv, 0.18);
    float3 sunTrans = TransmittanceLUT.SampleLevel(TransmittanceLUTSampler, sunLutUV, 0.0).rgb;
    float3 viewTrans = TransmittanceLUT.SampleLevel(TransmittanceLUTSampler, viewLutUV, 0.0).rgb;

    float3 atmoLut = SW_EvaluateAtmosphereRimWithLUT(
        nUnit,
        vDir,
        sDir,
        float3(0.25, 0.55, 1.0),
        OpticalDepth,
        0.45,
        sunTrans,
        viewTrans);

    FSWBlackHoleSample bh = SW_EvaluateBlackHoleLensing(
        ScreenUV,
        float2(0.5, 0.5),
        0.08,
        0.28,
        TimeSec);

    FSWNebulaSample neb = SW_EvaluateVolumetricNebula(
        nUnit * 0.99,
        -vDir,
        sDir,
        float3(0.12, 0.36, 0.72),
        float3(0.58, 0.16, 0.34),
        float3(1.0, 0.62, 0.28),
        1.45,
        1.85,
        0.55,
        7.3,
        TimeSec,
        18.0);

    float3 combined = starRad + planet.Albedo * (1.0 - bh.ShadowMask) + planet.Emissive
                    + atmoAnalytical * 0.25 + atmoLut + bh.AccretionColor + neb.Radiance;
    float alpha = saturate(bh.ShadowMask + bh.PhotonRing + bh.DistortedUV.x * 0.01
                         + planet.Height * 0.01 + planet.Roughness * 0.01 + neb.Opacity * 0.25);
    return float4(combined, alpha);
}
