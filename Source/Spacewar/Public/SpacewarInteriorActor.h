// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarInteriorActor.generated.h"

class ASpacewarShipPawn;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class USpacewarShipSystemsComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class ESpacewarInteriorSurfaceType : uint8
{
    Hull = 0,
    Deck = 1,
    Emissive = 2,
    Glass = 3
};

/**
 * Snapshot rendered onto the 3 live 3D diegetic Cockpit MFD screens mounted on the MV Kestrel-7 helm.
 */
USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarCockpitMfdTelemetry
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double SpeedMps = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    bool bFlightAssistEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double PropellantKg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    float ThrottlePercent = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double HullIntegrity = 1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double HullTemperatureK = 295.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double OxygenLevel = 1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double ShieldCharge = 1.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    bool bBrownoutActive = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    bool bOverheatWarning = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    bool bOxygenWarning = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    FString SystemName = TEXT("Dorvi-293");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    FString TargetCallsign = TEXT("NONE");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double TargetRangeMeters = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    FString TargetStatus = TEXT("CLEAR");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    FString ActiveWeaponName = TEXT("RAILGUN");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    FString ActiveObjectiveTitle = TEXT("Survey Dorvi-293");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    bool bOrbitalValid = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    bool bBoundOrbit = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double ApoapsisAU = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double PeriapsisAU = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Cockpit")
    double Eccentricity = 0.0;
};

USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarBulkheadDoorVisual
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    int32 DoorId = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    FString DoorName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    ESpacewarCompartment CompartmentA = ESpacewarCompartment::Cockpit;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    ESpacewarCompartment CompartmentB = ESpacewarCompartment::Engineering;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    float LocalXCm = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    float OpenAlpha = 1.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    bool bTargetOpen = true;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    bool bLocked = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    bool bPressureMismatch = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UStaticMeshComponent> LeftLeaf = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UStaticMeshComponent> RightLeaf = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UStaticMeshComponent> StatusBar = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UTextRenderComponent> ForeLabelText = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UTextRenderComponent> AftLabelText = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StatusBarMID = nullptr;

    FString LastRenderedDoorLabel;
};

USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarInteriorStationPoint
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    int32 StationId = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    FString StationName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    ESpacewarCompartment Compartment = ESpacewarCompartment::Cockpit;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    FVector LocalLocationCm = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    float InteractionRadiusCm = 220.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    bool bIsPilotSeat = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    bool bIsPartsLocker = false;

    // Integer mapping to SpacewarCore::ShipComponentType for Blueprint-safe reflection.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    int32 LinkedComponentTypeIndex = static_cast<int32>(SpacewarCore::ShipComponentType::HullPlating);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<USceneComponent> AnchorComponent = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UTextRenderComponent> StatusDisplayText = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<UStaticMeshComponent> BeaconStripMesh = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StatusScreenMID = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BeaconStripMID = nullptr;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    FString StatusStateLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    FString LastRenderedDisplayText;

    SpacewarCore::ShipComponentType GetLinkedComponentType() const
    {
        return static_cast<SpacewarCore::ShipComponentType>(LinkedComponentTypeIndex);
    }
};

/**
 * Physical 4-compartment walkable interior for the MV Kestrel-7 survey cutter.
 *
 * Compartments (fore +X to aft -X in interior-local centimeters, deck floor at Z = 0):
 *  0. Flight Deck / Cockpit  [+260 .. +660 cm]: canopy framing & tinted glass, pilot chair & helm, Lidar, Fire Control
 *  1. Engineering Core       [-260 .. +260 cm]: Fusion Core Reactor, Power Bus, Helion Drive, Shields,
 *                                               color-coded teal (coolant) / ochre (power) / chalk (O2) conduits
 *  2. Dorsal Cargo Bay       [-640 .. -260 cm]: O2 Scrubber, Amber Radiator Valve, Spare Parts Locker
 *  3. Ventral Airlock        [-900 .. -640 cm]: RCS Thruster Inspection, Ceramic Hull Frame Hatch, EVA Hatch + pressure beacons
 *
 * Loads authored uncheckered PBR materials (/Game/Spacewar/Materials/M_SpacewarInteriorHull,
 * M_SpacewarInteriorDeck, M_SpacewarInteriorEmissive, M_SpacewarInteriorGlass) with safe fallback,
 * drives live 3D world-space diegetic UTextRenderComponent maintenance panels + status beacon strips
 * at all stations, animates 3 sliding bulkhead doors, and responds to thermal/brownout/airlock-pressure alarms.
 */
