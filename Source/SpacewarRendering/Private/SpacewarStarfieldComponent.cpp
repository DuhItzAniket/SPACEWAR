// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarStarfieldComponent.h"
#include "SpacewarCore/UniverseGenerator.h"

USpacewarStarfieldComponent::USpacewarStarfieldComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetCastShadow(false);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    bReceivesDecals = false;
    // Per-instance custom data layout: [0]=R, [1]=G, [2]=B, [3]=RelativeMagnitude
    NumCustomDataFloats = 4;
}

void USpacewarStarfieldComponent::PopulateFromSector(
    const SpacewarCore::SectorSummary& Sector,
    const SpacewarCore::GalaxyCoordLy& ViewerPosLy)
{
    ClearInstances();
    RenderedStarCount = 0;

    for (const SpacewarCore::StarSystemStub& Stub : Sector.systems)
    {
        const SpacewarCore::Vec3d RelLy = Stub.galaxyPosition.value - ViewerPosLy.value;
        const double DistLy = FMath::Max(0.01, RelLy.Length());
        const SpacewarCore::Vec3d Dir = RelLy / DistLy;

        const FVector WorldPos(
            Dir.x * SkyShellRadiusCm,
            Dir.y * SkyShellRadiusCm,
            Dir.z * SkyShellRadiusCm);

        const float ScaleFactor = static_cast<float>(
            BaseStarScale * FMath::Clamp(12.0 / FMath::Sqrt(DistLy), 0.35, 3.25));
        const FTransform Xform(FRotator::ZeroRotator, WorldPos, FVector(ScaleFactor));
        const int32 InstanceIndex = AddInstance(Xform, true);

        double TempK = 5778.0;
        switch (Stub.primarySpectralHint)
        {
        case SpacewarCore::SpectralClass::O: TempK = 35000.0; break;
        case SpacewarCore::SpectralClass::B: TempK = 18000.0; break;
        case SpacewarCore::SpectralClass::A: TempK = 8800.0; break;
        case SpacewarCore::SpectralClass::F: TempK = 6700.0; break;
        case SpacewarCore::SpectralClass::G: TempK = 5778.0; break;
        case SpacewarCore::SpectralClass::K: TempK = 4400.0; break;
        case SpacewarCore::SpectralClass::M: TempK = 3100.0; break;
        default: TempK = 12000.0; break;
        }
        const SpacewarCore::ColorRGB LinRgb = SpacewarCore::KelvinToLinearRGB(TempK);
        const float RelMag = static_cast<float>(FMath::Clamp(1.0 / (0.1 + DistLy * 0.02), 0.15, 2.5));

        SetCustomDataValue(InstanceIndex, 0, static_cast<float>(LinRgb.r), false);
        SetCustomDataValue(InstanceIndex, 1, static_cast<float>(LinRgb.g), false);
        SetCustomDataValue(InstanceIndex, 2, static_cast<float>(LinRgb.b), false);
        SetCustomDataValue(InstanceIndex, 3, RelMag, false);
        ++RenderedStarCount;
    }

    MarkRenderStateDirty();
}
