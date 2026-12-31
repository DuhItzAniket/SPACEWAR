// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarAudioComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "Spacewar.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"

#include <atomic>
#include <cmath>
#include <cstdint>

struct FSpacewarAudioSynthState
{
    std::atomic<float> MasterGain{0.65f};
    std::atomic<float> AirborneGain{1.0f};
    std::atomic<float> HullConductionGain{1.0f};
    std::atomic<float> NormalizedThrust{0.0f};
    std::atomic<float> MainDriveEfficiency{1.0f};
    std::atomic<float> PowerAllocationRatio{1.0f};
    std::atomic<uint32> bExternalVacuum{0u};
    std::atomic<uint32> bAllowHullConduction{0u};
    std::atomic<uint32> bBrownoutActive{0u};
    std::atomic<uint32> bOverheatWarning{0u};
    std::atomic<uint32> bOxygenWarning{0u};

    // Monotonic trigger counters + payload parameters (lock-free Game -> Audio thread handoff)
    std::atomic<uint32> WeaponTriggerSeq{0u};
    std::atomic<int32> WeaponTypeIndex{0};

    std::atomic<uint32> ImpactTriggerSeq{0u};
    std::atomic<float> ImpactSeverity{0.65f};
    std::atomic<uint32> bImpactHullPenetrated{0u};
};

namespace
{
constexpr float kTwoPiF = 6.28318530718f;

class FSpacewarShipAudioGenerator final : public ISoundGenerator
{
public:
    FSpacewarShipAudioGenerator(
        TSharedRef<FSpacewarAudioSynthState, ESPMode::ThreadSafe> InState,
        float InSampleRate,
        int32 InNumChannels)
        : State(MoveTemp(InState))
        , SampleRate(FMath::Max(8000.0f, InSampleRate))
        , NumChannels(FMath::Clamp(InNumChannels, 1, 2))
    {
        const bool bVacuum = State->bExternalVacuum.load(std::memory_order_relaxed) != 0u;
        const bool bAllowHull = State->bAllowHullConduction.load(std::memory_order_relaxed) != 0u;
        SmoothedThrust = FMath::Clamp(State->NormalizedThrust.load(std::memory_order_relaxed), 0.0f, 1.0f);
        SmoothedAirGain = bVacuum ? 0.0f : FMath::Clamp(State->AirborneGain.load(std::memory_order_relaxed), 0.0f, 1.0f);
        SmoothedHullGain = bVacuum
            ? (bAllowHull ? FMath::Clamp(State->HullConductionGain.load(std::memory_order_relaxed), 0.0f, 1.0f) : 0.0f)
            : 1.0f;
    }

    virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override
    {
        return 512 * NumChannels;
    }

    virtual int32 GetNumChannels() const override
    {
        return NumChannels;
    }

    virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
    {
        if (!OutAudio || NumSamples <= 0)
        {
            return 0;
        }

        const int32 NumFrames = NumSamples / NumChannels;
        const float InvSampleRate = 1.0f / SampleRate;

        // Snapshot lock-free parameters once per callback block
        const float TargetMaster = FMath::Clamp(State->MasterGain.load(std::memory_order_relaxed), 0.0f, 2.0f);
        const bool bVacuum = State->bExternalVacuum.load(std::memory_order_relaxed) != 0u;
        const bool bAllowHull = State->bAllowHullConduction.load(std::memory_order_relaxed) != 0u;
        const float TargetAirGain = bVacuum ? 0.0f : FMath::Clamp(State->AirborneGain.load(std::memory_order_relaxed), 0.0f, 1.0f);
        const float TargetHullGain = bVacuum
            ? (bAllowHull ? FMath::Clamp(State->HullConductionGain.load(std::memory_order_relaxed), 0.0f, 1.0f) : 0.0f)
            : 1.0f;

        const float TargetThrust = FMath::Clamp(State->NormalizedThrust.load(std::memory_order_relaxed), 0.0f, 1.0f);
        const float DriveEff = FMath::Clamp(State->MainDriveEfficiency.load(std::memory_order_relaxed), 0.0f, 1.0f);
        const float PowerRatio = FMath::Clamp(State->PowerAllocationRatio.load(std::memory_order_relaxed), 0.0f, 1.0f);
        const bool bBrownout = State->bBrownoutActive.load(std::memory_order_relaxed) != 0u;
        const bool bOverheat = State->bOverheatWarning.load(std::memory_order_relaxed) != 0u;
        const bool bLowO2 = State->bOxygenWarning.load(std::memory_order_relaxed) != 0u;

        // Consume one-shot weapon fire trigger
        const uint32 WpnSeq = State->WeaponTriggerSeq.load(std::memory_order_acquire);
        if (WpnSeq != LastWeaponSeq)
        {
            LastWeaponSeq = WpnSeq;
            ActiveWeaponType = State->WeaponTypeIndex.load(std::memory_order_relaxed);
            WeaponEnv = 1.0f;
            WeaponTimeSec = 0.0f;
            WeaponPhase = 0.0f;
        }

        // Consume one-shot shield / hull impact trigger
        const uint32 ImpSeq = State->ImpactTriggerSeq.load(std::memory_order_acquire);
        if (ImpSeq != LastImpactSeq)
        {
            LastImpactSeq = ImpSeq;
            ActiveImpactSeverity = FMath::Clamp(State->ImpactSeverity.load(std::memory_order_relaxed), 0.1f, 1.5f);
            bActiveImpactHull = State->bImpactHullPenetrated.load(std::memory_order_relaxed) != 0u;
            ImpactEnv = 1.0f;
            ImpactTimeSec = 0.0f;
            ImpactPhase = 0.0f;
            ShieldRingPhase = 0.0f;
        }

        // Fast silence exit in complete external vacuum (Part 15) when envelopes have settled
        if (bVacuum && !bAllowHull && SmoothedAirGain < 1e-5f && SmoothedHullGain < 1e-5f)
        {
            FMemory::Memzero(OutAudio, static_cast<SIZE_T>(NumSamples) * sizeof(float));
            return NumSamples;
        }

        // One-pole lowpass coefficient for ~175 Hz hull-conduction filter in vacuum
        const float HullCutoffHz = 175.0f;
        const float HullLpAlpha = FMath::Clamp((kTwoPiF * HullCutoffHz * InvSampleRate) / (1.0f + kTwoPiF * HullCutoffHz * InvSampleRate), 0.001f, 0.5f);
        const float SmoothRate = FMath::Clamp(24.0f * InvSampleRate, 0.0001f, 0.1f);

        for (int32 Frame = 0; Frame < NumFrames; ++Frame)
        {
            SmoothedThrust += (TargetThrust - SmoothedThrust) * SmoothRate;
            SmoothedAirGain += (TargetAirGain - SmoothedAirGain) * SmoothRate;
            SmoothedHullGain += (TargetHullGain - SmoothedHullGain) * SmoothRate;

            // Deterministic xorshift32 white noise source for engine rumble & weapon transients
            NoiseSeed ^= (NoiseSeed << 13);
            NoiseSeed ^= (NoiseSeed >> 17);
            NoiseSeed ^= (NoiseSeed << 5);
            const float WhiteNoise = (static_cast<float>(NoiseSeed & 0x00FFFFFFu) / 8388608.0f) - 1.0f;
            RumbleNoiseLp += (WhiteNoise - RumbleNoiseLp) * 0.025f;

            // ---------------------------------------------------------------
            // 1. Hull-conducted Helion MainDrive vibration hum
            // ---------------------------------------------------------------
            const float DriveDegrade = 1.0f - DriveEff;
            const float EngineFundamentalHz = 44.0f + SmoothedThrust * 48.0f + DriveEff * 8.0f;
            const float WobbleHz = 3.5f + DriveDegrade * 7.5f;
            WobblePhase = WrapPhase(WobblePhase + kTwoPiF * WobbleHz * InvSampleRate);
            const float DegradedFlutter = 1.0f - DriveDegrade * 0.35f * (0.5f + 0.5f * FMath::Sin(WobblePhase));

            EnginePhase1 = WrapPhase(EnginePhase1 + kTwoPiF * EngineFundamentalHz * InvSampleRate);
            EnginePhase2 = WrapPhase(EnginePhase2 + kTwoPiF * (EngineFundamentalHz * 2.0f) * InvSampleRate);
            EnginePhase3 = WrapPhase(EnginePhase3 + kTwoPiF * (EngineFundamentalHz * 3.01f) * InvSampleRate);

            const float EngineLevel = (0.10f + 0.30f * SmoothedThrust) * (0.35f + 0.65f * DriveEff) * DegradedFlutter;
            const float EngineHum =
                (FMath::Sin(EnginePhase1) * 0.62f +
                 FMath::Sin(EnginePhase2) * 0.26f +
                 FMath::Sin(EnginePhase3) * (0.08f + 0.14f * DriveDegrade) +
                 RumbleNoiseLp * (0.20f + 0.45f * SmoothedThrust)) * EngineLevel;

            // ---------------------------------------------------------------
            // 2. Airborne 60/120 Hz electrical power bus hum + brownout stutter
            // ---------------------------------------------------------------
            float BusFreqHz = 60.0f * (0.88f + 0.12f * PowerRatio);
            float BusGate = 1.0f;
            if (bBrownout)
            {
                BrownoutClockSec += InvSampleRate;
                // Irregular relay stutter pattern (deterministic periodic dropout)
                const float StutterWave =
                    FMath::Sin(BrownoutClockSec * 29.0f) * 0.6f +
                    FMath::Sin(BrownoutClockSec * 11.3f) * 0.4f;
                BusFreqHz *= (0.72f + 0.14f * FMath::Sin(BrownoutClockSec * 4.7f));
                BusGate = (StutterWave > -0.18f) ? 0.55f : 0.08f;
            }
            BusPhase1 = WrapPhase(BusPhase1 + kTwoPiF * BusFreqHz * InvSampleRate);
            BusPhase2 = WrapPhase(BusPhase2 + kTwoPiF * (BusFreqHz * 2.0f) * InvSampleRate);
            const float BusHum = (FMath::Sin(BusPhase1) * 0.65f + FMath::Sin(BusPhase2) * 0.35f) * 0.065f * BusGate;

            // ---------------------------------------------------------------
            // 3. Airborne cabin avionics warning chimes (Overheat & Low O2)
            // ---------------------------------------------------------------
            float WarningChime = 0.0f;
            if (bOverheat)
            {
                OverheatClockSec = FMath::Fmod(OverheatClockSec + InvSampleRate, 0.90f);
                if (OverheatClockSec < 0.28f)
                {
                    const float ToneHz = (OverheatClockSec < 0.14f) ? 880.0f : 660.0f;
                    const float LocalT = FMath::Fmod(OverheatClockSec, 0.14f) / 0.14f;
                    const float Env = FMath::Sin(LocalT * 3.14159265f);
                    OverheatPhase = WrapPhase(OverheatPhase + kTwoPiF * ToneHz * InvSampleRate);
                    WarningChime += FMath::Sin(OverheatPhase) * Env * 0.16f;
                }
            }
            else
            {
                OverheatClockSec = 0.0f;
            }

            if (bLowO2)
            {
                OxygenClockSec = FMath::Fmod(OxygenClockSec + InvSampleRate, 1.35f);
                if (OxygenClockSec < 0.45f)
                {
                    float ToneHz = 1046.5f;
                    if (OxygenClockSec >= 0.30f) ToneHz = 587.3f;
                    else if (OxygenClockSec >= 0.15f) ToneHz = 784.0f;
                    const float LocalT = FMath::Fmod(OxygenClockSec, 0.15f) / 0.15f;
                    const float Env = FMath::Sin(LocalT * 3.14159265f);
                    OxygenPhase = WrapPhase(OxygenPhase + kTwoPiF * ToneHz * InvSampleRate);
                    WarningChime += FMath::Sin(OxygenPhase) * Env * 0.15f;
                }
            }
            else
            {
                OxygenClockSec = 0.0f;
            }

            // ---------------------------------------------------------------
            // 4. Weapon discharge thump (both hull recoil + airborne discharge)
            // ---------------------------------------------------------------
            float WeaponHull = 0.0f;
            float WeaponAir = 0.0f;
            if (WeaponEnv > 1e-4f)
            {
                WeaponTimeSec += InvSampleRate;
                if (ActiveWeaponType == 1)
                {
                    // Pulse Laser: high-voltage capacitor discharge chirp
                    const float LaserHz = 1350.0f * FMath::Exp(-WeaponTimeSec * 14.0f) + 320.0f;
                    WeaponPhase = WrapPhase(WeaponPhase + kTwoPiF * LaserHz * InvSampleRate);
                    WeaponAir = FMath::Sin(WeaponPhase) * WeaponEnv * 0.34f;
                    WeaponHull = FMath::Sin(WeaponPhase * 0.12f) * WeaponEnv * 0.14f;
                    WeaponEnv *= FMath::Exp(-InvSampleRate * 11.5f);
                }
                else if (ActiveWeaponType == 2)
                {
                    // Guided Torpedo: pneumatic tube launch thump + ignition whoosh
                    const float TubeHz = 95.0f * FMath::Exp(-WeaponTimeSec * 8.0f) + 38.0f;
                    WeaponPhase = WrapPhase(WeaponPhase + kTwoPiF * TubeHz * InvSampleRate);
                    WeaponHull = FMath::Sin(WeaponPhase) * WeaponEnv * 0.38f;
                    WeaponAir = (RumbleNoiseLp * 0.55f + WhiteNoise * 0.12f) * WeaponEnv * 0.42f;
                    WeaponEnv *= FMath::Exp(-InvSampleRate * 5.2f);
                }
                else
                {
                    // Kinetic Railgun: heavy electromagnetic recoil thump + capacitor crack
                    const float RecoilHz = 92.0f * FMath::Exp(-WeaponTimeSec * 18.0f) + 30.0f;
                    WeaponPhase = WrapPhase(WeaponPhase + kTwoPiF * RecoilHz * InvSampleRate);
                    WeaponHull = (FMath::Sin(WeaponPhase) * 0.80f + RumbleNoiseLp * 0.35f) * WeaponEnv * 0.52f;
                    WeaponAir = WhiteNoise * FMath::Exp(-WeaponTimeSec * 45.0f) * 0.32f;
                    WeaponEnv *= FMath::Exp(-InvSampleRate * 8.5f);
                }
            }

            // ---------------------------------------------------------------
            // 5. Shield impact & hull penetration thud
            // ---------------------------------------------------------------
            float ImpactHull = 0.0f;
            float ImpactAir = 0.0f;
            if (ImpactEnv > 1e-4f)
            {
                ImpactTimeSec += InvSampleRate;
                const float ThudHz = 118.0f * FMath::Exp(-ImpactTimeSec * 16.0f) + 28.0f;
                ImpactPhase = WrapPhase(ImpactPhase + kTwoPiF * ThudHz * InvSampleRate);
                ShieldRingPhase = WrapPhase(ShieldRingPhase + kTwoPiF * (bActiveImpactHull ? 310.0f : 225.0f) * InvSampleRate);

                ImpactHull = (FMath::Sin(ImpactPhase) * 0.82f + RumbleNoiseLp * 0.40f) * ImpactEnv * ActiveImpactSeverity * 0.55f;
                const float Shimmer = FMath::Sin(ShieldRingPhase) * FMath::Exp(-ImpactTimeSec * 9.5f);
                ImpactAir = Shimmer * ActiveImpactSeverity * (bActiveImpactHull ? 0.36f : 0.24f);
                ImpactEnv *= FMath::Exp(-InvSampleRate * 6.4f);
            }

            // ---------------------------------------------------------------
            // 6. Acoustic medium mix (PressurizedCabin vs ExternalVacuum)
            // ---------------------------------------------------------------
            const float RawHullSignal = EngineHum + WeaponHull + ImpactHull;
            const float RawAirSignal = BusHum + WarningChime + WeaponAir + ImpactAir;

            // Low-pass hull-conduction path when in external vacuum
            HullLowPassState += (RawHullSignal - HullLowPassState) * HullLpAlpha;
            const float HullMixed = bVacuum ? (HullLowPassState * SmoothedHullGain) : (RawHullSignal * SmoothedHullGain);
            const float AirMixed = RawAirSignal * SmoothedAirGain;

            // Soft tanh limiter prevents clipping during simultaneous combat + alarms
            const float SampleMono = std::tanh((HullMixed + AirMixed) * TargetMaster);

            if (NumChannels == 2)
            {
                // Subtle stereo spread on airborne warnings/shimmer while keeping bass strictly mono-centered
                const float StereoDelta = AirMixed * 0.06f * FMath::Sin(BusPhase1);
                OutAudio[Frame * 2] = FMath::Clamp(SampleMono + StereoDelta, -0.98f, 0.98f);
                OutAudio[Frame * 2 + 1] = FMath::Clamp(SampleMono - StereoDelta, -0.98f, 0.98f);
            }
            else
            {
                OutAudio[Frame] = FMath::Clamp(SampleMono, -0.98f, 0.98f);
            }
        }

        return NumSamples;
    }

private:
    static float WrapPhase(float Phase)
    {
        return (Phase >= kTwoPiF) ? (Phase - kTwoPiF * FMath::FloorToFloat(Phase / kTwoPiF)) : Phase;
    }

