// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarStarSystemActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
    for (UStaticMeshComponent* OldMesh : PlanetMeshes)
    {
        if (OldMesh) OldMesh->DestroyComponent();
    }
    PlanetMeshes.Empty();
    AsteroidBeltISM->ClearInstances();

    if (!SystemData.stars.empty())
    {
        const SpacewarCore::StarData& Primary = SystemData.stars[0];
        const double StarRadiusCm = FMath::Max(500.0, Primary.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.05);
        PrimaryStarMesh->SetWorldScale3D(FVector(StarRadiusCm / 50.0));
        PrimaryStarLight->SetLightColor(FLinearColor(
            static_cast<float>(Primary.colorRGB.r),
            static_cast<float>(Primary.colorRGB.g),
            static_cast<float>(Primary.colorRGB.b)));
    }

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

        const double RadiusCm = FMath::Max(250.0, P.radiusKm * 1000.0 * Scale.bodyRadiusCompression * 0.15);
        MeshComp->SetRelativeScale3D(FVector(RadiusCm / 50.0));
        MeshComp->RegisterComponent();
        PlanetMeshes.Add(MeshComp);
    }

    // Populate first asteroid belt deterministically via InstancedStaticMeshComponent.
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

    UE_LOG(LogSpacewar, Log, TEXT("Built StarSystemActor '%s' with %d planets and %d asteroid instances"),
        UTF8_TO_TCHAR(SystemData.name.c_str()),
        PlanetMeshes.Num(),
        AsteroidBeltISM->GetInstanceCount());
}
