// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarOrbitalStationActor.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarShipSystemsComponent.h"

namespace
{
const FLinearColor kStationCeramicHull(0.42f, 0.45f, 0.49f, 1.0f);
const FLinearColor kStationDarkSlate(0.16f, 0.19f, 0.24f, 1.0f);
const FLinearColor kStationDeckSteel(0.12f, 0.14f, 0.18f, 1.0f);
const FLinearColor kStationSolarDark(0.08f, 0.12f, 0.19f, 1.0f);
const FLinearColor kStationOchre(0.88f, 0.56f, 0.14f, 1.0f);
const FLinearColor kStationDockTeal(0.22f, 0.92f, 0.86f, 1.0f);
const FLinearColor kStationWarmCabin(1.0f, 0.78f, 0.42f, 1.0f);
const FLinearColor kStationAmberRad(0.98f, 0.56f, 0.12f, 1.0f);
const FLinearColor kStationNavRed(1.0f, 0.16f, 0.10f, 1.0f);
} // namespace

ASpacewarOrbitalStationActor::ASpacewarOrbitalStationActor()
{
    PrimaryActorTick.bCanEverTick = true;

    StationRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StationRoot"));
    SetRootComponent(StationRoot);

    OuterHabRingPivot = CreateDefaultSubobject<USceneComponent>(TEXT("OuterHabRingPivot"));
    OuterHabRingPivot->SetupAttachment(StationRoot);

    InnerCounterRingPivot = CreateDefaultSubobject<USceneComponent>(TEXT("InnerCounterRingPivot"));
    InnerCounterRingPivot->SetupAttachment(StationRoot);
    InnerCounterRingPivot->SetRelativeLocation(FVector(0.0f, 0.0f, 520.0f));

    DockingBayLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DockingBayLight"));
    DockingBayLight->SetupAttachment(StationRoot);
    DockingBayLight->SetRelativeLocation(FVector(980.0f, 0.0f, 0.0f));
    DockingBayLight->SetLightColor(kStationDockTeal);
    DockingBayLight->SetIntensity(18000.0f);
    DockingBayLight->SetAttenuationRadius(12000.0f);
    DockingBayLight->SetCastShadows(false);

    CoreBeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CoreBeaconLight"));
    CoreBeaconLight->SetupAttachment(StationRoot);
    CoreBeaconLight->SetRelativeLocation(FVector(0.0f, 0.0f, 3300.0f));
    CoreBeaconLight->SetLightColor(kStationOchre);
    CoreBeaconLight->SetIntensity(22000.0f);
    CoreBeaconLight->SetAttenuationRadius(18000.0f);
    CoreBeaconLight->SetCastShadows(false);

    StationCallsignText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StationCallsignText"));
    StationCallsignText->SetupAttachment(StationRoot);
    StationCallsignText->SetRelativeLocation(FVector(740.0f, 0.0f, 560.0f));
    StationCallsignText->SetRelativeRotation(FRotator(0.0f, 0.0f, 0.0f));
    StationCallsignText->SetHorizontalAlignment(EHTA_Center);
    StationCallsignText->SetVerticalAlignment(EVRTA_TextCenter);
    StationCallsignText->SetWorldSize(64.0f);
    StationCallsignText->SetTextRenderColor(FColor(74, 236, 222, 255));
    StationCallsignText->SetText(FText::FromString(TEXT("HELIOSPHERE RELAY WAYSTATION // DOCK [K]")));
    StationCallsignText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StationCallsignText->SetCastShadow(false);
}

void ASpacewarOrbitalStationActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    if (!HasAnyFlags(RF_ClassDefaultObject) && GetWorld())
    {
        BuildStationGeometry();
    }
}

void ASpacewarOrbitalStationActor::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    if (!HasAnyFlags(RF_ClassDefaultObject) && GetWorld())
    {
        BuildStationGeometry();
    }
}

void ASpacewarOrbitalStationActor::BeginPlay()
{
    Super::BeginPlay();
    BuildStationGeometry();
}

void ASpacewarOrbitalStationActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    StepStationAnimation(DeltaTime);
}

