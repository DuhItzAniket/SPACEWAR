// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarInteriorActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// Visual Style Guide ("Industrial Celestial Cartography") palette.
const FLinearColor kMatteSlateWall(0.11f, 0.13f, 0.16f, 1.0f);
const FLinearColor kDarkBulkhead(0.15f, 0.18f, 0.22f, 1.0f);
const FLinearColor kDeckFloor(0.08f, 0.09f, 0.11f, 1.0f);
const FLinearColor kDeckWalkwayStrip(0.17f, 0.20f, 0.24f, 1.0f);
const FLinearColor kCeilingTruss(0.13f, 0.15f, 0.18f, 1.0f);
const FLinearColor kConsoleChassis(0.19f, 0.22f, 0.26f, 1.0f);
const FLinearColor kCeramicTile(0.35f, 0.34f, 0.30f, 1.0f);
const FLinearColor kDoorLeafMetal(0.18f, 0.21f, 0.26f, 1.0f);

const FLinearColor kCoolantTeal(0.14f, 0.72f, 0.68f, 1.0f);
const FLinearColor kPowerOchre(0.86f, 0.56f, 0.14f, 1.0f);
const FLinearColor kOxygenChalk(0.84f, 0.87f, 0.90f, 1.0f);
const FLinearColor kHazardOrange(0.94f, 0.48f, 0.10f, 1.0f);

const FLinearColor kStatusTeal(0.26f, 1.30f, 1.22f, 1.0f);
const FLinearColor kStatusAmber(1.40f, 0.86f, 0.22f, 1.0f);
const FLinearColor kStatusRed(1.50f, 0.22f, 0.14f, 1.0f);
const FLinearColor kStatusOffline(0.36f, 0.26f, 0.12f, 1.0f);
const FLinearColor kReactorPlasmaNominal(0.28f, 1.35f, 1.65f, 1.0f);

constexpr float kBulkheadHalfThicknessCm = 7.0f;
constexpr float kDoorwayHalfWidthCm = 74.0f;
constexpr float kDoorwayHeightCm = 226.0f;
constexpr float kDoorLeafClosedYCm = 37.0f;
constexpr float kDoorLeafOpenYCm = 114.0f;

constexpr float kDoor1XCm = 260.0f;
constexpr float kDoor2XCm = -260.0f;
constexpr float kDoor3XCm = -640.0f;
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
}

void ASpacewarInteriorActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    SyncDoorsFromSimulation(DeltaTime, false);
    UpdateLightingFromShipSystems(DeltaTime);
    UpdateStationStatusVisuals();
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
}

UMaterialInstanceDynamic* ASpacewarInteriorActor::CreateTintedMaterial(const FLinearColor& Color)
{
    if (!BasicShapeMaterialAsset)
    {
        return nullptr;
    }

    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BasicShapeMaterialAsset, this);
    if (MID)
    {
        MID->SetVectorParameterValue(TEXT("Color"), Color);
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
    UMaterialInstanceDynamic** OutMID)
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

    UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(*PartName)));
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

    UMaterialInstanceDynamic* MID = CreateTintedMaterial(Color);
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
    UMaterialInstanceDynamic** OutMID)
{
    if (!Parent || !CylinderMeshAsset)
    {
        return nullptr;
    }

    UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(*PartName)));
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

    UMaterialInstanceDynamic* MID = CreateTintedMaterial(Color);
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

    UE_LOG(LogSpacewar, Log, TEXT("Built ASpacewarInteriorActor MV Kestrel-7 (%d compartments, %d doors, %d stations, %d meshes)"),
        GetCompartmentCount(), BulkheadDoors.Num(), StationPoints.Num(), GeneratedStructureMeshes.Num());
}

