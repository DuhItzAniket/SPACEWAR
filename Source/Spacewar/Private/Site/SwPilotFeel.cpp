// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwPilotFeel.h"

#include "GameFramework/PlayerController.h"

void FSwPadRumble::Pulse(float Heavy, float Light, float Seconds)
{
    if (Pulses.Num() >= 12)
    {
        Pulses.RemoveAt(0);
    }
    Pulses.Add({Heavy, Light, 0.0f, FMath::Max(Seconds, 0.02f)});
}

void FSwPadRumble::Hold(float Heavy, float Light)
{
    Steady.X = FMath::Max(Steady.X, Heavy);
    Steady.Y = FMath::Max(Steady.Y, Light);
}

void FSwPadRumble::Update(APlayerController* Player, float DeltaTime)
{
    FVector2f Wanted = Steady;
    Steady = FVector2f::ZeroVector;
    for (int32 i = Pulses.Num() - 1; i >= 0; --i)
    {
        FPulse& P = Pulses[i];
        const float Left = 1.0f - P.Age / P.Seconds;
        Wanted.X = FMath::Max(Wanted.X, P.Heavy * Left);
        Wanted.Y = FMath::Max(Wanted.Y, P.Light * Left);
        P.Age += DeltaTime;
        if (P.Age >= P.Seconds)
        {
            Pulses.RemoveAt(i);
        }
    }
    const bool bOn = Player && USwPilotSettings::Get()->bVibration;
    Now = bOn ? FVector2f(FMath::Clamp(Wanted.X, 0.0f, 1.0f), FMath::Clamp(Wanted.Y, 0.0f, 1.0f)) : FVector2f::ZeroVector;
    if (!Player)
    {
        HeavyHandle = LightHandle = 0;
        return;
    }
    auto Drive = [Player](uint64& Handle, float Strength, bool bHeavy) {
        if (Strength < 0.01f)
        {
            if (Handle != 0)
            {
                Player->PlayDynamicForceFeedback(0.0f, 0.0f, bHeavy, !bHeavy, bHeavy, !bHeavy, EDynamicForceFeedbackAction::Stop, Handle);
                Handle = 0;
            }
            return;
        }
        // Each order lasts a moment and is renewed every frame, so nothing can keep buzzing on its own.
        Handle = Player->PlayDynamicForceFeedback(Strength, 0.25f, bHeavy, !bHeavy, bHeavy, !bHeavy,
            EDynamicForceFeedbackAction::Start, Handle);
    };
    Drive(HeavyHandle, Now.X, true);
    Drive(LightHandle, Now.Y, false);
}
