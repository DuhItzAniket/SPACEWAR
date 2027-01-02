// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "SpacewarCore/SiteSimulation.h"
#include "SwShipPawn.generated.h"

class ASwCrewCharacter;
class UAudioComponent;
class UCameraComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class ULightComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USwCockpitScreens;
class USwSkyPainter;

UENUM(BlueprintType)
enum class ESwView : uint8 { Chase, Cockpit, OnFoot };

/**
 * The player's ship. It always sits at the Unreal origin so its rooms stay still and steady;
 * the simulation runs in true metres and the surroundings are placed around the ship each frame.
 */
UCLASS()
class SPACEWAR_API ASwShipPawn : public APawn
{
    GENERATED_BODY()

public:
    ASwShipPawn();
    virtual ~ASwShipPawn() override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

    FVector HelmLocation() const { return FVector(1745.0, 0.0, 280.0); }
    void TakeHelm();
    ESwView GetView() const { return View; }
    const SpacewarCore::SiteSimulation* Simulation() const { return Sim.Get(); }

    // What the HUD draws.
    FVector2D StickPosition() const { return Stick; }
    bool AimPoint(FVector& OutWorld) const;
    bool TargetPoint(FVector& OutWorld, float& OutHull01, float& OutShield01, bool& bOutThreat) const;
    FVector NosePoint() const { return FVector(140000.0, 0.0, 0.0); }
    float HitFlash() const { return Flash; }

    UFUNCTION(BlueprintCallable, Category = "Space War") void SetView(ESwView NewView);
    UFUNCTION(BlueprintCallable, Category = "Space War") void LeaveHelm();

    // Automated play tests drive the same command the player's keys produce.
    UFUNCTION(BlueprintCallable, Category = "Space War|Test")
    void SetScriptedCommand(FVector Thrust, FVector PitchYawRoll, bool bFire, bool bBrake, bool bBoost, bool bAutoAim);
    UFUNCTION(BlueprintCallable, Category = "Space War|Test") void ClearScriptedCommand() { bScripted = false; }
    UFUNCTION(BlueprintPure, Category = "Space War|Test") FString DescribeState() const;
    UFUNCTION(BlueprintPure, Category = "Space War|Test") ASwCrewCharacter* GetCrew() const { return Crew; }
    UFUNCTION(BlueprintPure, Category = "Space War|Test") bool IsArriving() const { return bArriving; }
    /** Where a fixed point of the site currently appears, for checking that movement is true to scale. */
    UFUNCTION(BlueprintPure, Category = "Space War|Test") FVector SiteToWorld(FVector SiteMetres) const;
    UFUNCTION(BlueprintPure, Category = "Space War|Test") FVector GetSitePositionMetres() const;

private:
    struct FSpark { FVector Position; FVector Velocity; float Age; float Life; float Size; };
    struct FBurst { FVector Position; FVector Velocity; float Age; float Life; float Size; FLinearColor Color; };

    UStaticMeshComponent* AddMesh(const TCHAR* Path, USceneComponent* Parent, const FVector& Where = FVector::ZeroVector, const FRotator& Turn = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector);
    UInstancedStaticMeshComponent* AddInstances(const TCHAR* Path, USceneComponent* Parent, const TCHAR* Material);
    void BuildShip();
    void BuildSurroundings();
    void BuildLook();
    SpacewarCore::PilotCommand ReadPilot(float DeltaTime);
    void PlaceWorld(double Alpha, float DeltaTime);
    void PlaceRaiders(double Alpha);
    void PlaceShots(double Alpha);
    void PlaceDust(const SpacewarCore::Vec3d& ShipMetres, const SpacewarCore::Vec3d& Velocity);
    void PlaceDriftLine();
    void UpdateEffects(float DeltaTime);
    void UpdateCameras(float DeltaTime);
    void UpdateScreens(float DeltaTime);
    void HandleEvents();
    void AddBurst(const FVector& SiteCm, float SizeCm, float Life, const FLinearColor& Color, int32 Sparks);
    void ApplyVisibility();
    void UpdateSound(float DeltaTime);
    void Play(const TCHAR* Name, float Volume, float Pitch = 1.0f);

    TUniquePtr<SpacewarCore::SiteSimulation> Sim;
    SpacewarCore::PilotCommand ScriptedCommand;
    bool bScripted = false;
    bool bScriptedAutoAim = false;

    UPROPERTY() TObjectPtr<USceneComponent> ShipRoot;
    UPROPERTY() TObjectPtr<USceneComponent> SiteRoot;  // the site, seen from the ship
    UPROPERTY() TObjectPtr<USceneComponent> SkyRoot;   // turns with the site but never moves
    UPROPERTY() TObjectPtr<UCameraComponent> ChaseCamera;
    UPROPERTY() TObjectPtr<UCameraComponent> CockpitCamera;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> PlanetShine;
    UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
    UPROPERTY() TObjectPtr<UPostProcessComponent> Look;
    UPROPERTY() TObjectPtr<USwSkyPainter> SkyPainter;
    UPROPERTY() TObjectPtr<USwCockpitScreens> Screens;
    UPROPERTY() TObjectPtr<ASwCrewCharacter> Crew;
    UPROPERTY() TObjectPtr<UAudioComponent> EngineSound;
    UPROPERTY() TObjectPtr<UAudioComponent> RoomSound;

    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Exterior;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Interior;
    UPROPERTY() TArray<TObjectPtr<ULightComponent>> RoomLights;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flames;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FlameLooks;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RaiderMeshes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RaiderFlames;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RaiderGlows;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BurstMeshes;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> BurstLooks;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PlayerShots;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> RaiderShots;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> SparkMeshes;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DustMeshes;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DriftMarks;

    TArray<FSpark> Sparks;
    TArray<FBurst> Bursts;
    TArray<FVector> DustSeeds;
    FTransform ShipInSite;
    FQuat SunTurn = FQuat::Identity;
    ESwView View = ESwView::Chase;
    FVector2D Stick = FVector2D::ZeroVector;
    FVector CameraLag = FVector::ZeroVector;
    FVector CameraPush = FVector::ZeroVector;
    float Trauma = 0.0f;
    float Flash = 0.0f;
    float ClosestPassM = 0.0f;
    bool bPathDanger = false;
    bool bAssistOn = true;
    bool bWasBoosting = false;
    uint32 WarnedRaider = 0;
    bool bArriving = true;   // the site is still being painted behind a dark screen
    std::vector<SpacewarCore::Vec3d> DriftPath;
    TMap<FKey, bool> WasDown;
    bool Pressed(const FKey& Key);
};