    TSharedRef<FSpacewarAudioSynthState, ESPMode::ThreadSafe> State;
    float SampleRate = 48000.0f;
    int32 NumChannels = 2;

    float SmoothedThrust = 0.0f;
    float SmoothedAirGain = 1.0f;
    float SmoothedHullGain = 1.0f;
    float HullLowPassState = 0.0f;
    float RumbleNoiseLp = 0.0f;
    uint32 NoiseSeed = 0x53504143u;

    float EnginePhase1 = 0.0f;
    float EnginePhase2 = 0.0f;
    float EnginePhase3 = 0.0f;
    float WobblePhase = 0.0f;
    float BusPhase1 = 0.0f;
    float BusPhase2 = 0.0f;
    float BrownoutClockSec = 0.0f;

    float OverheatClockSec = 0.0f;
    float OverheatPhase = 0.0f;
    float OxygenClockSec = 0.0f;
    float OxygenPhase = 0.0f;

    uint32 LastWeaponSeq = 0u;
    int32 ActiveWeaponType = 0;
    float WeaponEnv = 0.0f;
    float WeaponTimeSec = 0.0f;
    float WeaponPhase = 0.0f;

    uint32 LastImpactSeq = 0u;
    float ActiveImpactSeverity = 0.65f;
    bool bActiveImpactHull = false;
    float ImpactEnv = 0.0f;
    float ImpactTimeSec = 0.0f;
    float ImpactPhase = 0.0f;
    float ShieldRingPhase = 0.0f;
};
} // namespace