void ASpacewarInteriorActor::BuildFlightDeck()
{
    // Floor, walkway trim, rear ceiling (leaving +480..+660 open for panoramic canopy view into space).
    AddBoxPart(CockpitRoot, TEXT("Cockpit_Floor"), FVector(260.0, -200.0, -16.0), FVector(660.0, 200.0, 0.0), kDeckFloor);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_Walkway"), FVector(272.0, -54.0, -0.5), FVector(494.0, 54.0, 1.5), kDeckWalkwayStrip, false);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_RearCeiling"), FVector(260.0, -200.0, 265.0), FVector(485.0, 200.0, 279.0), kCeilingTruss);

    // Lower side hull skirts & rear upper side walls.
    AddBoxPart(CockpitRoot, TEXT("Cockpit_LowerPortWall"), FVector(260.0, -200.0, 0.0), FVector(660.0, -186.0, 108.0), kMatteSlateWall);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_LowerStbdWall"), FVector(260.0, 186.0, 0.0), FVector(660.0, 200.0, 108.0), kMatteSlateWall);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_RearPortWall"), FVector(260.0, -200.0, 108.0), FVector(462.0, -186.0, 265.0), kMatteSlateWall);
    AddBoxPart(CockpitRoot, TEXT("Cockpit_RearStbdWall"), FVector(260.0, 186.0, 108.0), FVector(462.0, 200.0, 265.0), kMatteSlateWall);

    // Forward nose apron below canopy glass.
    AddBoxPart(CockpitRoot, TEXT("Cockpit_NoseApron"), FVector(644.0, -200.0, 0.0), FVector(660.0, 200.0, 108.0), kDarkBulkhead);

    // Angular industrial canopy framing (open sightlines to stars/planets).
    AddBoxPart(CockpitRoot, TEXT("Canopy_BrowBeam"), FVector(476.0, -200.0, 250.0), FVector(494.0, 200.0, 268.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseHeader"), FVector(638.0, -196.0, 206.0), FVector(656.0, 196.0, 222.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseStanchionPort"), FVector(640.0, -76.0, 108.0), FVector(656.0, -64.0, 212.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_NoseStanchionStbd"), FVector(640.0, 64.0, 108.0), FVector(656.0, 76.0, 212.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_SidePostPort"), FVector(640.0, -198.0, 108.0), FVector(656.0, -184.0, 216.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("Canopy_SidePostStbd"), FVector(640.0, 184.0, 108.0), FVector(656.0, 198.0, 216.0), kDarkBulkhead);

    // Sloped roof mullions from brow (485, Z=259) forward-down to nose header (646, Z=214).
    const FRotator CanopySlope(-15.5f, 0.0f, 0.0f);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionOuterPort"), FVector(480.0, -196.0, 229.0), FVector(652.0, -184.0, 242.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionOuterStbd"), FVector(480.0, 184.0, 229.0), FVector(652.0, 196.0, 242.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionCenterPort"), FVector(480.0, -74.0, 229.0), FVector(652.0, -64.0, 240.0), kDarkBulkhead, false, CanopySlope);
    AddBoxPart(CockpitRoot, TEXT("Canopy_MullionCenterStbd"), FVector(480.0, 64.0, 229.0), FVector(652.0, 74.0, 240.0), kDarkBulkhead, false, CanopySlope);

    // Helm avionics desk & vector glass screens (amber + phosphor-teal).
    AddBoxPart(CockpitRoot, TEXT("Helm_Desk"), FVector(578.0, -112.0, 0.0), FVector(644.0, 112.0, 82.0), kConsoleChassis);
    UMaterialInstanceDynamic* HelmScreenMID = nullptr;
    AddBoxPart(CockpitRoot, TEXT("Helm_CenterAvionics"), FVector(574.0, -44.0, 82.0), FVector(588.0, 44.0, 116.0), kStatusTeal, false, FRotator(-24.0f, 0.0f, 0.0f), &HelmScreenMID);
    AddBoxPart(CockpitRoot, TEXT("Helm_LeftTelemetry"), FVector(576.0, -102.0, 82.0), FVector(590.0, -52.0, 110.0), kStatusAmber, false, FRotator(-22.0f, 12.0f, 0.0f));
    AddBoxPart(CockpitRoot, TEXT("Helm_RightTelemetry"), FVector(576.0, 52.0, 82.0), FVector(590.0, 102.0, 110.0), kStatusAmber, false, FRotator(-22.0f, -12.0f, 0.0f));

    // Pilot Chair (Station 1).
    AddBoxPart(CockpitRoot, TEXT("PilotChair_Pedestal"), FVector(512.0, -18.0, 0.0), FVector(544.0, 18.0, 38.0), kDarkBulkhead);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_Seat"), FVector(504.0, -34.0, 38.0), FVector(554.0, 34.0, 52.0), kCeramicTile);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_Backrest"), FVector(498.0, -30.0, 52.0), FVector(514.0, 30.0, 128.0), kCeramicTile);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_ArmPort"), FVector(506.0, -40.0, 52.0), FVector(550.0, -32.0, 72.0), kConsoleChassis);
    AddBoxPart(CockpitRoot, TEXT("PilotChair_ArmStbd"), FVector(506.0, 32.0, 52.0), FVector(550.0, 40.0, 72.0), kConsoleChassis);
    RegisterStationPoint(1, TEXT("Pilot Seat & Helm Console"), ESpacewarCompartment::Cockpit, FVector(520.0, 0.0, 95.0),
        SpacewarCore::ShipComponentType::HullPlating, true, false, HelmScreenMID, 230.0f);

    // Cartographic Lidar Rack (Station 2 - Starboard).
    AddBoxPart(CockpitRoot, TEXT("Lidar_Rack"), FVector(426.0, 146.0, 0.0), FVector(494.0, 186.0, 194.0), kConsoleChassis);
    AddBoxPart(CockpitRoot, TEXT("Lidar_Trim"), FVector(424.0, 142.0, 178.0), FVector(496.0, 152.0, 190.0), kCoolantTeal, false);
    UMaterialInstanceDynamic* LidarScreenMID = nullptr;
    AddBoxPart(CockpitRoot, TEXT("Lidar_Screen"), FVector(436.0, 142.0, 104.0), FVector(484.0, 147.0, 156.0), kStatusTeal, false, FRotator::ZeroRotator, &LidarScreenMID);
    RegisterStationPoint(2, TEXT("Cartographic Lidar Rack"), ESpacewarCompartment::Cockpit, FVector(460.0, 144.0, 120.0),
        SpacewarCore::ShipComponentType::Sensors, false, false, LidarScreenMID);

    // Orbital Defense Fire Control Console (Station 3 - Port).
    AddBoxPart(CockpitRoot, TEXT("FireCtrl_Console"), FVector(426.0, -186.0, 0.0), FVector(494.0, -146.0, 168.0), kConsoleChassis);
    AddBoxPart(CockpitRoot, TEXT("FireCtrl_Trim"), FVector(424.0, -152.0, 154.0), FVector(496.0, -142.0, 164.0), kPowerOchre, false);
    UMaterialInstanceDynamic* FireCtrlScreenMID = nullptr;
    AddBoxPart(CockpitRoot, TEXT("FireCtrl_Screen"), FVector(436.0, -147.0, 96.0), FVector(484.0, -142.0, 142.0), kStatusAmber, false, FRotator::ZeroRotator, &FireCtrlScreenMID);
    RegisterStationPoint(3, TEXT("Orbital Defense Fire Ctrl"), ESpacewarCompartment::Cockpit, FVector(460.0, -144.0, 118.0),
        SpacewarCore::ShipComponentType::WeaponArray, false, false, FireCtrlScreenMID);
}

