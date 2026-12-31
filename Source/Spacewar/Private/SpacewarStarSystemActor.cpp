// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarStarSystemActor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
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

    // 360-deg camera/origin-centered procedural starfield sky-dome (pinned to world (0,0,0) across origin shifts).
    SkyBackdropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SkyBackdropMesh"));
    SkyBackdropMesh->SetupAttachment(SystemRoot);
    SkyBackdropMesh->SetUsingAbsoluteLocation(true);
    SkyBackdropMesh->SetUsingAbsoluteRotation(true);
    SkyBackdropMesh->SetRelativeLocation(FVector::ZeroVector);
    SkyBackdropMesh->SetRelativeScale3D(FVector(SkyDomeRadiusCm / 50.0));
    SkyBackdropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SkyBackdropMesh->SetCastShadow(false);
    SkyBackdropMesh->bReceivesDecals = false;
    SkyBackdropMesh->bNeverDistanceCull = true;
    SkyBackdropMesh->SetBoundsScale(100.0f);

    PrimaryStarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryStarMesh"));
    PrimaryStarMesh->SetupAttachment(SystemRoot);
    PrimaryStarMesh->SetCastShadow(false);
    PrimaryStarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PrimaryStarMesh->bNeverDistanceCull = true;
    PrimaryStarMesh->SetBoundsScale(10.0f);

    PrimaryStarLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PrimaryStarLight"));
    PrimaryStarLight->SetupAttachment(PrimaryStarMesh);
    PrimaryStarLight->SetAttenuationRadius(1.0e8f);
    PrimaryStarLight->SetIntensity(2.5e6f);

    // System-wide movable DirectionalLight tracking the primary star -> illuminates ship, Waystation,
    // NPCs, and planets across full astronomical distances without point-light attenuation cutoff.
    PrimaryStarDirectionalLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("PrimaryStarDirectionalLight"));
    PrimaryStarDirectionalLight->SetupAttachment(SystemRoot);
    PrimaryStarDirectionalLight->SetMobility(EComponentMobility::Movable);
    PrimaryStarDirectionalLight->SetIntensity(5.0f);
    PrimaryStarDirectionalLight->SetLightColor(PrimaryStarLightColor);
    PrimaryStarDirectionalLight->SetCastShadows(true);
    PrimaryStarDirectionalLight->SetAtmosphereSunLight(false);
    PrimaryStarDirectionalLight->DynamicShadowDistanceMovableLight = 120000.0f;
    PrimaryStarDirectionalLight->LightSourceAngle = 2.0f;

    // Subtle deep-space ambient fill so shadow sides of metallic ships, Waystation, and planets
    // retain crisp PBR legibility instead of crushing to #000000.
    SpaceAmbientSkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SpaceAmbientSkyLight"));
    SpaceAmbientSkyLight->SetupAttachment(SystemRoot);
    SpaceAmbientSkyLight->SetMobility(EComponentMobility::Movable);
    SpaceAmbientSkyLight->SourceType = ESkyLightSourceType::SLS_CapturedScene;
    SpaceAmbientSkyLight->bRealTimeCapture = false;
    SpaceAmbientSkyLight->bCaptureEmissiveOnly = true;
    SpaceAmbientSkyLight->bLowerHemisphereIsBlack = false;
    SpaceAmbientSkyLight->LowerHemisphereColor = FLinearColor(0.08f, 0.12f, 0.18f, 1.0f);
    SpaceAmbientSkyLight->SkyDistanceThreshold = 1.0e6f;
    SpaceAmbientSkyLight->SetIntensity(0.35f);
    SpaceAmbientSkyLight->SetLightColor(FLinearColor(0.48f, 0.68f, 0.90f, 1.0f));

    AsteroidBeltISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("AsteroidBeltISM"));
    AsteroidBeltISM->SetupAttachment(SystemRoot);
    AsteroidBeltISM->SetCastShadow(false);

    StarfieldComponent = CreateDefaultSubobject<USpacewarStarfieldComponent>(TEXT("StarfieldComponent"));
    StarfieldComponent->SetupAttachment(SystemRoot);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultSphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (DefaultSphere.Succeeded())
    {
        SphereMeshAsset = DefaultSphere.Object;
        SkyBackdropMesh->SetStaticMesh(SphereMeshAsset);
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

void ASpacewarStarSystemActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (!bAutoBuildPreviewInEditor || HasAnyFlags(RF_ClassDefaultObject))
    {
        return;
    }

    UWorld* World = GetWorld();
    if (World && (World->WorldType == EWorldType::Editor || World->WorldType == EWorldType::EditorPreview))
    {
        BuildEditorPreviewDorvi293();
    }
}

