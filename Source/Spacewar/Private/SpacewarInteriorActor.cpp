// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarInteriorActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Spacewar.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarUniverseSubsystem.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// Visual Style Guide ("Industrial Celestial Cartography") PBR palette.
const FLinearColor kMatteSlateWall(0.14f, 0.17f, 0.21f, 1.0f);
const FLinearColor kDarkBulkhead(0.18f, 0.21f, 0.26f, 1.0f);
const FLinearColor kDeckFloor(0.10f, 0.12f, 0.15f, 1.0f);
const FLinearColor kDeckWalkwayStrip(0.20f, 0.24f, 0.29f, 1.0f);
const FLinearColor kCeilingTruss(0.15f, 0.18f, 0.22f, 1.0f);
const FLinearColor kConsoleChassis(0.21f, 0.25f, 0.30f, 1.0f);
const FLinearColor kCeramicTile(0.38f, 0.36f, 0.32f, 1.0f);
const FLinearColor kDoorLeafMetal(0.20f, 0.24f, 0.30f, 1.0f);
const FLinearColor kCanopyGlassTint(0.10f, 0.22f, 0.26f, 0.22f);

const FLinearColor kCoolantTeal(0.14f, 0.72f, 0.68f, 1.0f);
const FLinearColor kPowerOchre(0.86f, 0.56f, 0.14f, 1.0f);
const FLinearColor kOxygenChalk(0.84f, 0.87f, 0.90f, 1.0f);
const FLinearColor kHazardOrange(0.94f, 0.48f, 0.10f, 1.0f);

const FLinearColor kStatusTeal(0.22f, 0.92f, 0.86f, 1.0f);
const FLinearColor kStatusAmber(0.98f, 0.64f, 0.16f, 1.0f);
const FLinearColor kStatusRed(1.0f, 0.16f, 0.10f, 1.0f);
const FLinearColor kStatusIsolated(0.40f, 0.58f, 0.80f, 1.0f);
const FLinearColor kStatusOffline(0.90f, 0.34f, 0.12f, 1.0f);
const FLinearColor kReactorPlasmaNominal(0.24f, 0.92f, 1.0f, 1.0f);

const FColor kTextTeal(72, 238, 224, 255);
const FColor kTextAmber(248, 178, 56, 255);
const FColor kTextRed(255, 68, 48, 255);
const FColor kTextIsolated(132, 178, 226, 255);
const FColor kTextOffline(232, 118, 64, 255);

constexpr float kBulkheadHalfThicknessCm = 7.0f;
constexpr float kDoorwayHalfWidthCm = 74.0f;
constexpr float kDoorwayHeightCm = 226.0f;
constexpr float kDoorLeafClosedYCm = 37.0f;
constexpr float kDoorLeafOpenYCm = 114.0f;

constexpr float kDoor1XCm = 260.0f;
constexpr float kDoor2XCm = -260.0f;
constexpr float kDoor3XCm = -640.0f;

constexpr float kStationDisplayWorldSizeCm = 7.2f;
constexpr float kDoorLabelWorldSizeCm = 6.4f;
} // namespace

ASpacewarInteriorActor::ASpacewarInteriorActor()
{
    PrimaryActorTick.bCanEverTick = true;

    InteriorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("InteriorRoot"));
    InteriorRoot->SetUsingAbsoluteScale(true);
    SetRootComponent(InteriorRoot);

    CockpitRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CockpitRoot"));
    CockpitRoot->SetupAttachment(InteriorRoot);

    EngineeringRoot = CreateDefaultSubobject<USceneComponent>(TEXT("EngineeringRoot"));
    EngineeringRoot->SetupAttachment(InteriorRoot);

    CargoBayRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CargoBayRoot"));
    CargoBayRoot->SetupAttachment(InteriorRoot);

    AirlockRoot = CreateDefaultSubobject<USceneComponent>(TEXT("AirlockRoot"));
    AirlockRoot->SetupAttachment(InteriorRoot);

    CockpitLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CockpitLight"));
    CockpitLight->SetupAttachment(CockpitRoot);
    CockpitLight->SetRelativeLocation(FVector(450.0f, 0.0f, 232.0f));
    CockpitLight->SetAttenuationRadius(680.0f);
    CockpitLight->SetIntensity(GetNominalLightIntensity(ESpacewarCompartment::Cockpit));
    CockpitLight->SetLightColor(GetNominalLightColor(ESpacewarCompartment::Cockpit));

    EngineeringLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EngineeringLight"));
    EngineeringLight->SetupAttachment(EngineeringRoot);
    EngineeringLight->SetRelativeLocation(FVector(0.0f, 0.0f, 244.0f));
    EngineeringLight->SetAttenuationRadius(820.0f);
    EngineeringLight->SetIntensity(GetNominalLightIntensity(ESpacewarCompartment::Engineering));
    EngineeringLight->SetLightColor(GetNominalLightColor(ESpacewarCompartment::Engineering));

    CargoBayLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CargoBayLight"));
    CargoBayLight->SetupAttachment(CargoBayRoot);
    CargoBayLight->SetRelativeLocation(FVector(-450.0f, 0.0f, 238.0f));
    CargoBayLight->SetAttenuationRadius(720.0f);
    CargoBayLight->SetIntensity(GetNominalLightIntensity(ESpacewarCompartment::CargoBay));
    CargoBayLight->SetLightColor(GetNominalLightColor(ESpacewarCompartment::CargoBay));

    AirlockLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AirlockLight"));
    AirlockLight->SetupAttachment(AirlockRoot);
    AirlockLight->SetRelativeLocation(FVector(-770.0f, 0.0f, 224.0f));
    AirlockLight->SetAttenuationRadius(560.0f);
    AirlockLight->SetIntensity(GetNominalLightIntensity(ESpacewarCompartment::Airlock));
    AirlockLight->SetLightColor(GetNominalLightColor(ESpacewarCompartment::Airlock));

    ReactorCoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ReactorCoreLight"));
    ReactorCoreLight->SetupAttachment(EngineeringRoot);
    ReactorCoreLight->SetRelativeLocation(FVector(0.0f, 0.0f, 135.0f));
    ReactorCoreLight->SetAttenuationRadius(420.0f);
    ReactorCoreLight->SetIntensity(1400.0f);
    ReactorCoreLight->SetLightColor(FLinearColor(0.22f, 0.88f, 0.96f));

    AirlockPressureWarningLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AirlockPressureWarningLight"));
    AirlockPressureWarningLight->SetupAttachment(AirlockRoot);
    AirlockPressureWarningLight->SetRelativeLocation(FVector(-856.0f, 0.0f, 206.0f));
    AirlockPressureWarningLight->SetAttenuationRadius(460.0f);
    AirlockPressureWarningLight->SetIntensity(280.0f);
    AirlockPressureWarningLight->SetLightColor(FLinearColor(1.0f, 0.14f, 0.08f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        CubeMeshAsset = CubeFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderFinder.Succeeded())
    {
        CylinderMeshAsset = CylinderFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereFinder.Succeeded())
    {
        SphereMeshAsset = SphereFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        BasicShapeMaterialAsset = MatFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> DefaultMatFinder(TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    if (DefaultMatFinder.Succeeded())
    {
        DefaultFallbackMaterialAsset = DefaultMatFinder.Object;
    }
}

void ASpacewarInteriorActor::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    if (!HasAnyFlags(RF_ClassDefaultObject) && GetWorld())
    {
        BuildInteriorGeometry();
    }
}

void ASpacewarInteriorActor::BeginPlay()
{
    Super::BeginPlay();

    BuildInteriorGeometry();

    if (!AttachedShip.IsValid())
    {
        if (ASpacewarShipPawn* ParentShip = Cast<ASpacewarShipPawn>(GetAttachParentActor()))
        {
            AttachToShip(ParentShip);
        }
    }

    SyncDoorsFromSimulation(0.0f, true);
    UpdateLightingFromShipSystems(0.0f);
    UpdateStationStatusVisuals();
    if (!bExternalMfdOverrideActive)
    {
        RefreshCockpitMFDsFromAttachedShip();
    }
}

void ASpacewarInteriorActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    SyncDoorsFromSimulation(DeltaTime, false);
    UpdateLightingFromShipSystems(DeltaTime);
    UpdateStationStatusVisuals();
    if (!bExternalMfdOverrideActive)
    {
        RefreshCockpitMFDsFromAttachedShip();
    }
}

UMaterialInterface* ASpacewarInteriorActor::TryLoadAuthoredMaterial(
    const TCHAR* PackagePath,
    const TCHAR* ObjectPath,
    bool& bOutAuthored) const
{
    bOutAuthored = false;
    if (PackagePath && ObjectPath && FPackageName::DoesPackageExist(PackagePath))
    {
        if (UMaterialInterface* AuthoredMat = LoadObject<UMaterialInterface>(nullptr, ObjectPath))
        {
            bOutAuthored = true;
            return AuthoredMat;
        }
    }

    if (BasicShapeMaterialAsset)
    {
        return BasicShapeMaterialAsset.Get();
    }
    return DefaultFallbackMaterialAsset.Get();
}

void ASpacewarInteriorActor::EnsureBasicShapeAssets()
{
    if (!CubeMeshAsset)
    {
        CubeMeshAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    }
    if (!CylinderMeshAsset)
    {
        CylinderMeshAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    }
    if (!SphereMeshAsset)
    {
        SphereMeshAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    }
    if (!BasicShapeMaterialAsset)
    {
        BasicShapeMaterialAsset = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    }
    if (!DefaultFallbackMaterialAsset)
    {
        DefaultFallbackMaterialAsset = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    }

    // Load Sprint 2 authored uncheckered PBR interior materials with safe fallback.
    InteriorHullMaterial = TryLoadAuthoredMaterial(InteriorHullMaterialPkg, InteriorHullMaterialObj, bUsingAuthoredHullMaterial);
    InteriorDeckMaterial = TryLoadAuthoredMaterial(InteriorDeckMaterialPkg, InteriorDeckMaterialObj, bUsingAuthoredDeckMaterial);
    InteriorEmissiveMaterial = TryLoadAuthoredMaterial(InteriorEmissiveMaterialPkg, InteriorEmissiveMaterialObj, bUsingAuthoredEmissiveMaterial);
    InteriorGlassMaterial = TryLoadAuthoredMaterial(InteriorGlassMaterialPkg, InteriorGlassMaterialObj, bUsingAuthoredGlassMaterial);
}

UMaterialInterface* ASpacewarInteriorActor::GetSurfaceBaseMaterial(ESpacewarInteriorSurfaceType SurfaceType) const
{
    switch (SurfaceType)
    {
    case ESpacewarInteriorSurfaceType::Hull:     return InteriorHullMaterial.Get();
    case ESpacewarInteriorSurfaceType::Deck:     return InteriorDeckMaterial.Get();
    case ESpacewarInteriorSurfaceType::Emissive: return InteriorEmissiveMaterial.Get();
    case ESpacewarInteriorSurfaceType::Glass:    return InteriorGlassMaterial.Get();
    }
    return InteriorHullMaterial ? InteriorHullMaterial.Get() : BasicShapeMaterialAsset.Get();
}

void ASpacewarInteriorActor::ApplyColorToMID(
    UMaterialInstanceDynamic* MID,
    ESpacewarInteriorSurfaceType SurfaceType,
    const FLinearColor& Color,
    float EmissiveStrength) const
{
    if (!MID)
    {
        return;
    }

    // Set exact authored parameter names (matching Tools/ue59_generate_assets.py M_SpacewarInterior*).
    const FLinearColor EffectiveColor = (SurfaceType == ESpacewarInteriorSurfaceType::Emissive && !bUsingAuthoredEmissiveMaterial)
        ? FLinearColor(Color.R * EmissiveStrength, Color.G * EmissiveStrength, Color.B * EmissiveStrength, Color.A)
        : Color;

    MID->SetVectorParameterValue(TEXT("Color"), EffectiveColor);

    switch (SurfaceType)
    {
    case ESpacewarInteriorSurfaceType::Hull:
        MID->SetScalarParameterValue(TEXT("Roughness"), 0.54f);
        MID->SetScalarParameterValue(TEXT("Metallic"), 0.28f);
        break;
    case ESpacewarInteriorSurfaceType::Deck:
        MID->SetScalarParameterValue(TEXT("Roughness"), 0.40f);
        MID->SetScalarParameterValue(TEXT("Metallic"), 0.68f);
        break;
    case ESpacewarInteriorSurfaceType::Emissive:
        MID->SetScalarParameterValue(TEXT("EmissiveIntensity"), EmissiveStrength);
        break;
    case ESpacewarInteriorSurfaceType::Glass:
        MID->SetScalarParameterValue(TEXT("Opacity"), FMath::Clamp(Color.A, 0.08f, 0.35f));
        MID->SetScalarParameterValue(TEXT("BaseOpacity"), FMath::Clamp(Color.A, 0.08f, 0.35f));
        MID->SetScalarParameterValue(TEXT("FresnelOpacity"), 0.46f);
        MID->SetScalarParameterValue(TEXT("SpecularTint"), 0.55f);
        break;
    }
}

UMaterialInstanceDynamic* ASpacewarInteriorActor::CreateSurfaceMaterial(
    ESpacewarInteriorSurfaceType SurfaceType,
    const FLinearColor& Color,
    float EmissiveStrength)
{
    UMaterialInterface* BaseMat = GetSurfaceBaseMaterial(SurfaceType);
    if (!BaseMat)
    {
        return nullptr;
    }

    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this);
    if (MID)
    {
        ApplyColorToMID(MID, SurfaceType, Color, EmissiveStrength);
        DynamicMaterials.Add(MID);
    }
    return MID;
}