void ASpacewarInteriorActor::BuildEngineeringCore()
{
    // Main deck floor, port/starboard aisles around the Fusion Core, walls, ceiling & structural ribs.
    AddBoxPart(EngineeringRoot, TEXT("Eng_Floor"), FVector(-260.0, -240.0, -16.0), FVector(260.0, 240.0, 0.0), kDeckFloor);
    AddBoxPart(EngineeringRoot, TEXT("Eng_WalkwayPort"), FVector(-248.0, -156.0, -0.5), FVector(248.0, -86.0, 1.5), kDeckWalkwayStrip, false);
    AddBoxPart(EngineeringRoot, TEXT("Eng_WalkwayStbd"), FVector(-248.0, 86.0, -0.5), FVector(248.0, 156.0, 1.5), kDeckWalkwayStrip, false);
    AddBoxPart(EngineeringRoot, TEXT("Eng_Ceiling"), FVector(-260.0, -240.0, 275.0), FVector(260.0, 240.0, 289.0), kCeilingTruss);
    AddBoxPart(EngineeringRoot, TEXT("Eng_PortWall"), FVector(-260.0, -240.0, 0.0), FVector(260.0, -226.0, 275.0), kMatteSlateWall);
    AddBoxPart(EngineeringRoot, TEXT("Eng_StbdWall"), FVector(-260.0, 226.0, 0.0), FVector(260.0, 240.0, 275.0), kMatteSlateWall);

    // Overhead structural ceiling ribs.
    AddBoxPart(EngineeringRoot, TEXT("Eng_RibFore"), FVector(152.0, -226.0, 258.0), FVector(168.0, 226.0, 275.0), kDarkBulkhead, false);
    AddBoxPart(EngineeringRoot, TEXT("Eng_RibMid"), FVector(-8.0, -226.0, 258.0), FVector(8.0, 226.0, 275.0), kDarkBulkhead, false);
    AddBoxPart(EngineeringRoot, TEXT("Eng_RibAft"), FVector(-168.0, -226.0, 258.0), FVector(-152.0, 226.0, 275.0), kDarkBulkhead, false);

    // Fusion Core Reactor & Access Panel (Station 4 - Center column with 1.9 m aisles on port & starboard).
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_BasePedestal"), FVector(0.0, 0.0, 21.0), 46.0f, 42.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_UpperCap"), FVector(0.0, 0.0, 251.0), 46.0f, 48.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    UMaterialInstanceDynamic* PlasmaMID = nullptr;
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_PlasmaColumn"), FVector(0.0, 0.0, 135.0), 24.0f, 188.0f, FRotator::ZeroRotator, kReactorPlasmaNominal, false, &PlasmaMID);
    ReactorPlasmaMID = PlasmaMID;
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_RingLower"), FVector(0.0, 0.0, 88.0), 44.0f, 10.0f, FRotator::ZeroRotator, kPowerOchre, false);
    AddCylinderPart(EngineeringRoot, TEXT("Reactor_RingUpper"), FVector(0.0, 0.0, 182.0), 44.0f, 10.0f, FRotator::ZeroRotator, kCoolantTeal, false);

    // Fore-facing Reactor Access Panel terminal.
    AddBoxPart(EngineeringRoot, TEXT("Reactor_AccessPanel"), FVector(34.0, -28.0, 68.0), FVector(52.0, 28.0, 142.0), kConsoleChassis);
    UMaterialInstanceDynamic* ReactorScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("Reactor_StatusScreen"), FVector(51.0, -22.0, 92.0), FVector(55.0, 22.0, 132.0), kStatusTeal, false, FRotator::ZeroRotator, &ReactorScreenMID);
    RegisterStationPoint(4, TEXT("Fusion Core Access Panel"), ESpacewarCompartment::Engineering, FVector(52.0, 0.0, 115.0),
        SpacewarCore::ShipComponentType::Reactor, false, false, ReactorScreenMID, 230.0f);

    // Main Power Bus Breaker (Station 5 - Starboard, Power Ochre housing).
    AddBoxPart(EngineeringRoot, TEXT("PowerBus_Cabinet"), FVector(16.0, 184.0, 0.0), FVector(104.0, 226.0, 212.0), kConsoleChassis);
    AddBoxPart(EngineeringRoot, TEXT("PowerBus_OchreFrame"), FVector(14.0, 178.0, 166.0), FVector(106.0, 190.0, 196.0), kPowerOchre, false);
    UMaterialInstanceDynamic* PowerBusScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("PowerBus_Screen"), FVector(28.0, 180.0, 96.0), FVector(92.0, 185.0, 148.0), kStatusTeal, false, FRotator::ZeroRotator, &PowerBusScreenMID);
    RegisterStationPoint(5, TEXT("Main Power Bus Breaker"), ESpacewarCompartment::Engineering, FVector(60.0, 180.0, 118.0),
        SpacewarCore::ShipComponentType::PowerDistribution, false, false, PowerBusScreenMID);

    // Helion Drive Manifold (Station 6 - Twin flanking aft plasma injectors + overhead arch, unobstructed central aisle).
    AddCylinderPart(EngineeringRoot, TEXT("Helion_InjectorStbd"), FVector(-180.0, 178.0, 118.0), 34.0f, 236.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    AddCylinderPart(EngineeringRoot, TEXT("Helion_InjectorPort"), FVector(-180.0, -178.0, 118.0), 34.0f, 236.0f, FRotator::ZeroRotator, kDarkBulkhead, true);
    AddBoxPart(EngineeringRoot, TEXT("Helion_OverheadBridge"), FVector(-208.0, -214.0, 224.0), FVector(-152.0, 214.0, 256.0), kConsoleChassis, false);
    AddBoxPart(EngineeringRoot, TEXT("Helion_ControlBox"), FVector(-204.0, 134.0, 70.0), FVector(-156.0, 154.0, 146.0), kConsoleChassis, false);
    UMaterialInstanceDynamic* HelionScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("Helion_StatusScreen"), FVector(-198.0, 130.0, 92.0), FVector(-162.0, 135.0, 134.0), kStatusTeal, false, FRotator::ZeroRotator, &HelionScreenMID);
    RegisterStationPoint(6, TEXT("Helion Drive Manifold"), ESpacewarCompartment::Engineering, FVector(-180.0, 0.0, 115.0),
        SpacewarCore::ShipComponentType::MainDrive, false, false, HelionScreenMID, 240.0f);

    // Deflector Field Coil Bay (Station 7 - Port, stacked emitter coils).
    AddBoxPart(EngineeringRoot, TEXT("ShieldBay_Cabinet"), FVector(16.0, -226.0, 0.0), FVector(104.0, -184.0, 206.0), kConsoleChassis);
    AddCylinderPart(EngineeringRoot, TEXT("ShieldBay_Coil1"), FVector(34.0, -176.0, 108.0), 12.0f, 124.0f, FRotator::ZeroRotator, kCoolantTeal, false);
    AddCylinderPart(EngineeringRoot, TEXT("ShieldBay_Coil2"), FVector(86.0, -176.0, 108.0), 12.0f, 124.0f, FRotator::ZeroRotator, kCoolantTeal, false);
    UMaterialInstanceDynamic* ShieldScreenMID = nullptr;
    AddBoxPart(EngineeringRoot, TEXT("ShieldBay_Screen"), FVector(46.0, -185.0, 98.0), FVector(74.0, -180.0, 146.0), kStatusTeal, false, FRotator::ZeroRotator, &ShieldScreenMID);
    RegisterStationPoint(7, TEXT("Deflector Field Coil Bay"), ESpacewarCompartment::Engineering, FVector(60.0, -180.0, 118.0),
        SpacewarCore::ShipComponentType::ShieldGenerator, false, false, ShieldScreenMID);
}