USpacewarAudioComponent::USpacewarAudioComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = true;
    bAllowSpatialization = false;
    bIsUISound = false;
    NumChannels = 2;
    SynthState = MakeShared<FSpacewarAudioSynthState, ESPMode::ThreadSafe>();
    PushStateToSynth();
}

void USpacewarAudioComponent::BeginPlay()
{
    Super::BeginPlay();
    PushStateToSynth();
    if (bAutoStartOnBeginPlay)
    {
        Start();
    }
    if (bEnableMetaSoundHullLayer)
    {
        EnsureMetaSoundAssetLoaded();
        if (MetaSoundAudioComponent && bAutoStartOnBeginPlay && !MetaSoundAudioComponent->IsPlaying())
        {
            MetaSoundAudioComponent->Play();
        }
    }
}

void USpacewarAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (MetaSoundAudioComponent)
    {
        MetaSoundAudioComponent->Stop();
    }
    Super::EndPlay(EndPlayReason);
}

bool USpacewarAudioComponent::EnsureMetaSoundAssetLoaded()
{
    if (!LoadedMetaSoundHullHum)
    {
        if (USoundBase* Existing = FindObject<USoundBase>(nullptr, MetaSoundHullHumPath))
        {
            LoadedMetaSoundHullHum = Existing;
        }
        else
        {
            const FString PackageName = FPackageName::ObjectPathToPackageName(FString(MetaSoundHullHumPath));
            if (!PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName))
            {
                LoadedMetaSoundHullHum = LoadObject<USoundBase>(nullptr, MetaSoundHullHumPath);
            }
        }
    }

    bMetaSoundAssetLoaded = (LoadedMetaSoundHullHum != nullptr);
    if (!bMetaSoundAssetLoaded)
    {
        return false;
    }

    if (!MetaSoundAudioComponent)
    {
        if (AActor* Owner = GetOwner())
        {
            MetaSoundAudioComponent = NewObject<UAudioComponent>(Owner, TEXT("SpacewarMetaSoundHullHumAudio"));
            if (MetaSoundAudioComponent)
            {
                MetaSoundAudioComponent->bAutoActivate = false;
                MetaSoundAudioComponent->bAllowSpatialization = false;
                MetaSoundAudioComponent->SetupAttachment(this);
                MetaSoundAudioComponent->SetSound(LoadedMetaSoundHullHum);
                if (Owner->GetWorld() && Owner->GetWorld()->bIsWorldInitialized)
                {
                    MetaSoundAudioComponent->RegisterComponent();
                }
            }
        }
    }
    else if (MetaSoundAudioComponent->Sound != LoadedMetaSoundHullHum)
    {
        MetaSoundAudioComponent->SetSound(LoadedMetaSoundHullHum);
    }

    UpdateMetaSoundParameters();
    return true;
}