UCLASS()
class SPACEWAR_API ASpacewarInteriorActor : public AActor
{
    GENERATED_BODY()

public:
    static constexpr const TCHAR* InteriorHullMaterialPkg = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorHull");
    static constexpr const TCHAR* InteriorHullMaterialObj = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorHull.M_SpacewarInteriorHull");
    static constexpr const TCHAR* InteriorDeckMaterialPkg = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorDeck");
    static constexpr const TCHAR* InteriorDeckMaterialObj = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorDeck.M_SpacewarInteriorDeck");
    static constexpr const TCHAR* InteriorEmissiveMaterialPkg = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorEmissive");
    static constexpr const TCHAR* InteriorEmissiveMaterialObj = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorEmissive.M_SpacewarInteriorEmissive");
    static constexpr const TCHAR* InteriorGlassMaterialPkg = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorGlass");
    static constexpr const TCHAR* InteriorGlassMaterialObj = TEXT("/Game/Spacewar/Materials/M_SpacewarInteriorGlass.M_SpacewarInteriorGlass");

    ASpacewarInteriorActor();

    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaTime) override;

    // Builds all 4 compartments, conduits, consoles, sliding bulkheads, 3D maintenance displays, and station anchors (idempotent).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void BuildInteriorGeometry();

    // Attaches the interior to the spacecraft in absolute (1,1,1) scale and binds its ship components.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void AttachToShip(ASpacewarShipPawn* InShip, FVector LocalOffsetCm = FVector::ZeroVector);

    // Binds simulation components directly (useful for standalone tests or custom pawns).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void BindShipComponents(USpacewarInteriorComponent* InInteriorComp, USpacewarShipSystemsComponent* InShipSystemsComp);

    // Toggles a bulkhead door via USpacewarInteriorComponent::ToggleDoor (with pressure interlocks).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    bool ToggleDoor(int32 DoorId, bool bOverridePressureSafety = false);

    // Synchronizes all 3 sliding doors, status strips, and doorway labels with USpacewarInteriorComponent::GetSimulation().
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void SyncDoorsFromSimulation(float DeltaTime, bool bSnapImmediately = false);

    // Updates compartment point lights (dim/flicker on brownout, thermal amber/red alarm on overheat, airlock pressure red beacons).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void UpdateLightingFromShipSystems(float DeltaTime);

    // Refreshes diegetic 3D world-space maintenance displays, beacon strips, and console screens from live ShipSystems state.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Interior")
    void UpdateStationStatusVisuals();

    // Updates the 3 live 3D Cockpit MFD displays (Left: Flight, Center: Systems, Right: Tactical/Act I).
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Cockpit")
    void UpdateCockpitMFDs(const FSpacewarCockpitMfdTelemetry& Telemetry);

    // Pulls live telemetry directly from the attached ASpacewarShipPawn into the 3 Cockpit MFD displays.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Cockpit")
    void RefreshCockpitMFDsFromAttachedShip();

    // Seals Airlock inner hatch (Door 3), pulses warning beacons, and toggles Airlock pressurization with interlock enforcement.
    UFUNCTION(BlueprintCallable, Category="SPACEWAR|Airlock")
    bool CycleAirlockPressurization(USpacewarInteriorComponent* InInteriorComp = nullptr);

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Airlock")
    bool IsAirlockPressurized() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Airlock")
    int32 GetAirlockCycleCount() const { return AirlockCycleCount; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Airlock")
    FString GetAirlockPressureStatusText() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Cockpit")
    FVector GetPilotSeatEyeLocalLocation() const { return FVector(524.0, 0.0, 134.0); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Cockpit")
    int32 GetCockpitMfdCount() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Cockpit")
    FString GetCockpitMfdText(int32 MfdIndex) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetRibbedArchCount() const { return RibbedArchCount; }

    // Resolves ship-local walkable character movement against hull walls, closed bulkheads, and consoles.
    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    FVector ResolveWalkableLocalPosition(const FVector& FromLocalPosCm, const FVector& DesiredLocalPosCm, float CapsuleRadiusCm = 32.0f) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    ESpacewarCompartment GetCompartmentAtLocalPosition(const FVector& LocalPosCm) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    FVector GetCompartmentSpawnLocalPosition(ESpacewarCompartment Compartment) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool IsDoorOpen(int32 DoorId) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    float GetDoorOpenAlpha(int32 DoorId) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool GetDoorLocalLocation(int32 DoorId, FVector& OutLocalLocationCm) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool GetDoorWorldLocation(int32 DoorId, FVector& OutWorldLocation) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool FindStationById(int32 StationId, FSpacewarInteriorStationPoint& OutStation) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    FString GetStationDisplayText(int32 StationId) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    FString GetStationStatusLabel(int32 StationId) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    UPointLightComponent* GetCompartmentLight(ESpacewarCompartment Compartment) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    UPointLightComponent* GetAirlockPressureWarningLight() const { return AirlockPressureWarningLight; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    FLinearColor GetCompartmentLightColor(ESpacewarCompartment Compartment) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    float GetCompartmentLightIntensity(ESpacewarCompartment Compartment) const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool IsEmergencyLightingActive() const { return bEmergencyLightingActive; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool IsBrownoutLightingActive() const { return bBrownoutLightingActive; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool IsOverheatAlarmLightingActive() const { return bOverheatAlarmLightingActive; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool IsAirlockPressureWarningActive() const { return bAirlockPressureWarningActive; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool IsUsingAuthoredInteriorMaterials() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetAuthoredInteriorMaterialCount() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    bool HasAuthoredCanopyGlass() const { return bUsingAuthoredGlassMaterial; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetDiegeticDisplayCount() const;

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetCompartmentCount() const { return 4; }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetDoorCount() const { return BulkheadDoors.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetStationCount() const { return StationPoints.Num(); }

    UFUNCTION(BlueprintPure, Category="SPACEWAR|Interior")
    int32 GetStructureMeshCount() const { return GeneratedStructureMeshes.Num(); }

    const TArray<FSpacewarBulkheadDoorVisual>& GetBulkheadDoors() const { return BulkheadDoors; }
    const TArray<FSpacewarInteriorStationPoint>& GetStationPoints() const { return StationPoints; }

    ASpacewarShipPawn* GetAttachedShip() const { return AttachedShip.Get(); }
    USpacewarInteriorComponent* GetBoundInteriorComponent() const { return BoundInteriorComponent.Get(); }
    USpacewarShipSystemsComponent* GetBoundShipSystemsComponent() const { return BoundShipSystemsComponent.Get(); }

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<USceneComponent> InteriorRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<USceneComponent> CockpitRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<USceneComponent> EngineeringRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<USceneComponent> CargoBayRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Interior")
    TObjectPtr<USceneComponent> AirlockRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> CockpitLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> EngineeringLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> CargoBayLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> AirlockLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> ReactorCoreLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Lighting")
    TObjectPtr<UPointLightComponent> AirlockPressureWarningLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Cockpit")
    TObjectPtr<UTextRenderComponent> CockpitMfdLeftText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Cockpit")
    TObjectPtr<UTextRenderComponent> CockpitMfdCenterText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Cockpit")
    TObjectPtr<UTextRenderComponent> CockpitMfdRightText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SPACEWAR|Airlock")
    TObjectPtr<UTextRenderComponent> AirlockOuterHatchLabelText;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="SPACEWAR|Interior")
    float DoorSlideSpeed = 3.5f;

protected:
    virtual void BeginPlay() override;

private:
    void EnsureBasicShapeAssets();
    UMaterialInterface* TryLoadAuthoredMaterial(const TCHAR* PackagePath, const TCHAR* ObjectPath, bool& bOutAuthored) const;
    UMaterialInterface* GetSurfaceBaseMaterial(ESpacewarInteriorSurfaceType SurfaceType) const;
    UMaterialInstanceDynamic* CreateSurfaceMaterial(
        ESpacewarInteriorSurfaceType SurfaceType,
        const FLinearColor& Color,
        float EmissiveStrength = 1.0f);
    void ApplyColorToMID(
        UMaterialInstanceDynamic* MID,
        ESpacewarInteriorSurfaceType SurfaceType,
        const FLinearColor& Color,
        float EmissiveStrength = 1.0f) const;

    UStaticMeshComponent* AddBoxPart(
        USceneComponent* Parent,
        const FString& PartName,
        const FVector& MinCm,
        const FVector& MaxCm,
        const FLinearColor& Color,
        bool bSolidCollision = true,
        const FRotator& Rotation = FRotator::ZeroRotator,
        UMaterialInstanceDynamic** OutMID = nullptr,
        ESpacewarInteriorSurfaceType SurfaceType = ESpacewarInteriorSurfaceType::Hull,
        float EmissiveStrength = 1.0f);
    UStaticMeshComponent* AddCylinderPart(
        USceneComponent* Parent,
        const FString& PartName,
        const FVector& CenterCm,
        float RadiusCm,
        float LengthCm,
        const FRotator& Rotation,
        const FLinearColor& Color,
        bool bSolidCollision = false,
        UMaterialInstanceDynamic** OutMID = nullptr,
        ESpacewarInteriorSurfaceType SurfaceType = ESpacewarInteriorSurfaceType::Hull,
        float EmissiveStrength = 1.0f);
    UTextRenderComponent* AddDiegeticTextDisplay(
        USceneComponent* Parent,
        const FString& DisplayName,
        const FVector& LocalPosCm,
        const FRotator& LocalRot,
        float WorldSizeCm,
        const FString& InitialText,
        const FColor& TextColor);

    void BuildFlightDeck();
    void BuildEngineeringCore();
    void BuildDorsalCargoBay();
    void BuildVentralAirlock();
    void BuildColorCodedConduits();
    void AddRibbedBulkheadArch(
        USceneComponent* Parent,
        const FString& ArchPrefix,
        float ArchXCm,
        float HalfWidthCm,
        float CeilingZCm);
    void BuildBulkheadDoor(
        int32 DoorId,
        const FString& DoorName,
        ESpacewarCompartment CompA,
        ESpacewarCompartment CompB,
        float DoorXCm,
        float HalfWidthCm,
        float CeilingZCm);
    void RegisterStationPoint(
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
        float InteractionRadiusCm = 220.0f);

    bool IsLocalPointWalkable(const FVector& LocalPosCm, float CapsuleRadiusCm) const;
    float GetCompartmentWalkHalfWidthCm(float LocalXCm) const;
    const FSpacewarBulkheadDoorVisual* FindDoorVisual(int32 DoorId) const;
    FSpacewarBulkheadDoorVisual* FindDoorVisualMutable(int32 DoorId);
    FLinearColor GetNominalLightColor(ESpacewarCompartment Compartment) const;
    float GetNominalLightIntensity(ESpacewarCompartment Compartment) const;
    void ApplyDoorVisualPose(FSpacewarBulkheadDoorVisual& Door);

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> CubeMeshAsset = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> CylinderMeshAsset = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> SphereMeshAsset = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> BasicShapeMaterialAsset = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> DefaultFallbackMaterialAsset = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> InteriorHullMaterial = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> InteriorDeckMaterial = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> InteriorEmissiveMaterial = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> InteriorGlassMaterial = nullptr;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Interior")
    TArray<FSpacewarBulkheadDoorVisual> BulkheadDoors;

    UPROPERTY(VisibleAnywhere, Category="SPACEWAR|Interior")
    TArray<FSpacewarInteriorStationPoint> StationPoints;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> GeneratedStructureMeshes;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> CanopyGlassMeshes;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ReactorPlasmaMID = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> AirlockOuterHatchBeaconMID = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> AirlockInnerHatchBeaconMID = nullptr;

    TWeakObjectPtr<ASpacewarShipPawn> AttachedShip;
    TWeakObjectPtr<USpacewarInteriorComponent> BoundInteriorComponent;
    TWeakObjectPtr<USpacewarShipSystemsComponent> BoundShipSystemsComponent;

    bool bInteriorGeometryBuilt = false;
    bool bUsingAuthoredHullMaterial = false;
    bool bUsingAuthoredDeckMaterial = false;
    bool bUsingAuthoredEmissiveMaterial = false;
    bool bUsingAuthoredGlassMaterial = false;
    bool bEmergencyLightingActive = false;
    bool bBrownoutLightingActive = false;
    bool bOverheatAlarmLightingActive = false;
    bool bAirlockPressureWarningActive = false;
    float LightingElapsedSeconds = 0.0f;

    int32 RibbedArchCount = 0;
    int32 AirlockCycleCount = 0;
    FString LastMfdTextLeft;
    FString LastMfdTextCenter;
    FString LastMfdTextRight;
    FString LastAirlockHatchLabelText;
    bool bExternalMfdOverrideActive = false;
};