void ASpacewarInteriorActor::BuildDorsalCargoBay()
{
    AddBoxPart(CargoBayRoot, TEXT("Cargo_Floor"), FVector(-640.0, -220.0, -16.0), FVector(-260.0, 220.0, 0.0), kDeckFloor);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_Walkway"), FVector(-628.0, -56.0, -0.5), FVector(-272.0, 56.0, 1.5), kDeckWalkwayStrip, false);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_Ceiling"), FVector(-640.0, -220.0, 270.0), FVector(-260.0, 220.0, 284.0), kCeilingTruss);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_PortWall"), FVector(-640.0, -220.0, 0.0), FVector(-260.0, -206.0, 270.0), kMatteSlateWall);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_StbdWall"), FVector(-640.0, 206.0, 0.0), FVector(-260.0, 220.0, 270.0), kMatteSlateWall);

    AddBoxPart(CargoBayRoot, TEXT("Cargo_RibFore"), FVector(-368.0, -206.0, 254.0), FVector(-352.0, 206.0, 270.0), kDarkBulkhead, false);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_RibAft"), FVector(-538.0, -206.0, 254.0), FVector(-522.0, 206.0, 270.0), kDarkBulkhead, false);

    // O2 Scrubber Cabinet (Station 8 - Starboard, chalk-white cylinders).
    AddBoxPart(CargoBayRoot, TEXT("O2Scrubber_Housing"), FVector(-442.0, 168.0, 0.0), FVector(-358.0, 206.0, 206.0), kConsoleChassis);
    AddCylinderPart(CargoBayRoot, TEXT("O2Scrubber_TankA"), FVector(-420.0, 158.0, 114.0), 16.0f, 156.0f, FRotator::ZeroRotator, kOxygenChalk, false);
    AddCylinderPart(CargoBayRoot, TEXT("O2Scrubber_TankB"), FVector(-380.0, 158.0, 114.0), 16.0f, 156.0f, FRotator::ZeroRotator, kOxygenChalk, false);
    UMaterialInstanceDynamic* O2ScreenMID = nullptr;
    AddBoxPart(CargoBayRoot, TEXT("O2Scrubber_Screen"), FVector(-414.0, 164.0, 96.0), FVector(-386.0, 169.0, 140.0), kStatusTeal, false, FRotator::ZeroRotator, &O2ScreenMID);
    RegisterStationPoint(8, TEXT("O2 Scrubber Cabinet"), ESpacewarCompartment::CargoBay, FVector(-400.0, 164.0, 118.0),
        SpacewarCore::ShipComponentType::LifeSupport, false, false, O2ScreenMID);

    // Amber Radiator Valve (Station 9 - Port, glowing amber radiator fins).
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Housing"), FVector(-524.0, -206.0, 0.0), FVector(-436.0, -168.0, 198.0), kConsoleChassis);
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Fin1"), FVector(-516.0, -172.0, 52.0), FVector(-444.0, -162.0, 66.0), kStatusAmber, false);
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Fin2"), FVector(-516.0, -172.0, 82.0), FVector(-444.0, -162.0, 96.0), kStatusAmber, false);
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Fin3"), FVector(-516.0, -172.0, 112.0), FVector(-444.0, -162.0, 126.0), kStatusAmber, false);
    UMaterialInstanceDynamic* RadiatorScreenMID = nullptr;
    AddBoxPart(CargoBayRoot, TEXT("Radiator_Screen"), FVector(-504.0, -170.0, 140.0), FVector(-456.0, -165.0, 180.0), kStatusTeal, false, FRotator::ZeroRotator, &RadiatorScreenMID);
    RegisterStationPoint(9, TEXT("Amber Radiator Valve"), ESpacewarCompartment::CargoBay, FVector(-480.0, -164.0, 118.0),
        SpacewarCore::ShipComponentType::ThermalRadiators, false, false, RadiatorScreenMID);

    // Spare Parts Locker (Station 10 - Starboard-aft rack keeping corridor to Door 3 unobstructed).
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Frame"), FVector(-596.0, 162.0, 0.0), FVector(-514.0, 206.0, 212.0), kDarkBulkhead);
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Drawer1"), FVector(-588.0, 156.0, 20.0), FVector(-522.0, 164.0, 64.0), kPowerOchre, false);
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Drawer2"), FVector(-588.0, 156.0, 74.0), FVector(-522.0, 164.0, 118.0), kPowerOchre, false);
    UMaterialInstanceDynamic* LockerScreenMID = nullptr;
    AddBoxPart(CargoBayRoot, TEXT("PartsLocker_Label"), FVector(-582.0, 158.0, 134.0), FVector(-528.0, 163.0, 174.0), kStatusAmber, false, FRotator::ZeroRotator, &LockerScreenMID);
    RegisterStationPoint(10, TEXT("Spare Parts Locker"), ESpacewarCompartment::CargoBay, FVector(-555.0, 158.0, 115.0),
        SpacewarCore::ShipComponentType::HullPlating, false, true, LockerScreenMID);

    // Tied-down utility cargo crates along port-fore edge.
    AddBoxPart(CargoBayRoot, TEXT("Cargo_CrateA"), FVector(-348.0, -198.0, 0.0), FVector(-294.0, -148.0, 62.0), kCeramicTile, false);
    AddBoxPart(CargoBayRoot, TEXT("Cargo_CrateB"), FVector(-342.0, -194.0, 62.0), FVector(-302.0, -156.0, 108.0), kPowerOchre, false);
}