bool USpacewarAudioComponent::Init(int32& SampleRate)
{
    NumChannels = 2;
    PushStateToSynth();
    return true;
}

ISoundGeneratorPtr USpacewarAudioComponent::CreateSoundGenerator(const FSoundGeneratorInitParams& InParams)
{
    if (!SynthState.IsValid())
    {
        SynthState = MakeShared<FSpacewarAudioSynthState, ESPMode::ThreadSafe>();
    }
    PushStateToSynth();
    const float ResolvedSampleRate = (InParams.SampleRate > 0.0f) ? InParams.SampleRate : 48000.0f;
    const int32 ResolvedChannels = (InParams.NumChannels > 0) ? InParams.NumChannels : 2;
    return MakeShared<FSpacewarShipAudioGenerator, ESPMode::ThreadSafe>(
        SynthState.ToSharedRef(),
        ResolvedSampleRate,
        ResolvedChannels);
}

void USpacewarAudioComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!bAutoSyncFromOwner)
    {
        return;
    }

    if (AActor* Owner = GetOwner())
    {
        const USpacewarFlightComponent* FlightComp = Owner->FindComponentByClass<USpacewarFlightComponent>();
        const USpacewarShipSystemsComponent* ShipSysComp = Owner->FindComponentByClass<USpacewarShipSystemsComponent>();
        bool bExternal = bExternalVacuumView;

        if (const ASpacewarShipPawn* ShipPawn = Cast<ASpacewarShipPawn>(Owner))
        {
            const bool bOnFootInterior = ShipPawn->InteriorComponent &&
                ShipPawn->InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior;
            bExternal = !bOnFootInterior &&
                (ShipPawn->GetCameraMode() == ESpacewarCameraMode::ThirdPersonExternal);
        }

        if (FlightComp || ShipSysComp)
        {
            SyncFromShipState(FlightComp, ShipSysComp, bExternal);
        }
    }
}