UStaticMeshComponent* ASpacewarInteriorActor::AddBoxPart(
    USceneComponent* Parent,
    const FString& PartName,
    const FVector& MinCm,
    const FVector& MaxCm,
    const FLinearColor& Color,
    bool bSolidCollision,
    const FRotator& Rotation,
    UMaterialInstanceDynamic** OutMID,
    ESpacewarInteriorSurfaceType SurfaceType,
    float EmissiveStrength)
{
    if (!Parent || !CubeMeshAsset)
    {
        return nullptr;
    }

    const FVector Center = (MinCm + MaxCm) * 0.5;
    const FVector Size = MaxCm - MinCm;
    const FVector Scale(
        FMath::Max(0.01, FMath::Abs(Size.X) / 100.0),
        FMath::Max(0.01, FMath::Abs(Size.Y) / 100.0),
        FMath::Max(0.01, FMath::Abs(Size.Z) / 100.0));

    UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(
        this,
        MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(*PartName)));
    if (!MeshComp)
    {
        return nullptr;
    }

    MeshComp->SetupAttachment(Parent);
    MeshComp->SetStaticMesh(CubeMeshAsset);
    MeshComp->SetRelativeLocation(Center);
    MeshComp->SetRelativeRotation(Rotation);
    MeshComp->SetRelativeScale3D(Scale);
    MeshComp->SetCollisionEnabled(bSolidCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    if (bSolidCollision)
    {
        MeshComp->SetCollisionProfileName(TEXT("BlockAll"));
    }
    if (SurfaceType == ESpacewarInteriorSurfaceType::Glass)
    {
        MeshComp->SetCastShadow(false);
        MeshComp->SetVisibility(bUsingAuthoredGlassMaterial);
        CanopyGlassMeshes.Add(MeshComp);
    }

    UMaterialInstanceDynamic* MID = CreateSurfaceMaterial(SurfaceType, Color, EmissiveStrength);
    if (MID)
    {
        MeshComp->SetMaterial(0, MID);
    }
    if (OutMID)
    {
        *OutMID = MID;
    }

    MeshComp->RegisterComponent();
    GeneratedStructureMeshes.Add(MeshComp);
    return MeshComp;
}

UStaticMeshComponent* ASpacewarInteriorActor::AddCylinderPart(
    USceneComponent* Parent,
    const FString& PartName,
    const FVector& CenterCm,
    float RadiusCm,
    float LengthCm,
    const FRotator& Rotation,
    const FLinearColor& Color,
    bool bSolidCollision,
    UMaterialInstanceDynamic** OutMID,
    ESpacewarInteriorSurfaceType SurfaceType,
    float EmissiveStrength)
{
    if (!Parent || !CylinderMeshAsset)
    {
        return nullptr;
    }

    UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(
        this,
        MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(*PartName)));
    if (!MeshComp)
    {
        return nullptr;
    }

    const float XYScale = FMath::Max(0.01f, RadiusCm / 50.0f);
    const float ZScale = FMath::Max(0.01f, LengthCm / 100.0f);

    MeshComp->SetupAttachment(Parent);
    MeshComp->SetStaticMesh(CylinderMeshAsset);
    MeshComp->SetRelativeLocation(CenterCm);
    MeshComp->SetRelativeRotation(Rotation);
    MeshComp->SetRelativeScale3D(FVector(XYScale, XYScale, ZScale));
    MeshComp->SetCollisionEnabled(bSolidCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    if (bSolidCollision)
    {
        MeshComp->SetCollisionProfileName(TEXT("BlockAll"));
    }

    UMaterialInstanceDynamic* MID = CreateSurfaceMaterial(SurfaceType, Color, EmissiveStrength);
    if (MID)
    {
        MeshComp->SetMaterial(0, MID);
    }
    if (OutMID)
    {
        *OutMID = MID;
    }

    MeshComp->RegisterComponent();
    GeneratedStructureMeshes.Add(MeshComp);
    return MeshComp;
}

UTextRenderComponent* ASpacewarInteriorActor::AddDiegeticTextDisplay(
    USceneComponent* Parent,
    const FString& DisplayName,
    const FVector& LocalPosCm,
    const FRotator& LocalRot,
    float WorldSizeCm,
    const FString& InitialText,
    const FColor& TextColor)
{
    if (!Parent)
    {
        return nullptr;
    }

    UTextRenderComponent* TextComp = NewObject<UTextRenderComponent>(
        this,
        MakeUniqueObjectName(this, UTextRenderComponent::StaticClass(), FName(*DisplayName)));
    if (!TextComp)
    {
        return nullptr;
    }

    TextComp->SetupAttachment(Parent);
    TextComp->SetRelativeLocation(LocalPosCm);
    TextComp->SetRelativeRotation(LocalRot);
    TextComp->SetHorizontalAlignment(EHTA_Center);
    TextComp->SetVerticalAlignment(EVRTA_TextCenter);
    TextComp->SetWorldSize(WorldSizeCm);
    TextComp->SetTextRenderColor(TextColor);
    TextComp->SetText(FText::FromString(InitialText));
    TextComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TextComp->SetCastShadow(false);
    TextComp->RegisterComponent();
    return TextComp;
}

void ASpacewarInteriorActor::BuildInteriorGeometry()
{
    if (bInteriorGeometryBuilt)
    {
        return;
    }

    EnsureBasicShapeAssets();
    if (!CubeMeshAsset)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("ASpacewarInteriorActor: BasicShapes Cube mesh unavailable; skipping geometry build."));
        return;
    }

    BulkheadDoors.Empty();
    StationPoints.Empty();
    CanopyGlassMeshes.Empty();
    RibbedArchCount = 0;

    BuildFlightDeck();
    BuildEngineeringCore();
    BuildDorsalCargoBay();
    BuildVentralAirlock();
    BuildColorCodedConduits();

    // 3 sliding bulkhead doors matching SpacewarCore::InteriorSimulation IDs 1..3.
    BuildBulkheadDoor(1, TEXT("Helm Bulkhead"),        ESpacewarCompartment::Cockpit,     ESpacewarCompartment::Engineering, kDoor1XCm, 240.0f, 275.0f);
    BuildBulkheadDoor(2, TEXT("Engineering Bulkhead"), ESpacewarCompartment::Engineering, ESpacewarCompartment::CargoBay,    kDoor2XCm, 240.0f, 275.0f);
    BuildBulkheadDoor(3, TEXT("Airlock Inner Hatch"),  ESpacewarCompartment::CargoBay,    ESpacewarCompartment::Airlock,     kDoor3XCm, 220.0f, 270.0f);

    bInteriorGeometryBuilt = true;
    SyncDoorsFromSimulation(0.0f, true);
    UpdateStationStatusVisuals();
    UpdateLightingFromShipSystems(0.0f);
    RefreshCockpitMFDsFromAttachedShip();

    UE_LOG(LogSpacewar, Log, TEXT("Built ASpacewarInteriorActor MV Kestrel-7 (%d compartments, %d ribbed arches, %d doors, %d stations, %d 3D panels, %d cockpit MFDs, %d meshes, authoredPbr=%d/4)"),
        GetCompartmentCount(), RibbedArchCount, BulkheadDoors.Num(), StationPoints.Num(), GetDiegeticDisplayCount(),
        GetCockpitMfdCount(), GeneratedStructureMeshes.Num(), GetAuthoredInteriorMaterialCount());
}

void ASpacewarInteriorActor::BuildFlightDeck()
{
    // Deck floor & walkway grating strips (Deck PBR).
    AddBoxPart(CockpitRoot, TEXT("Cockpit_Floor"), FVector(260.0, -200.0, -16.0), FVector(660.0, 200.0, 0.0), kDeckFloor, true, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_Walkway"), FVector(272.0, -54.0, -0.5), FVector(494.0, 54.0, 1.5), kDeckWalkwayStrip, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_RearCeiling"), FVector(260.0, -200.0, 265.0), FVector(485.0, 200.0, 279.0), kCeilingTruss);

    // Lower side hull skirts & rear upper side walls.
    AddBoxPart(CockpitRoot, TEXT("Cockpit_LowerPortWall"), FVector(260.0, -200.0, 0.0), FVector(660.0, -186.0, 108.0), kMatteSlateWall);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_LowerStbdWall"), FVector(260.0, 186.0, 0.0), FVector(660.0, 200.0, 108.0), kMatteSlateWall);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_RearPortWall"), FVector(260.0, -200.0, 108.0), FVector(462.0, -186.0, 265.0), kMatteSlateWall);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_RearStbdWall"), FVector(260.0, 186.0, 108.0), FVector(462.0, 200.0, 265.0), kMatteSlateWall);

    // Forward nose apron below canopy glass + glare-shield hood over helm desk.
    AddBoxPart(CockpitRoot, TEXT("Cockpit_NoseApron"), FVector(644.0, -200.0, 0.0), FVector(660.0, 200.0, 108.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_GlareShieldHood"), FVector(576.0, -118.0, 114.0), FVector(646.0, 118.0, 122.0), kDarkBulkhead, false);

    // Ribbed structural bulkhead arches framing the rear Flight Deck.
    AddRibbedBulkheadArch(CockpitRoot, TEXT("Cockpit_ArchAft"), 330.0f, 186.0f, 265.0f);
    AddRibbedBulkheadArch(CockpitRoot, TEXT("Cockpit_ArchMid"), 440.0f, 186.0f, 265.0f);

    // Recessed angled industrial canopy framing & inner channels.
    AddBoxPart(CockpitRoot, TEXT("Canopy_BrowBeam"), FVector(476.0, -200.0, 250.0), FVector(494.0, 200.0, 268.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_BrowRecessLip"), FVector(488.0, -190.0, 242.0), FVector(504.0, 190.0, 252.0), kMatteSlateWall, false);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseHeader"), FVector(638.0, -196.0, 206.0), FVector(656.0, 196.0, 222.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseSillChannel"), FVector(634.0, -190.0, 104.0), FVector(650.0, 190.0, 114.0), kMatteSlateWall, false);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseStanchionPort"), FVector(640.0, -76.0, 108.0), FVector(656.0, -64.0, 212.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseStanchionStbd"), FVector(640.0, 64.0, 108.0), FVector(656.0, 76.0, 212.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_SidePostPort"), FVector(640.0, -198.0, 108.0), FVector(656.0, -184.0, 216.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_SidePostStbd"), FVector(640.0, 184.0, 108.0), FVector(656.0, 198.0, 216.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_SideMidStrutPort"), FVector(548.0, -198.0, 108.0), FVector(560.0, -184.0, 238.0), kDarkBulkhead, false, FRotator(10.0f, 0.0f, 0.0f));
    AddBoxPart(CockpitRoot, TEXT("Canopy_SideMidStrutStbd"), FVector(548.0, 184.0, 108.0), FVector(560.0, 198.0, 238.0), kDarkBulkhead, false, FRotator(10.0f, 0.0f, 0.0f));

    // Sloped recessed roof mullions from brow (485, Z=259) forward-down to nose header (646, Z=214).
    const FRotator CanopySlope(-15.5f, 0.0f, 0.0f);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionOuterPort"), FVector(480.0, -196.0, 229.0), FVector(652.0, -184.0, 242.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionOuterStbd"), FVector(480.0, 184.0, 229.0), FVector(652.0, 196.0, 242.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionCenterPort"), FVector(480.0, -74.0, 229.0), FVector(652.0, -64.0, 240.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionCenterStbd"), FVector(480.0, 64.0, 229.0), FVector(652.0, 74.0, 240.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_RecessRibPort"), FVector(484.0, -72.0, 224.0), FVector(646.0, -66.0, 230.0), kConsoleChassis, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_RecessRibStbd"), FVector(484.0, 66.0, 224.0), FVector(646.0, 72.0, 230.0), kConsoleChassis, false, CanopySlope);

    // Translucent dark-tinted cockpit canopy glass panes (visible when M_SpacewarInteriorGlass is authored).
    AddBoxPart(CockpitRoot, TEXT("Canopy_GlassNoseCenter"), FVector(646.0, -64.0, 108.0), FVector(650.0, 64.0, 206.0), kCanopyGlassTint, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Glass);
    AddBoxPart(CockpitRoot, TEXT("Canopy_GlassNosePort"), FVector(646.0, -184.0, 108.0), FVector(650.0, -76.0, 206.0), kCanopyGlassTint, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Glass);
    AddBoxPart(CockpitRoot, TEXT("Canopy_GlassNoseStbd"), FVector(646.0, 76.0, 108.0), FVector(650.0, 184.0, 206.0), kCanopyGlassTint, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Glass);
    AddBoxPart(CockpitRoot, TEXT("Canopy_GlassRoofCenter"), FVector(488.0, -64.0, 232.0), FVector(646.0, 64.0, 236.0), kCanopyGlassTint, false, CanopySlope, nullptr, ESpacewarInteriorSurfaceType::Glass);
    AddBoxPart(CockpitRoot, TEXT("Canopy_GlassSidePort"), FVector(464.0, -193.0, 108.0), FVector(640.0, -189.0, 224.0), kCanopyGlassTint, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Glass);
    AddBoxPart(CockpitRoot, TEXT("Canopy_GlassSideStbd"), FVector(464.0, 189.0, 108.0), FVector(640.0, 193.0, 224.0), kCanopyGlassTint, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Glass);

    // Helm avionics desk & 3 angled live 3D Cockpit MFD display screens (Left Flight, Center Systems, Right Tactical).
    AddBoxPart(CockpitRoot, TEXT("Helm_Desk"), FVector(578.0, -118.0, 0.0), FVector(644.0, 118.0, 82.0), kConsoleChassis);
    const FRotator MfdCenterRot(22.0f, 180.0f, 0.0f);
    const FRotator MfdLeftRot(22.0f, 164.0f, 0.0f);
    const FRotator MfdRightRot(22.0f, -164.0f, 0.0f);
    const FLinearColor MfdObsidianBezel(0.012f, 0.026f, 0.036f, 1.0f);

    AddBoxPart(CockpitRoot, TEXT("Helm_CenterAvionics"), FVector(576.0, -40.0, 82.0), FVector(582.0, 40.0, 114.0), MfdObsidianBezel, false, MfdCenterRot, nullptr, ESpacewarInteriorSurfaceType::Hull);
    AddBoxPart(CockpitRoot, TEXT("Helm_LeftTelemetry"), FVector(580.0, -108.0, 82.0), FVector(586.0, -48.0, 112.0), MfdObsidianBezel, false, MfdLeftRot, nullptr, ESpacewarInteriorSurfaceType::Hull);
    AddBoxPart(CockpitRoot, TEXT("Helm_RightTelemetry"), FVector(580.0, 48.0, 82.0), FVector(586.0, 108.0, 112.0), MfdObsidianBezel, false, MfdRightRot, nullptr, ESpacewarInteriorSurfaceType::Hull);

    // Flush-mounted 3D Cockpit MFD text panels angled cleanly toward the seated pilot at (524, 0, 134).
    const FVector CenterMfdTextPos = FVector(579.0, 0.0, 99.0) + MfdCenterRot.Vector() * 4.5;
    const FVector LeftMfdTextPos = FVector(583.0, -78.0, 98.0) + MfdLeftRot.Vector() * 4.5;
    const FVector RightMfdTextPos = FVector(583.0, 78.0, 98.0) + MfdRightRot.Vector() * 4.5;

    CockpitMfdLeftText = AddDiegeticTextDisplay(
        CockpitRoot,
        TEXT("Cockpit_MFD_Left"),
        LeftMfdTextPos,
        MfdLeftRot,
        3.6f,
        TEXT("FLIGHT // 6-DOF\nSPD: 0.0 m/s\nASSIST: ON\nPROP: 8000 kg"),
        kTextTeal);
    CockpitMfdCenterText = AddDiegeticTextDisplay(
        CockpitRoot,
        TEXT("Cockpit_MFD_Center"),
        CenterMfdTextPos,
        MfdCenterRot,
        3.8f,
        TEXT("KESTREL-7 // SYS\nHULL: 100% | SHD: 100%\nTEMP: 295K | O2: 100%\nSTATUS: NOMINAL"),
        kTextTeal);
    CockpitMfdRightText = AddDiegeticTextDisplay(
        CockpitRoot,
        TEXT("Cockpit_MFD_Right"),
        RightMfdTextPos,
        MfdRightRot,
        3.6f,
        TEXT("NAV // DORVI-293\nTGT: NONE\nWPN: RAILGUN\nOBJ: SURVEY"),
        kTextAmber);

    // Pilot Chair (Station 1 — standing interact readout mounted overhead on canopy brow so windshield & MFDs stay unobstructed).
    AddBoxPart(CockpitRoot, TEXT("PilotChair_Pedestal"), FVector(512.0, -18.0, 0.0), FVector(544.0, 18.0, 38.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_Seat"), FVector(504.0, -34.0, 38.0), FVector(554.0, 34.0, 52.0), kCeramicTile);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_Backrest"), FVector(498.0, -30.0, 52.0), FVector(514.0, 30.0, 128.0), kCeramicTile);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_ArmPort"), FVector(506.0, -40.0, 52.0), FVector(550.0, -32.0, 72.0), kConsoleChassis);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_ArmStbd"), FVector(506.0, 32.0, 52.0), FVector(550.0, 40.0, 72.0), kConsoleChassis);
    RegisterStationPoint(
        1, TEXT("Pilot Seat & Helm Console"), ESpacewarCompartment::Cockpit, FVector(520.0, 0.0, 95.0),
        SpacewarCore::ShipComponentType::HullPlating, true, false, nullptr,
        FVector(494.0, 0.0, 232.0), FRotator(-12.0f, 180.0f, 0.0f),
        FVector(488.0, -46.0, 243.0), FVector(494.0, 46.0, 247.0),
        230.0f);

    // Cartographic Lidar Rack (Station 2 - Starboard).
    AddBoxPart(CockpitRoot, TEXT("Lidar_Rack"), FVector(426.0, 146.0, 0.0), FVector(494.0, 186.0, 194.0), kConsoleChassis);
    AddBoxPart(CockpitRoot, TEXT("Lidar_Trim"), FVector(424.0, 142.0, 178.0), FVector(496.0, 152.0, 190.0), kCoolantTeal, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.8f);
    UMaterialInstanceDynamic* LidarScreenMID = nullptr;
    AddBoxPart(CockpitRoot, TEXT("Lidar_Screen"), FVector(436.0, 142.0, 104.0), FVector(484.0, 147.0, 156.0), kStatusTeal, false, FRotator::ZeroRotator, &LidarScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        2, TEXT("Cartographic Lidar Rack"), ESpacewarCompartment::Cockpit, FVector(460.0, 144.0, 120.0),
        SpacewarCore::ShipComponentType::Sensors, false, false, LidarScreenMID,
        FVector(460.0, 139.0, 132.0), FRotator(0.0f, -90.0f, 0.0f),
        FVector(432.0, 139.0, 160.0), FVector(488.0, 146.0, 166.0));

    // Orbital Defense Fire Control Console (Station 3 - Port).
    AddBoxPart(CockpitRoot, TEXT("FireCtrl_Console"), FVector(426.0, -186.0, 0.0), FVector(494.0, -146.0, 168.0), kConsoleChassis);
    AddBoxPart(CockpitRoot, TEXT("FireCtrl_Trim"), FVector(424.0, -152.0, 154.0), FVector(496.0, -142.0, 164.0), kPowerOchre, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.8f);
    UMaterialInstanceDynamic* FireCtrlScreenMID = nullptr;
    AddBoxPart(CockpitRoot, TEXT("FireCtrl_Screen"), FVector(436.0, -147.0, 96.0), FVector(484.0, -142.0, 142.0), kStatusAmber, false, FRotator::ZeroRotator, &FireCtrlScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        3, TEXT("Orbital Defense Fire Ctrl"), ESpacewarCompartment::Cockpit, FVector(460.0, -144.0, 118.0),
        SpacewarCore::ShipComponentType::WeaponArray, false, false, FireCtrlScreenMID,
        FVector(460.0, -139.0, 122.0), FRotator(0.0f, 90.0f, 0.0f),
        FVector(432.0, -146.0, 146.0), FVector(488.0, -139.0, 152.0));
}

