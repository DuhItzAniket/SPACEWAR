// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SwPilotFeel.generated.h"

class APlayerController;

/** What the pilot chose on the pause screen. Kept between sessions. */
UCLASS(Config = GameUserSettings)
class SPACEWAR_API USwPilotSettings : public UObject
{
    GENERATED_BODY()

public:
    /** True: pushing the stick up raises the nose. False: like an aircraft stick, pulling back raises it. */
    UPROPERTY(Config) bool bStickUpClimbs = true;
    UPROPERTY(Config) bool bVibration = true;
    /** The controls are shown once by themselves, the first time the game is played. */
    UPROPERTY(Config) bool bSeenControls = false;

    static USwPilotSettings* Get() { return GetMutableDefault<USwPilotSettings>(); }
};

/**
 * Gamepad vibration. Heavy is the slow, strong motor (engines, impacts); Light is the fast, fine
 * one (guns, shaking air). Short pulses are added to whatever is steady; the strongest one wins.
 */
struct SPACEWAR_API FSwPadRumble
{
    void Pulse(float Heavy, float Light, float Seconds);
    /** Steady feeling for this frame only: call it every frame while it lasts. */
    void Hold(float Heavy, float Light);
    void Update(APlayerController* Player, float DeltaTime);
    FVector2f Current() const { return Now; }

private:
    struct FPulse { float Heavy; float Light; float Age; float Seconds; };
    TArray<FPulse> Pulses;
    FVector2f Steady = FVector2f::ZeroVector;
    FVector2f Now = FVector2f::ZeroVector;
    uint64 HeavyHandle = 0;
    uint64 LightHandle = 0;
};