void USpacewarAudioComponent::SyncFromShipState(
    const USpacewarFlightComponent* FlightComp,
    const USpacewarShipSystemsComponent* ShipSystemsComp,
    bool bInExternalVacuum)
{
    bExternalVacuumView = bInExternalVacuum;

    if (FlightComp)
    {
        const double SpeedMps = FlightComp->GetCurrentSpeedMps();
        double InferredThrust = 0.0;
        if (bHasPreviousSpeed)
        {
            const double DeltaSpeed = FMath::Abs(SpeedMps - PreviousSpeedMps);
            // Map acceleration burst + residual orbital cruise hum into [0..1]
            InferredThrust = FMath::Clamp(DeltaSpeed * 0.25 + FMath::Min(SpeedMps / 450.0, 0.35), 0.0, 1.0);
        }
        else
        {
            InferredThrust = FMath::Clamp(SpeedMps / 450.0, 0.0, 0.35);
            bHasPreviousSpeed = true;
        }
        PreviousSpeedMps = SpeedMps;
        NormalizedThrust = static_cast<float>(InferredThrust);
    }

    if (ShipSystemsComp)
    {
        MainDriveEfficiency = static_cast<float>(FMath::Clamp(ShipSystemsComp->GetMainDriveEfficiency(), 0.0, 1.0));
        // Read live telemetry flags via const-safe manager query
        const SpacewarCore::ShipTelemetry& Telemetry =
            const_cast<USpacewarShipSystemsComponent*>(ShipSystemsComp)->GetMutableManager().GetTelemetry();
        bBrownoutActive = Telemetry.bBrownoutActive;
        bOverheatWarning = Telemetry.bOverheatWarning;
        bOxygenWarning = Telemetry.bOxygenWarning;
        PowerAllocationRatio = (Telemetry.totalPowerDemandKw > 1e-3)
            ? static_cast<float>(FMath::Clamp(Telemetry.totalPowerAllocatedKw / Telemetry.totalPowerDemandKw, 0.0, 1.0))
            : 1.0f;
    }

    PushStateToSynth();
}