UStaticMeshComponent* ASpacewarOrbitalStationActor::AddStationMesh(
    USceneComponent* Parent,
    UStaticMesh* MeshAsset,
    const FString& NameHint,
    const FVector& RelLocCm,
    const FRotator& RelRot,
    const FVector& RelScale,
    UMaterialInterface* BaseMat,
    const FLinearColor& Color,
    bool bIsEmissive,
    float Metallic,
    float Roughness,
    float EmissiveIntensity,
    UMaterialInstanceDynamic** OutMID)
{
    if (!Parent || !MeshAsset)
    {
        return nullptr;
    }

    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(
        this,
        MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(*NameHint)));
    if (!Comp)
    {
        return nullptr;
    }

    Comp->SetupAttachment(Parent);
    Comp->SetStaticMesh(MeshAsset);
    Comp->SetRelativeLocation(RelLocCm);
    Comp->SetRelativeRotation(RelRot);
    Comp->SetRelativeScale3D(RelScale);
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetCastShadow(!bIsEmissive);
    Comp->bReceivesDecals = false;

    if (BaseMat)
    {
        UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this);
        if (MID)
        {
            const FLinearColor Effective = (bIsEmissive && !bUsingAuthoredPbrMaterials)
                ? FLinearColor(Color.R * EmissiveIntensity, Color.G * EmissiveIntensity, Color.B * EmissiveIntensity, Color.A)
                : Color;
            MID->SetVectorParameterValue(TEXT("Color"), Effective);
            if (bIsEmissive)
            {
                MID->SetScalarParameterValue(TEXT("EmissiveIntensity"), EmissiveIntensity);
                MID->SetScalarParameterValue(TEXT("ScanlineDensity"), 6.0f);
                MID->SetScalarParameterValue(TEXT("PulseSpeed"), 0.0f);
            }
            else
            {
                MID->SetScalarParameterValue(TEXT("Metallic"), Metallic);
                MID->SetScalarParameterValue(TEXT("Roughness"), Roughness);
                MID->SetScalarParameterValue(TEXT("PanelScale"), 0.005f);
            }
            Comp->SetMaterial(0, MID);
            DynamicMaterials.Add(MID);
            if (OutMID)
            {
                *OutMID = MID;
            }
        }
    }

    if (GetWorld())
    {
        Comp->RegisterComponent();
    }
    GeneratedMeshes.Add(Comp);
    return Comp;
}

