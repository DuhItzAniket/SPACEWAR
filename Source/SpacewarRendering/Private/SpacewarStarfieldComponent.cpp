// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarStarfieldComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarRendering.h"

namespace
{
double PickDeterministicCatalogTempK(SpacewarCore::PCG32& Rng)
{
    const double Roll = Rng.NextDouble01();
    if (Roll < 0.04) return Rng.NextRangeDouble(22000.0, 34000.0); // O/B blue-white giants
    if (Roll < 0.14) return Rng.NextRangeDouble(9000.0, 16000.0);  // B/A crisp blue-white
    if (Roll < 0.34) return Rng.NextRangeDouble(6400.0, 8800.0);   // A/F ivory white
    if (Roll < 0.62) return Rng.NextRangeDouble(5100.0, 6400.0);   // G warm solar
    if (Roll < 0.85) return Rng.NextRangeDouble(3900.0, 5100.0);   // K pale amber
    return Rng.NextRangeDouble(2900.0, 3900.0);                    // M warm orange-red
}
} // namespace

USpacewarStarfieldComponent::USpacewarStarfieldComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetCastShadow(false);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    bReceivesDecals = false;
    // Pin distant starfield shell strictly to render origin (0,0,0) across floating-origin shifts.
    SetUsingAbsoluteLocation(true);
    SetUsingAbsoluteRotation(true);
    bNeverDistanceCull = true;
    SetBoundsScale(100.0f);
    // Per-instance custom data layout: [0]=R, [1]=G, [2]=B, [3]=RelativeMagnitude
    NumCustomDataFloats = 4;
}

void USpacewarStarfieldComponent::BeginPlay()
{
    Super::BeginPlay();
    SetWorldLocation(FVector::ZeroVector);
    EnsureStarfieldMaterialLoaded();
}

UMaterialInterface* USpacewarStarfieldComponent::EnsureStarfieldMaterialLoaded()
{
    bool bUsedFallback = false;
    UMaterialInterface* BaseMat = StarfieldMaterialOverride.Get();
    if (!BaseMat)
    {
        BaseMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(
            ESpacewarMaterialSlot::Starfield,
            /*bAllowFallback=*/true,
            bUsedFallback);
    }

    if (!BaseMat)
    {
        bUsingFallbackMaterial = true;
        return nullptr;
    }

    bUsingFallbackMaterial = bUsedFallback;

    if (!StarfieldMaterialInstance || StarfieldMaterialInstance->Parent != BaseMat)
    {
        StarfieldMaterialInstance = UMaterialInstanceDynamic::Create(BaseMat, this);
        UE_LOG(LogSpacewarRendering, Log,
            TEXT("USpacewarStarfieldComponent bound material '%s' (fallback=%s)"),
            *BaseMat->GetPathName(),
            bUsingFallbackMaterial ? TEXT("yes") : TEXT("no"));
    }

    if (StarfieldMaterialInstance)
    {
        if (!bUsingFallbackMaterial)
        {
            StarfieldMaterialInstance->SetScalarParameterValue(TEXT("SkyDomeMode"), 0.0f);
            StarfieldMaterialInstance->SetScalarParameterValue(TEXT("BrightnessScale"), BrightnessScale);
            StarfieldMaterialInstance->SetScalarParameterValue(
                TEXT("Scintillate"), bEnableSubtleScintillation ? 1.0f : 0.0f);
        }
        else
        {
            StarfieldMaterialInstance->SetVectorParameterValue(
                TEXT("Color"), FLinearColor(1.8f, 1.85f, 2.0f, 1.0f));
        }

        if (GetMaterial(0) != StarfieldMaterialInstance)
        {
            SetMaterial(0, StarfieldMaterialInstance);
        }
        return StarfieldMaterialInstance;
    }

    if (GetMaterial(0) != BaseMat)
    {
        SetMaterial(0, BaseMat);
    }
    return BaseMat;
}

