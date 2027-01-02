// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Site/SwPilotFeel.h"
#include "SpacewarCore/SiteSimulation.h"
#include "SwShipPawn.generated.h"

class ASwCrewCharacter;
class UAudioComponent;
class UCameraComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class ULightComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPostProcessComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;
class USwCockpitScreens;
class USwPlanetView;
class USwSkyPainter;
class USwWeaponView;
class USwWreckView;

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
    /** Every missile that is still following this ship. */
    TArray<FVector> IncomingMissiles() const;
    /** The other raiders: where they are, and whether they are about to fire. */
    struct FOther { FVector World; bool bThreat; };
    TArray<FOther> OtherRaiders() const;
    bool IsAssistOn() const { return bAssistOn; }
    float AssistSeconds() const { return AssistShown; }
    float RefusedSeconds() const { return RefusedShown; }
    float DrySeconds() const { return DryShown; }
    void PlayStep();
    SpacewarCore::WeaponKind SelectedWeapon() const { return Weapon; }
    float WeaponMarkSeconds() const { return WeaponShown; }
    float LeaveSeat01() const { return LeaveHeld / 0.45f; }
    /** The Plumb, for finding the way back from far away. */
    FVector SitePoint() const { return ShipInSite.InverseTransformPosition(FVector::ZeroVector); }

    UFUNCTION(BlueprintCallable, Category = "Space War") void SetView(ESwView NewView);
    UFUNCTION(BlueprintCallable, Category = "Space War") void LeaveHelm();
    UFUNCTION(BlueprintCallable, Category = "Space War") void SelectWeapon(int32 Index);
    UFUNCTION(BlueprintCallable, Category = "Space War") void SetCruise(bool bOn) { bCruiseWanted = bOn; }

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
    /** Feeds one gamepad button or stick through the real input path, as if a controller had sent it. */
    UFUNCTION(BlueprintCallable, Category = "Space War|Test") void PressPad(FKey Key, float Amount);
    /** Where a point of the ship is on screen, 0..1 from the top left. */
    UFUNCTION(BlueprintPure, Category = "Space War|Test") FVector2D ShipPointOnScreen(FVector ShipCm) const;
    /** Puts the ship somewhere else at once: for pictures and tests only. */
    UFUNCTION(BlueprintCallable, Category = "Space War|Test") void PlaceShipForTest(FVector SiteMetres, FVector NoseToward, FVector VelocityMps);
    UFUNCTION(BlueprintCallable, Category = "Space War|Test") void HurtForTest(float Hull, bool bEnemy);
    /** Puts one raider this far in front of the nose, moving along with the ship, or an enemy missile when bMissile. */
    UFUNCTION(BlueprintCallable, Category = "Space War|Test") void StageForTest(float AheadMetres, bool bMissile);
    /** Puts an asteroid at a point given in ship axes, in metres. */
    UFUNCTION(BlueprintCallable, Category = "Space War|Test") void StageRockForTest(FVector ShipMetres, float RadiusMetres);

private:
    UStaticMeshComponent* AddMesh(const TCHAR* Path, USceneComponent* Parent, const FVector& Where = FVector::ZeroVector, const FRotator& Turn = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector);
    UInstancedStaticMeshComponent* AddInstances(const TCHAR* Path, USceneComponent* Parent, const TCHAR* Material);
    void BuildShip();
    void BuildSurroundings();
    void BuildLook();
    SpacewarCore::PilotCommand ReadPilot(float DeltaTime);
    void PlaceWorld(double Alpha, float DeltaTime);
    void PlaceRaiders(double Alpha);
    void PlaceRocks(double Alpha);
    void PlaceDust(float DeltaTime);
    void PlaceDriftLine();
    void UpdateEffects(float DeltaTime);
    void UpdateCameras(float DeltaTime);
    void UpdateScreens(float DeltaTime);
    void HandleEvents();
    void ApplyVisibility();
    void UpdateSound(float DeltaTime);
    void UpdateFeel(float DeltaTime);
    float Tide01() const;
    void LoadSounds();
    void UpdateHeat();
    void Play(const TCHAR* Name, float Volume, float Pitch = 1.0f);
    void Loop(const TCHAR* Name, float Volume, float Pitch = 1.0f);
    void Announce(const TCHAR* Name, float Volume, bool bOn, bool bAgain);
    USoundBase* FindSound(const FString& Name);
    FVector EyeLocation() const;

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
    UPROPERTY() TObjectPtr<USwPlanetView> PlanetView;
    UPROPERTY() TObjectPtr<USwWreckView> WreckView;
    UPROPERTY() TObjectPtr<USwWeaponView> WeaponView;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SunDisc;
    UPROPERTY() TMap<FString, TObjectPtr<USoundBase>> Sounds;
    UPROPERTY() TMap<FString, TObjectPtr<UAudioComponent>> Loops;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> RockFields;

    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Exterior;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Interior;
    UPROPERTY() TArray<TObjectPtr<ULightComponent>> RoomLights;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flames;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FlameLooks;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RaiderMeshes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RaiderFlames;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RaiderGlows;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> HeatMesh;     // glowing air around the ship
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HeatLook;
    UPROPERTY() TObjectPtr<UPointLightComponent> HeatLight;
    UPROPERTY() TObjectPtr<UMaterialInterface> DriftCalm;
    UPROPERTY() TObjectPtr<UMaterialInterface> DriftDanger;
    UPROPERTY() TObjectPtr<USceneComponent> NearRoot;  // turns with the site but stays at the ship, so small things keep their precision
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DustMeshes;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DriftMarks;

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
    TMap<FString, bool> Announced;
    double SpoolBefore = 0.0;
    float AlarmSeconds = 0.0f;
    float ScrapeSeconds = 0.0f;
    bool bWasLocked = false;
    bool bCruiseWanted = false;
    bool bRestartFade = false;
    bool bForgetKeys = false;
    bool bSkipWanted = false;
    float AssistShown = 0.0f;
    float RefusedShown = 0.0f;
    float DryShown = 0.0f;
    SpacewarCore::WeaponKind Weapon = SpacewarCore::WeaponKind::Blaster;
    FSwPadRumble Rumble;
    FVector DustAt = FVector::ZeroVector;
    float WeaponShown = 0.0f;
    float LeaveHeld = 0.0f;
    float TurboSeconds = 0.0f;
    float Turbo = 0.0f;
    float WreckWatch = 0.0f;   // 1 once the camera has pulled back to show the wreck
    uint32 WarnedRaider = 0;
    bool bArriving = true;   // the site is still being painted behind a dark screen
    std::vector<SpacewarCore::Vec3d> DriftPath;
    TMap<FKey, bool> WasDown;
    bool Pressed(const FKey& Key);
};