void ASpacewarInteriorActor::BuildVentralAirlock()
{
    AddBoxPart(AirlockRoot, TEXT("Airlock_Floor"), FVector(-900.0, -180.0, -16.0), FVector(-640.0, 180.0, 0.0), kDeckFloor);
    AddBoxPart(AirlockRoot, TEXT("Airlock_HazardThreshold"), FVector(-882.0, -90.0, -0.5), FVector(-856.0, 90.0, 1.8), kHazardOrange, false);
    AddBoxPart(AirlockRoot, TEXT("Airlock_Ceiling"), FVector(-900.0, -180.0, 255.0), FVector(-640.0, 180.0, 269.0), kCeilingTruss);
    AddBoxPart(AirlockRoot, TEXT("Airlock_PortWall"), FVector(-900.0, -180.0, 0.0), FVector(-640.0, -166.0, 255.0), kMatteSlateWall);
    AddBoxPart(AirlockRoot, TEXT("Airlock_StbdWall"), FVector(-900.0, 166.0, 0.0), FVector(-640.0, 180.0, 255.0), kMatteSlateWall);
    AddBoxPart(AirlockRoot, TEXT("Airlock_AftBulkhead"), FVector(-900.0, -180.0, 0.0), FVector(-884.0, 180.0, 255.0), kDarkBulkhead);

    // Outer EVA airlock hatch on aft bulkhead.
    AddCylinderPart(AirlockRoot, TEXT("Airlock_OuterHatchRim"), FVector(-882.0, 0.0, 118.0), 68.0f, 10.0f, FRotator(90.0f, 0.0f, 0.0f), kHazardOrange, false);
    AddCylinderPart(AirlockRoot, TEXT("Airlock_OuterHatchDoor"), FVector(-880.0, 0.0, 118.0), 56.0f, 12.0f, FRotator(90.0f, 0.0f, 0.0f), kDoorLeafMetal, false);

    // RCS Thruster Inspection Hatch (Station 11 - Starboard).
    AddBoxPart(AirlockRoot, TEXT("RCS_InspectionBay"), FVector(-818.0, 134.0, 0.0), FVector(-742.0, 166.0, 188.0), kConsoleChassis);
    AddCylinderPart(AirlockRoot, TEXT("RCS_PropellantValve"), FVector(-780.0, 128.0, 74.0), 12.0f, 96.0f, FRotator::ZeroRotator, kCoolantTeal, false);
    UMaterialInstanceDynamic* RcsScreenMID = nullptr;
    AddBoxPart(AirlockRoot, TEXT("RCS_StatusScreen"), FVector(-806.0, 130.0, 114.0), FVector(-754.0, 135.0, 156.0), kStatusTeal, false, FRotator::ZeroRotator, &RcsScreenMID);
    RegisterStationPoint(11, TEXT("RCS Thruster Inspection"), ESpacewarCompartment::Airlock, FVector(-780.0, 130.0, 118.0),
        SpacewarCore::ShipComponentType::ManeuveringRCS, false, false, RcsScreenMID);

    // Ceramic Hull Frame Hatch (Station 12 - Port).
    AddBoxPart(AirlockRoot, TEXT("HullFrame_InspectionBay"), FVector(-856.0, -166.0, 0.0), FVector(-780.0, -134.0, 192.0), kCeramicTile);
    UMaterialInstanceDynamic* HullScreenMID = nullptr;
    AddBoxPart(AirlockRoot, TEXT("HullFrame_StatusScreen"), FVector(-842.0, -135.0, 110.0), FVector(-794.0, -130.0, 154.0), kStatusTeal, false, FRotator::ZeroRotator, &HullScreenMID);
    RegisterStationPoint(12, TEXT("Ceramic Hull Frame Hatch"), ESpacewarCompartment::Airlock, FVector(-818.0, -130.0, 118.0),
        SpacewarCore::ShipComponentType::HullPlating, false, false, HullScreenMID);
}