void ASpacewarInteriorActor::BuildEngineeringCore()
{
    // Main deck floor & port/starboard aisles around the Fusion Core (Deck PBR).
    AddBoxPart(EngineeringRoot, TEXT("Eng_Floor"), FVector(-260.0, -240.0, -16.0), FVector(260.0, 240.0, 0.0), kDeckFloor, true, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(EngineeringRoot, TEXT("Eng_WalkwayPort"), FVector(-248.0, -156.0, -0.5), FVector(248.0, -86.0, 1.5), kDeckWalkwayStrip, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(EngineeringRoot, TEXT("Eng_WalkwayStbd"), FVector(-248.0, 86.0, -0.5), FVector(248.0, 156.0, 1.5), kDeckWalkwayStrip, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(EngineeringRoot, TEXT("Eng_Ceiling"), FVector(-260.0, -240.0, 275.0), FVector(260.0, 240.0, 289.0), kCeilingTruss);
    AddBoxPart(EngineeringRoot, TEXT("Eng_PortWall"), FVector(-260.0, -240.0, 0.0), FVector(260.0, -226.0, 275.0), kMatteSlateWall);
    AddBoxPart(EngineeringRoot, TEXT("Eng_StbdWall"), FVector(-260.0, 226.0, 0.0), FVector(260.0, 240.0, 275.0), kMatteSlateWall);

    // Full ribbed structural bulkhead arches framing Engineering Core.
    AddRibbedBulkheadArch(EngineeringRoot, TEXT("Eng_ArchFore"), 160.0f, 226.0f, 275.0f);
    AddRibbedBulkheadArch(EngineeringRoot, TEXT("Eng_ArchMid"), 0.0f, 226.0f, 275.0f);
    AddRibbedBulkheadArch(EngineeringRoot, TEXT("Eng_ArchAft"), -160.0f, 226.0f, 275.0f);

    // Fusion Core Reactor & Access Panel (Station 4 - Center column with 1.9 m aisles on port & starboard).
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_BasePedestal"), FVector(0.0, 0.0, 21.0), 46.0f, 42.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_UpperCap"), FVector(0.0, 0.0, 251.0), 46.0f, 48.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    UMaterialInstanceDynamic* PlasmaMID = nullptr;
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_PlasmaColumn"), FVector(0.0, 0.0, 135.0), 24.0f, 188.0f, FRotator::ZeroRotator, kReactorPlasmaNominal, false, &PlasmaMID, ESpacewarInteriorSurfaceType::Emissive, 2.4f);
    ReactorPlasmaMID = PlasmaMID;
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_RingLower"), FVector(0.0, 0.0, 88.0), 44.0f, 10.0f, FRotator::ZeroRotator, kPowerOchre, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.85f);
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_RingUpper"), FVector(0.0, 0.0, 182.0), 44.0f, 10.0f, FRotator::ZeroRotator, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.85f);

    // Fore-facing Reactor Access Panel terminal.
    AddBoxPart(EngineeringRoot, TEXT("Reactor_AccessPanel"), FVector(34.0, -28.0, 68.0), FVector(52.0, 28.0, 142.0), kConsoleChassis);
    UMaterialInstanceDynamic* ReactorScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("Reactor_StatusScreen"), FVector(51.0, -22.0, 92.0), FVector(55.0, 22.0, 132.0), kStatusTeal, false, FRotator::ZeroRotator, &ReactorScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        4, TEXT("Fusion Core Access Panel"), ESpacewarCompartment::Engineering, FVector(52.0, 0.0, 115.0),
        SpacewarCore::ShipComponentType::Reactor, false, false, ReactorScreenMID,
        FVector(58.0, 0.0, 116.0), FRotator(0.0f, 0.0f, 0.0f),
        FVector(49.0, -26.0, 135.0), FVector(57.0, 26.0, 141.0),
        230.0f);

    // Main Power Bus Breaker (Station 5 - Starboard, Power Ochre housing).
    AddBoxPart(EngineeringRoot, TEXT("PowerBus_Cabinet"), FVector(16.0, 184.0, 0.0), FVector(104.0, 226.0, 212.0), kConsoleChassis);
    AddBoxPart(EngineeringRoot, TEXT("PowerBus_OchreFrame"), FVector(14.0, 178.0, 166.0), FVector(106.0, 190.0, 196.0), kPowerOchre, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.75f);
    UMaterialInstanceDynamic* PowerBusScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("PowerBus_Screen"), FVector(28.0, 180.0, 96.0), FVector(92.0, 185.0, 148.0), kStatusTeal, false, FRotator::ZeroRotator, &PowerBusScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        5, TEXT("Main Power Bus Breaker"), ESpacewarCompartment::Engineering, FVector(60.0, 180.0, 118.0),
        SpacewarCore::ShipComponentType::PowerDistribution, false, false, PowerBusScreenMID,
        FVector(60.0, 177.0, 126.0), FRotator(0.0f, -90.0f, 0.0f),
        FVector(24.0, 177.0, 152.0), FVector(96.0, 184.0, 158.0));

    // Helion Drive Manifold (Station 6 - Twin flanking aft plasma injectors + overhead arch, unobstructed central aisle).
    AddCylinderPart(EngineeringRoot, TEXT("Helion_InjectorStbd"), FVector(-180.0, 178.0, 118.0), 34.0f, 236.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    AddCylinderPart(EngineeringRoot, TEXT("Helion_InjectorPort"), FVector(-180.0, -178.0, 118.0), 34.0f, 236.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    AddBoxPart(EngineeringRoot, TEXT("Helion_OverheadBridge"), FVector(-208.0, -214.0, 224.0), FVector(-152.0, 214.0, 256.0), kConsoleChassis, false);
    AddBoxPart(EngineeringRoot, TEXT("Helion_ControlBox"), FVector(-204.0, 134.0, 70.0), FVector(-156.0, 154.0, 146.0), kConsoleChassis, false);
    UMaterialInstanceDynamic* HelionScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("Helion_StatusScreen"), FVector(-198.0, 130.0, 92.0), FVector(-162.0, 135.0, 134.0), kStatusTeal, false, FRotator::ZeroRotator, &HelionScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        6, TEXT("Helion Drive Manifold"), ESpacewarCompartment::Engineering, FVector(-180.0, 0.0, 115.0),
        SpacewarCore::ShipComponentType::MainDrive, false, false, HelionScreenMID,
        FVector(-180.0, 127.0, 116.0), FRotator(0.0f, -90.0f, 0.0f),
        FVector(-202.0, 127.0, 138.0), FVector(-158.0, 134.0, 144.0),
        240.0f);

    // Deflector Field Coil Bay (Station 7 - Port, stacked emitter coils).
    AddBoxPart(EngineeringRoot, TEXT("ShieldBay_Cabinet"), FVector(16.0, -226.0, 0.0), FVector(104.0, -184.0, 206.0), kConsoleChassis);
    AddCylinderPart(EngineeringRoot, TEXT("ShieldBay_Coil1"), FVector(34.0, -176.0, 108.0), 12.0f, 124.0f, FRotator::ZeroRotator, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.75f);
    AddCylinderPart(EngineeringRoot, TEXT("ShieldBay_Coil2"), FVector(86.0, -176.0, 108.0), 12.0f, 124.0f, FRotator::ZeroRotator, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.75f);
    UMaterialInstanceDynamic* ShieldScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("ShieldBay_Screen"), FVector(46.0, -185.0, 98.0), FVector(74.0, -180.0, 146.0), kStatusTeal, false, FRotator::ZeroRotator, &ShieldScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        7, TEXT("Deflector Field Coil Bay"), ESpacewarCompartment::Engineering, FVector(60.0, -180.0, 118.0),
        SpacewarCore::ShipComponentType::ShieldGenerator, false, false, ShieldScreenMID,
        FVector(60.0, -177.0, 126.0), FRotator(0.0f, 90.0f, 0.0f),
        FVector(24.0, -184.0, 152.0), FVector(96.0, -177.0, 158.0));
}