void USpacewarAudioComponent::SetExternalVacuumView(bool bInExternalVacuum)
{
    bExternalVacuumView = bInExternalVacuum;
    PushStateToSynth();
}

void USpacewarAudioComponent::SetAllowHullConductionInVacuum(bool bAllow)
{
    bAllowHullConductionInVacuum = bAllow;
    PushStateToSynth();
}

void USpacewarAudioComponent::SetEngineTelemetry(float InNormalizedThrust, float InMainDriveEfficiency)
{
    NormalizedThrust = FMath::Clamp(InNormalizedThrust, 0.0f, 1.0f);
    MainDriveEfficiency = FMath::Clamp(InMainDriveEfficiency, 0.0f, 1.0f);
    PushStateToSynth();
}

void USpacewarAudioComponent::SetPowerBusTelemetry(bool bInBrownoutActive, float InPowerAllocationRatio)
{
    bBrownoutActive = bInBrownoutActive;
    PowerAllocationRatio = FMath::Clamp(InPowerAllocationRatio, 0.0f, 1.0f);
    PushStateToSynth();
}

void USpacewarAudioComponent::SetWarningStates(bool bInOverheatWarning, bool bInOxygenWarning)
{
    bOverheatWarning = bInOverheatWarning;
    bOxygenWarning = bInOxygenWarning;
    PushStateToSynth();
}

void USpacewarAudioComponent::TriggerWeaponFire(int32 WeaponTypeIndex)
{
    ++WeaponFireCount;
    if (SynthState.IsValid())
    {
        SynthState->WeaponTypeIndex.store(FMath::Clamp(WeaponTypeIndex, 0, 2), std::memory_order_relaxed);
        SynthState->WeaponTriggerSeq.fetch_add(1u, std::memory_order_release);
    }
}

void USpacewarAudioComponent::TriggerShieldImpact(float NormalizedSeverity, bool bHullPenetrated)
{
    ++ShieldImpactCount;
    if (SynthState.IsValid())
    {
        SynthState->ImpactSeverity.store(FMath::Clamp(NormalizedSeverity, 0.1f, 1.5f), std::memory_order_relaxed);
        SynthState->bImpactHullPenetrated.store(bHullPenetrated ? 1u : 0u, std::memory_order_relaxed);
        SynthState->ImpactTriggerSeq.fetch_add(1u, std::memory_order_release);
    }
}

float USpacewarAudioComponent::GetEffectiveOutputGain() const
{
    if (bExternalVacuumView)
    {
        return bAllowHullConductionInVacuum ? (MasterGain * FMath::Clamp(VacuumHullConductionGain, 0.0f, 1.0f)) : 0.0f;
    }
    return MasterGain;
}

FSpacewarAudioTelemetrySnapshot USpacewarAudioComponent::GetAudioTelemetrySnapshot() const
{
    FSpacewarAudioTelemetrySnapshot Snap;
    Snap.AcousticMedium = bExternalVacuumView
        ? ESpacewarAcousticMedium::ExternalVacuum
        : ESpacewarAcousticMedium::PressurizedCabin;
    Snap.bExternalVacuumMuted = IsExternalVacuumMuted();
    Snap.bHullConductionActive = bExternalVacuumView && bAllowHullConductionInVacuum;
    Snap.EffectiveOutputGain = GetEffectiveOutputGain();
    Snap.AirborneGain = bExternalVacuumView ? 0.0f : 1.0f;
    Snap.HullConductionGain = bExternalVacuumView
        ? (bAllowHullConductionInVacuum ? FMath::Clamp(VacuumHullConductionGain, 0.0f, 1.0f) : 0.0f)
        : 1.0f;
    Snap.NormalizedThrust = NormalizedThrust;
    Snap.MainDriveEfficiency = MainDriveEfficiency;
    Snap.bBrownoutActive = bBrownoutActive;
    Snap.bOverheatWarning = bOverheatWarning;
    Snap.bOxygenWarning = bOxygenWarning;
    Snap.WeaponFireTriggerCount = WeaponFireCount;
    Snap.ShieldImpactTriggerCount = ShieldImpactCount;
    Snap.bMetaSoundAssetLoaded = bMetaSoundAssetLoaded;
    Snap.bMetaSoundLayerActive = bEnableMetaSoundHullLayer && bMetaSoundAssetLoaded && !IsExternalVacuumMuted();
    return Snap;
}

