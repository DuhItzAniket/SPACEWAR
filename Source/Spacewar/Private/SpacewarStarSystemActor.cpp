// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarStarSystemActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarStarfieldComponent.h"
#include "SpacewarUniverseSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ASpacewarStarSystemActor::ASpacewarStarSystemActor()
{
    PrimaryActorTick.bCanEverTick = false;

    SystemRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SystemRoot"));
    SetRootComponent(SystemRoot);

    PrimaryStarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryStarMesh"));
    PrimaryStarMesh->SetupAttachment(SystemRoot);
    PrimaryStarMesh->SetCastShadow(false);

    PrimaryStarLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PrimaryStarLight"));
    PrimaryStarLight->SetupAttachment(PrimaryStarMesh);
    PrimaryStarLight->SetAttenuationRadius(1.0e8f);
    PrimaryStarLight->SetIntensity(2.5e6f);

    AsteroidBeltISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("AsteroidBeltISM"));
    AsteroidBeltISM->SetupAttachment(SystemRoot);
    AsteroidBeltISM->SetCastShadow(false);

    StarfieldComponent = CreateDefaultSubobject<USpacewarStarfieldComponent>(TEXT("StarfieldComponent"));
    StarfieldComponent->SetupAttachment(SystemRoot);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultSphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (DefaultSphere.Succeeded())
    {
        SphereMeshAsset = DefaultSphere.Object;
        PrimaryStarMesh->SetStaticMesh(SphereMeshAsset);
        AsteroidMeshAsset = DefaultSphere.Object;
        AsteroidBeltISM->SetStaticMesh(AsteroidMeshAsset);
        StarfieldComponent->SetStaticMesh(SphereMeshAsset);
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (DefaultCyl.Succeeded())
    {
        RingMeshAsset = DefaultCyl.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultPlane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (DefaultPlane.Succeeded())
    {
        PlaneMeshAsset = DefaultPlane.Object;
    }
}

void ASpacewarStarSystemActor::BeginPlay()
{
    Super::BeginPlay();
    BuildFromActiveSubsystem();
}

void ASpacewarStarSystemActor::BuildFromActiveSubsystem()
{
    if (UGameInstance* GI = GetGameInstance())
    {
        if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
        {
            const SpacewarCore::ScaleModel Scale{OrbitalDistanceCompression, BodyRadiusCompression};
            BuildFromData(Univ->GetActiveSystem(), Univ->GetOriginFrame(), Scale);

            if (SpacewarCore::SpatialStreamingManager* Stream = Univ->GetStreamingManager())
            {
                const SpacewarCore::SectorSummary& Sec = Stream->GetOrLoadSectorSync(Univ->GetActiveSystem().sectorIndex);
                StarfieldComponent->PopulateFromSector(Sec, Univ->GetActiveSystem().galaxyPosition);
            }
        }
    }
}

void ASpacewarStarSystemActor::BuildFromData(
    const SpacewarCore::StarSystemData& SystemData,
    const SpacewarCore::OriginShiftFrame& OriginFrame,
    const SpacewarCore::ScaleModel& Scale)
{
    // Record the origin this assembly is expressed in so later floating-origin rebases can
    // re-anchor the whole system by moving only the actor root.
    if (!bBaseActorLocationCaptured)
    {
        BaseActorLocationCm = GetActorLocation();
        bBaseActorLocationCaptured = true;
    }
    else
    {
        SetActorLocation(BaseActorLocationCm, false, nullptr, ETeleportType::TeleportPhysics);
    }
    BuildOriginMeters = OriginFrame.GetOrigin().value;
    BuildDistanceCompression = Scale.distanceCompression;

    for (UStaticMeshComponent* OldMesh : CompanionStarMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    CompanionStarMeshes.Empty();

    for (UStaticMeshComponent* OldMesh : AtmosphereMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    AtmosphereMeshes.Empty();

    for (UStaticMeshComponent* OldMesh : RingMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    RingMeshes.Empty();

    for (UStaticMeshComponent* OldMesh : NebulaMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    NebulaMeshes.Empty();

    for (UStaticMeshComponent* OldMesh : PlanetMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    PlanetMeshes.Empty();

    if (BeaconMesh)
    {
        BeaconMesh->DestroyComponent();
        BeaconMesh = nullptr;
    }

    AsteroidBeltISM->ClearInstances();
    BuiltStarCount = 0;
    bUsingAuthoredMaterials = false;

    if (StarfieldComponent)
    {
        StarfieldComponent->EnsureStarfieldMaterialLoaded();
    }

    bool bAnyAuthoredMaterial = false;
    FVector PrimaryStarLocationCm = FVector::ZeroVector;
    UMaterialInterface* FallbackMat = LoadObject<UMaterialInterface>(nullptr, USpacewarMaterialLibrary::FallbackBasicMaterialPath);

    // 1. Primary star & any companion stars (e.g., Dorvi-293 B Pulsar)
    for (int32 sIdx = 0; sIdx < static_cast<int32>(SystemData.stars.size()); ++sIdx)
    {
        const SpacewarCore::StarData& Star = SystemData.stars[sIdx];
        const SpacewarCore::SystemCoordMeters StarPosM{{Star.localPositionMeters.x, Star.localPositionMeters.y, Star.localPositionMeters.z}};
        const SpacewarCore::UnrealRenderCoordCm StarPosCm = OriginFrame.SystemToUnrealCm(StarPosM, Scale);
        const FVector StarLocCm(StarPosCm.value.x, StarPosCm.value.y, StarPosCm.value.z);
        const bool bIsBlackHole = (Star.spectralClass == SpacewarCore::SpectralClass::BlackHole);
        const bool bCompactRemnant = (Star.spectralClass == SpacewarCore::SpectralClass::Pulsar ||
                                      Star.spectralClass == SpacewarCore::SpectralClass::NeutronStar ||
                                      bIsBlackHole);
        const ESpacewarMaterialSlot StarSlot = bIsBlackHole ? ESpacewarMaterialSlot::BlackHole : ESpacewarMaterialSlot::Star;

        if (sIdx == 0)
        {
            PrimaryStarLocationCm = StarLocCm;
            PrimaryStarMesh->SetRelativeLocation(StarLocCm);
            if (bIsBlackHole && PlaneMeshAsset)
            {
                PrimaryStarMesh->SetStaticMesh(PlaneMeshAsset);
            }
            else if (SphereMeshAsset)
            {
                PrimaryStarMesh->SetStaticMesh(SphereMeshAsset);
            }

            const double StarRadiusCm = bCompactRemnant
                ? 750.0
                : FMath::Max(500.0, Star.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.05);
            PrimaryStarMesh->SetRelativeScale3D(FVector(StarRadiusCm / 50.0));
            PrimaryStarLight->SetLightColor(FLinearColor(
                static_cast<float>(Star.colorRGB.r),
                static_cast<float>(Star.colorRGB.g),
                static_cast<float>(Star.colorRGB.b)));

            bool bFallback = true;
            if (UMaterialInstanceDynamic* StarMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(this, StarSlot, true, bFallback))
            {
                if (!bFallback)
                {
                    bAnyAuthoredMaterial = true;
                    if (bIsBlackHole)
                    {
                        StarMID->SetScalarParameterValue(TEXT("SchwarzschildRadiusUV"), 0.14f);
                        StarMID->SetScalarParameterValue(TEXT("DiskTiltY"), 0.28f);
                        StarMID->SetScalarParameterValue(TEXT("Intensity"), 2.6f);
                    }
                    else
                    {
                        StarMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                            static_cast<float>(Star.colorRGB.r),
                            static_cast<float>(Star.colorRGB.g),
                            static_cast<float>(Star.colorRGB.b),
                            1.0f));
                        StarMID->SetScalarParameterValue(TEXT("TemperatureK"), static_cast<float>(Star.temperatureK));
                        StarMID->SetScalarParameterValue(TEXT("UseTemperature"), 0.0f);
                        StarMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), bCompactRemnant ? 6.0f : 4.5f);
                        StarMID->SetScalarParameterValue(TEXT("GranulationScale"), bCompactRemnant ? 10.0f : 5.5f);
                    }
                }
                else
                {
                    StarMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                        static_cast<float>(Star.colorRGB.r * 2.5),
                        static_cast<float>(Star.colorRGB.g * 2.5),
                        static_cast<float>(Star.colorRGB.b * 2.5),
                        1.0f));
                }
                PrimaryStarMesh->SetMaterial(0, StarMID);
            }
            ++BuiltStarCount;
        }
        else if (SphereMeshAsset)
        {
            const FName CompName(*FString::Printf(TEXT("CompanionStarMesh_%d"), sIdx));
            UStaticMeshComponent* CompMesh = NewObject<UStaticMeshComponent>(this, CompName);
            CompMesh->SetupAttachment(SystemRoot);
            CompMesh->SetStaticMesh((bIsBlackHole && PlaneMeshAsset) ? PlaneMeshAsset.Get() : SphereMeshAsset.Get());
            CompMesh->SetCastShadow(false);
            CompMesh->SetRelativeLocation(StarLocCm);
            const double RadiusCm = bCompactRemnant ? 650.0 : FMath::Max(450.0, Star.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.04);
            CompMesh->SetRelativeScale3D(FVector(RadiusCm / 50.0));

            bool bFallback = true;
            if (UMaterialInstanceDynamic* CompMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(this, StarSlot, true, bFallback))
            {
                if (!bFallback)
                {
                    bAnyAuthoredMaterial = true;
                    if (bIsBlackHole)
                    {
                        CompMID->SetScalarParameterValue(TEXT("SchwarzschildRadiusUV"), 0.14f);
                        CompMID->SetScalarParameterValue(TEXT("DiskTiltY"), 0.28f);
                        CompMID->SetScalarParameterValue(TEXT("Intensity"), 2.6f);
                    }
                    else
                    {
                        const FLinearColor StarCol = bCompactRemnant
                            ? FLinearColor(0.38f, 0.85f, 1.0f, 1.0f)
                            : FLinearColor(static_cast<float>(Star.colorRGB.r), static_cast<float>(Star.colorRGB.g), static_cast<float>(Star.colorRGB.b), 1.0f);
                        CompMID->SetVectorParameterValue(TEXT("Color"), StarCol);
                        CompMID->SetScalarParameterValue(TEXT("TemperatureK"), static_cast<float>(Star.temperatureK));
                        CompMID->SetScalarParameterValue(TEXT("UseTemperature"), 0.0f);
                        CompMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), bCompactRemnant ? 6.5f : 4.2f);
                        CompMID->SetScalarParameterValue(TEXT("GranulationScale"), bCompactRemnant ? 11.0f : 6.0f);
                    }
                }
                else
                {
                    const FLinearColor Tint = bCompactRemnant
                        ? FLinearColor(0.45f, 0.85f, 1.0f, 1.0f)
                        : FLinearColor(static_cast<float>(Star.colorRGB.r * 2.0), static_cast<float>(Star.colorRGB.g * 2.0), static_cast<float>(Star.colorRGB.b * 2.0), 1.0f);
                    CompMID->SetVectorParameterValue(TEXT("Color"), Tint);
                }
                CompMesh->SetMaterial(0, CompMID);
            }
            CompMesh->RegisterComponent();
            CompanionStarMeshes.Add(CompMesh);
            ++BuiltStarCount;
        }
    }

    // 2. Planets, optional atmospheric scattering shells, and planetary ring discs
    for (int32 i = 0; i < static_cast<int32>(SystemData.planets.size()); ++i)
    {
        const SpacewarCore::PlanetData& P = SystemData.planets[i];
        if (P.destroyed || !SphereMeshAsset) continue;

        const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, 0.0);
        const SpacewarCore::UnrealRenderCoordCm PosCm = OriginFrame.SystemToUnrealCm(PosM, Scale);
        const FVector PlanetLocCm(PosCm.value.x, PosCm.value.y, PosCm.value.z);

        const FName CompName(*FString::Printf(TEXT("PlanetMesh_%d"), i));
        UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(this, CompName);
        MeshComp->SetupAttachment(SystemRoot);
        MeshComp->SetStaticMesh(SphereMeshAsset);
        MeshComp->SetRelativeLocation(PlanetLocCm);

        bool bPlanetFallback = true;
        if (UMaterialInstanceDynamic* PlanetMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(this, ESpacewarMaterialSlot::Planet, true, bPlanetFallback))
        {
            if (!bPlanetFallback)
            {
                bAnyAuthoredMaterial = true;
                PlanetMID->SetVectorParameterValue(TEXT("PrimaryColor"), FLinearColor(
                    static_cast<float>(P.surfacePrimaryRgb.r),
                    static_cast<float>(P.surfacePrimaryRgb.g),
                    static_cast<float>(P.surfacePrimaryRgb.b),
                    1.0f));
                PlanetMID->SetVectorParameterValue(TEXT("SecondaryColor"), FLinearColor(
                    static_cast<float>(P.surfaceSecondaryRgb.r),
                    static_cast<float>(P.surfaceSecondaryRgb.g),
                    static_cast<float>(P.surfaceSecondaryRgb.b),
                    1.0f));
                PlanetMID->SetScalarParameterValue(TEXT("SeedOffset"), static_cast<float>((P.id.value % 997ULL) * 0.17 + 1.3));

                const float CraterStrength = (P.archetype == SpacewarCore::PlanetArchetype::Airless) ? 0.55f
                    : (P.archetype == SpacewarCore::PlanetArchetype::Rocky || P.archetype == SpacewarCore::PlanetArchetype::Frozen) ? 0.30f
                    : (P.archetype == SpacewarCore::PlanetArchetype::Volcanic) ? 0.40f
                    : 0.08f;
                const float OceanLevel = (P.archetype == SpacewarCore::PlanetArchetype::Ocean) ? 0.65f
                    : (P.archetype == SpacewarCore::PlanetArchetype::Anomalous) ? 0.48f
                    : (P.archetype == SpacewarCore::PlanetArchetype::Rocky && P.atmosphere.hasAtmosphere) ? 0.38f
                    : 0.0f;
                const float VolcanicEmission = (P.archetype == SpacewarCore::PlanetArchetype::Volcanic) ? 2.1f
                    : (P.archetype == SpacewarCore::PlanetArchetype::Anomalous) ? 0.45f
                    : 0.0f;

                PlanetMID->SetScalarParameterValue(TEXT("CraterStrength"), CraterStrength);
                PlanetMID->SetScalarParameterValue(TEXT("OceanLevel"), OceanLevel);
                PlanetMID->SetScalarParameterValue(TEXT("VolcanicEmission"), VolcanicEmission);
                PlanetMID->SetScalarParameterValue(TEXT("Metallic"), (P.archetype == SpacewarCore::PlanetArchetype::Anomalous) ? 0.18f : 0.02f);
            }
            else
            {
                PlanetMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                    static_cast<float>(P.surfacePrimaryRgb.r),
                    static_cast<float>(P.surfacePrimaryRgb.g),
                    static_cast<float>(P.surfacePrimaryRgb.b),
                    1.0f));
            }
            MeshComp->SetMaterial(0, PlanetMID);
        }

        const double RadiusCm = FMath::Max(250.0, P.radiusKm * 1000.0 * Scale.bodyRadiusCompression * 0.15);
        MeshComp->SetRelativeScale3D(FVector(RadiusCm / 50.0));
        MeshComp->RegisterComponent();
        PlanetMeshes.Add(MeshComp);

        // Attach additive Rayleigh/Mie atmosphere rim only when authored M_SpacewarAtmosphere exists
        if (P.atmosphere.hasAtmosphere)
        {
            bool bAtmoFallback = true;
            if (UMaterialInstanceDynamic* AtmoMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(this, ESpacewarMaterialSlot::Atmosphere, false, bAtmoFallback))
            {
                if (!bAtmoFallback)
                {
                    bAnyAuthoredMaterial = true;
                    const FVector SunDir = (PrimaryStarLocationCm - PlanetLocCm).GetSafeNormal();
                    AtmoMID->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(SunDir.X, SunDir.Y, SunDir.Z, 1.0f));
                    AtmoMID->SetVectorParameterValue(TEXT("RayleighColor"), FLinearColor(
                        static_cast<float>(P.atmosphere.rayleighRgb.r),
                        static_cast<float>(P.atmosphere.rayleighRgb.g),
                        static_cast<float>(P.atmosphere.rayleighRgb.b),
                        1.0f));
                    AtmoMID->SetScalarParameterValue(TEXT("OpticalDepth"), FMath::Clamp(static_cast<float>(P.atmosphere.surfacePressureAtm * 0.8 + 0.8), 0.6f, 2.4f));
                    AtmoMID->SetScalarParameterValue(TEXT("MieFactor"), FMath::Clamp(static_cast<float>(P.atmosphere.mieFactor + 0.25), 0.15f, 0.85f));
                    AtmoMID->SetScalarParameterValue(TEXT("Intensity"), 2.2f);

                    const FName AtmoName(*FString::Printf(TEXT("PlanetAtmosphere_%d"), i));
                    UStaticMeshComponent* AtmoComp = NewObject<UStaticMeshComponent>(this, AtmoName);
                    AtmoComp->SetupAttachment(MeshComp);
                    AtmoComp->SetStaticMesh(SphereMeshAsset);
                    AtmoComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    AtmoComp->SetCastShadow(false);
                    AtmoComp->SetRelativeScale3D(FVector(1.055f));
                    AtmoComp->SetMaterial(0, AtmoMID);
                    AtmoComp->RegisterComponent();
                    AtmosphereMeshes.Add(AtmoComp);
                }
            }
        }

        if (P.rings.hasRings && (PlaneMeshAsset || RingMeshAsset))
        {
            const FName RingName(*FString::Printf(TEXT("PlanetRing_%d"), i));
            UStaticMeshComponent* RingComp = NewObject<UStaticMeshComponent>(this, RingName);
            RingComp->SetupAttachment(MeshComp);
            RingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            RingComp->SetCastShadow(false);
            const double OuterScale = FMath::Max(2.2, P.rings.outerRadiusKm / FMath::Max(1.0, P.radiusKm));

            bool bRingFallback = true;
            if (UMaterialInstanceDynamic* RingMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(this, ESpacewarMaterialSlot::Ring, true, bRingFallback))
            {
                RingMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                    static_cast<float>(P.rings.tintRgb.r),
                    static_cast<float>(P.rings.tintRgb.g),
                    static_cast<float>(P.rings.tintRgb.b),
                    1.0f));
                if (!bRingFallback)
                {
                    bAnyAuthoredMaterial = true;
                    // Use planar UV BasicShapes/Plane so M_SpacewarRing renders a seamless 360-deg disc.
                    RingComp->SetStaticMesh(PlaneMeshAsset ? PlaneMeshAsset.Get() : RingMeshAsset.Get());
                    RingComp->SetRelativeScale3D(FVector(OuterScale, OuterScale, 1.0));
                    const float InnerRatio = FMath::Clamp(
                        static_cast<float>(P.rings.innerRadiusKm / FMath::Max(1.0, P.rings.outerRadiusKm)),
                        0.25f,
                        0.75f);
                    RingMID->SetScalarParameterValue(TEXT("InnerRadiusRatio"), InnerRatio);
                    RingMID->SetScalarParameterValue(TEXT("OuterRadiusRatio"), 0.98f);
                    RingMID->SetScalarParameterValue(TEXT("OpticalDepth"), FMath::Clamp(static_cast<float>(P.rings.opticalDepth), 0.25f, 0.95f));
                    RingMID->SetScalarParameterValue(TEXT("SeedOffset"), static_cast<float>((P.id.value % 97ULL) * 0.37 + 1.1));
                }
                else
                {
                    RingComp->SetStaticMesh(RingMeshAsset ? RingMeshAsset.Get() : PlaneMeshAsset.Get());
                    RingComp->SetRelativeScale3D(FVector(OuterScale, OuterScale, 0.02));
                }
                RingComp->SetMaterial(0, RingMID);
            }
            else
            {
                RingComp->SetStaticMesh(RingMeshAsset ? RingMeshAsset.Get() : PlaneMeshAsset.Get());
                RingComp->SetRelativeScale3D(FVector(OuterScale, OuterScale, 0.02));
            }
            RingComp->RegisterComponent();
            RingMeshes.Add(RingComp);
        }
    }

    // 3. Deterministic Tidal Lattice Beacon marker if present in this system.
    if (SystemData.hasLatticeBeacon && RingMeshAsset)
    {
        const uint64_t EncSeed = SpacewarCore::DeriveSeed(
            SystemData.universeSeed.value,
            SpacewarCore::EntityKind::Station,
            SystemData.systemId.value,
            SystemData.generationVersion,
            SpacewarCore::StreamCategory::Encounter);
        SpacewarCore::PCG32 Rng(EncSeed);
        const double Angle = Rng.NextRangeDouble(0.0, SpacewarCore::kTwoPi);
        const double DistM = SpacewarCore::AUToMeters(FMath::Max(0.8, SystemData.habitableZoneOuterAU * 1.15));
        const SpacewarCore::SystemCoordMeters BeaconPosM{{FMath::Cos(Angle) * DistM, FMath::Sin(Angle) * DistM, 0.0}};
        const SpacewarCore::UnrealRenderCoordCm BeaconCm = OriginFrame.SystemToUnrealCm(BeaconPosM, Scale);

        BeaconMesh = NewObject<UStaticMeshComponent>(this, TEXT("TidalLatticeBeaconMesh"));
        BeaconMesh->SetupAttachment(SystemRoot);
        BeaconMesh->SetStaticMesh(RingMeshAsset);
        BeaconMesh->SetRelativeLocation(FVector(BeaconCm.value.x, BeaconCm.value.y, BeaconCm.value.z));
        BeaconMesh->SetRelativeScale3D(FVector(4.0, 4.0, 12.0));
        if (FallbackMat)
        {
            UMaterialInstanceDynamic* BeaconMID = UMaterialInstanceDynamic::Create(FallbackMat, this);
            BeaconMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.68f, 0.18f, 1.0f));
            BeaconMesh->SetMaterial(0, BeaconMID);
        }
        BeaconMesh->RegisterComponent();
    }

    // 4. Populate first asteroid belt deterministically via InstancedStaticMeshComponent.
    for (const SpacewarCore::PhenomenonData& Ph : SystemData.phenomena)
    {
        if (Ph.type != SpacewarCore::PhenomenonType::AsteroidBelt || Ph.clearedOrDepleted) continue;
        SpacewarCore::PCG32 Rng(Ph.id.value);
        const int32 Count = FMath::Clamp(static_cast<int32>(Ph.instanceCountHint), 100, 1200);
        for (int32 a = 0; a < Count; ++a)
        {
            const double Angle = Rng.NextRangeDouble(0.0, SpacewarCore::kTwoPi);
            const double DistAU = Rng.NextRangeDouble(Ph.innerRadiusAU, Ph.outerRadiusAU);
            const double DistM = SpacewarCore::AUToMeters(DistAU);
            const double ZM = Rng.NextRangeDouble(-Ph.thicknessMeters * 0.5, Ph.thicknessMeters * 0.5);
            const SpacewarCore::SystemCoordMeters AstPos{{FMath::Cos(Angle) * DistM, FMath::Sin(Angle) * DistM, ZM}};
            const SpacewarCore::UnrealRenderCoordCm AstCm = OriginFrame.SystemToUnrealCm(AstPos, Scale);
            const float RockScale = static_cast<float>(Rng.NextRangeDouble(1.5, 9.0));
            const FRotator Rot(
                static_cast<float>(Rng.NextRangeDouble(0.0, 360.0)),
                static_cast<float>(Rng.NextRangeDouble(0.0, 360.0)),
                static_cast<float>(Rng.NextRangeDouble(0.0, 360.0)));
            AsteroidBeltISM->AddInstance(FTransform(Rot, FVector(AstCm.value.x, AstCm.value.y, AstCm.value.z), FVector(RockScale)));
        }
        break;
    }

    // 5. Volumetric nebula pockets via authored M_SpacewarNebula (only when authored translucent shader exists).
    int32 NebulaIndex = 0;
    for (const SpacewarCore::PhenomenonData& Ph : SystemData.phenomena)
    {
        if (Ph.type != SpacewarCore::PhenomenonType::NebulaPocket || Ph.clearedOrDepleted || !SphereMeshAsset) continue;

        bool bNebFallback = true;
        if (UMaterialInstanceDynamic* NebMID = USpacewarMaterialLibrary::CreateSpacewarMaterialInstanceWithStatus(this, ESpacewarMaterialSlot::Nebula, false, bNebFallback))
        {
            if (!bNebFallback)
            {
                bAnyAuthoredMaterial = true;
                SpacewarCore::PCG32 NebRng(Ph.id.value ^ 0x4E4542554C41ULL);
                const double Angle = NebRng.NextRangeDouble(0.0, SpacewarCore::kTwoPi);
                const double MidAU = FMath::Max(0.6, 0.5 * (Ph.innerRadiusAU + Ph.outerRadiusAU));
                const double DistM = SpacewarCore::AUToMeters(MidAU);
                const double ZM = NebRng.NextRangeDouble(-Ph.thicknessMeters * 0.25, Ph.thicknessMeters * 0.25);
                const SpacewarCore::SystemCoordMeters NebPosM{{FMath::Cos(Angle) * DistM, FMath::Sin(Angle) * DistM, ZM}};
                const SpacewarCore::UnrealRenderCoordCm NebCm = OriginFrame.SystemToUnrealCm(NebPosM, Scale);
                const FVector NebLocCm(NebCm.value.x, NebCm.value.y, NebCm.value.z);

                const double BandWidthAU = FMath::Max(0.25, Ph.outerRadiusAU - Ph.innerRadiusAU);
                const double SphereRadiusCm = FMath::Clamp(SpacewarCore::AUToMeters(BandWidthAU) * Scale.distanceCompression * 100.0 * 0.45, 2500.0, 28000.0);
                const FVector LightDir = (PrimaryStarLocationCm - NebLocCm).GetSafeNormal();

                NebMID->SetVectorParameterValue(TEXT("PrimaryColor"), FLinearColor(0.08f, 0.34f, 0.46f, 1.0f));
                NebMID->SetVectorParameterValue(TEXT("SecondaryColor"), FLinearColor(0.56f, 0.24f, 0.14f, 1.0f));
                NebMID->SetVectorParameterValue(TEXT("FilamentColor"), FLinearColor(0.32f, 0.92f, 0.86f, 1.0f));
                NebMID->SetVectorParameterValue(TEXT("LightDir"), FLinearColor(LightDir.X, LightDir.Y, LightDir.Z, 1.0f));
                NebMID->SetScalarParameterValue(TEXT("DensityScale"), FMath::Clamp(static_cast<float>(0.8 + Ph.density * 1.4), 0.6f, 2.2f));
                NebMID->SetScalarParameterValue(TEXT("AbsorptionCoeff"), 1.35f);
                NebMID->SetScalarParameterValue(TEXT("AnisotropyG"), 0.55f);
                NebMID->SetScalarParameterValue(TEXT("SeedOffset"), static_cast<float>((Ph.id.value % 313ULL) * 0.29 + 2.1));
                NebMID->SetScalarParameterValue(TEXT("MaxSteps"), 22.0f);
                NebMID->SetScalarParameterValue(TEXT("Intensity"), 1.85f);
                // MaterialExpressionLocalPosition evaluates pre-scale mesh space; BasicShapes/Sphere always has radius 50 cm.
                NebMID->SetScalarParameterValue(TEXT("SphereRadiusCm"), 50.0f);

                const FName NebName(*FString::Printf(TEXT("NebulaPocket_%d"), NebulaIndex++));
                UStaticMeshComponent* NebComp = NewObject<UStaticMeshComponent>(this, NebName);
                NebComp->SetupAttachment(SystemRoot);
                NebComp->SetStaticMesh(SphereMeshAsset);
                NebComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                NebComp->SetCastShadow(false);
                NebComp->SetRelativeLocation(NebLocCm);
                NebComp->SetRelativeScale3D(FVector(SphereRadiusCm / 50.0));
                NebComp->SetMaterial(0, NebMID);
                NebComp->RegisterComponent();
                NebulaMeshes.Add(NebComp);
            }
        }
    }

    bUsingAuthoredMaterials = bAnyAuthoredMaterial;

    UE_LOG(LogSpacewar, Log, TEXT("Built StarSystemActor '%s' (%d stars, %d planets, %d atmospheres, %d rings, %d nebulae, beacon=%s, %d asteroids, authoredMats=%s)"),
        UTF8_TO_TCHAR(SystemData.name.c_str()),
        BuiltStarCount,
        PlanetMeshes.Num(),
        AtmosphereMeshes.Num(),
        RingMeshes.Num(),
        NebulaMeshes.Num(),
        BeaconMesh ? TEXT("yes") : TEXT("no"),
        AsteroidBeltISM->GetInstanceCount(),
        bUsingAuthoredMaterials ? TEXT("yes") : TEXT("fallback"));
}

int32 ASpacewarStarSystemActor::GetAsteroidInstanceCount() const
{
    return AsteroidBeltISM ? AsteroidBeltISM->GetInstanceCount() : 0;
}

void ASpacewarStarSystemActor::RefreshTransformsFromOrigin(const SpacewarCore::OriginShiftFrame& OriginFrame)
{
    if (!bBaseActorLocationCaptured)
    {
        BaseActorLocationCm = GetActorLocation();
        bBaseActorLocationCaptured = true;
    }

    const SpacewarCore::Vec3d& CurrentOrigin = OriginFrame.GetOrigin().value;
    const double CmPerMeter = BuildDistanceCompression * SpacewarCore::kUnrealCmPerMeter;
    const FVector OffsetCm(
        (BuildOriginMeters.x - CurrentOrigin.x) * CmPerMeter,
        (BuildOriginMeters.y - CurrentOrigin.y) * CmPerMeter,
        (BuildOriginMeters.z - CurrentOrigin.z) * CmPerMeter);

    SetActorLocation(BaseActorLocationCm + OffsetCm, false, nullptr, ETeleportType::TeleportPhysics);
    ++OriginRefreshCount;
}
