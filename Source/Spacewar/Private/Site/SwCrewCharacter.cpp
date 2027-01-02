// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwCrewCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Site/SwPilotFeel.h"
#include "Site/SwShipPawn.h"

namespace
{
const FVector LadderTop(960.0, 150.0, 122.0);
const FVector LadderBottom(960.0, 215.0, -208.0);
} // namespace

ASwCrewCharacter::ASwCrewCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(34.0f, 90.0f);
    bUseControllerRotationYaw = true;
    Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetCapsuleComponent());
    Eyes->SetRelativeLocation(FVector(0.0, 0.0, 75.0));
    Eyes->bUsePawnControlRotation = true;
    Eyes->SetFieldOfView(85.0f);

    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->MaxWalkSpeed = 300.0f;
    Move->MaxAcceleration = 2200.0f;
    Move->BrakingDecelerationWalking = 2200.0f;
    Move->MaxStepHeight = 36.0f;
    Move->SetWalkableFloorAngle(50.0f);
}

bool ASwCrewCharacter::IsNearHelm() const
{
    return Ship && FVector::Dist(GetActorLocation(), Ship->HelmLocation()) < 190.0;
}

bool ASwCrewCharacter::IsNearLadder() const
{
    const FVector At = GetActorLocation();
    return FVector::Dist(At, LadderTop) < 130.0 || FVector::Dist(At, LadderBottom) < 130.0;
}

void ASwCrewCharacter::ScriptedWalkTo(FVector WorldPoint, float Seconds)
{
    WalkTarget = WorldPoint;
    WalkSeconds = Seconds;
}

void ASwCrewCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }
    if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::P) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
    {
        bUseWasDown = true; // a key still held when the pause ends is not a new press
        UGameplayStatics::SetGamePaused(this, true);
        return;
    }
    float DX = 0.0f;
    float DY = 0.0f;
    PC->GetInputMouseDelta(DX, DY);
    // The engine multiplies both by 2.5, so the middle setting turns 160 degrees a second with the stick fully over.
    // The curve keeps small movements slow, for looking at things up close.
    const USwPilotSettings* Settings = USwPilotSettings::Get();
    const float LookStep = 12.8f * FMath::Clamp(Settings->WalkLookSpeed, 1, 10) * DeltaTime;
    auto Soft = [](float V) { return FMath::Sign(V) * FMath::Pow(FMath::Abs(V), 1.6f); };
    AddControllerYawInput(DX * 1.1f + Soft(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)) * LookStep);
    AddControllerPitchInput(-DY * 1.1f - Soft(Settings->LookUp(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY))) * LookStep * 0.7f);

    const FRotator Facing(0.0, GetControlRotation().Yaw, 0.0);
    const float Ahead = (PC->IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (PC->IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f) + PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const float Across = (PC->IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (PC->IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f) + PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    AddMovementInput(Facing.RotateVector(FVector::ForwardVector), FMath::Abs(Ahead) > 0.15f ? Ahead : 0.0f);
    AddMovementInput(Facing.RotateVector(FVector::RightVector), FMath::Abs(Across) > 0.15f ? Across : 0.0f);
    if (WalkSeconds > 0.0f)
    {
        WalkSeconds -= DeltaTime;
        const FVector To = (WalkTarget - GetActorLocation()).GetSafeNormal2D();
        AddMovementInput(To, 1.0f);
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), To.Rotation(), DeltaTime, 4.0f));
    }
    const bool bRun = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > 0.3f;
    GetCharacterMovement()->MaxWalkSpeed = bRun || WalkSeconds > 0.0f ? 450.0f : 300.0f;

    // A light step bob, scaled by real movement.
    const float Speed = GetVelocity().Size2D();
    const int32 StepBefore = FMath::FloorToInt(StepPhase / UE_PI);
    StepPhase += DeltaTime * Speed * 0.021f;
    if (FMath::FloorToInt(StepPhase / UE_PI) != StepBefore && GetCharacterMovement()->IsMovingOnGround())
    {
        if (Ship) { Ship->PlayStep(); }
    }
    Eyes->SetRelativeLocation(FVector(0.0, 0.0, 75.0 + FMath::Sin(StepPhase * 2.0f) * 1.3f * FMath::Min(1.0f, Speed / 300.0f)));

    const bool bUse = PC->IsInputKeyDown(EKeys::F) || PC->IsInputKeyDown(EKeys::E) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
    const bool bTapped = PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
    const bool bUseNow = !bUseWasDown && (bUse || bTapped);
    bUseWasDown = bUse;
    if (bUseNow && IsNearLadder())
    {
        TeleportTo(GetActorLocation().Z > 0.0 ? LadderBottom : LadderTop, GetActorRotation());
    }
    else if (bUseNow && IsNearHelm())
    {
        Ship->TakeHelm(); // destroys this character
    }
}