void ASpacewarOrbitalStationActor::BuildStationGeometry()
{
    if (bStationBuilt || HasAnyFlags(RF_ClassDefaultObject))
    {
        return;
    }

    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (!Cube || !Cylinder || !Sphere)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("ASpacewarOrbitalStationActor: Engine BasicShapes unavailable."));
        return;
    }

    bool bFallbackHull = true;
    bool bFallbackDeck = true;
    bool bFallbackEmissive = true;
    UMaterialInterface* HullMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorHull, false, bFallbackHull);
    UMaterialInterface* DeckMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorDeck, false, bFallbackDeck);
    UMaterialInterface* EmissiveMat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(ESpacewarMaterialSlot::InteriorEmissive, false, bFallbackEmissive);

    // Uncheckered safe fallback when authored PBR materials are not yet generated.
    UMaterialInterface* UncheckeredFallback = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
    if (!HullMat) HullMat = UncheckeredFallback;
    if (!DeckMat) DeckMat = UncheckeredFallback;
    if (!EmissiveMat) EmissiveMat = UncheckeredFallback;

    bUsingAuthoredPbrMaterials = !bFallbackHull && !bFallbackDeck && !bFallbackEmissive;

    const FRotator AlongX(90.0f, 0.0f, 0.0f);
    const FRotator AlongY(0.0f, 0.0f, 90.0f);

    // 1. Central Docking Spine & Core Hub (~64 m vertical tower along Z).
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_CoreSpine"), FVector(0.0, 0.0, 0.0), FRotator::ZeroRotator, FVector(5.4, 5.4, 52.0), HullMat, kStationDarkSlate, false, 0.44f, 0.46f);
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_DockHubDrum"), FVector(0.0, 0.0, 0.0), FRotator::ZeroRotator, FVector(10.6, 10.6, 9.5), HullMat, kStationCeramicHull, false, 0.32f, 0.50f);
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_UpperCommand"), FVector(0.0, 0.0, 1450.0), FRotator::ZeroRotator, FVector(7.8, 7.8, 8.0), HullMat, kStationCeramicHull, false, 0.34f, 0.48f);
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_LowerReactorDrum"), FVector(0.0, 0.0, -1450.0), FRotator::ZeroRotator, FVector(7.4, 7.4, 9.0), DeckMat, kStationDeckSteel, false, 0.62f, 0.42f);
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_UpperAntennaSpire"), FVector(0.0, 0.0, 2900.0), FRotator::ZeroRotator, FVector(1.1, 1.1, 12.0), DeckMat, kStationDarkSlate, false, 0.68f, 0.38f);
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_LowerCommsSpire"), FVector(0.0, 0.0, -2900.0), FRotator::ZeroRotator, FVector(1.0, 1.0, 11.0), DeckMat, kStationDarkSlate, false, 0.68f, 0.38f);

    // 2. Glowing Teal/Amber Docking Collar & Approach Guide Pylons (+X primary docking approach).
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_DockingTunnelFore"), FVector(620.0, 0.0, 0.0), AlongX, FVector(7.4, 7.4, 5.2), DeckMat, kStationDeckSteel, false, 0.64f, 0.40f);
    UMaterialInstanceDynamic* CollarMID = nullptr;
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_DockingCollarGlow"), FVector(895.0, 0.0, 0.0), AlongX, FVector(7.8, 7.8, 0.75), EmissiveMat, kStationDockTeal, true, 0.1f, 0.2f, 3.2f, &CollarMID);
    DockingCollarMID = CollarMID;

    // 4 amber approach guide rails & strobe pips framing the docking approach vector.
    const FVector GuideOffsets[4] = {
        FVector(1040.0, -390.0, -240.0),
        FVector(1040.0,  390.0, -240.0),
        FVector(1040.0, -390.0,  240.0),
        FVector(1040.0,  390.0,  240.0)
    };
    for (int32 g = 0; g < 4; ++g)
    {
        AddStationMesh(StationRoot, Cube, FString::Printf(TEXT("Waystation_ApproachRail_%d"), g), GuideOffsets[g], FRotator::ZeroRotator, FVector(4.6, 0.42, 0.42), HullMat, kStationOchre, false, 0.36f, 0.50f);
        UMaterialInstanceDynamic* PipMID = nullptr;
        AddStationMesh(StationRoot, Sphere, FString::Printf(TEXT("Waystation_ApproachBeacon_%d"), g), GuideOffsets[g] + FVector(240.0, 0.0, 0.0), FRotator::ZeroRotator, FVector(0.55, 0.55, 0.55), EmissiveMat, kStationOchre, true, 0.1f, 0.2f, 3.0f, &PipMID);
        if (PipMID) NavBeaconMIDs.Add(PipMID);
    }

    // 3. Outer Rotating Habitation Ring (12 faceted modules + illuminated cabin viewports + 4 radial spokes).
    const double OuterRadiusCm = 2200.0;
    const int32 OuterSegments = 12;
    for (int32 i = 0; i < OuterSegments; ++i)
    {
        const double AngleRad = (static_cast<double>(i) / static_cast<double>(OuterSegments)) * UE_DOUBLE_TWO_PI;
        const float AngleDeg = static_cast<float>(FMath::RadiansToDegrees(AngleRad));
        const FVector SegLoc(FMath::Cos(AngleRad) * OuterRadiusCm, FMath::Sin(AngleRad) * OuterRadiusCm, 0.0);
        const FRotator SegRot(0.0f, AngleDeg, 0.0f);

        AddStationMesh(OuterHabRingPivot, Cube, FString::Printf(TEXT("Waystation_HabSeg_%d"), i), SegLoc, SegRot, FVector(3.4, 12.2, 3.8), HullMat, (i % 3 == 0) ? kStationOchre : kStationCeramicHull, false, 0.34f, 0.50f);

        // Warm lit cabin viewport band around the exterior of each habitation module.
        const FVector WindowLoc(FMath::Cos(AngleRad) * (OuterRadiusCm + 172.0), FMath::Sin(AngleRad) * (OuterRadiusCm + 172.0), 0.0);
        AddStationMesh(OuterHabRingPivot, Cube, FString::Printf(TEXT("Waystation_HabWindow_%d"), i), WindowLoc, SegRot, FVector(0.24, 8.8, 0.85), EmissiveMat, kStationWarmCabin, true, 0.1f, 0.2f, 2.2f);
    }

    for (int32 s = 0; s < 4; ++s)
    {
        const float SpokeYaw = static_cast<float>(s) * 90.0f;
        const double Rad = FMath::DegreesToRadians(SpokeYaw);
        const FVector SpokeLoc(FMath::Cos(Rad) * 1120.0, FMath::Sin(Rad) * 1120.0, 0.0);
        AddStationMesh(OuterHabRingPivot, Cube, FString::Printf(TEXT("Waystation_OuterSpoke_%d"), s), SpokeLoc, FRotator(0.0f, SpokeYaw, 0.0f), FVector(19.0, 1.8, 1.8), DeckMat, kStationDarkSlate, false, 0.58f, 0.44f);
    }

    // 4. Inner Counter-Rotating Centrifuge Ring (8 industrial bays + 4 truss spokes).
    const double InnerRadiusCm = 1350.0;
    const int32 InnerSegments = 8;
    for (int32 i = 0; i < InnerSegments; ++i)
    {
        const double AngleRad = (static_cast<double>(i) / static_cast<double>(InnerSegments)) * UE_DOUBLE_TWO_PI;
        const float AngleDeg = static_cast<float>(FMath::RadiansToDegrees(AngleRad));
        const FVector SegLoc(FMath::Cos(AngleRad) * InnerRadiusCm, FMath::Sin(AngleRad) * InnerRadiusCm, 0.0);
        const FRotator SegRot(0.0f, AngleDeg, 0.0f);

        AddStationMesh(InnerCounterRingPivot, Cube, FString::Printf(TEXT("Waystation_CounterSeg_%d"), i), SegLoc, SegRot, FVector(2.6, 11.0, 2.8), HullMat, kStationDarkSlate, false, 0.42f, 0.46f);
        const FVector StripLoc(FMath::Cos(AngleRad) * (InnerRadiusCm + 132.0), FMath::Sin(AngleRad) * (InnerRadiusCm + 132.0), 0.0);
        AddStationMesh(InnerCounterRingPivot, Cube, FString::Printf(TEXT("Waystation_CounterStrip_%d"), i), StripLoc, SegRot, FVector(0.20, 7.6, 0.55), EmissiveMat, kStationDockTeal, true, 0.1f, 0.2f, 2.0f);
    }

    for (int32 s = 0; s < 4; ++s)
    {
        const float SpokeYaw = static_cast<float>(s) * 90.0f + 45.0f;
        const double Rad = FMath::DegreesToRadians(SpokeYaw);
        const FVector SpokeLoc(FMath::Cos(Rad) * 680.0, FMath::Sin(Rad) * 680.0, 0.0);
        AddStationMesh(InnerCounterRingPivot, Cube, FString::Printf(TEXT("Waystation_InnerSpoke_%d"), s), SpokeLoc, FRotator(0.0f, SpokeYaw, 0.0f), FVector(11.5, 1.3, 1.3), DeckMat, kStationDeckSteel, false, 0.62f, 0.42f);
    }

    // 5. Symmetrical Solar Arrays (upper spine) & Glowing Amber Thermal Radiator Arrays (lower spine).
    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_SolarBoom"), FVector(0.0, 0.0, 1850.0), AlongY, FVector(1.0, 1.0, 54.0), DeckMat, kStationDarkSlate, false, 0.68f, 0.38f);
    AddStationMesh(StationRoot, Cube, TEXT("Waystation_SolarWingPort"), FVector(0.0, -1720.0, 1850.0), FRotator(22.0f, 0.0f, 0.0f), FVector(7.2, 24.0, 0.30), DeckMat, kStationSolarDark, false, 0.78f, 0.24f);
    AddStationMesh(StationRoot, Cube, TEXT("Waystation_SolarWingStbd"), FVector(0.0,  1720.0, 1850.0), FRotator(22.0f, 0.0f, 0.0f), FVector(7.2, 24.0, 0.30), DeckMat, kStationSolarDark, false, 0.78f, 0.24f);

    AddStationMesh(StationRoot, Cylinder, TEXT("Waystation_RadiatorBoom"), FVector(0.0, 0.0, -1850.0), AlongY, FVector(1.1, 1.1, 46.0), DeckMat, kStationDarkSlate, false, 0.68f, 0.38f);
    AddStationMesh(StationRoot, Cube, TEXT("Waystation_RadiatorWingPort"), FVector(0.0, -1480.0, -1850.0), FRotator(-18.0f, 0.0f, 0.0f), FVector(5.4, 19.0, 0.32), EmissiveMat, kStationAmberRad, true, 0.1f, 0.2f, 2.1f);
    AddStationMesh(StationRoot, Cube, TEXT("Waystation_RadiatorWingStbd"), FVector(0.0,  1480.0, -1850.0), FRotator(-18.0f, 0.0f, 0.0f), FVector(5.4, 19.0, 0.32), EmissiveMat, kStationAmberRad, true, 0.1f, 0.2f, 2.1f);

    // 6. Spire-tip & boom-tip navigation strobe beacons.
    const FVector NavBeaconLocs[4] = {
        FVector(0.0, 0.0, 3520.0),
        FVector(0.0, 0.0, -3460.0),
        FVector(0.0, -2950.0, 1850.0),
        FVector(0.0,  2950.0, 1850.0)
    };
    for (int32 b = 0; b < 4; ++b)
    {
        UMaterialInstanceDynamic* BeaconMID = nullptr;
        AddStationMesh(StationRoot, Sphere, FString::Printf(TEXT("Waystation_NavStrobe_%d"), b), NavBeaconLocs[b], FRotator::ZeroRotator, FVector(0.95, 0.95, 0.95), EmissiveMat, (b < 2) ? kStationNavRed : kStationDockTeal, true, 0.1f, 0.2f, 3.8f, &BeaconMID);
        if (BeaconMID) NavBeaconMIDs.Add(BeaconMID);
    }

    if (StationCallsignText)
    {
        StationCallsignText->SetText(FText::FromString(FString::Printf(TEXT("%s // DOCK [K]"), *StationName.ToUpper())));
    }

    bStationBuilt = true;

    UE_LOG(LogSpacewar, Log, TEXT("Built ASpacewarOrbitalStationActor '%s' (%d meshes, dockingRadius=%.0f m, authoredPbr=%s)"),
        *StationName, GeneratedMeshes.Num(), DockingRadiusCm / 100.0, bUsingAuthoredPbrMaterials ? TEXT("yes") : TEXT("fallback"));
}