void ASpacewarStarSystemActor::BeginPlay()
{
    Super::BeginPlay();
    BuildFromActiveSubsystem();
}

void ASpacewarStarSystemActor::EnsureSkyBackdropConfigured()
{
    if (SkyBackdropMesh)
    {
        if (SphereMeshAsset && SkyBackdropMesh->GetStaticMesh() != SphereMeshAsset)
        {
            SkyBackdropMesh->SetStaticMesh(SphereMeshAsset);
        }
        SkyBackdropMesh->SetWorldLocation(FVector::ZeroVector);
        SkyBackdropMesh->SetWorldRotation(FRotator::ZeroRotator);
        SkyBackdropMesh->SetRelativeScale3D(FVector(SkyDomeRadiusCm / 50.0));

        bool bFallback = true;
        UMaterialInterface* StarfieldMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(
            ESpacewarMaterialSlot::Starfield, /*bAllowFallback=*/true, bFallback);
        if (StarfieldMat)
        {
            if (!SkyBackdropMaterialInstance || SkyBackdropMaterialInstance->Parent != StarfieldMat)
            {
                SkyBackdropMaterialInstance = UMaterialInstanceDynamic::Create(StarfieldMat, this);
            }
            if (SkyBackdropMaterialInstance)
            {
                if (!bFallback)
                {
                    SkyBackdropMaterialInstance->SetScalarParameterValue(TEXT("SkyDomeMode"), 1.0f);
                    SkyBackdropMaterialInstance->SetScalarParameterValue(TEXT("BrightnessScale"), 1.45f);
                    SkyBackdropMaterialInstance->SetScalarParameterValue(TEXT("DustIntensity"), 0.72f);
                    SkyBackdropMaterialInstance->SetScalarParameterValue(TEXT("Scintillate"), 0.0f);
                }
                else
                {
                    SkyBackdropMaterialInstance->SetVectorParameterValue(
                        TEXT("Color"), FLinearColor(0.01f, 0.015f, 0.03f, 1.0f));
                }
                SkyBackdropMesh->SetMaterial(0, SkyBackdropMaterialInstance);
            }
        }
    }

    if (StarfieldComponent)
    {
        StarfieldComponent->SetWorldLocation(FVector::ZeroVector);
        StarfieldComponent->SetWorldRotation(FRotator::ZeroRotator);
    }
}

void ASpacewarStarSystemActor::UpdateStarLightingFromPrimaryStar()
{
    if (SkyBackdropMesh)
    {
        SkyBackdropMesh->SetWorldLocation(FVector::ZeroVector);
    }
    if (StarfieldComponent)
    {
        StarfieldComponent->SetWorldLocation(FVector::ZeroVector);
    }

    if (PrimaryStarDirectionalLight && PrimaryStarMesh)
    {
        const FVector StarWorldLoc = PrimaryStarMesh->GetComponentLocation();
        // Shine from the primary star directly toward local render origin (0,0,0) where the player sits.
        FVector LightDir = (-StarWorldLoc).GetSafeNormal();
        if (LightDir.IsNearlyZero())
        {
            LightDir = FVector(0.85f, -0.45f, -0.25f).GetSafeNormal();
        }
        PrimaryStarDirectionalLight->SetWorldRotation(LightDir.Rotation());
        PrimaryStarDirectionalLight->SetLightColor(PrimaryStarLightColor);
    }

    if (SpaceAmbientSkyLight)
    {
        if (UWorld* World = GetWorld())
        {
            if (World->Scene)
            {
                SpaceAmbientSkyLight->RecaptureSky();
            }
        }
    }
}