float USpacewarAudioComponent::SynthesizeTestBlockRms(int32 NumFrames, float SampleRate)
{
    if (!SynthState.IsValid() || NumFrames <= 0)
    {
        return 0.0f;
    }

    PushStateToSynth();
    const int32 ClampedFrames = FMath::Clamp(NumFrames, 64, 16384);
    FSpacewarShipAudioGenerator Generator(SynthState.ToSharedRef(), FMath::Max(8000.0f, SampleRate), 1);

    TArray<float> Samples;
    Samples.SetNumZeroed(ClampedFrames);

    const int32 Generated = Generator.OnGenerateAudio(Samples.GetData(), ClampedFrames);
    if (Generated <= 0)
    {
        return 0.0f;
    }

    double SumSq = 0.0;
    for (int32 i = 0; i < Generated; ++i)
    {
        const double s = static_cast<double>(Samples[i]);
        SumSq += s * s;
    }
    return static_cast<float>(FMath::Sqrt(SumSq / static_cast<double>(Generated)));
}

void USpacewarAudioComponent::PushStateToSynth()
{
    if (!SynthState.IsValid())
    {
        return;
    }

    SynthState->MasterGain.store(FMath::Clamp(MasterGain, 0.0f, 2.0f), std::memory_order_relaxed);
    SynthState->AirborneGain.store(bExternalVacuumView ? 0.0f : 1.0f, std::memory_order_relaxed);
    SynthState->HullConductionGain.store(
        bExternalVacuumView ? FMath::Clamp(VacuumHullConductionGain, 0.0f, 1.0f) : 1.0f,
        std::memory_order_relaxed);
    SynthState->NormalizedThrust.store(NormalizedThrust, std::memory_order_relaxed);
    SynthState->MainDriveEfficiency.store(MainDriveEfficiency, std::memory_order_relaxed);
    SynthState->PowerAllocationRatio.store(PowerAllocationRatio, std::memory_order_relaxed);
    SynthState->bExternalVacuum.store(bExternalVacuumView ? 1u : 0u, std::memory_order_relaxed);
    SynthState->bAllowHullConduction.store(bAllowHullConductionInVacuum ? 1u : 0u, std::memory_order_relaxed);
    SynthState->bBrownoutActive.store(bBrownoutActive ? 1u : 0u, std::memory_order_relaxed);
    SynthState->bOverheatWarning.store(bOverheatWarning ? 1u : 0u, std::memory_order_relaxed);
    SynthState->bOxygenWarning.store(bOxygenWarning ? 1u : 0u, std::memory_order_relaxed);

    UpdateMetaSoundParameters();
}

void USpacewarAudioComponent::UpdateMetaSoundParameters()
{
    if (!MetaSoundAudioComponent || !bMetaSoundAssetLoaded)
    {
        return;
    }

    const float EffectiveGain = bEnableMetaSoundHullLayer ? GetEffectiveOutputGain() : 0.0f;
    // Blend subtle MetaSound layer underneath the primary USynthComponent synthesizer
    MetaSoundAudioComponent->SetVolumeMultiplier(FMath::Clamp(EffectiveGain * 0.35f, 0.0f, 1.0f));

    const float DriveHz = 46.0f + NormalizedThrust * 44.0f + MainDriveEfficiency * 8.0f;
    const float BusScale = bBrownoutActive ? 0.45f : 1.0f;
    MetaSoundAudioComponent->SetFloatParameter(TEXT("HullHumFrequency"), DriveHz);
    MetaSoundAudioComponent->SetFloatParameter(TEXT("HarmonicFrequency"), DriveHz * 2.0f);
    MetaSoundAudioComponent->SetFloatParameter(TEXT("HullHumGain"), FMath::Clamp((0.18f + 0.28f * NormalizedThrust) * BusScale, 0.0f, 0.6f));
    MetaSoundAudioComponent->SetFloatParameter(TEXT("HarmonicGain"), FMath::Clamp((0.08f + 0.14f * NormalizedThrust) * MainDriveEfficiency, 0.0f, 0.4f));
}