void ASpacewarOrbitalStationActor::StepStationAnimation(float DeltaTime)
{
    if (DeltaTime <= 0.0f)
    {
        return;
    }

    AnimationElapsedSec += DeltaTime;
    OuterRingYawDeg = FMath::Fmod(OuterRingYawDeg + OuterRingSpinDegPerSec * DeltaTime, 360.0f);
    CounterRingYawDeg = FMath::Fmod(CounterRingYawDeg + CounterRingSpinDegPerSec * DeltaTime, 360.0f);

    if (OuterHabRingPivot)
    {
        OuterHabRingPivot->SetRelativeRotation(FRotator(0.0f, OuterRingYawDeg, 0.0f));
    }
    if (InnerCounterRingPivot)
    {
        InnerCounterRingPivot->SetRelativeRotation(FRotator(0.0f, CounterRingYawDeg, 0.0f));
    }

    if (ServiceFlashRemainingSec > 0.0f)
    {
        ServiceFlashRemainingSec = FMath::Max(0.0f, ServiceFlashRemainingSec - DeltaTime);
    }

    const float Pulse = 0.72f + 0.28f * FMath::Sin(AnimationElapsedSec * 3.2f);
    const float CollarBoost = (ServiceFlashRemainingSec > 0.0f) ? 6.5f : (3.0f * Pulse);
    if (DockingCollarMID)
    {
        DockingCollarMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), CollarBoost);
    }
    if (DockingBayLight)
    {
        DockingBayLight->SetIntensity((ServiceFlashRemainingSec > 0.0f) ? 38000.0f : (18000.0f * Pulse));
    }
}