void ASpacewarInteriorActor::BuildColorCodedConduits()
{
    const FRotator AlongX(90.0f, 0.0f, 0.0f);
    const FRotator AlongY(0.0f, 0.0f, 90.0f);

    // 1. COOLANT TEAL conduits: Engineering Reactor & Helion Drive <-> Cargo Bay Amber Radiator Valve.
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Coolant_MainPort"), FVector(-160.0, -196.0, 236.0), 6.5f, 640.0f, AlongX, kCoolantTeal);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Coolant_ReactorCross"), FVector(0.0, -98.0, 236.0), 5.5f, 196.0f, AlongY, kCoolantTeal);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Coolant_DriveBranch"), FVector(-180.0, -178.0, 236.0), 5.5f, 44.0f, AlongY, kCoolantTeal);
    AddCylinderPart(CargoBayRoot, TEXT("Conduit_Coolant_RadiatorDrop"), FVector(-480.0, -188.0, 214.0), 6.0f, 54.0f, FRotator::ZeroRotator, kCoolantTeal);

    // 2. POWER OCHRE conduits: Main Power Bus Breaker <-> Reactor, Shields, Helion Drive, Cockpit.
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Power_MainStbd"), FVector(130.0, 196.0, 236.0), 6.5f, 660.0f, AlongX, kPowerOchre);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Power_CrossBus"), FVector(60.0, 0.0, 248.0), 6.0f, 392.0f, AlongY, kPowerOchre);
    AddCylinderPart(EngineeringRoot, TEXT("Conduit_Power_BreakerRiser"), FVector(60.0, 196.0, 224.0), 6.0f, 36.0f, FRotator::ZeroRotator, kPowerOchre);
    AddCylinderPart(CockpitRoot, TEXT("Conduit_Power_CockpitFeed"), FVector(370.0, 174.0, 238.0), 5.0f, 210.0f, AlongX, kPowerOchre);

    // 3. O2 CHALK-WHITE conduits: Cargo Bay O2 Scrubber <-> Spine ductwork through all 4 compartments.
    AddCylinderPart(InteriorRoot, TEXT("Conduit_O2_SpineStbd"), FVector(-170.0, 52.0, 248.0), 5.5f, 1220.0f, AlongX, kOxygenChalk);
    AddCylinderPart(InteriorRoot, TEXT("Conduit_O2_SpinePort"), FVector(-170.0, -52.0, 248.0), 5.5f, 1220.0f, AlongX, kOxygenChalk);
    AddCylinderPart(CargoBayRoot, TEXT("Conduit_O2_ScrubberCross"), FVector(-400.0, 118.0, 248.0), 5.5f, 134.0f, AlongY, kOxygenChalk);
    AddCylinderPart(CargoBayRoot, TEXT("Conduit_O2_ScrubberRiser"), FVector(-400.0, 182.0, 224.0), 5.5f, 48.0f, FRotator::ZeroRotator, kOxygenChalk);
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

    // Doorframe visual trim strips & keypad control boxes on both sides.
    AddBoxPart(InteriorRoot, Prefix + TEXT("_KeypadFore"), FVector(MaxX, kDoorwayHalfWidthCm + 4.0, 112.0), FVector(MaxX + 6.0, kDoorwayHalfWidthCm + 22.0, 146.0), kPowerOchre, false);
    AddBoxPart(InteriorRoot, Prefix + TEXT("_KeypadAft"), FVector(MinX - 6.0, kDoorwayHalfWidthCm + 4.0, 112.0), FVector(MinX, kDoorwayHalfWidthCm + 22.0, 146.0), kPowerOchre, false);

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

    // Dual-sided overhead status light strip visible from both adjoining compartments.
    UMaterialInstanceDynamic* StatusMID = nullptr;
    UStaticMeshComponent* StatusBar = AddBoxPart(
        InteriorRoot,
        Prefix + TEXT("_StatusBar"),
        FVector(DoorXCm - 9.0, -52.0, kDoorwayHeightCm + 4.0),
        FVector(DoorXCm + 9.0, 52.0, kDoorwayHeightCm + 12.0),
        kStatusTeal,
        false,
        FRotator::ZeroRotator,
        &StatusMID);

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
    Point.StatusScreenMID = StatusScreenMID;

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
    const float LeafY = FMath::Lerp(kDoorLeafClosedYCm, kDoorLeafOpenYCm, FMath::Clamp(Door.OpenAlpha, 0.0f, 1.0f));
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
    if (Door.StatusBarMID)
    {
        FLinearColor BarColor = kStatusTeal;
        if (Door.bLocked || Door.bPressureMismatch)
        {
            BarColor = kStatusRed;
        }
        else if (!Door.bTargetOpen)
        {
            BarColor = kStatusAmber;
        }
        Door.StatusBarMID->SetVectorParameterValue(TEXT("Color"), BarColor);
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
            OverheatFactor = FMath::Clamp(FMath::Max(0.70f, RawHeat), 0.0f, 1.0f);
        }
        if (const SpacewarCore::ShipComponent* Reactor = Mgr.FindByType(SpacewarCore::ShipComponentType::Reactor))
        {
            ReactorFactor = (Reactor->bIsolated || !Reactor->bPowered) ? 0.12f : static_cast<float>(FMath::Clamp(Reactor->health, 0.15, 1.0));
        }
    }

    const USpacewarInteriorComponent* InteriorComp = BoundInteriorComponent.Get();
    bEmergencyLightingActive = bBrownout || bOverheat || bOxygenLow;

    const float BrownoutFlicker = bBrownout ? (0.86f + 0.14f * FMath::Sin(LightingElapsedSeconds * 19.0f)) : 1.0f;
    const float AlarmPulse = bOverheat ? (0.82f + 0.18f * FMath::Sin(LightingElapsedSeconds * 6.5f)) : 1.0f;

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
            const float DimScale = FMath::Lerp(0.24f, 0.48f, PowerRatio) * BrownoutFlicker;
            TargetIntensity *= DimScale;
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(0.95f, 0.34f, 0.12f), 0.65f);
        }

        if (bOverheat)
        {
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(1.0f, 0.12f, 0.06f), OverheatFactor);
            TargetIntensity *= AlarmPulse;
        }
        else if (bDepressurized)
        {
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(1.0f, 0.18f, 0.08f), 0.80f);
            TargetIntensity *= 0.72f;
        }
        else if (bOxygenLow)
        {
            TargetColor = FMath::Lerp(TargetColor, FLinearColor(0.96f, 0.56f, 0.16f), 0.45f);
        }

        Light->SetLightColor(TargetColor);
        Light->SetIntensity(TargetIntensity);
    }

    if (ReactorCoreLight)
    {
        FLinearColor CoreLightColor = bOverheat
            ? FLinearColor(1.0f, 0.24f, 0.10f)
            : FLinearColor(0.22f, 0.88f, 0.96f);
        const float CoreIntensity = 1400.0f * ReactorFactor * (bBrownout ? (0.45f * BrownoutFlicker) : 1.0f);
        ReactorCoreLight->SetLightColor(CoreLightColor);
        ReactorCoreLight->SetIntensity(CoreIntensity);
    }

    if (ReactorPlasmaMID)
    {
        FLinearColor PlasmaTint = bOverheat
            ? FLinearColor(1.55f, 0.28f, 0.12f, 1.0f)
            : (kReactorPlasmaNominal * FMath::Max(0.2f, ReactorFactor));
        PlasmaTint.A = 1.0f;
        ReactorPlasmaMID->SetVectorParameterValue(TEXT("Color"), PlasmaTint);
    }
}