void USpacewarStarfieldComponent::PopulateFromSector(
    const SpacewarCore::SectorSummary& Sector,
    const SpacewarCore::GalaxyCoordLy& ViewerPosLy)
{
    EnsureStarfieldMaterialLoaded();
    SetWorldLocation(FVector::ZeroVector);
    ClearInstances();
    RenderedStarCount = 0;

    for (const SpacewarCore::StarSystemStub& Stub : Sector.systems)
    {
        const SpacewarCore::Vec3d RelLy = Stub.galaxyPosition.value - ViewerPosLy.value;
        const double DistLy = FMath::Max(0.01, RelLy.Length());
        const SpacewarCore::Vec3d Dir = RelLy / DistLy;

        const FVector LocalPos(
            Dir.x * SkyShellRadiusCm,
            Dir.y * SkyShellRadiusCm,
            Dir.z * SkyShellRadiusCm);

        const float ScaleFactor = static_cast<float>(
            BaseStarScale * FMath::Clamp(12.0 / FMath::Sqrt(DistLy), 0.55, 2.35));
        const FTransform Xform(FRotator::ZeroRotator, LocalPos, FVector(ScaleFactor));
        const int32 InstanceIndex = AddInstance(Xform, false);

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
        const float RelMag = static_cast<float>(FMath::Clamp(1.35 / (0.18 + DistLy * 0.015), 0.65, 2.6));

        SetCustomDataValue(InstanceIndex, 0, static_cast<float>(LinRgb.r), false);
        SetCustomDataValue(InstanceIndex, 1, static_cast<float>(LinRgb.g), false);
        SetCustomDataValue(InstanceIndex, 2, static_cast<float>(LinRgb.b), false);
        SetCustomDataValue(InstanceIndex, 3, RelMag, false);
        ++RenderedStarCount;
    }

    // Supplement with deterministic 360-deg spectral catalog stars so >= MinCatalogStarCount
    // (default 720, >= 600) stars wrap every direction around the sky shell.
    const int32 TargetCount = FMath::Max(600, MinCatalogStarCount);
    const int32 Remaining = TargetCount - RenderedStarCount;
    if (Remaining > 0)
    {
        SpacewarCore::PCG32 Rng(Sector.sectorId.value ^ 0x535441524649454CULL);
        const double GoldenAngle = SpacewarCore::kPi * (3.0 - FMath::Sqrt(5.0));
        const FVector GalAxis = FVector(0.28f, -0.52f, 0.80f).GetSafeNormal();

        for (int32 i = 0; i < Remaining; ++i)
        {
            const double YBase = 1.0 - (2.0 * (static_cast<double>(i) + 0.5) / static_cast<double>(Remaining));
            const double YJit = FMath::Clamp(YBase + Rng.NextRangeDouble(-0.04, 0.04), -0.999, 0.999);
            const double RadXZ = FMath::Sqrt(FMath::Max(0.0, 1.0 - YJit * YJit));
            const double Theta = GoldenAngle * static_cast<double>(i) + Rng.NextRangeDouble(-0.18, 0.18);

            FVector Dir(FMath::Cos(Theta) * RadXZ, FMath::Sin(Theta) * RadXZ, YJit);
            // Gently concentrate ~35% of stars toward the tilted galactic plane for realistic sky depth.
            if (Rng.NextBool(0.35))
            {
                const double DotG = FVector::DotProduct(Dir, GalAxis);
                Dir = (Dir - GalAxis * (DotG * 0.65)).GetSafeNormal();
            }

            const FVector LocalPos = Dir * SkyShellRadiusCm;
            const bool bHeroStar = Rng.NextBool(0.14);
            const float ScaleFactor = static_cast<float>(
                BaseStarScale * (bHeroStar ? Rng.NextRangeDouble(1.15, 2.15) : Rng.NextRangeDouble(0.45, 1.05)));
            const FTransform Xform(FRotator::ZeroRotator, LocalPos, FVector(ScaleFactor));
            const int32 InstanceIndex = AddInstance(Xform, false);

            const double TempK = PickDeterministicCatalogTempK(Rng);
            const SpacewarCore::ColorRGB LinRgb = SpacewarCore::KelvinToLinearRGB(TempK);
            const float RelMag = static_cast<float>(
                bHeroStar ? Rng.NextRangeDouble(1.45, 2.50) : Rng.NextRangeDouble(0.55, 1.35));

            SetCustomDataValue(InstanceIndex, 0, static_cast<float>(LinRgb.r), false);
            SetCustomDataValue(InstanceIndex, 1, static_cast<float>(LinRgb.g), false);
            SetCustomDataValue(InstanceIndex, 2, static_cast<float>(LinRgb.b), false);
            SetCustomDataValue(InstanceIndex, 3, RelMag, false);
            ++RenderedStarCount;
        }
    }

    MarkRenderStateDirty();
}

void USpacewarStarfieldComponent::PopulateDeterministicBackdrop(int64 Seed, int32 StarCount)
{
    SpacewarCore::SectorSummary EmptySector;
    EmptySector.sectorId = SpacewarCore::SectorID(static_cast<uint64_t>(Seed != 0 ? Seed : 0x5350414345574152LL));
    const int32 SavedMin = MinCatalogStarCount;
    MinCatalogStarCount = FMath::Max(600, StarCount);
    PopulateFromSector(EmptySector, SpacewarCore::GalaxyCoordLy{});
    MinCatalogStarCount = SavedMin;
}