void ASpacewarStarSystemActor::BuildEditorPreviewDorvi293()
{
    const SpacewarCore::StarSystemData DebugSys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    SpacewarCore::OriginShiftFrame PreviewOrigin(SpacewarCore::kDefaultOriginShiftThresholdMeters);
    PreviewOrigin.ForceOrigin({{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}});
    const SpacewarCore::ScaleModel Scale{OrbitalDistanceCompression, BodyRadiusCompression};

    BuildFromData(DebugSys, PreviewOrigin, Scale);

    if (StarfieldComponent)
    {
        StarfieldComponent->PopulateDeterministicBackdrop(static_cast<int64>(DebugSys.sectorId.value), StarfieldComponent->MinCatalogStarCount);
    }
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

    EnsureSkyBackdropConfigured();

    if (StarfieldComponent)
    {
        StarfieldComponent->EnsureStarfieldMaterialLoaded();
    }

    const double DistScaleRatio = FMath::Max(1.0e-9, Scale.distanceCompression / 1.0e-5);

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

            // Explicit visual presentation scale (does NOT alter SpacewarCore SI physics):
            // Renders a vivid ~4.3 deg solar disk for Dorvi-293 A at 1.0 AU (1.496e8 cm).
            double StarRadiusCm = 0.0;
            if (bUseCelestialPresentationScale)
            {
                const double BaseSolarVisualCm = 5.4e6 * DistScaleRatio;
                StarRadiusCm = bCompactRemnant
                    ? FMath::Max(1.85e6 * DistScaleRatio, 750.0)
                    : FMath::Clamp(BaseSolarVisualCm * FMath::Pow(FMath::Max(0.15, Star.radiusSolar), 0.35),
                        2.5e6 * DistScaleRatio, 1.2e7 * DistScaleRatio);
            }
            else
            {
                StarRadiusCm = bCompactRemnant
                    ? 750.0
                    : FMath::Max(500.0, Star.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.05);
            }
            PrimaryStarMesh->SetRelativeScale3D(FVector(StarRadiusCm / 50.0));
            PrimaryStarLightColor = FLinearColor(
                FMath::Clamp(static_cast<float>(Star.colorRGB.r * 0.85 + 0.15), 0.35f, 1.0f),
                FMath::Clamp(static_cast<float>(Star.colorRGB.g * 0.85 + 0.15), 0.35f, 1.0f),
                FMath::Clamp(static_cast<float>(Star.colorRGB.b * 0.85 + 0.12), 0.30f, 1.0f),
                1.0f);
            PrimaryStarLight->SetLightColor(PrimaryStarLightColor);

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
            CompMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            CompMesh->bNeverDistanceCull = true;
            CompMesh->SetBoundsScale(10.0f);
            double RadiusCm = 0.0;
            if (bUseCelestialPresentationScale)
            {
                const double BaseCompVisualCm = 4.2e6 * DistScaleRatio;
                RadiusCm = bCompactRemnant
                    ? FMath::Max(1.85e6 * DistScaleRatio, 650.0)
                    : FMath::Clamp(BaseCompVisualCm * FMath::Pow(FMath::Max(0.15, Star.radiusSolar), 0.35),
                        1.8e6 * DistScaleRatio, 9.0e6 * DistScaleRatio);
            }
            else
            {
                RadiusCm = bCompactRemnant ? 650.0 : FMath::Max(450.0, Star.radiusSolar * 695700.0 * 1000.0 * Scale.bodyRadiusCompression * 0.04);
            }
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
                // Ensure sunlit rocky/airless worlds keep readable geological surface contrast under deep-space directional lighting.
                const float MinAlbedo = (P.archetype == SpacewarCore::PlanetArchetype::Rocky ||
                                         P.archetype == SpacewarCore::PlanetArchetype::Airless) ? 0.14f : 0.04f;
                PlanetMID->SetVectorParameterValue(TEXT("PrimaryColor"), FLinearColor(
                    FMath::Max(MinAlbedo, static_cast<float>(P.surfacePrimaryRgb.r)),
                    FMath::Max(MinAlbedo, static_cast<float>(P.surfacePrimaryRgb.g)),
                    FMath::Max(MinAlbedo, static_cast<float>(P.surfacePrimaryRgb.b)),
                    1.0f));
                PlanetMID->SetVectorParameterValue(TEXT("SecondaryColor"), FLinearColor(
                    FMath::Max(MinAlbedo + 0.08f, static_cast<float>(P.surfaceSecondaryRgb.r)),
                    FMath::Max(MinAlbedo + 0.08f, static_cast<float>(P.surfaceSecondaryRgb.g)),
                    FMath::Max(MinAlbedo + 0.08f, static_cast<float>(P.surfaceSecondaryRgb.b)),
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

        double RadiusCm = 0.0;
        if (bUseCelestialPresentationScale)
        {
            // Explicit visual presentation scale: ~9.9 deg disc (23.5 deg with rings) for nearby
            // hero world Dorvi-293 I at 1.12 AU, ~6.8 deg for Dorvi-293 II at 1.48 AU, clamped
            // safely below inter-orbital spacing so planets never collide with ship or neighbors.
            const double RefEarthVisualCm = 1.35e7 * DistScaleRatio;
            const double NormRadius = FMath::Max(0.25, P.radiusKm / 6371.0);
            RadiusCm = FMath::Clamp(
                RefEarthVisualCm * FMath::Pow(NormRadius, 0.42),
                6.5e6 * DistScaleRatio,
                3.2e7 * DistScaleRatio);
        }
        else
        {
            RadiusCm = FMath::Max(250.0, P.radiusKm * 1000.0 * Scale.bodyRadiusCompression * 0.15);
        }
        MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MeshComp->SetCastShadow(false);
        MeshComp->bNeverDistanceCull = true;
        MeshComp->SetBoundsScale(10.0f);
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
                    AtmoMID->SetScalarParameterValue(TEXT("OpticalDepth"), FMath::Clamp(static_cast<float>(P.atmosphere.surfacePressureAtm * 0.45 + 0.55), 0.45f, 1.35f));
                    AtmoMID->SetScalarParameterValue(TEXT("MieFactor"), FMath::Clamp(static_cast<float>(P.atmosphere.mieFactor + 0.18), 0.12f, 0.65f));
                    AtmoMID->SetScalarParameterValue(TEXT("NormalizedAltitude"), 0.16f);
                    AtmoMID->SetScalarParameterValue(TEXT("Intensity"), 1.15f);

                    const FName AtmoName(*FString::Printf(TEXT("PlanetAtmosphere_%d"), i));
                    UStaticMeshComponent* AtmoComp = NewObject<UStaticMeshComponent>(this, AtmoName);
                    AtmoComp->SetupAttachment(MeshComp);
                    AtmoComp->SetStaticMesh(SphereMeshAsset);
                    AtmoComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    AtmoComp->SetCastShadow(false);
                    AtmoComp->bNeverDistanceCull = true;
                    AtmoComp->SetBoundsScale(10.0f);
                    AtmoComp->SetRelativeScale3D(FVector(1.06f));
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
            RingComp->bNeverDistanceCull = true;
            RingComp->SetBoundsScale(10.0f);
            // Tilt ring disc off the ecliptic plane so rings read with rich 3D depth from orbital viewpoints.
            const float RingTiltPitch = FMath::Clamp(static_cast<float>(P.axialTiltDeg), 18.0f, 34.0f);
            RingComp->SetRelativeRotation(FRotator(RingTiltPitch, 14.0f, -12.0f));
            const double OuterScale = FMath::Max(2.3, P.rings.outerRadiusKm / FMath::Max(1.0, P.radiusKm));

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
    UpdateStarLightingFromPrimaryStar();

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
    // Keep distant 360-deg sky-dome & catalog starfield pinned at render origin (0,0,0)
    // and update directional sunlight direction from shifted primary star.
    UpdateStarLightingFromPrimaryStar();
    ++OriginRefreshCount;
}