void ASpacewarInteriorActor::UpdateStationStatusVisuals()
{
    USpacewarShipSystemsComponent* ShipSys = BoundShipSystemsComponent.Get();

    for (FSpacewarInteriorStationPoint& Station : StationPoints)
    {
        if (!Station.StatusScreenMID)
        {
            continue;
        }

        if (Station.bIsPilotSeat)
        {
            Station.StatusScreenMID->SetVectorParameterValue(TEXT("Color"), bEmergencyLightingActive ? kStatusAmber : kStatusTeal);
            continue;
        }

        if (Station.bIsPartsLocker)
        {
            const bool bHasParts = !ShipSys || ShipSys->SpareParts > 0;
            Station.StatusScreenMID->SetVectorParameterValue(TEXT("Color"), bHasParts ? kStatusAmber : kStatusRed);
            continue;
        }

        if (!ShipSys)
        {
            Station.StatusScreenMID->SetVectorParameterValue(TEXT("Color"), kStatusTeal);
            continue;
        }

        const SpacewarCore::ShipComponent* Comp = ShipSys->GetMutableManager().FindByType(Station.GetLinkedComponentType());
        if (!Comp)
        {
            continue;
        }

        FLinearColor ScreenColor = kStatusTeal;
        switch (Comp->damageState)
        {
        case SpacewarCore::DamageState::Nominal:
            ScreenColor = kStatusTeal;
            break;
        case SpacewarCore::DamageState::Degraded:
            ScreenColor = kStatusAmber;
            break;
        case SpacewarCore::DamageState::Critical:
        case SpacewarCore::DamageState::Destroyed:
            ScreenColor = kStatusRed;
            break;
        case SpacewarCore::DamageState::Offline:
            ScreenColor = kStatusOffline;
            break;
        }
        Station.StatusScreenMID->SetVectorParameterValue(TEXT("Color"), ScreenColor);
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