void ASpacewarInteriorActor::BuildDorsalCargoBay()
{
    AddBoxPart(CargoBayRoot, TEXT("Cargo_Floor"), FVector(-640.0, -220.0, -16.0), FVector(-260.0, 220.0, 0.0), kDeckFloor, true, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_Walkway"), FVector(-628.0, -56.0, -0.5), FVector(-272.0, 56.0, 1.5), kDeckWalkwayStrip, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_Ceiling"), FVector(-640.0, -220.0, 270.0), FVector(-260.0, 220.0, 284.0), kCeilingTruss);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_PortWall"), FVector(-640.0, -220.0, 0.0), FVector(-260.0, -206.0, 270.0), kMatteSlateWall);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_StbdWall"), FVector(-640.0, 206.0, 0.0), FVector(-260.0, 220.0, 270.0), kMatteSlateWall);

    AddRibbedBulkheadArch(CargoBayRoot, TEXT("Cargo_ArchFore"), -355.0f, 206.0f, 270.0f);
    AddRibbedBulkheadArch(CargoBayRoot, TEXT("Cargo_ArchAft"), -525.0f, 206.0f, 270.0f);

    // O2 Scrubber Cabinet (Station 8 - Starboard, chalk-white cylinders).
    AddBoxPart(CargoBayRoot, TEXT("O2Scrubber_Housing"), FVector(-442.0, 168.0, 0.0), FVector(-358.0, 206.0, 206.0), kConsoleChassis);
    AddCylinderPart(CargoBayRoot, TEXT("O2Scrubber_TankA"), FVector(-420.0, 158.0, 114.0), 16.0f, 156.0f, FRotator::ZeroRotator, kOxygenChalk, false);
    AddCylinderPart(CargoBayRoot, TEXT("O2Scrubber_TankB"), FVector(-380.0, 158.0, 114.0), 16.0f, 156.0f, FRotator::ZeroRotator, kOxygenChalk, false);
    UMaterialInstanceDynamic* O2ScreenMID = nullptr;
    AddBoxPart(CargoBayRoot, TEXT("O2Scrubber_Screen"), FVector(-414.0, 164.0, 96.0), FVector(-386.0, 169.0, 140.0), kStatusTeal, false, FRotator::ZeroRotator, &O2ScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        8, TEXT("O2 Scrubber Cabinet"), ESpacewarCompartment::CargoBay, FVector(-400.0, 164.0, 118.0),
        SpacewarCore::ShipComponentType::LifeSupport, false, false, O2ScreenMID,
        FVector(-400.0, 140.0, 126.0), FRotator(0.0f, -90.0f, 0.0f),
        FVector(-432.0, 161.0, 194.0), FVector(-368.0, 168.0, 201.0));

    // Amber Radiator Valve (Station 9 - Port, glowing amber radiator fins).
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Housing"), FVector(-524.0, -206.0, 0.0), FVector(-436.0, -168.0, 198.0), kConsoleChassis);
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Fin1"), FVector(-516.0, -172.0, 52.0), FVector(-444.0, -162.0, 66.0), kStatusAmber, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 1.9f);
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Fin2"), FVector(-516.0, -172.0, 82.0), FVector(-444.0, -162.0, 96.0), kStatusAmber, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 1.9f);
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Fin3"), FVector(-516.0, -172.0, 112.0), FVector(-444.0, -162.0, 126.0), kStatusAmber, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 1.9f);
    UMaterialInstanceDynamic* RadiatorScreenMID = nullptr;
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Screen"), FVector(-504.0, -170.0, 140.0), FVector(-456.0, -165.0, 180.0), kStatusTeal, false, FRotator::ZeroRotator, &RadiatorScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        9, TEXT("Amber Radiator Valve"), ESpacewarCompartment::CargoBay, FVector(-480.0, -164.0, 118.0),
        SpacewarCore::ShipComponentType::ThermalRadiators, false, false, RadiatorScreenMID,
        FVector(-480.0, -161.0, 160.0), FRotator(0.0f, 90.0f, 0.0f),
        FVector(-512.0, -168.0, 184.0), FVector(-448.0, -161.0, 190.0));

    // Spare Parts Locker (Station 10 - Starboard-aft rack keeping corridor to Door 3 unobstructed).
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Frame"), FVector(-596.0, 162.0, 0.0), FVector(-514.0, 206.0, 212.0), kDarkBulkhead);
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Drawer1"), FVector(-588.0, 156.0, 20.0), FVector(-522.0, 164.0, 64.0), kPowerOchre, false);
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Drawer2"), FVector(-588.0, 156.0, 74.0), FVector(-522.0, 164.0, 118.0), kPowerOchre, false);
    UMaterialInstanceDynamic* LockerScreenMID = nullptr;
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Label"), FVector(-582.0, 158.0, 134.0), FVector(-528.0, 163.0, 174.0), kStatusAmber, false, FRotator::ZeroRotator, &LockerScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.5f);
    RegisterStationPoint(
        10, TEXT("Spare Parts Locker"), ESpacewarCompartment::CargoBay, FVector(-555.0, 158.0, 115.0),
        SpacewarCore::ShipComponentType::HullPlating, false, true, LockerScreenMID,
        FVector(-555.0, 154.0, 154.0), FRotator(0.0f, -90.0f, 0.0f),
        FVector(-588.0, 155.0, 180.0), FVector(-522.0, 162.0, 186.0));

    // Tied-down utility cargo crates along port-fore edge.
    AddBoxPart(CargoBayRoot, TEXT("Cargo_CrateA"), FVector(-348.0, -198.0, 0.0), FVector(-294.0, -148.0, 62.0), kCeramicTile, false);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_CrateB"), FVector(-342.0, -194.0, 62.0), FVector(-302.0, -156.0, 108.0), kPowerOchre, false);
}

void ASpacewarInteriorActor::BuildVentralAirlock()
{
    AddBoxPart(AirlockRoot, TEXT("Airlock_Floor"), FVector(-900.0, -180.0, -16.0), FVector(-640.0, 180.0, 0.0), kDeckFloor, true, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(AirlockRoot, TEXT("Airlock_HazardThreshold"), FVector(-882.0, -90.0, -0.5), FVector(-856.0, 90.0, 1.8), kHazardOrange, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Deck);
    AddBoxPart(AirlockRoot, TEXT("Airlock_Ceiling"), FVector(-900.0, -180.0, 255.0), FVector(-640.0, 180.0, 269.0), kCeilingTruss);
    AddBoxPart(AirlockRoot, TEXT("Airlock_PortWall"), FVector(-900.0, -180.0, 0.0), FVector(-640.0, -166.0, 255.0), kMatteSlateWall);
    AddBoxPart(AirlockRoot, TEXT("Airlock_StbdWall"), FVector(-900.0, 166.0, 0.0), FVector(-640.0, 180.0, 255.0), kMatteSlateWall);
    AddBoxPart(AirlockRoot, TEXT("Airlock_AftBulkhead"), FVector(-900.0, -180.0, 0.0), FVector(-884.0, 180.0, 255.0), kDarkBulkhead);

    // Ribbed pressurized hull arches inside Ventral Airlock.
    AddRibbedBulkheadArch(AirlockRoot, TEXT("Airlock_ArchFore"), -715.0f, 166.0f, 255.0f);
    AddRibbedBulkheadArch(AirlockRoot, TEXT("Airlock_ArchAft"), -830.0f, 166.0f, 255.0f);

    // Outer EVA airlock hatch on aft bulkhead + pressure-warning red indicator beacons.
    AddCylinderPart(AirlockRoot, TEXT("Airlock_OuterHatchRim"), FVector(-882.0, 0.0, 118.0), 68.0f, 10.0f, FRotator(90.0f, 0.0f, 0.0f), kHazardOrange, false);
    AddCylinderPart(AirlockRoot, TEXT("Airlock_OuterHatchDoor"), FVector(-880.0, 0.0, 118.0), 56.0f, 12.0f, FRotator(90.0f, 0.0f, 0.0f), kDoorLeafMetal, false);

    UMaterialInstanceDynamic* OuterBeaconMID = nullptr;
    AddBoxPart(AirlockRoot, TEXT("Airlock_OuterPressureBeacon"), FVector(-886.0, -44.0, 198.0), FVector(-876.0, 44.0, 210.0), kStatusRed, false, FRotator::ZeroRotator, &OuterBeaconMID, ESpacewarInteriorSurfaceType::Emissive, 1.4f);
    AirlockOuterHatchBeaconMID = OuterBeaconMID;

    UMaterialInstanceDynamic* InnerBeaconMID = nullptr;
    AddBoxPart(AirlockRoot, TEXT("Airlock_InnerPressureBeacon"), FVector(-656.0, -42.0, 238.0), FVector(-648.0, 42.0, 248.0), kStatusRed, false, FRotator::ZeroRotator, &InnerBeaconMID, ESpacewarInteriorSurfaceType::Emissive, 0.9f);
    AirlockInnerHatchBeaconMID = InnerBeaconMID;

    LastAirlockHatchLabelText = TEXT("AIRLOCK PRESSURIZED [101 kPa]\n[C] CYCLE DEPRESSURIZATION");
    AirlockOuterHatchLabelText = AddDiegeticTextDisplay(
        AirlockRoot,
        TEXT("Airlock_OuterHatchLabel"),
        FVector(-874.0, 0.0, 224.0),
        FRotator(0.0f, 0.0f, 0.0f),
        6.2f,
        LastAirlockHatchLabelText,
        kTextTeal);

    // RCS Thruster Inspection Hatch (Station 11 - Starboard).
    AddBoxPart(AirlockRoot, TEXT("RCS_InspectionBay"), FVector(-818.0, 134.0, 0.0), FVector(-742.0, 166.0, 188.0), kConsoleChassis);
    AddCylinderPart(AirlockRoot, TEXT("RCS_PropellantValve"), FVector(-780.0, 128.0, 74.0), 12.0f, 96.0f, FRotator::ZeroRotator, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.55f);
    UMaterialInstanceDynamic* RcsScreenMID = nullptr;
    AddBoxPart(AirlockRoot, TEXT("RCS_StatusScreen"), FVector(-806.0, 130.0, 114.0), FVector(-754.0, 135.0, 156.0), kStatusTeal, false, FRotator::ZeroRotator, &RcsScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        11, TEXT("RCS Thruster Inspection"), ESpacewarCompartment::Airlock, FVector(-780.0, 130.0, 118.0),
        SpacewarCore::ShipComponentType::ManeuveringRCS, false, false, RcsScreenMID,
        FVector(-780.0, 127.0, 136.0), FRotator(0.0f, -90.0f, 0.0f),
        FVector(-810.0, 127.0, 160.0), FVector(-750.0, 134.0, 166.0));

    // Ceramic Hull Frame Hatch (Station 12 - Port).
    AddBoxPart(AirlockRoot, TEXT("HullFrame_InspectionBay"), FVector(-856.0, -166.0, 0.0), FVector(-780.0, -134.0, 192.0), kCeramicTile);
    UMaterialInstanceDynamic* HullScreenMID = nullptr;
    AddBoxPart(AirlockRoot, TEXT("HullFrame_StatusScreen"), FVector(-842.0, -135.0, 110.0), FVector(-794.0, -130.0, 154.0), kStatusTeal, false, FRotator::ZeroRotator, &HullScreenMID, ESpacewarInteriorSurfaceType::Emissive, 1.6f);
    RegisterStationPoint(
        12, TEXT("Ceramic Hull Frame Hatch"), ESpacewarCompartment::Airlock, FVector(-818.0, -130.0, 118.0),
        SpacewarCore::ShipComponentType::HullPlating, false, false, HullScreenMID,
        FVector(-818.0, -127.0, 134.0), FRotator(0.0f, 90.0f, 0.0f),
        FVector(-846.0, -134.0, 158.0), FVector(-790.0, -127.0, 164.0));
}

void ASpacewarInteriorActor::AddRibbedBulkheadArch(
    USceneComponent* Parent,
    const FString& ArchPrefix,
    float ArchXCm,
    float HalfWidthCm,
    float CeilingZCm)
{
    if (!Parent)
    {
        return;
    }

    const float MinX = ArchXCm - 7.0f;
    const float MaxX = ArchXCm + 7.0f;
    const float PillarDepth = 16.0f;
    const float BeamHeight = 16.0f;

    // Port & Starboard vertical structural rib stanchions.
    AddBoxPart(Parent, ArchPrefix + TEXT("_PillarPort"), FVector(MinX, -HalfWidthCm, 0.0), FVector(MaxX, -HalfWidthCm + PillarDepth, CeilingZCm), kDarkBulkhead, false);
    AddBoxPart(Parent, ArchPrefix + TEXT("_PillarStbd"), FVector(MinX, HalfWidthCm - PillarDepth, 0.0), FVector(MaxX, HalfWidthCm, CeilingZCm), kDarkBulkhead, false);

    // Overhead transverse arch beam.
    AddBoxPart(Parent, ArchPrefix + TEXT("_HeaderBeam"), FVector(MinX - 1.0, -HalfWidthCm, CeilingZCm - BeamHeight), FVector(MaxX + 1.0, HalfWidthCm, CeilingZCm), kDarkBulkhead, false);

    // Angled corner knee gussets reinforcing the rib arch.
    const float GussetZ = CeilingZCm - 28.0f;
    AddBoxPart(Parent, ArchPrefix + TEXT("_GussetPort"), FVector(MinX + 1.0, -HalfWidthCm + 8.0, GussetZ - 14.0), FVector(MaxX - 1.0, -HalfWidthCm + 42.0, GussetZ + 14.0), kConsoleChassis, false, FRotator(0.0f, 0.0f, 45.0f));
    AddBoxPart(Parent, ArchPrefix + TEXT("_GussetStbd"), FVector(MinX + 1.0, HalfWidthCm - 42.0, GussetZ - 14.0), FVector(MaxX - 1.0, HalfWidthCm - 8.0, GussetZ + 14.0), kConsoleChassis, false, FRotator(0.0f, 0.0f, -45.0f));

    ++RibbedArchCount;
}

void ASpacewarInteriorActor::BuildColorCodedConduits()
{
    const FRotator AlongX(90.0f, 0.0f, 0.0f);
    const FRotator AlongY(0.0f, 0.0f, 90.0f);

    // Continuous color-coded ceiling & deck-edge conduit runs guide navigation across all 4 compartments.
    constexpr float kConduitGlow = 0.55f;
    constexpr float kDeckConduitGlow = 0.45f;

    // 1. COOLANT TEAL conduits: ceiling trunk + continuous port deck-edge run across Cockpit -> Engineering -> Cargo -> Airlock.
    AddCylinderPart(InteriorRoot, TEXT("Conduit_Coolant_CeilingMain"), FVector(-190.0, -158.0, 236.0), 6.0f, 1260.0f, AlongX, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);
    AddCylinderPart(InteriorRoot, TEXT("Conduit_Coolant_DeckRun"), FVector(-190.0, -154.0, 12.0), 4.5f, 1240.0f, AlongX, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kDeckConduitGlow);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Coolant_ReactorCross"), FVector(0.0, -79.0, 236.0), 5.5f, 158.0f, AlongY, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Coolant_DriveBranch"), FVector(-180.0, -172.0, 236.0), 5.5f, 44.0f, AlongY, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);
    AddCylinderPart(CargoBayRoot, TEXT("Conduit_Coolant_RadiatorDrop"), FVector(-480.0, -172.0, 212.0), 6.0f, 56.0f, FRotator::ZeroRotator, kCoolantTeal, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);

    // 2. POWER OCHRE conduits: ceiling bus + continuous starboard deck-edge trunk across all 4 compartments.
    AddCylinderPart(InteriorRoot, TEXT("Conduit_Power_CeilingMain"), FVector(-180.0, 158.0, 236.0), 6.0f, 1280.0f, AlongX, kPowerOchre, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);
    AddCylinderPart(InteriorRoot, TEXT("Conduit_Power_DeckRun"), FVector(-180.0, 154.0, 12.0), 4.5f, 1260.0f, AlongX, kPowerOchre, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kDeckConduitGlow);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Power_CrossBus"), FVector(60.0, 0.0, 248.0), 6.0f, 360.0f, AlongY, kPowerOchre, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Power_BreakerRiser"), FVector(60.0, 186.0, 224.0), 6.0f, 36.0f, FRotator::ZeroRotator, kPowerOchre, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, kConduitGlow);

    // 3. O2 CHALK-WHITE conduits: twin overhead spine ducts + Cargo Bay O2 Scrubber riser + Airlock pressure manifold drop.
    AddCylinderPart(InteriorRoot, TEXT("Conduit_O2_SpineStbd"), FVector(-190.0, 52.0, 248.0), 5.5f, 1300.0f, AlongX, kOxygenChalk, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.40f);
    AddCylinderPart(InteriorRoot, TEXT("Conduit_O2_SpinePort"), FVector(-190.0, -52.0, 248.0), 5.5f, 1300.0f, AlongX, kOxygenChalk, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.40f);
    AddCylinderPart(CargoBayRoot, TEXT("Conduit_O2_ScrubberCross"), FVector(-400.0, 118.0, 248.0), 5.5f, 134.0f, AlongY, kOxygenChalk, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.40f);
    AddCylinderPart(CargoBayRoot, TEXT("Conduit_O2_ScrubberRiser"), FVector(-400.0, 182.0, 224.0), 5.5f, 48.0f, FRotator::ZeroRotator, kOxygenChalk, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.40f);
    AddCylinderPart(AirlockRoot, TEXT("Conduit_O2_AirlockValveDrop"), FVector(-686.0, 152.0, 198.0), 5.0f, 102.0f, FRotator::ZeroRotator, kOxygenChalk, false, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.42f);
}

