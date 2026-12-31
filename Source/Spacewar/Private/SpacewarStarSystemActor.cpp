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
    for (UStaticMeshComponent* OldMesh : CompanionStarMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    CompanionStarMeshes.Empty();

    for (UStaticMeshComponent* OldMesh : PlanetMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    PlanetMeshes.Empty();

    for (UStaticMeshComponent* OldMesh : RingMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    RingMeshes.Empty();

    if (BeaconMesh)
    {
        BeaconMesh->DestroyComponent();
        BeaconMesh = nullptr;
    }

    AsteroidBeltISM->ClearInstances();
    BuiltStarCount = 0;

    UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

    // 1. Primary star & any companion stars (e.g., Dorvi-293 B Pulsar)
    for (int32 sIdx = 0; sIdx < static_cast<int32>(SystemData.stars.size()); ++sIdx)
    {
        const SpacewarCore::StarData& Star = SystemData.stars[sIdx];
        if (sIdx == 0)
        {
            const double StarRadiusCm = FMath::Max(500.0, Star.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.05);
            PrimaryStarMesh->SetWorldScale3D(FVector(StarRadiusCm / 50.0));
            PrimaryStarLight->SetLightColor(FLinearColor(
                static_cast<float>(Star.colorRGB.r),
                static_cast<float>(Star.colorRGB.g),
                static_cast<float>(Star.colorRGB.b)));
            if (BaseMat)
            {
                UMaterialInstanceDynamic* StarMID = UMaterialInstanceDynamic::Create(BaseMat, this);
                StarMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                    static_cast<float>(Star.colorRGB.r * 2.5),
                    static_cast<float>(Star.colorRGB.g * 2.5),
                    static_cast<float>(Star.colorRGB.b * 2.5)));
                PrimaryStarMesh->SetMaterial(0, StarMID);
            }
            ++BuiltStarCount;
        }
        else if (SphereMeshAsset)
        {
            const SpacewarCore::SystemCoordMeters StarPosM{{Star.localPositionMeters.x, Star.localPositionMeters.y, Star.localPositionMeters.z}};
            const SpacewarCore::UnrealRenderCoordCm StarPosCm = OriginFrame.SystemToUnrealCm(StarPosM, Scale);
            const FName CompName(*FString::Printf(TEXT("CompanionStarMesh_%d"), sIdx));
            UStaticMeshComponent* CompMesh = NewObject<UStaticMeshComponent>(this, CompName);
            CompMesh->SetupAttachment(SystemRoot);
            CompMesh->SetStaticMesh(SphereMeshAsset);
            CompMesh->SetCastShadow(false);
            CompMesh->SetRelativeLocation(FVector(StarPosCm.value.x, StarPosCm.value.y, StarPosCm.value.z));
            const bool bCompactRemnant = (Star.spectralClass == SpacewarCore::SpectralClass::Pulsar ||
                                          Star.spectralClass == SpacewarCore::SpectralClass::NeutronStar ||
                                          Star.spectralClass == SpacewarCore::SpectralClass::BlackHole);
            const double RadiusCm = bCompactRemnant ? 650.0 : FMath::Max(450.0, Star.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.04);
            CompMesh->SetRelativeScale3D(FVector(RadiusCm / 50.0));
            if (BaseMat)
            {
                UMaterialInstanceDynamic* CompMID = UMaterialInstanceDynamic::Create(BaseMat, this);
                const FLinearColor Tint = bCompactRemnant
                    ? FLinearColor(0.45f, 0.85f, 1.0f)
                    : FLinearColor(static_cast<float>(Star.colorRGB.r * 2.0), static_cast<float>(Star.colorRGB.g * 2.0), static_cast<float>(Star.colorRGB.b * 2.0));
                CompMID->SetVectorParameterValue(TEXT("Color"), Tint);
                CompMesh->SetMaterial(0, CompMID);
            }
            CompMesh->RegisterComponent();
            CompanionStarMeshes.Add(CompMesh);
            ++BuiltStarCount;
        }
    }

    // 2. Planets and optional planetary ring discs
    for (int32 i = 0; i < static_cast<int32>(SystemData.planets.size()); ++i)
    {
        const SpacewarCore::PlanetData& P = SystemData.planets[i];
        if (P.destroyed || !SphereMeshAsset) continue;

        const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, 0.0);
        const SpacewarCore::UnrealRenderCoordCm PosCm = OriginFrame.SystemToUnrealCm(PosM, Scale);

        const FName CompName(*FString::Printf(TEXT("PlanetMesh_%d"), i));
        UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(this, CompName);
        MeshComp->SetupAttachment(SystemRoot);
        MeshComp->SetStaticMesh(SphereMeshAsset);
        MeshComp->SetRelativeLocation(FVector(PosCm.value.x, PosCm.value.y, PosCm.value.z));

        if (BaseMat)
        {
            UMaterialInstanceDynamic* PlanetMID = UMaterialInstanceDynamic::Create(BaseMat, this);
            PlanetMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                static_cast<float>(P.surfacePrimaryRgb.r),
                static_cast<float>(P.surfacePrimaryRgb.g),
                static_cast<float>(P.surfacePrimaryRgb.b)));
            MeshComp->SetMaterial(0, PlanetMID);
        }

        const double RadiusCm = FMath::Max(250.0, P.radiusKm * 1000.0 * Scale.bodyRadiusCompression * 0.15);
        MeshComp->SetRelativeScale3D(FVector(RadiusCm / 50.0));
        MeshComp->RegisterComponent();
        PlanetMeshes.Add(MeshComp);

        if (P.rings.hasRings && RingMeshAsset)
        {
            const FName RingName(*FString::Printf(TEXT("PlanetRing_%d"), i));
            UStaticMeshComponent* RingComp = NewObject<UStaticMeshComponent>(this, RingName);
            RingComp->SetupAttachment(MeshComp);
            RingComp->SetStaticMesh(RingMeshAsset);
            RingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            RingComp->SetCastShadow(false);
            const double OuterScale = FMath::Max(2.2, P.rings.outerRadiusKm / FMath::Max(1.0, P.radiusKm));
            RingComp->SetRelativeScale3D(FVector(OuterScale, OuterScale, 0.02));
            if (BaseMat)
            {
                UMaterialInstanceDynamic* RingMID = UMaterialInstanceDynamic::Create(BaseMat, this);
                RingMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(
                    static_cast<float>(P.rings.tintRgb.r),
                    static_cast<float>(P.rings.tintRgb.g),
                    static_cast<float>(P.rings.tintRgb.b)));
                RingComp->SetMaterial(0, RingMID);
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
        if (BaseMat)
        {
            UMaterialInstanceDynamic* BeaconMID = UMaterialInstanceDynamic::Create(BaseMat, this);
            BeaconMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.68f, 0.18f));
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

    UE_LOG(LogSpacewar, Log, TEXT("Built StarSystemActor '%s' (%d stars, %d planets, %d rings, beacon=%s, %d asteroids)"),
        UTF8_TO_TCHAR(SystemData.name.c_str()),
        BuiltStarCount,
        PlanetMeshes.Num(),
        RingMeshes.Num(),
        BeaconMesh ? TEXT("yes") : TEXT("no"),
        AsteroidBeltISM->GetInstanceCount());
}

int32 ASpacewarStarSystemActor::GetAsteroidInstanceCount() const
{
    return AsteroidBeltISM ? AsteroidBeltISM->GetInstanceCount() : 0;
}