bool ASpacewarOrbitalStationActor::IsLocationInDockingRange(const FVector& WorldLocCm) const
{
    return FVector::DistSquared(GetActorLocation(), WorldLocCm) <= (DockingRadiusCm * DockingRadiusCm);
}

double ASpacewarOrbitalStationActor::GetDistanceToLocationMeters(const FVector& WorldLocCm) const
{
    return FVector::Dist(GetActorLocation(), WorldLocCm) / 100.0;
}

void ASpacewarOrbitalStationActor::ApplyOriginShiftCm(const FVector& ShiftCm)
{
    AddActorWorldOffset(ShiftCm, false, nullptr, ETeleportType::TeleportPhysics);
}

bool ASpacewarOrbitalStationActor::ExecuteDockingService(
    USpacewarFlightComponent* FlightComp,
    USpacewarShipSystemsComponent* ShipSys,
    int32 MaxSpareParts,
    double MaxPropellantKg,
    int32& OutPartsRestored,
    double& OutFuelAdded,
    int32& OutComponentsRepaired)
{
    OutPartsRestored = 0;
    OutFuelAdded = 0.0;
    OutComponentsRepaired = 0;

    if (!FlightComp && !ShipSys)
    {
        return false;
    }

    // 1. Refuel propellant up to MaxPropellantKg while preserving orbital/flight state.
    if (FlightComp)
    {
        SpacewarCore::FlightState& FS = FlightComp->GetMutableFlightState();
        const double SafeMaxFuel = FMath::Max(0.0, MaxPropellantKg);
        if (SafeMaxFuel > FS.propellantKg)
        {
            OutFuelAdded = SafeMaxFuel - FS.propellantKg;
            FS.propellantKg = SafeMaxFuel;
        }
        FS.generatedHeatJoules = 0.0;
    }

    // 2. Full ship systems overhaul: clear isolation, repair all components to 100%,
    //    cool hull temperature to 295 K, restore O2 & shields to 100%, and restock spare parts.
    if (ShipSys)
    {
        SpacewarCore::ShipSystemsManager& Mgr = ShipSys->GetMutableManager();
        for (SpacewarCore::ShipComponent& Comp : Mgr.GetMutableComponents())
        {
            if (Comp.bIsolated || Comp.health < 0.9999)
            {
                ++OutComponentsRepaired;
            }
            Comp.bIsolated = false;
            Comp.health = 1.0;
            Comp.bDiagnosed = true;
            Comp.damageState = SpacewarCore::DamageState::Nominal;
        }

        Mgr.SetHullTemperatureK(295.0);
        Mgr.SetOxygenLevel(1.0);
        Mgr.SetShieldCharge(1.0);
        Mgr.Update(0.001, 0.0);
        Mgr.SetHullTemperatureK(295.0);
        Mgr.SetOxygenLevel(1.0);
        Mgr.SetShieldCharge(1.0);

        if (AActor* ShipOwner = ShipSys->GetOwner())
        {
            if (USpacewarCombatComponent* CombatComp = ShipOwner->FindComponentByClass<USpacewarCombatComponent>())
            {
                for (double& Quadrant : CombatComp->GetMutableVessel().shields.quadrantCharge)
                {
                    Quadrant = 1.0;
                }
            }
        }

        const int32 SafeMaxParts = FMath::Max(0, MaxSpareParts);
        if (SafeMaxParts > ShipSys->SpareParts)
        {
            OutPartsRestored = SafeMaxParts - ShipSys->SpareParts;
            ShipSys->SpareParts = SafeMaxParts;
        }
    }

    ++TotalServicesCompleted;
    ServiceFlashRemainingSec = 1.5f;

    UE_LOG(LogSpacewar, Log,
        TEXT("Waystation '%s' completed docking service #%d: +%.1f kg fuel, %d components repaired, +%d spare parts"),
        *StationName, TotalServicesCompleted, OutFuelAdded, OutComponentsRepaired, OutPartsRestored);

    return true;
}