void ASpacewarInteriorActor::BuildBulkheadDoor(
    int32 DoorId,
    const FString& DoorName,
    ESpacewarCompartment CompA,
    ESpacewarCompartment CompB,
    float DoorXCm,
    float HalfWidthCm,
    float CeilingZCm)
{
    const FString Prefix = FString::Printf(TEXT("Bulkhead_%d"), DoorId);
    const float MinX = DoorXCm - kBulkheadHalfThicknessCm;
    const float MaxX = DoorXCm + kBulkheadHalfThicknessCm;

    // Static bulkhead side frames and top lintel around the 148 cm x 226 cm doorway.
    AddBoxPart(InteriorRoot, Prefix + TEXT("_PortWall"), FVector(MinX, -HalfWidthCm, 0.0), FVector(MaxX, -kDoorwayHalfWidthCm, CeilingZCm), kDarkBulkhead);
    AddBoxPart(InteriorRoot, Prefix + TEXT("_StbdWall"), FVector(MinX, kDoorwayHalfWidthCm, 0.0), FVector(MaxX, HalfWidthCm, CeilingZCm), kDarkBulkhead);
    AddBoxPart(InteriorRoot, Prefix + TEXT("_Lintel"), FVector(MinX, -kDoorwayHalfWidthCm, kDoorwayHeightCm), FVector(MaxX, kDoorwayHalfWidthCm, CeilingZCm), kDarkBulkhead);

    // Doorframe keypad control boxes on both sides.
    AddBoxPart(InteriorRoot, Prefix + TEXT("_KeypadFore"), FVector(MaxX, kDoorwayHalfWidthCm + 4.0, 112.0), FVector(MaxX + 6.0, kDoorwayHalfWidthCm + 22.0, 146.0), kPowerOchre, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.85f);
    AddBoxPart(InteriorRoot, Prefix + TEXT("_KeypadAft"), FVector(MinX - 6.0, kDoorwayHalfWidthCm + 4.0, 112.0), FVector(MinX, kDoorwayHalfWidthCm + 22.0, 146.0), kPowerOchre, false, FRotator::ZeroRotator, nullptr, ESpacewarInteriorSurfaceType::Emissive, 0.85f);

    // Twin sliding pocket door leaves.
    UStaticMeshComponent* LeftLeaf = AddBoxPart(
        InteriorRoot,
        Prefix + TEXT("_LeafLeft"),
        FVector(DoorXCm - 3.5, -kDoorLeafClosedYCm - 38.0, 0.0),
        FVector(DoorXCm + 3.5, -kDoorLeafClosedYCm + 38.0, kDoorwayHeightCm),
        kDoorLeafMetal,
        true);

    UStaticMeshComponent* RightLeaf = AddBoxPart(
        InteriorRoot,
        Prefix + TEXT("_LeafRight"),
        FVector(DoorXCm - 3.5, kDoorLeafClosedYCm - 38.0, 0.0),
        FVector(DoorXCm + 3.5, kDoorLeafClosedYCm + 38.0, kDoorwayHeightCm),
        kDoorLeafMetal,
        true);

    // Dual-sided overhead emissive status strip visible from both adjoining compartments.
    UMaterialInstanceDynamic* StatusMID = nullptr;
    UStaticMeshComponent* StatusBar = AddBoxPart(
        InteriorRoot,
        Prefix + TEXT("_StatusBar"),
        FVector(DoorXCm - 9.0, -52.0, kDoorwayHeightCm + 4.0),
        FVector(DoorXCm + 9.0, 52.0, kDoorwayHeightCm + 12.0),
        kStatusTeal,
        false,
        FRotator::ZeroRotator,
        &StatusMID,
        ESpacewarInteriorSurfaceType::Emissive,
        1.8f);

    // Dual-sided diegetic doorway signage above the lintel.
    const FString InitialLabel = FString::Printf(TEXT("%s [OPEN]"), *DoorName.ToUpper());
    UTextRenderComponent* ForeLabel = AddDiegeticTextDisplay(
        InteriorRoot,
        Prefix + TEXT("_ForeLabel"),
        FVector(MaxX + 2.5, 0.0, kDoorwayHeightCm + 22.0),
        FRotator(0.0f, 0.0f, 0.0f),
        kDoorLabelWorldSizeCm,
        InitialLabel,
        kTextTeal);
    UTextRenderComponent* AftLabel = AddDiegeticTextDisplay(
        InteriorRoot,
        Prefix + TEXT("_AftLabel"),
        FVector(MinX - 2.5, 0.0, kDoorwayHeightCm + 22.0),
        FRotator(0.0f, 180.0f, 0.0f),
        kDoorLabelWorldSizeCm,
        InitialLabel,
        kTextTeal);

    FSpacewarBulkheadDoorVisual DoorVisual;
    DoorVisual.DoorId = DoorId;
    DoorVisual.DoorName = DoorName;
    DoorVisual.CompartmentA = CompA;
    DoorVisual.CompartmentB = CompB;
    DoorVisual.LocalXCm = DoorXCm;
    DoorVisual.OpenAlpha = 1.0f;
    DoorVisual.bTargetOpen = true;
    DoorVisual.LeftLeaf = LeftLeaf;
    DoorVisual.RightLeaf = RightLeaf;
    DoorVisual.StatusBar = StatusBar;
    DoorVisual.StatusBarMID = StatusMID;
    DoorVisual.ForeLabelText = ForeLabel;
    DoorVisual.AftLabelText = AftLabel;
    DoorVisual.LastRenderedDoorLabel = InitialLabel;

    ApplyDoorVisualPose(DoorVisual);
    BulkheadDoors.Add(DoorVisual);
}

void ASpacewarInteriorActor::RegisterStationPoint(
    int32 StationId,
    const FString& StationName,
    ESpacewarCompartment Compartment,
    const FVector& AnchorLocalCm,
    SpacewarCore::ShipComponentType LinkedType,
    bool bIsPilotSeat,
    bool bIsPartsLocker,
    UMaterialInstanceDynamic* StatusScreenMID,
    const FVector& DisplayPosCm,
    const FRotator& DisplayRot,
    const FVector& BeaconMinCm,
    const FVector& BeaconMaxCm,
    float InteractionRadiusCm)
{
    USceneComponent* Anchor = NewObject<USceneComponent>(
        this,
        MakeUniqueObjectName(this, USceneComponent::StaticClass(), FName(*FString::Printf(TEXT("StationAnchor_%d"), StationId))));
    if (Anchor)
    {
        Anchor->SetupAttachment(InteriorRoot);
        Anchor->SetRelativeLocation(AnchorLocalCm);
        Anchor->RegisterComponent();
    }

    // Color-coded emissive status beacon strip above each physical station.
    UMaterialInstanceDynamic* BeaconMID = nullptr;
    UStaticMeshComponent* BeaconMesh = AddBoxPart(
        InteriorRoot,
        FString::Printf(TEXT("StationBeacon_%d"), StationId),
        BeaconMinCm,
        BeaconMaxCm,
        kStatusTeal,
        false,
        FRotator::ZeroRotator,
        &BeaconMID,
        ESpacewarInteriorSurfaceType::Emissive,
        1.9f);

    // World-space diegetic maintenance readout directly in front of each station console.
    const FString InitialText = FString::Printf(TEXT("%s\n[NOMINAL] 100%%\n[E] DIAGNOSE / [I] ISOLATE / [R] REPAIR"), *StationName.ToUpper());
    UTextRenderComponent* DisplayText = AddDiegeticTextDisplay(
        InteriorRoot,
        FString::Printf(TEXT("StationDisplay_%d"), StationId),
        DisplayPosCm,
        DisplayRot,
        kStationDisplayWorldSizeCm,
        InitialText,
        kTextTeal);

    FSpacewarInteriorStationPoint Point;
    Point.StationId = StationId;
    Point.StationName = StationName;
    Point.Compartment = Compartment;
    Point.LocalLocationCm = AnchorLocalCm;
    Point.InteractionRadiusCm = InteractionRadiusCm;
    Point.bIsPilotSeat = bIsPilotSeat;
    Point.bIsPartsLocker = bIsPartsLocker;
    Point.LinkedComponentTypeIndex = static_cast<int32>(LinkedType);
    Point.AnchorComponent = Anchor;
    Point.StatusDisplayText = DisplayText;
    Point.BeaconStripMesh = BeaconMesh;
    Point.StatusScreenMID = StatusScreenMID;
    Point.BeaconStripMID = BeaconMID;
    Point.StatusStateLabel = bIsPilotSeat ? TEXT("HELM") : (bIsPartsLocker ? TEXT("STOCK") : TEXT("NOMINAL"));
    Point.LastRenderedDisplayText = InitialText;

    StationPoints.Add(Point);
}

void ASpacewarInteriorActor::AttachToShip(ASpacewarShipPawn* InShip, FVector LocalOffsetCm)
{
    if (!InShip)
    {
        return;
    }

    BuildInteriorGeometry();

    AttachedShip = InShip;
    InteriorRoot->SetUsingAbsoluteScale(true);
    SetActorScale3D(FVector::OneVector);

    const FAttachmentTransformRules AttachRules(
        EAttachmentRule::SnapToTarget,
        EAttachmentRule::SnapToTarget,
        EAttachmentRule::KeepWorld,
        false);
    AttachToActor(InShip, AttachRules);

    const FVector ParentScale = InShip->GetActorScale3D();
    const FVector UnscaledRelativeOffset(
        FMath::IsNearlyZero(ParentScale.X) ? LocalOffsetCm.X : (LocalOffsetCm.X / ParentScale.X),
        FMath::IsNearlyZero(ParentScale.Y) ? LocalOffsetCm.Y : (LocalOffsetCm.Y / ParentScale.Y),
        FMath::IsNearlyZero(ParentScale.Z) ? LocalOffsetCm.Z : (LocalOffsetCm.Z / ParentScale.Z));
    SetActorRelativeLocation(UnscaledRelativeOffset);
    SetActorRelativeRotation(FRotator::ZeroRotator);
    SetActorScale3D(FVector::OneVector);

    AddTickPrerequisiteActor(InShip);
    BindShipComponents(InShip->InteriorComponent, InShip->ShipSystemsComponent);
}

void ASpacewarInteriorActor::BindShipComponents(
    USpacewarInteriorComponent* InInteriorComp,
    USpacewarShipSystemsComponent* InShipSystemsComp)
{
    BoundInteriorComponent = InInteriorComp;
    BoundShipSystemsComponent = InShipSystemsComp;

    SyncDoorsFromSimulation(0.0f, true);
    UpdateLightingFromShipSystems(0.0f);
    UpdateStationStatusVisuals();
    if (!bExternalMfdOverrideActive)
    {
        RefreshCockpitMFDsFromAttachedShip();
    }
}

bool ASpacewarInteriorActor::ToggleDoor(int32 DoorId, bool bOverridePressureSafety)
{
    if (USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get())
    {
        const bool bChanged = InteriorComp->ToggleDoor(DoorId, bOverridePressureSafety);
        SyncDoorsFromSimulation(0.0f, false);
        return bChanged;
    }

    if (FSpacewarBulkheadDoorVisual* Door = FindDoorVisualMutable(DoorId))
    {
        if (Door->bLocked)
        {
            return false;
        }
        if (!Door->bTargetOpen && Door->bPressureMismatch && !bOverridePressureSafety)
        {
            return false;
        }
        Door->bTargetOpen = !Door->bTargetOpen;
        ApplyDoorVisualPose(*Door);
        return true;
    }

    return false;
}

void ASpacewarInteriorActor::SyncDoorsFromSimulation(float DeltaTime, bool bSnapImmediately)
{
    const USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get();

    for (FSpacewarBulkheadDoorVisual& Door : BulkheadDoors)
    {
        if (InteriorComp)
        {
            if (const SpacewarCore::BulkheadDoor* SimDoor = InteriorComp->GetSimulation().FindDoor(static_cast<uint32_t>(Door.DoorId)))
            {
                Door.bTargetOpen = SimDoor->bOpen;
                Door.bLocked = SimDoor->bLocked;
                Door.bPressureMismatch = (SimDoor->bPressurizedSideA != SimDoor->bPressurizedSideB);
            }
        }

        const float TargetAlpha = Door.bTargetOpen ? 1.0f : 0.0f;
        if (bSnapImmediately)
        {
            Door.OpenAlpha = TargetAlpha;
        }
        else if (DeltaTime > 0.0f)
        {
            Door.OpenAlpha = FMath::FInterpConstantTo(Door.OpenAlpha, TargetAlpha, DeltaTime, FMath::Max(0.1f, DoorSlideSpeed));
        }

        ApplyDoorVisualPose(Door);
    }
}

