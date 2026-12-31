// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "SpacewarAudioComponent.generated.h"

class UAudioComponent;
class USoundBase;
class USpacewarFlightComponent;
class USpacewarShipSystemsComponent;
struct FSpacewarAudioSynthState;

UENUM(BlueprintType)
enum class ESpacewarAcousticMedium : uint8
{
    PressurizedCabin = 0 UMETA(DisplayName = "Pressurized Cabin (Interior / 1P Cockpit)"),
    ExternalVacuum = 1 UMETA(DisplayName = "External Vacuum (Muted / Hull Conduction Only)")
};

USTRUCT(BlueprintType)
struct SPACEWAR_API FSpacewarAudioTelemetrySnapshot
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    ESpacewarAcousticMedium AcousticMedium = ESpacewarAcousticMedium::PressurizedCabin;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bExternalVacuumMuted = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bHullConductionActive = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    float EffectiveOutputGain = 1.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    float AirborneGain = 1.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    float HullConductionGain = 1.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    float NormalizedThrust = 0.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    float MainDriveEfficiency = 1.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bBrownoutActive = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bOverheatWarning = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bOxygenWarning = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    int32 WeaponFireTriggerCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    int32 ShieldImpactTriggerCount = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bMetaSoundAssetLoaded = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bMetaSoundLayerActive = false;
};

/**
 * Diegetic procedural ship audio synthesizer built on UE 5.9 USynthComponent + ISoundGenerator.
 *
 * Synthesizes real-time spacecraft acoustics on the AudioMixer render thread via lock-free atomics:
 *  - Interior Helion MainDrive vibration hum (pitch/harmonics scaled by thrust + MainDrive efficiency)
 *  - 60/120 Hz electrical power bus hum (drops in pitch and stutters on brownout)
 *  - Distinct overheat and low-O2 cockpit avionics warning pulse chimes
 *  - One-shot weapon discharge thump (Kinetic Railgun / Pulse Laser / Guided Torpedo)
 *  - One-shot directional shield shimmer & hull impact sub-bass thud
 *
 * Part 15 hard sci-fi vacuum discipline:
 *  - In ExternalVacuum mode, airborne cabin audio is strictly muted (0.0).
 *  - By default (bAllowHullConductionInVacuum == false), external vacuum view produces
 *    complete silence (0.0). Enabling bAllowHullConductionInVacuum passes only heavily
 *    low-passed (<180 Hz) sub-bass hull vibration (engine/recoil/impact) at attenuated gain.
 *
 * Module dependency required in Spacewar.Build.cs: "AudioMixer".
 */
UCLASS(ClassGroup = (SPACEWAR), meta = (BlueprintSpawnableComponent))
class SPACEWAR_API USpacewarAudioComponent : public USynthComponent
{
    GENERATED_BODY()

public:
    static constexpr const TCHAR* MetaSoundHullHumPath =
        TEXT("/Game/Spacewar/Audio/MS_Kestrel7_HullHum.MS_Kestrel7_HullHum");

    USpacewarAudioComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // Safely checks & loads /Game/Spacewar/Audio/MS_Kestrel7_HullHum if authored (zero linker warnings if absent).
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    bool EnsureMetaSoundAssetLoaded();

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Audio")
    bool IsMetaSoundAssetLoaded() const { return bMetaSoundAssetLoaded; }

    // Updates all audio synthesis parameters from live flight & ship-systems components.
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void SyncFromShipState(
        const USpacewarFlightComponent* FlightComp,
        const USpacewarShipSystemsComponent* ShipSystemsComp,
        bool bInExternalVacuum);

    // Switches between PressurizedCabin and ExternalVacuum (Part 15 vacuum muting).
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void SetExternalVacuumView(bool bInExternalVacuum);

    // Controls whether sub-bass hull-conducted vibration is audible in external vacuum view.
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void SetAllowHullConductionInVacuum(bool bAllow);

    // Direct telemetry setters (also usable in headless automation tests without ticking a ship).
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void SetEngineTelemetry(float InNormalizedThrust, float InMainDriveEfficiency);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void SetPowerBusTelemetry(bool bInBrownoutActive, float InPowerAllocationRatio = 1.0f);

    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void SetWarningStates(bool bInOverheatWarning, bool bInOxygenWarning);

    // Triggers a one-shot weapon discharge transient (0=Railgun, 1=PulseLaser, 2=GuidedTorpedo).
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void TriggerWeaponFire(int32 WeaponTypeIndex = 0);

    // Triggers a one-shot shield impact / hull penetration transient.
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    void TriggerShieldImpact(float NormalizedSeverity = 0.65f, bool bHullPenetrated = false);

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Audio")
    bool IsExternalVacuumMuted() const { return bExternalVacuumView && !bAllowHullConductionInVacuum; }

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Audio")
    bool IsInExternalVacuum() const { return bExternalVacuumView; }

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Audio")
    float GetEffectiveOutputGain() const;

    UFUNCTION(BlueprintPure, Category = "SPACEWAR|Audio")
    FSpacewarAudioTelemetrySnapshot GetAudioTelemetrySnapshot() const;

    /**
     * Runs the exact real-time DSP generator into a temporary buffer and returns the
     * resulting RMS amplitude in [0..1]. Safe in headless automation tests with NullAudio.
     */
    UFUNCTION(BlueprintCallable, Category = "SPACEWAR|Audio")
    float SynthesizeTestBlockRms(int32 NumFrames = 1024, float SampleRate = 48000.0f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0"))
    float MasterGain = 0.65f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Audio")
    bool bAutoStartOnBeginPlay = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Audio")
    bool bAutoSyncFromOwner = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Audio")
    bool bAllowHullConductionInVacuum = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float VacuumHullConductionGain = 0.22f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPACEWAR|Audio")
    bool bEnableMetaSoundHullLayer = true;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SPACEWAR|Audio")
    bool bMetaSoundAssetLoaded = false;

protected:
    virtual bool Init(int32& SampleRate) override;
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& InParams) override;

private:
    void PushStateToSynth();
    void UpdateMetaSoundParameters();

    TSharedPtr<FSpacewarAudioSynthState, ESPMode::ThreadSafe> SynthState;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> LoadedMetaSoundHullHum = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> MetaSoundAudioComponent = nullptr;

    bool bExternalVacuumView = false;
    float NormalizedThrust = 0.0f;
    float MainDriveEfficiency = 1.0f;
    bool bBrownoutActive = false;
    float PowerAllocationRatio = 1.0f;
    bool bOverheatWarning = false;
    bool bOxygenWarning = false;
    int32 WeaponFireCount = 0;
    int32 ShieldImpactCount = 0;

    // Smoothed speed tracking for automatic thrust inference when syncing from FlightComponent
    double PreviousSpeedMps = 0.0;
    bool bHasPreviousSpeed = false;
};
