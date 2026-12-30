// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// NOTE: Authored for Unreal Engine 5.9 — awaiting UBT verification on Windows UE 5.9 workstation.

#include "SpacewarShipPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarShipSystemsComponent.h"

ASpacewarShipPawn::ASpacewarShipPawn()
{
    PrimaryActorTick.bCanEverTick = false;

    HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
    SetRootComponent(HullMesh);

    CockpitCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CockpitCamera"));
    CockpitCamera->SetupAttachment(HullMesh);
    CockpitCamera->SetRelativeLocation(FVector(260.0f, 0.0f, 110.0f));
    CockpitCamera->bUsePawnControlRotation = false;

    ExternalSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ExternalSpringArm"));
    ExternalSpringArm->SetupAttachment(HullMesh);
    ExternalSpringArm->TargetArmLength = 1400.0f;
    ExternalSpringArm->bEnableCameraLag = true;
    ExternalSpringArm->CameraLagSpeed = 6.0f;
    ExternalSpringArm->bDoCollisionTest = true;

    ExternalCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ExternalCamera"));
    ExternalCamera->SetupAttachment(ExternalSpringArm, USpringArmComponent::SocketName);

    FlightComponent = CreateDefaultSubobject<USpacewarFlightComponent>(TEXT("FlightComponent"));
    ShipSystemsComponent = CreateDefaultSubobject<USpacewarShipSystemsComponent>(TEXT("ShipSystemsComponent"));

    SetCameraMode(ESpacewarCameraMode::FirstPersonCockpit);
}

void ASpacewarShipPawn::BeginPlay()
{
    Super::BeginPlay();
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (ULocalPlayer* LP = PC->GetLocalPlayer())
        {
            if (UEnhancedInputLocalPlayerSubsystem* InputSys = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                if (FlightMappingContext)
                {
                    InputSys->AddMappingContext(FlightMappingContext, 0);
                }
            }
        }
    }
}

void ASpacewarShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        if (MoveThrottleAction)
        {
            EIC->BindAction(MoveThrottleAction, ETriggerEvent::Triggered, this, &ASpacewarShipPawn::HandleMoveThrottle);
            EIC->BindAction(MoveThrottleAction, ETriggerEvent::Completed, this, &ASpacewarShipPawn::HandleMoveThrottle);
        }
        if (LookTorqueAction)
        {
            EIC->BindAction(LookTorqueAction, ETriggerEvent::Triggered, this, &ASpacewarShipPawn::HandleLookTorque);
            EIC->BindAction(LookTorqueAction, ETriggerEvent::Completed, this, &ASpacewarShipPawn::HandleLookTorque);
        }
        if (ToggleCameraAction)
        {
            EIC->BindAction(ToggleCameraAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleToggleCamera);
        }
        if (ToggleFlightAssistAction)
        {
            EIC->BindAction(ToggleFlightAssistAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleToggleAssist);
        }
    }
}

void ASpacewarShipPawn::ToggleCameraMode()
{
    SetCameraMode(ActiveCameraMode == ESpacewarCameraMode::FirstPersonCockpit
        ? ESpacewarCameraMode::ThirdPersonExternal
        : ESpacewarCameraMode::FirstPersonCockpit);
}

void ASpacewarShipPawn::SetCameraMode(ESpacewarCameraMode NewMode)
{
    // Switching cameras strictly toggles active camera components;
    // FlightComponent state (velocity, orientation, momentum) is untouched.
    ActiveCameraMode = NewMode;
    const bool bFirstPerson = (NewMode == ESpacewarCameraMode::FirstPersonCockpit);
    CockpitCamera->SetActive(bFirstPerson);
    ExternalCamera->SetActive(!bFirstPerson);
}

void ASpacewarShipPawn::HandleMoveThrottle(const FInputActionValue& Value)
{
    FlightComponent->SetLinearThrottle(Value.Get<FVector>());
}

void ASpacewarShipPawn::HandleLookTorque(const FInputActionValue& Value)
{
    FlightComponent->SetAngularInput(Value.Get<FVector>());
}

void ASpacewarShipPawn::HandleToggleCamera()
{
    ToggleCameraMode();
}

void ASpacewarShipPawn::HandleToggleAssist()
{
    FlightComponent->ToggleFlightAssist();
}