void ASpacewarInteriorActor::ApplyDoorVisualPose(FSpacewarBulkheadDoorVisual& Door)
{
    // Smooth eased hydraulic door leaf slide along Y.
    const float EasedAlpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(Door.OpenAlpha, 0.0f, 1.0f));
    const float LeafY = FMath::Lerp(kDoorLeafClosedYCm, kDoorLeafOpenYCm, EasedAlpha);
    const float LeafZ = kDoorwayHeightCm * 0.5f;
    const bool bSolid = (Door.OpenAlpha < 0.7f);
    const ECollisionEnabled::Type LeafCollision = bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;

    if (Door.LeftLeaf)
    {
        Door.LeftLeaf->SetRelativeLocation(FVector(Door.LocalXCm, -LeafY, LeafZ));
        Door.LeftLeaf->SetCollisionEnabled(LeafCollision);
    }
    if (Door.RightLeaf)
    {
        Door.RightLeaf->SetRelativeLocation(FVector(Door.LocalXCm, LeafY, LeafZ));
        Door.RightLeaf->SetCollisionEnabled(LeafCollision);
    }

    FLinearColor BarColor = kStatusTeal;
    FColor LabelColor = kTextTeal;
    FString StateTag = TEXT("OPEN");
    float BarEmissive = 1.8f;

    if (Door.bLocked)
    {
        BarColor = kStatusRed;
        LabelColor = kTextRed;
        StateTag = TEXT("LOCKED");
        BarEmissive = 2.4f;
    }
    else if (Door.bPressureMismatch)
    {
        const float AlarmPulse = 0.45f + 0.55f * (0.5f + 0.5f * FMath::Sin(LightingElapsedSeconds * 8.0f));
        BarColor = kStatusRed;
        LabelColor = kTextRed;
        StateTag = TEXT("PRESSURE LOCK");
        BarEmissive = 2.8f * AlarmPulse;
    }
    else if (!Door.bTargetOpen)
    {
        BarColor = kStatusAmber;
        LabelColor = kTextAmber;
        StateTag = (Door.OpenAlpha > 0.05f) ? TEXT("SEALING") : TEXT("SEALED");
        BarEmissive = 1.7f;
    }
    else if (Door.OpenAlpha < 0.95f)
    {
        StateTag = TEXT("OPENING");
    }

    if (Door.StatusBarMID)
    {
        ApplyColorToMID(Door.StatusBarMID, ESpacewarInteriorSurfaceType::Emissive, BarColor, BarEmissive);
    }

    const FString NewLabel = FString::Printf(TEXT("%s [%s]"), *Door.DoorName.ToUpper(), *StateTag);
    const bool bLabelChanged = (NewLabel != Door.LastRenderedDoorLabel);
    if (bLabelChanged)
    {
        Door.LastRenderedDoorLabel = NewLabel;
    }

    if (Door.ForeLabelText)
    {
        if (bLabelChanged)
        {
            Door.ForeLabelText->SetText(FText::FromString(NewLabel));
        }
        Door.ForeLabelText->SetTextRenderColor(LabelColor);
    }
    if (Door.AftLabelText)
    {
        if (bLabelChanged)
        {
            Door.AftLabelText->SetText(FText::FromString(NewLabel));
        }
        Door.AftLabelText->SetTextRenderColor(LabelColor);
    }
}

void ASpacewarInteriorActor::UpdateLightingFromShipSystems(float DeltaTime)
{
    LightingElapsedSeconds += FMath::Max(0.0f, DeltaTime);

    bool bBrownout = false;
    bool bOverheat = false;
    bool bOxygenLow = false;
    float PowerRatio = 1.0f;
    float OverheatFactor = 0.0f;
    float ReactorFactor = 1.0f;

    if (USpacewarShipSystemsComponent* ShipSys = BoundShipSystemsComponent.Get())
    {
        const SpacewarCore::ShipSystemsManager& Mgr = ShipSys->GetMutableManager();
        const SpacewarCore::ShipTelemetry& Telemetry = Mgr.GetTelemetry();
        bBrownout = Telemetry.bBrownoutActive;
        bOverheat = Telemetry.bOverheatWarning || (Telemetry.hullTemperatureK >= Telemetry.overheatThresholdK);
        bOxygenLow = Telemetry.bOxygenWarning;

        if (Telemetry.totalPowerDemandKw > 1.0e-3)
        {
            PowerRatio = FMath::Clamp(static_cast<float>(Telemetry.availablePowerKw / Telemetry.totalPowerDemandKw), 0.12f, 1.0f);
        }
        if (bOverheat)
        {
            const float RawHeat = static_cast<float>((Telemetry.hullTemperatureK - 550.0) / 300.0);
            OverheatFactor = FMath::Clamp(FMath::Max(0.72f, RawHeat), 0.0f, 1.0f);
        }
        if (const SpacewarCore::ShipComponent* Reactor = Mgr.FindByType(SpacewarCore::ShipComponentType::Reactor))
        {
            ReactorFactor = (Reactor->bIsolated || !Reactor->bPowered) ? 0.12f : static_cast<float>(FMath::Clamp(Reactor->health, 0.15, 1.0));
        }
    }

    const USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get();
    bBrownoutLightingActive = bBrownout;
    bOverheatAlarmLightingActive = bOverheat;
    bEmergencyLightingActive = bBrownout || bOverheat || bOxygenLow;

    const float BrownoutFlicker = bBrownout
        ? (0.82f + 0.18f * FMath::Sin(LightingElapsedSeconds * 19.0f) * FMath::Cos(LightingElapsedSeconds * 7.3f))
        : 1.0f;
    const float ThermalAlarmPulse = bOverheat
        ? (0.74f + 0.26f * FMath::Sin(LightingElapsedSeconds * 6.5f))
        : 1.0f;

    const ESpacewarCompartment Compartments[4] = {
        ESpacewarCompartment::Cockpit,
        ESpacewarCompartment::Engineering,
        ESpacewarCompartment::CargoBay,
        ESpacewarCompartment::Airlock
    };

    for (ESpacewarCompartment Comp : Compartments)
    {
        UPointLightComponent* Light = GetCompartmentLight(Comp);
        if (!Light)
        {
            continue;
        }

        const bool bDepressurized = InteriorComp
            ? !InteriorComp->GetSimulation().IsCompartmentPressurized(static_cast<SpacewarCore::CompartmentId>(Comp))
            : false;

        if (bDepressurized)
        {
            bEmergencyLightingActive = true;
        }

        FLinearColor TargetColor = GetNominalLightColor(Comp);
        float TargetIntensity = GetNominalLightIntensity(Comp);

        if (bBrownout)
        {
            const float DimScale = FMath::Lerp(0.22f, 0.46f, PowerRatio) * BrownoutFlicker;
            TargetIntensity *= DimScale;
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(0.98f, 0.40f, 0.12f), 0.70f);
        }

        if (bOverheat)
        {
            // Thermal cabin alarm shifts between hot amber and emergency crimson.
            const float HeatOsc = 0.5f + 0.5f * FMath::Sin(LightingElapsedSeconds * 5.0f);
            const FLinearColor ThermalAlarmTint = FMath::Lerp(
                FLinearColor(1.0f, 0.34f, 0.08f),
                FLinearColor(1.0f, 0.10f, 0.05f),
                HeatOsc);
            TargetColor = FMath::Lerp(TargetColor, ThermalAlarmTint, OverheatFactor);
            TargetIntensity *= ThermalAlarmPulse;
        }
        else if (bDepressurized)
        {
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(1.0f, 0.14f, 0.06f), 0.84f);
            TargetIntensity *= 0.70f;
        }
        else if (bOxygenLow)
        {
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(0.96f, 0.56f, 0.16f), 0.48f);
        }

        Light->SetLightColor(TargetColor);
        Light->SetIntensity(TargetIntensity);
    }

    // Airlock pressure-warning red indicator light & inner/outer hatch warning beacons.
    const bool bAirlockDepressurized = InteriorComp
        ? !InteriorComp->GetSimulation().IsCompartmentPressurized(SpacewarCore::CompartmentId::Airlock)
        : false;
    const FSpacewarBulkheadDoorVisual* AirlockDoor = FindDoorVisual(3);
    const bool bAirlockPressureMismatch = AirlockDoor && AirlockDoor->bPressureMismatch;
    bAirlockPressureWarningActive = bAirlockDepressurized || bAirlockPressureMismatch;

    const float PressurePulse = 0.40f + 0.60f * (0.5f + 0.5f * FMath::Sin(LightingElapsedSeconds * 9.0f));
    if (AirlockPressureWarningLight)
    {
        if (bAirlockPressureWarningActive)
        {
            AirlockPressureWarningLight->SetLightColor(FLinearColor(1.0f, 0.08f, 0.05f));
            AirlockPressureWarningLight->SetIntensity(2600.0f * PressurePulse);
        }
        else
        {
            // Persistent subtle red vacuum-boundary standby indicator at outer EVA hatch.
            AirlockPressureWarningLight->SetLightColor(FLinearColor(0.95f, 0.22f, 0.12f));
            AirlockPressureWarningLight->SetIntensity(bBrownout ? 140.0f : 320.0f);
        }
    }
    if (AirlockOuterHatchBeaconMID)
    {
        const float OuterGlow = bAirlockPressureWarningActive ? (3.0f * PressurePulse) : 1.15f;
        ApplyColorToMID(AirlockOuterHatchBeaconMID, ESpacewarInteriorSurfaceType::Emissive, kStatusRed, OuterGlow);
        AirlockOuterHatchBeaconMID->SetScalarParameterValue(TEXT("PulseSpeed"), bAirlockPressureWarningActive ? 2.2f : 0.0f);
    }
    if (AirlockInnerHatchBeaconMID)
    {
        const FLinearColor InnerColor = bAirlockPressureWarningActive ? kStatusRed : kStatusAmber;
        const float InnerGlow = bAirlockPressureWarningActive ? (2.8f * PressurePulse) : 0.75f;
        ApplyColorToMID(AirlockInnerHatchBeaconMID, ESpacewarInteriorSurfaceType::Emissive, InnerColor, InnerGlow);
        AirlockInnerHatchBeaconMID->SetScalarParameterValue(TEXT("PulseSpeed"), bAirlockPressureWarningActive ? 2.2f : 0.0f);
    }

    if (AirlockOuterHatchLabelText)
    {
        const FString NewHatchText = bAirlockDepressurized
            ? TEXT("AIRLOCK VACUUM [0 kPa — INTERLOCK ACTIVE]\n[C] RE-PRESSURIZE AIRLOCK")
            : TEXT("AIRLOCK PRESSURIZED [101 kPa]\n[C] CYCLE DEPRESSURIZATION");
        if (NewHatchText != LastAirlockHatchLabelText)
        {
            LastAirlockHatchLabelText = NewHatchText;
            AirlockOuterHatchLabelText->SetText(FText::FromString(NewHatchText));
        }
        AirlockOuterHatchLabelText->SetTextRenderColor(bAirlockDepressurized ? kTextRed : kTextTeal);
    }

    if (ReactorCoreLight)
    {
        const FLinearColor CoreLightColor = bOverheat
            ? FLinearColor(1.0f, 0.20f, 0.08f)
            : FLinearColor(0.22f, 0.88f, 0.96f);
        const float CoreIntensity = 1400.0f * ReactorFactor * (bBrownout ? (0.45f * BrownoutFlicker) : 1.0f) * ThermalAlarmPulse;
        ReactorCoreLight->SetLightColor(CoreLightColor);
        ReactorCoreLight->SetIntensity(CoreIntensity);
    }

    if (ReactorPlasmaMID)
    {
        const FLinearColor PlasmaColor = bOverheat ? kStatusRed : kReactorPlasmaNominal;
        const float PlasmaGlow = bOverheat ? (2.8f * ThermalAlarmPulse) : (2.4f * FMath::Max(0.2f, ReactorFactor));
        ApplyColorToMID(ReactorPlasmaMID, ESpacewarInteriorSurfaceType::Emissive, PlasmaColor, PlasmaGlow);
    }
}

void ASpacewarInteriorActor::UpdateStationStatusVisuals()
{
    USpacewarShipSystemsComponent* ShipSys = BoundShipSystemsComponent.Get();
    const USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get();
    const float CriticalPulse = 0.45f + 0.55f * (0.5f + 0.5f * FMath::Sin(LightingElapsedSeconds * 8.0f));

    for (FSpacewarInteriorStationPoint& Station : StationPoints)
    {
        FLinearColor EmissiveColor = kStatusTeal;
        float EmissiveStrength = 1.6f;
        FColor TextColor = kTextTeal;
        FString StateLabel = TEXT("NOMINAL");
        FString DisplayLines;

        if (Station.bIsPilotSeat)
        {
            const bool bOnFoot = InteriorComp && (InteriorComp->GetControlMode() == ESpacewarControlMode::OnFootInterior);
            StateLabel = bOnFoot ? TEXT("AUTOPILOT HOLD") : TEXT("PILOTING");
            EmissiveColor = bEmergencyLightingActive ? kStatusAmber : kStatusTeal;
            TextColor = bEmergencyLightingActive ? kTextAmber : kTextTeal;
            EmissiveStrength = bEmergencyLightingActive ? 2.1f : 1.8f;
            DisplayLines = FString::Printf(
                TEXT("HELM // MV KESTREL-7\n[%s]\n[E] / [F] ENTER PILOT SEAT"),
                *StateLabel);
        }
        else if (Station.bIsPartsLocker)
        {
            const int32 Parts = ShipSys ? ShipSys->SpareParts : 48;
            const bool bHasParts = Parts > 0;
            StateLabel = bHasParts ? TEXT("STOCK") : TEXT("EMPTY");
            EmissiveColor = bHasParts ? kStatusAmber : kStatusRed;
            TextColor = bHasParts ? kTextAmber : kTextRed;
            EmissiveStrength = bHasParts ? 1.5f : (2.6f * CriticalPulse);
            DisplayLines = FString::Printf(
                TEXT("SPARE PARTS LOCKER\n[%s] %d PARTS\n[E] INSPECT INVENTORY"),
                *StateLabel,
                Parts);
        }
        else if (ShipSys)
        {
            const SpacewarCore::ShipSystemsManager& Mgr = ShipSys->GetMutableManager();
            const SpacewarCore::ShipComponent* Comp = Mgr.FindByType(Station.GetLinkedComponentType());
            if (Comp)
            {
                const int32 HealthPct = FMath::RoundToInt32(Comp->health * 100.0);
                FString PowerStr;
                if (Comp->type == SpacewarCore::ShipComponentType::Reactor)
                {
                    PowerStr = FString::Printf(TEXT("+%.0f kW"), Mgr.GetTelemetry().availablePowerKw);
                }
                else if (Comp->powerDrawKw > 0.0)
                {
                    PowerStr = FString::Printf(TEXT("%.1f/%.0f kW"), Comp->allocatedPowerKw, Comp->powerDrawKw);
                }
                else
                {
                    PowerStr = TEXT("STRUCTURAL");
                }

                FString ActionPrompt = TEXT("[E] DIAGNOSE / [I] ISOLATE / [R] REPAIR");
                if (Comp->bIsolated)
                {
                    StateLabel = TEXT("ISOLATED");
                    EmissiveColor = kStatusIsolated;
                    TextColor = kTextIsolated;
                    EmissiveStrength = 1.15f;
                    ActionPrompt = (Comp->health < 0.999)
                        ? TEXT("[R] REPAIR / [I] RE-ENABLE")
                        : TEXT("[I] RE-ENABLE BREAKER");
                }
                else
                {
                    switch (Comp->damageState)
                    {
                    case SpacewarCore::DamageState::Nominal:
                        StateLabel = TEXT("NOMINAL");
                        EmissiveColor = kStatusTeal;
                        TextColor = kTextTeal;
                        EmissiveStrength = 1.6f;
                        break;
                    case SpacewarCore::DamageState::Degraded:
                        StateLabel = TEXT("DEGRADED");
                        EmissiveColor = kStatusAmber;
                        TextColor = kTextAmber;
                        EmissiveStrength = 2.0f;
                        break;
                    case SpacewarCore::DamageState::Critical:
                    case SpacewarCore::DamageState::Destroyed:
                        StateLabel = (Comp->damageState == SpacewarCore::DamageState::Destroyed) ? TEXT("DESTROYED") : TEXT("CRITICAL");
                        EmissiveColor = kStatusRed;
                        TextColor = kTextRed;
                        EmissiveStrength = 2.8f * CriticalPulse;
                        break;
                    case SpacewarCore::DamageState::Offline:
                        StateLabel = TEXT("OFFLINE");
                        EmissiveColor = kStatusOffline;
                        TextColor = kTextOffline;
                        EmissiveStrength = 1.3f * CriticalPulse;
                        break;
                    }
                }

                DisplayLines = FString::Printf(
                    TEXT("%s\n[%s] %d%% | %s\n%s"),
                    *Station.StationName.ToUpper(),
                    *StateLabel,
                    HealthPct,
                    *PowerStr,
                    *ActionPrompt);
            }
        }
        else
        {
            DisplayLines = FString::Printf(
                TEXT("%s\n[NOMINAL] 100%%\n[E] DIAGNOSE / [I] ISOLATE / [R] REPAIR"),
                *Station.StationName.ToUpper());
        }

        Station.StatusStateLabel = StateLabel;

        const bool bIsCriticalPulsing = (StateLabel == TEXT("CRITICAL") || StateLabel == TEXT("DESTROYED"));
        if (Station.StatusScreenMID)
        {
            ApplyColorToMID(Station.StatusScreenMID, ESpacewarInteriorSurfaceType::Emissive, EmissiveColor, EmissiveStrength);
            Station.StatusScreenMID->SetScalarParameterValue(TEXT("PulseSpeed"), bIsCriticalPulsing ? 2.0f : 0.0f);
        }
        if (Station.BeaconStripMID)
        {
            ApplyColorToMID(Station.BeaconStripMID, ESpacewarInteriorSurfaceType::Emissive, EmissiveColor, EmissiveStrength * 1.15f);
            Station.BeaconStripMID->SetScalarParameterValue(TEXT("PulseSpeed"), bIsCriticalPulsing ? 2.0f : 0.0f);
        }
        if (Station.StatusDisplayText)
        {
            if (DisplayLines != Station.LastRenderedDisplayText)
            {
                Station.LastRenderedDisplayText = DisplayLines;
                Station.StatusDisplayText->SetText(FText::FromString(DisplayLines));
            }
            Station.StatusDisplayText->SetTextRenderColor(TextColor);
        }
    }
}

void ASpacewarInteriorActor::UpdateCockpitMFDs(const FSpacewarCockpitMfdTelemetry& Telemetry)
{
    bExternalMfdOverrideActive = true;

    const FString LeftText = FString::Printf(
        TEXT("FLIGHT // 6-DOF\nSPD: %.1f m/s\nASSIST: %s | THR: %.0f%%\nPROP: %.0f kg"),
        Telemetry.SpeedMps,
        Telemetry.bFlightAssistEnabled ? TEXT("ON") : TEXT("OFF"),
        FMath::Clamp(Telemetry.ThrottlePercent, 0.0f, 100.0f),
        Telemetry.PropellantKg);

    FString AlertTag = TEXT("NOMINAL");
    FColor CenterCol = kTextTeal;
    if (Telemetry.bOverheatWarning)
    {
        AlertTag = TEXT("OVERHEAT ALARM");
        CenterCol = kTextRed;
    }
    else if (Telemetry.bBrownoutActive)
    {
        AlertTag = TEXT("POWER BROWNOUT");
        CenterCol = kTextAmber;
    }
    else if (Telemetry.bOxygenWarning)
    {
        AlertTag = TEXT("O2 LOW");
        CenterCol = kTextAmber;
    }

    const FString CenterText = FString::Printf(
        TEXT("KESTREL-7 // SYS\nHULL: %d%% | SHD: %d%%\nTEMP: %.0fK | O2: %d%%\n%s"),
        FMath::RoundToInt32(Telemetry.HullIntegrity * 100.0),
        FMath::RoundToInt32(Telemetry.ShieldCharge * 100.0),
        Telemetry.HullTemperatureK,
        FMath::RoundToInt32(Telemetry.OxygenLevel * 100.0),
        *AlertTag);

    const FString TargetLine = (Telemetry.TargetCallsign.IsEmpty() || Telemetry.TargetCallsign == TEXT("NONE"))
        ? TEXT("TGT: CLEAR")
        : FString::Printf(TEXT("TGT: %s (%.0fm)"), *Telemetry.TargetCallsign, Telemetry.TargetRangeMeters);
    const FString OrbitLine = Telemetry.bOrbitalValid
        ? (Telemetry.bBoundOrbit
            ? FString::Printf(TEXT("APO %.2f | PER %.2f AU | e=%.2f"), Telemetry.ApoapsisAU, Telemetry.PeriapsisAU, Telemetry.Eccentricity)
            : FString::Printf(TEXT("ESCAPE | PER %.2f AU | e=%.2f"), Telemetry.PeriapsisAU, Telemetry.Eccentricity))
        : FString::Printf(TEXT("OBJ: %s"), *Telemetry.ActiveObjectiveTitle);
    const FString RightText = FString::Printf(
        TEXT("NAV // %s\n%s\nWPN: %s\n%s"),
        *Telemetry.SystemName.ToUpper(),
        *TargetLine,
        *Telemetry.ActiveWeaponName.ToUpper(),
        *OrbitLine);

    if (CockpitMfdLeftText)
    {
        if (LeftText != LastMfdTextLeft)
        {
            LastMfdTextLeft = LeftText;
            CockpitMfdLeftText->SetText(FText::FromString(LeftText));
        }
        CockpitMfdLeftText->SetTextRenderColor(Telemetry.bFlightAssistEnabled ? kTextTeal : kTextAmber);
    }

    if (CockpitMfdCenterText)
    {
        if (CenterText != LastMfdTextCenter)
        {
            LastMfdTextCenter = CenterText;
            CockpitMfdCenterText->SetText(FText::FromString(CenterText));
        }
        CockpitMfdCenterText->SetTextRenderColor(CenterCol);
    }

    if (CockpitMfdRightText)
    {
        if (RightText != LastMfdTextRight)
        {
            LastMfdTextRight = RightText;
            CockpitMfdRightText->SetText(FText::FromString(RightText));
        }
        const bool bHostileActive = !Telemetry.TargetCallsign.IsEmpty() && Telemetry.TargetCallsign != TEXT("NONE") && Telemetry.TargetStatus == TEXT("ACTIVE");
        CockpitMfdRightText->SetTextRenderColor(bHostileActive ? kTextRed : kTextAmber);
    }
}

void ASpacewarInteriorActor::RefreshCockpitMFDsFromAttachedShip()
{
    FSpacewarCockpitMfdTelemetry Telemetry;

    if (ASpacewarShipPawn* Ship = AttachedShip.Get())
    {
        if (Ship->FlightComponent)
        {
            Telemetry.SpeedMps = Ship->FlightComponent->GetCurrentSpeedMps();
            Telemetry.bFlightAssistEnabled = Ship->FlightComponent->IsFlightAssistEnabled();
            Telemetry.PropellantKg = Ship->FlightComponent->GetRemainingPropellantKg();

            const USpacewarUniverseSubsystem* Univ = nullptr;
            if (UGameInstance* GI = Ship->GetGameInstance())
            {
                Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
            }
            const SpacewarCore::OrbitalTelemetry Orb = Ship->FlightComponent->ComputeCurrentOrbitalTelemetry(Univ);
            if (Orb.valid)
            {
                Telemetry.bOrbitalValid = true;
                Telemetry.bBoundOrbit = Orb.boundOrbit;
                Telemetry.ApoapsisAU = SpacewarCore::MetersToAU(Orb.apoapsisMeters);
                Telemetry.PeriapsisAU = SpacewarCore::MetersToAU(Orb.periapsisMeters);
                Telemetry.Eccentricity = Orb.eccentricity;
            }
        }

        if (Ship->ShipSystemsComponent)
        {
            const SpacewarCore::ShipTelemetry& SysT = Ship->ShipSystemsComponent->GetMutableManager().GetTelemetry();
            Telemetry.HullIntegrity = SysT.hullIntegrity;
            Telemetry.HullTemperatureK = SysT.hullTemperatureK;
            Telemetry.OxygenLevel = SysT.oxygenLevel;
            Telemetry.ShieldCharge = Ship->CombatComponent
                ? Ship->CombatComponent->GetAverageShieldCharge()
                : SysT.shieldCharge;
            Telemetry.bBrownoutActive = SysT.bBrownoutActive;
            Telemetry.bOverheatWarning = SysT.bOverheatWarning;
            Telemetry.bOxygenWarning = SysT.bOxygenWarning;
        }

        switch (Ship->GetActiveWeaponSlot())
        {
        case 0:  Telemetry.ActiveWeaponName = TEXT("RAILGUN"); break;
        case 1:  Telemetry.ActiveWeaponName = TEXT("PULSE LASER"); break;
        case 2:  Telemetry.ActiveWeaponName = TEXT("TORPEDO"); break;
        default: Telemetry.ActiveWeaponName = TEXT("RAILGUN"); break;
        }

        if (Ship->ExplorationComponent)
        {
            const FString Obj = Ship->ExplorationComponent->GetActiveObjectiveTitle();
            if (!Obj.IsEmpty())
            {
                Telemetry.ActiveObjectiveTitle = Obj.Left(26);
            }
        }

        if (UGameInstance* GI = Ship->GetGameInstance())
        {
            if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
            {
                Telemetry.SystemName = Univ->GetActiveSystemName();
            }
        }

        if (UWorld* World = Ship->GetWorld())
        {
            ASpacewarEnemyShipActor* NearestEnemy = nullptr;
            double BestDistCm = TNumericLimits<double>::Max();
            for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
            {
                if (!IsValid(*It)) continue;
                const double D = FVector::Dist(Ship->GetActorLocation(), It->GetActorLocation());
                if (D < BestDistCm)
                {
                    BestDistCm = D;
                    NearestEnemy = *It;
                }
            }
            if (NearestEnemy)
            {
                Telemetry.TargetCallsign = NearestEnemy->GetCallsign();
                Telemetry.TargetRangeMeters = BestDistCm / 100.0;
                Telemetry.TargetStatus = NearestEnemy->GetStatusText();
            }
        }
    }

    const bool bSavedOverride = bExternalMfdOverrideActive;
    UpdateCockpitMFDs(Telemetry);
    bExternalMfdOverrideActive = bSavedOverride;
}

bool ASpacewarInteriorActor::CycleAirlockPressurization(USpacewarInteriorComponent* InInteriorComp)
{
    USpacewarInteriorComponent* InteriorComp = InInteriorComp ? InInteriorComp : BoundInteriorComponent.Get();
    if (!InteriorComp)
    {
        return false;
    }

    SpacewarCore::InteriorSimulation& Sim = InteriorComp->GetMutableSimulation();
    const bool bCurrentlyPressurized = Sim.IsCompartmentPressurized(SpacewarCore::CompartmentId::Airlock);

    // Step 1: Close & seal Airlock Inner Hatch (Door 3) before cycling pressure so Cargo Bay never vents.
    if (const SpacewarCore::BulkheadDoor* Door3 = Sim.FindDoor(3))
    {
        if (Door3->bOpen)
        {
            InteriorComp->ToggleDoor(3, false);
        }
    }

    // Step 2: Toggle Airlock pressurization (updates Door 3 pressure safety interlock flags automatically).
    Sim.SetCompartmentPressurized(SpacewarCore::CompartmentId::Airlock, !bCurrentlyPressurized);
    ++AirlockCycleCount;

    // Step 3: Refresh door interlock visuals, red airlock warning beacons, and signage immediately.
    SyncDoorsFromSimulation(0.0f, false);
    UpdateLightingFromShipSystems(0.0f);
    UpdateStationStatusVisuals();

    UE_LOG(LogSpacewar, Log, TEXT("ASpacewarInteriorActor cycled Ventral Airlock -> %s (Door 3 open=%s, interlock=%s)"),
        !bCurrentlyPressurized ? TEXT("PRESSURIZED [101 kPa]") : TEXT("DEPRESSURIZED [VACUUM]"),
        IsDoorOpen(3) ? TEXT("yes") : TEXT("no"),
        bAirlockPressureWarningActive ? TEXT("ACTIVE") : TEXT("CLEAR"));

    return true;
}

bool ASpacewarInteriorActor::IsAirlockPressurized() const
{
    if (const USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get())
    {
        return InteriorComp->GetSimulation().IsCompartmentPressurized(SpacewarCore::CompartmentId::Airlock);
    }
    return !bAirlockPressureWarningActive;
}

FString ASpacewarInteriorActor::GetAirlockPressureStatusText() const
{
    return IsAirlockPressurized()
        ? TEXT("AIRLOCK PRESSURIZED [101 kPa]")
        : TEXT("AIRLOCK DEPRESSURIZED [VACUUM — INNER HATCH INTERLOCKED]");
}

int32 ASpacewarInteriorActor::GetCockpitMfdCount() const
{
    return (CockpitMfdLeftText ? 1 : 0)
        + (CockpitMfdCenterText ? 1 : 0)
        + (CockpitMfdRightText ? 1 : 0);
}

FString ASpacewarInteriorActor::GetCockpitMfdText(int32 MfdIndex) const
{
    switch (MfdIndex)
    {
    case 0: return LastMfdTextLeft;
    case 1: return LastMfdTextCenter;
    case 2: return LastMfdTextRight;
    default: return FString();
    }
}

float ASpacewarInteriorActor::GetCompartmentWalkHalfWidthCm(float LocalXCm) const
{
    if (LocalXCm > kDoor1XCm)
    {
        return 186.0f; // Cockpit interior wall face
    }
    if (LocalXCm >= kDoor2XCm)
    {
        return 226.0f; // Engineering interior wall face
    }
    if (LocalXCm >= kDoor3XCm)
    {
        return 206.0f; // Cargo Bay interior wall face
    }
    return 166.0f;     // Airlock interior wall face
}

bool ASpacewarInteriorActor::IsLocalPointWalkable(const FVector& LocalPosCm, float CapsuleRadiusCm) const
{
    const double R = static_cast<double>(FMath::Max(8.0f, CapsuleRadiusCm));
    const double MinX = -884.0 + R;
    const double MaxX = 576.0 - R;
    if (LocalPosCm.X < MinX || LocalPosCm.X > MaxX)
    {
        return false;
    }

    const double MaxY = static_cast<double>(GetCompartmentWalkHalfWidthCm(static_cast<float>(LocalPosCm.X))) - R;
    if (FMath::Abs(LocalPosCm.Y) > MaxY)
    {
        return false;
    }

    // Bulkhead planes & sliding door pass-through checks.
    const double DoorPlaneMargin = static_cast<double>(kBulkheadHalfThicknessCm) + R;
    const double DoorPassageHalfY = FMath::Max(4.0, static_cast<double>(kDoorwayHalfWidthCm) - R);
    for (const FSpacewarBulkheadDoorVisual& Door : BulkheadDoors)
    {
        const double DoorX = static_cast<double>(Door.LocalXCm);
        if (FMath::Abs(LocalPosCm.X - DoorX) < DoorPlaneMargin)
        {
            if (!IsDoorOpen(Door.DoorId))
            {
                return false;
            }
            if (FMath::Abs(LocalPosCm.Y) > DoorPassageHalfY)
            {
                return false;
            }
        }
    }

    // Solid obstacle: Fusion Core Reactor central column at (0, 0), radius 46 cm.
    const double ReactorExclusionR = 46.0 + R;
    if (FVector2D(LocalPosCm.X, LocalPosCm.Y).SizeSquared() < (ReactorExclusionR * ReactorExclusionR))
    {
        return false;
    }

    // Solid obstacle: Pilot Chair footprint [496..556, -42..+42].
    if (LocalPosCm.X > (496.0 - R) && LocalPosCm.X < (556.0 + R) &&
        FMath::Abs(LocalPosCm.Y) < (42.0 + R))
    {
        return false;
    }

    return true;
}

FVector ASpacewarInteriorActor::ResolveWalkableLocalPosition(
    const FVector& FromLocalPosCm,
    const FVector& DesiredLocalPosCm,
    float CapsuleRadiusCm) const
{
    const float ClampedR = FMath::Max(8.0f, CapsuleRadiusCm);
    const double R = static_cast<double>(ClampedR);
    FVector Candidate(DesiredLocalPosCm.X, DesiredLocalPosCm.Y, 0.0);

    // Prevent single-step tunneling across closed bulkheads or outside doorway jambs.
    const double DoorPlaneMargin = static_cast<double>(kBulkheadHalfThicknessCm) + R + 0.5;
    const double DoorPassageHalfY = FMath::Max(4.0, static_cast<double>(kDoorwayHalfWidthCm) - R);
    for (const FSpacewarBulkheadDoorVisual& Door : BulkheadDoors)
    {
        const double DoorX = static_cast<double>(Door.LocalXCm);
        const double FromSide = FromLocalPosCm.X - DoorX;
        const double ToSide = Candidate.X - DoorX;
        const bool bCrossedPlane = (FromSide * ToSide < 0.0) || (FMath::Abs(ToSide) < DoorPlaneMargin);
        if (bCrossedPlane)
        {
            const double DeltaX = Candidate.X - FromLocalPosCm.X;
            const double Alpha = (FMath::Abs(DeltaX) > 1.0e-3)
                ? FMath::Clamp((DoorX - FromLocalPosCm.X) / DeltaX, 0.0, 1.0)
                : 0.5;
            const double CrossingY = FMath::Lerp(FromLocalPosCm.Y, Candidate.Y, Alpha);

            if (!IsDoorOpen(Door.DoorId) || FMath::Abs(CrossingY) > DoorPassageHalfY)
            {
                const double SideSign = (FromSide >= 0.0) ? 1.0 : -1.0;
                Candidate.X = DoorX + SideSign * DoorPlaneMargin;
            }
        }
    }

    // Try full move, then smooth axis-aligned wall slides, then radial pushout around Reactor column.
    if (IsLocalPointWalkable(Candidate, ClampedR))
    {
        return Candidate;
    }

    const FVector SlideX(Candidate.X, FromLocalPosCm.Y, 0.0);
    if (IsLocalPointWalkable(SlideX, ClampedR))
    {
        return SlideX;
    }

    const FVector SlideY(FromLocalPosCm.X, Candidate.Y, 0.0);
    if (IsLocalPointWalkable(SlideY, ClampedR))
    {
        return SlideY;
    }

    // Radial slide around Fusion Core column if that was the sole blocker.
    const double ReactorExclusionR = 46.0 + R + 1.0;
    const FVector2D FromCore(Candidate.X, Candidate.Y);
    if (FromCore.SizeSquared() < (ReactorExclusionR * ReactorExclusionR))
    {
        FVector2D Dir = FromCore.GetSafeNormal();
        if (Dir.IsNearlyZero())
        {
            Dir = FVector2D(0.0, 1.0);
        }
        const FVector Pushed(Dir.X * ReactorExclusionR, Dir.Y * ReactorExclusionR, 0.0);
        if (IsLocalPointWalkable(Pushed, ClampedR))
        {
            return Pushed;
        }
    }

    return FVector(FromLocalPosCm.X, FromLocalPosCm.Y, 0.0);
}

ESpacewarCompartment ASpacewarInteriorActor::GetCompartmentAtLocalPosition(const FVector& LocalPosCm) const
{
    if (LocalPosCm.X > kDoor1XCm)
    {
        return ESpacewarCompartment::Cockpit;
    }
    if (LocalPosCm.X >= kDoor2XCm)
    {
        return ESpacewarCompartment::Engineering;
    }
    if (LocalPosCm.X >= kDoor3XCm)
    {
        return ESpacewarCompartment::CargoBay;
    }
    return ESpacewarCompartment::Airlock;
}

FVector ASpacewarInteriorActor::GetCompartmentSpawnLocalPosition(ESpacewarCompartment Compartment) const
{
    switch (Compartment)
    {
    case ESpacewarCompartment::Cockpit:     return FVector(420.0, 0.0, 0.0);
    case ESpacewarCompartment::Engineering: return FVector(140.0, 0.0, 0.0);
    case ESpacewarCompartment::CargoBay:    return FVector(-430.0, 0.0, 0.0);
    case ESpacewarCompartment::Airlock:     return FVector(-760.0, 0.0, 0.0);
    }
    return FVector(420.0, 0.0, 0.0);
}

bool ASpacewarInteriorActor::IsDoorOpen(int32 DoorId) const
{
    if (const USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get())
    {
        if (const SpacewarCore::BulkheadDoor* SimDoor = InteriorComp->GetSimulation().FindDoor(static_cast<uint32_t>(DoorId)))
        {
            return SimDoor->bOpen;
        }
    }

    if (const FSpacewarBulkheadDoorVisual* Door = FindDoorVisual(DoorId))
    {
        return Door->bTargetOpen;
    }
    return false;
}

float ASpacewarInteriorActor::GetDoorOpenAlpha(int32 DoorId) const
{
    if (const FSpacewarBulkheadDoorVisual* Door = FindDoorVisual(DoorId))
    {
        return Door->OpenAlpha;
    }
    return 0.0f;
}

bool ASpacewarInteriorActor::GetDoorLocalLocation(int32 DoorId, FVector& OutLocalLocationCm) const
{
    if (const FSpacewarBulkheadDoorVisual* Door = FindDoorVisual(DoorId))
    {
        OutLocalLocationCm = FVector(Door->LocalXCm, 0.0, 125.0);
        return true;
    }
    return false;
}

bool ASpacewarInteriorActor::GetDoorWorldLocation(int32 DoorId, FVector& OutWorldLocation) const
{
    FVector LocalLoc;
    if (!GetDoorLocalLocation(DoorId, LocalLoc))
    {
        return false;
    }
    OutWorldLocation = GetActorTransform().TransformPositionNoScale(LocalLoc);
    return true;
}

bool ASpacewarInteriorActor::FindStationById(int32 StationId, FSpacewarInteriorStationPoint& OutStation) const
{
    for (const FSpacewarInteriorStationPoint& St : StationPoints)
    {
        if (St.StationId == StationId)
        {
            OutStation = St;
            return true;
        }
    }
    return false;
}

FString ASpacewarInteriorActor::GetStationDisplayText(int32 StationId) const
{
    for (const FSpacewarInteriorStationPoint& St : StationPoints)
    {
        if (St.StationId == StationId)
        {
            return St.LastRenderedDisplayText;
        }
    }
    return FString();
}

FString ASpacewarInteriorActor::GetStationStatusLabel(int32 StationId) const
{
    for (const FSpacewarInteriorStationPoint& St : StationPoints)
    {
        if (St.StationId == StationId)
        {
            return St.StatusStateLabel;
        }
    }
    return FString();
}

bool ASpacewarInteriorActor::IsUsingAuthoredInteriorMaterials() const
{
    return bUsingAuthoredHullMaterial && bUsingAuthoredDeckMaterial && bUsingAuthoredEmissiveMaterial && bUsingAuthoredGlassMaterial;
}

int32 ASpacewarInteriorActor::GetAuthoredInteriorMaterialCount() const
{
    return (bUsingAuthoredHullMaterial ? 1 : 0)
        + (bUsingAuthoredDeckMaterial ? 1 : 0)
        + (bUsingAuthoredEmissiveMaterial ? 1 : 0)
        + (bUsingAuthoredGlassMaterial ? 1 : 0);
}

int32 ASpacewarInteriorActor::GetDiegeticDisplayCount() const
{
    int32 Count = 0;
    for (const FSpacewarInteriorStationPoint& St : StationPoints)
    {
        if (St.StatusDisplayText)
        {
            ++Count;
        }
    }
    return Count;
}

UPointLightComponent* ASpacewarInteriorActor::GetCompartmentLight(ESpacewarCompartment Compartment) const
{
    switch (Compartment)
    {
    case ESpacewarCompartment::Cockpit:     return CockpitLight;
    case ESpacewarCompartment::Engineering: return EngineeringLight;
    case ESpacewarCompartment::CargoBay:    return CargoBayLight;
    case ESpacewarCompartment::Airlock:     return AirlockLight;
    }
    return nullptr;
}

FLinearColor ASpacewarInteriorActor::GetCompartmentLightColor(ESpacewarCompartment Compartment) const
{
    if (const UPointLightComponent* Light = GetCompartmentLight(Compartment))
    {
        return Light->GetLightColor();
    }
    return FLinearColor::Black;
}

float ASpacewarInteriorActor::GetCompartmentLightIntensity(ESpacewarCompartment Compartment) const
{
    if (const UPointLightComponent* Light = GetCompartmentLight(Compartment))
    {
        return Light->Intensity;
    }
    return 0.0f;
}

const FSpacewarBulkheadDoorVisual* ASpacewarInteriorActor::FindDoorVisual(int32 DoorId) const
{
    for (const FSpacewarBulkheadDoorVisual& Door : BulkheadDoors)
    {
        if (Door.DoorId == DoorId)
        {
            return &Door;
        }
    }
    return nullptr;
}

FSpacewarBulkheadDoorVisual* ASpacewarInteriorActor::FindDoorVisualMutable(int32 DoorId)
{
    for (FSpacewarBulkheadDoorVisual& Door : BulkheadDoors)
    {
        if (Door.DoorId == DoorId)
        {
            return &Door;
        }
    }
    return nullptr;
}

FLinearColor ASpacewarInteriorActor::GetNominalLightColor(ESpacewarCompartment Compartment) const
{
    switch (Compartment)
    {
    case ESpacewarCompartment::Cockpit:     return FLinearColor(0.62f, 0.90f, 0.88f);
    case ESpacewarCompartment::Engineering: return FLinearColor(0.95f, 0.80f, 0.58f);
    case ESpacewarCompartment::CargoBay:    return FLinearColor(0.80f, 0.88f, 0.92f);
    case ESpacewarCompartment::Airlock:     return FLinearColor(0.58f, 0.82f, 0.86f);
    }
    return FLinearColor::White;
}

float ASpacewarInteriorActor::GetNominalLightIntensity(ESpacewarCompartment Compartment) const
{
    switch (Compartment)
    {
    case ESpacewarCompartment::Cockpit:     return 2200.0f;
    case ESpacewarCompartment::Engineering: return 2600.0f;
    case ESpacewarCompartment::CargoBay:    return 2200.0f;
    case ESpacewarCompartment::Airlock:     return 1800.0f;
    }
    return 2000.0f;
}
