// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCrewCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Spacewar.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarInteriorActor.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"

namespace
{
constexpr float kCrewCapsuleRadiusCm = 32.0f;
constexpr float kCrewCapsuleHalfHeightCm = 88.0f;
constexpr float kCrewCameraOffsetZCm = 68.0f; // Eye height 156 cm above deck floor
constexpr int32 kCrewInputMappingPriority = 10;
} // namespace

ASpacewarCrewCharacter::ASpacewarCrewCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->InitCapsuleSize(kCrewCapsuleRadiusCm, kCrewCapsuleHalfHeightCm);
        Capsule->SetUsingAbsoluteScale(true);
        Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    }

    if (USkeletalMeshComponent* CharMesh = GetMesh())
    {
        CharMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    // Disable world-gravity CharacterMovement solver so 6-DOF ship flight, roll, and origin shifts
    // never fight or eject the character; walking runs deterministically in the ship's local frame.
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->GravityScale = 0.0f;
        MoveComp->DefaultLandMovementMode = MOVE_None;
        MoveComp->SetMovementMode(MOVE_None);
        MoveComp->bEnablePhysicsInteraction = false;
        MoveComp->SetComponentTickEnabled(false);
    }

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, kCrewCameraOffsetZCm));
    FirstPersonCamera->bUsePawnControlRotation = false;

    SuitHelmetLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SuitHelmetLight"));
    SuitHelmetLight->SetupAttachment(FirstPersonCamera);
    SuitHelmetLight->SetRelativeLocation(FVector(16.0f, 0.0f, 8.0f));
    SuitHelmetLight->SetAttenuationRadius(450.0f);
    SuitHelmetLight->SetLightColor(FLinearColor(0.84f, 0.92f, 0.98f));
    SuitHelmetLight->SetIntensity(0.0f);
}

void ASpacewarCrewCharacter::BeginPlay()
{
    Super::BeginPlay();
    EnsureRuntimeInputAssets();

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        ApplyInputContextToController(PC, true);
    }
}

void ASpacewarCrewCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!bActiveInInterior)
    {
        return;
    }

    if (!PendingMoveInput.IsNearlyZero())
    {
        ApplyLocalMovement(PendingMoveInput, DeltaTime);
    }
    else
    {
        SyncRelativeTransformToInterior();
    }

    RefreshFocusedInteractable();
}

void ASpacewarCrewCharacter::EnsureRuntimeInputAssets()
{
    if (!MoveAction)
    {
        MoveAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewMove"));
        MoveAction->ValueType = EInputActionValueType::Axis2D;
    }
    if (!LookAction)
    {
        LookAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewLook"));
        LookAction->ValueType = EInputActionValueType::Axis2D;
    }
    if (!InteractAction)
    {
        InteractAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewInteract"));
        InteractAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!IsolateAction)
    {
        IsolateAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewIsolate"));
        IsolateAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!RepairAction)
    {
        RepairAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewRepair"));
        RepairAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!ReturnToSeatAction)
    {
        ReturnToSeatAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewReturnToSeat"));
        ReturnToSeatAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!HelmetLightAction)
    {
        HelmetLightAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarCrewHelmetLight"));
        HelmetLightAction->ValueType = EInputActionValueType::Boolean;
    }

    if (!CrewMappingContext && !RuntimeCrewMappingContext)
    {
        RuntimeCrewMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_SpacewarCrewRuntime"));

        // W/S = Forward/Back (+X/-X)
        RuntimeCrewMappingContext->MapKey(MoveAction, EKeys::W);
        {
            FEnhancedActionKeyMapping& BackMap = RuntimeCrewMappingContext->MapKey(MoveAction, EKeys::S);
            BackMap.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeCrewMappingContext));
        }

        // D/A = Strafe Right/Left (+Y/-Y)
        {
            FEnhancedActionKeyMapping& RightMap = RuntimeCrewMappingContext->MapKey(MoveAction, EKeys::D);
            UInputModifierSwizzleAxis* SwizR = NewObject<UInputModifierSwizzleAxis>(RuntimeCrewMappingContext);
            SwizR->Order = EInputAxisSwizzle::YXZ;
            RightMap.Modifiers.Add(SwizR);

            FEnhancedActionKeyMapping& LeftMap = RuntimeCrewMappingContext->MapKey(MoveAction, EKeys::A);
            UInputModifierSwizzleAxis* SwizL = NewObject<UInputModifierSwizzleAxis>(RuntimeCrewMappingContext);
            SwizL->Order = EInputAxisSwizzle::YXZ;
            LeftMap.Modifiers.Add(SwizL);
            LeftMap.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeCrewMappingContext));
        }

        // Mouse look & context interactions
        RuntimeCrewMappingContext->MapKey(LookAction, EKeys::Mouse2D);
        RuntimeCrewMappingContext->MapKey(InteractAction, EKeys::E);
        RuntimeCrewMappingContext->MapKey(IsolateAction, EKeys::I);
        RuntimeCrewMappingContext->MapKey(RepairAction, EKeys::R);
        RuntimeCrewMappingContext->MapKey(ReturnToSeatAction, EKeys::F);
        RuntimeCrewMappingContext->MapKey(HelmetLightAction, EKeys::L);
    }
}

void ASpacewarCrewCharacter::ApplyInputContextToController(APlayerController* PC, bool bAdd)
{
    if (!PC)
    {
        return;
    }

    EnsureRuntimeInputAssets();
    UInputMappingContext* ActiveIMC = CrewMappingContext ? CrewMappingContext.Get() : RuntimeCrewMappingContext.Get();
    if (!ActiveIMC)
    {
        return;
    }

    if (ULocalPlayer* LP = PC->GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* InputSys = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            if (bAdd)
            {
                InputSys->AddMappingContext(ActiveIMC, kCrewInputMappingPriority);
            }
            else
            {
                InputSys->RemoveMappingContext(ActiveIMC);
            }
        }
    }
}

void ASpacewarCrewCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    EnsureRuntimeInputAssets();

    if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        if (MoveAction)
        {
            EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASpacewarCrewCharacter::HandleMove);
            EIC->BindAction(MoveAction, ETriggerEvent::Completed, this, &ASpacewarCrewCharacter::HandleMove);
            EIC->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ASpacewarCrewCharacter::HandleMove);
        }
        if (LookAction)
        {
            EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASpacewarCrewCharacter::HandleLook);
        }
        if (InteractAction)
        {
            EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ASpacewarCrewCharacter::HandleInteract);
        }
        if (IsolateAction)
        {
            EIC->BindAction(IsolateAction, ETriggerEvent::Started, this, &ASpacewarCrewCharacter::HandleIsolate);
        }
        if (RepairAction)
        {
            EIC->BindAction(RepairAction, ETriggerEvent::Started, this, &ASpacewarCrewCharacter::HandleRepair);
        }
        if (ReturnToSeatAction)
        {
            EIC->BindAction(ReturnToSeatAction, ETriggerEvent::Started, this, &ASpacewarCrewCharacter::HandleReturnToSeat);
        }
        if (HelmetLightAction)
        {
            EIC->BindAction(HelmetLightAction, ETriggerEvent::Started, this, &ASpacewarCrewCharacter::HandleToggleHelmetLight);
        }
    }

    // Preserve 1-4 compartment quick-navigation shortcuts while on foot (respecting open bulkhead paths).
    PlayerInputComponent->BindKey(EKeys::One,   IE_Pressed, this, &ASpacewarCrewCharacter::HandleSelectCompartment0);
    PlayerInputComponent->BindKey(EKeys::Two,   IE_Pressed, this, &ASpacewarCrewCharacter::HandleSelectCompartment1);
    PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASpacewarCrewCharacter::HandleSelectCompartment2);
    PlayerInputComponent->BindKey(EKeys::Four,  IE_Pressed, this, &ASpacewarCrewCharacter::HandleSelectCompartment3);
}

void ASpacewarCrewCharacter::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);

    if (APlayerController* PC = Cast<APlayerController>(NewController))
    {
        ApplyInputContextToController(PC, true);
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
    }
}

void ASpacewarCrewCharacter::UnPossessed()
{
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        ApplyInputContextToController(PC, false);
    }

    PendingMoveInput = FVector2D::ZeroVector;
    Super::UnPossessed();
}

bool ASpacewarCrewCharacter::EnterInteriorFromShip(
    ASpacewarShipPawn* InShip,
    ASpacewarInteriorActor* InInterior,
    APlayerController* InPlayerController,
    bool bHoldAttitude)
{
    if (!InShip || !InInterior || !InShip->InteriorComponent || !InShip->FlightComponent)
    {
        return false;
    }

    InInterior->BuildInteriorGeometry();
    if (InInterior->GetAttachedShip() != InShip)
    {
        InInterior->AttachToShip(InShip);
    }

    // Transition simulation state from Piloting -> OnFootInterior if not already on foot.
    // Never modifies FlightState velocity, position, orientation, or propellant.
    if (InShip->InteriorComponent->GetControlMode() == ESpacewarControlMode::Piloting)
    {
        if (!InShip->InteriorComponent->ExitPilotSeat(InShip->FlightComponent, bHoldAttitude))
        {
            return false;
        }
    }

    // Clear any stale held manual stick input without touching FlightState velocity or orbit.
    InShip->FlightComponent->SetLinearThrottle(FVector::ZeroVector);
    InShip->FlightComponent->SetAngularInput(FVector::ZeroVector);

    OwningShip = InShip;
    InteriorActor = InInterior;

    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetUsingAbsoluteScale(true);
    }
    SetActorScale3D(FVector::OneVector);

    const FAttachmentTransformRules AttachRules(
        EAttachmentRule::KeepRelative,
        EAttachmentRule::KeepRelative,
        EAttachmentRule::KeepWorld,
        false);
    AttachToActor(InInterior, AttachRules);
    AddTickPrerequisiteActor(InInterior);

    const ESpacewarCompartment StartComp = InShip->InteriorComponent->GetCurrentCompartment();
    ShipLocalPositionCm = InInterior->GetCompartmentSpawnLocalPosition(StartComp);
    LocalYawDeg = 0.0f;
    LocalPitchDeg = 0.0f;
    PendingMoveInput = FVector2D::ZeroVector;
    bActiveInInterior = true;

    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);
    SyncRelativeTransformToInterior();

    // Hide the ship's placeholder exterior cone mesh while walking inside the cabin so it never clips into Engineering.
    if (bHideShipPlaceholderHullOnFoot && InShip->HullMesh && InShip->HullMesh->IsVisible())
    {
        InShip->HullMesh->SetVisibility(false, false);
        bHidShipHullMesh = true;
    }

    if (InPlayerController)
    {
        InPlayerController->Possess(this);
        if (FirstPersonCamera)
        {
            FirstPersonCamera->SetActive(true);
        }
    }

    RefreshFocusedInteractable();
    LastInteractionStatus = FString::Printf(
        TEXT("Exited pilot seat into %s (flight velocity preserved)"),
        UTF8_TO_TCHAR(SpacewarCore::InteriorSimulation::CompartmentName(static_cast<SpacewarCore::CompartmentId>(StartComp))));

    UE_LOG(LogSpacewar, Log, TEXT("ASpacewarCrewCharacter entered MV Kestrel-7 interior at %s"), *ShipLocalPositionCm.ToCompactString());
    return true;
}

bool ASpacewarCrewCharacter::RequestReturnToPilotSeat(bool bForceMoveToCockpit)
{
    ASpacewarShipPawn* Ship = OwningShip.Get();
    if (!Ship || !Ship->InteriorComponent || !Ship->FlightComponent)
    {
        return false;
    }

    SyncCompartmentWithSimulation();

    if (Ship->InteriorComponent->GetCurrentCompartment() != ESpacewarCompartment::Cockpit)
    {
        if (!bForceMoveToCockpit || !Ship->InteriorComponent->MoveToCompartment(ESpacewarCompartment::Cockpit))
        {
            LastInteractionStatus = TEXT("Return to Flight Deck (Cockpit) to re-enter pilot seat");
            return false;
        }
        if (ASpacewarInteriorActor* Interior = InteriorActor.Get())
        {
            ShipLocalPositionCm = Interior->GetCompartmentSpawnLocalPosition(ESpacewarCompartment::Cockpit);
            SyncRelativeTransformToInterior();
        }
    }

    // Preserves FlightComponent velocity, orbit, orientation, and propellant identically.
    if (!Ship->InteriorComponent->EnterPilotSeat(Ship->FlightComponent))
    {
        LastInteractionStatus = TEXT("Unable to re-enter pilot seat");
        return false;
    }

    if (bHidShipHullMesh && Ship->HullMesh)
    {
        Ship->HullMesh->SetVisibility(true, false);
        bHidShipHullMesh = false;
    }

    APlayerController* PC = Cast<APlayerController>(GetController());
    PendingMoveInput = FVector2D::ZeroVector;
    bActiveInInterior = false;
    SetActorHiddenInGame(true);
    SetActorTickEnabled(false);

    if (PC)
    {
        ApplyInputContextToController(PC, false);
        PC->Possess(Ship);
    }

    LastInteractionStatus = TEXT("Seated at MV Kestrel-7 helm");
    OnReturnedToPilotSeat.Broadcast(this, Ship);
    UE_LOG(LogSpacewar, Log, TEXT("ASpacewarCrewCharacter returned control to ASpacewarShipPawn (velocity preserved)."));
    return true;
}

void ASpacewarCrewCharacter::ApplyLocalMovement(FVector2D ForwardRightInput, float DeltaTime)
{
    if (DeltaTime <= 0.0f)
    {
        return;
    }

    const FVector2D ClampedInput = ForwardRightInput.GetClampedToMaxSize(1.0);
    if (ClampedInput.IsNearlyZero())
    {
        return;
    }

    const double YawRad = static_cast<double>(FMath::DegreesToRadians(LocalYawDeg));
    const double CosY = FMath::Cos(YawRad);
    const double SinY = FMath::Sin(YawRad);

    // UE ship-local axes: +X forward, +Y right (FRotator(0, Yaw, 0) basis).
    const FVector LocalForward(CosY, SinY, 0.0);
    const FVector LocalRight(-SinY, CosY, 0.0);

    const double StepDistCm = static_cast<double>(WalkSpeedCmPerSec) * static_cast<double>(FMath::Min(DeltaTime, 0.25f));
    const FVector DesiredPos = ShipLocalPositionCm + (LocalForward * ClampedInput.X + LocalRight * ClampedInput.Y) * StepDistCm;

    if (ASpacewarInteriorActor* Interior = InteriorActor.Get())
    {
        ShipLocalPositionCm = Interior->ResolveWalkableLocalPosition(ShipLocalPositionCm, DesiredPos, kCrewCapsuleRadiusCm);
    }
    else
    {
        ShipLocalPositionCm = FVector(DesiredPos.X, DesiredPos.Y, 0.0);
    }

    SyncRelativeTransformToInterior();
    SyncCompartmentWithSimulation();
}

void ASpacewarCrewCharacter::ApplyLocalLookDelta(FVector2D YawPitchDeltaDeg)
{
    SetLocalLookAngles(
        LocalYawDeg + static_cast<float>(YawPitchDeltaDeg.X),
        LocalPitchDeg + static_cast<float>(YawPitchDeltaDeg.Y));
}

void ASpacewarCrewCharacter::SetLocalLookAngles(float InYawDeg, float InPitchDeg)
{
    LocalYawDeg = FMath::UnwindDegrees(InYawDeg);
    LocalPitchDeg = FMath::Clamp(InPitchDeg, -80.0f, 80.0f);
    SyncRelativeTransformToInterior();
    RefreshFocusedInteractable();
}

bool ASpacewarCrewCharacter::TeleportToCompartment(ESpacewarCompartment TargetCompartment)
{
    ASpacewarShipPawn* Ship = OwningShip.Get();
    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    if (!Ship || !Ship->InteriorComponent || !Interior)
    {
        return false;
    }

    if (!Ship->InteriorComponent->MoveToCompartment(TargetCompartment))
    {
        LastInteractionStatus = TEXT("Bulkhead closed — open connecting doors to enter compartment");
        return false;
    }

    ShipLocalPositionCm = Interior->GetCompartmentSpawnLocalPosition(TargetCompartment);
    SyncRelativeTransformToInterior();
    RefreshFocusedInteractable();
    LastInteractionStatus = FString::Printf(
        TEXT("Moved to %s"),
        UTF8_TO_TCHAR(SpacewarCore::InteriorSimulation::CompartmentName(static_cast<SpacewarCore::CompartmentId>(TargetCompartment))));
    return true;
}

void ASpacewarCrewCharacter::SyncRelativeTransformToInterior()
{
    const FVector RelLoc(ShipLocalPositionCm.X, ShipLocalPositionCm.Y, kCrewCapsuleHalfHeightCm);
    SetActorRelativeLocation(RelLoc, false);
    SetActorRelativeRotation(FRotator(0.0f, LocalYawDeg, 0.0f));
    SetActorScale3D(FVector::OneVector);

    if (FirstPersonCamera)
    {
        FirstPersonCamera->SetRelativeRotation(FRotator(LocalPitchDeg, 0.0f, 0.0f));
    }
}

void ASpacewarCrewCharacter::SyncCompartmentWithSimulation()
{
    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    ASpacewarShipPawn* Ship = OwningShip.Get();
    if (!Interior || !Ship || !Ship->InteriorComponent)
    {
        return;
    }

    const ESpacewarCompartment SpatialComp = Interior->GetCompartmentAtLocalPosition(ShipLocalPositionCm);
    if (Ship->InteriorComponent->GetCurrentCompartment() != SpatialComp)
    {
        Ship->InteriorComponent->MoveToCompartment(SpatialComp);
    }
}

ESpacewarCompartment ASpacewarCrewCharacter::GetCurrentCompartment() const
{
    if (const ASpacewarInteriorActor* Interior = InteriorActor.Get())
    {
        return Interior->GetCompartmentAtLocalPosition(ShipLocalPositionCm);
    }
    if (const ASpacewarShipPawn* Ship = OwningShip.Get())
    {
        if (Ship->InteriorComponent)
        {
            return Ship->InteriorComponent->GetCurrentCompartment();
        }
    }
    return ESpacewarCompartment::Cockpit;
}

FString ASpacewarCrewCharacter::BuildStationActionPrompt(const FSpacewarInteriorStationPoint& Station) const
{
    if (Station.bIsPilotSeat)
    {
        return TEXT("[E] Re-enter Pilot Seat");
    }

    const ASpacewarShipPawn* Ship = OwningShip.Get();
    USpacewarShipSystemsComponent* ShipSys = Ship ? Ship->ShipSystemsComponent.Get() : nullptr;

    if (Station.bIsPartsLocker)
    {
        const int32 Parts = ShipSys ? ShipSys->SpareParts : 0;
        return FString::Printf(TEXT("[E] Inspect Spare Parts Locker (%d parts)"), Parts);
    }

    if (ShipSys)
    {
        if (const SpacewarCore::ShipComponent* Comp = ShipSys->GetMutableManager().FindByType(Station.GetLinkedComponentType()))
        {
            const int32 Pct = FMath::RoundToInt32(Comp->health * 100.0);
            if (!Comp->bDiagnosed)
            {
                return FString::Printf(TEXT("[E] Diagnose %s (%d%%)"), *Station.StationName, Pct);
            }
            if (Comp->health < 0.999)
            {
                if (Comp->bRequiresIsolationForRepair && !Comp->bIsolated)
                {
                    return FString::Printf(TEXT("[E] Isolate %s for Repair (%d%%)"), *Station.StationName, Pct);
                }
                return FString::Printf(TEXT("[E] Repair %s (%d%% | Parts: %d)"), *Station.StationName, Pct, ShipSys->SpareParts);
            }
            if (Comp->bIsolated)
            {
                return FString::Printf(TEXT("[E] Re-enable %s"), *Station.StationName);
            }
            return FString::Printf(TEXT("[E] Inspect %s (Nominal %d%% | [I] Isolate)"), *Station.StationName, Pct);
        }
    }

    return FString::Printf(TEXT("[E] Interact: %s"), *Station.StationName);
}

FSpacewarInteractTarget ASpacewarCrewCharacter::RefreshFocusedInteractable()
{
    FocusedTarget = FSpacewarInteractTarget{};

    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    if (!Interior)
    {
        return FocusedTarget;
    }

    const ESpacewarCompartment CurrentComp = GetCurrentCompartment();
    const FVector EyeLocal = ShipLocalPositionCm + FVector(0.0, 0.0, kCrewCapsuleHalfHeightCm + kCrewCameraOffsetZCm);
    const FVector LookDir = FRotator(LocalPitchDeg, LocalYawDeg, 0.0f).Vector().GetSafeNormal();

    float BestScore = -1.0e9f;

    // 1. Evaluate bulkhead doors adjoining the player's current compartment.
    for (const FSpacewarBulkheadDoorVisual& Door : Interior->GetBulkheadDoors())
    {
        if (Door.CompartmentA != CurrentComp && Door.CompartmentB != CurrentComp)
        {
            continue;
        }

        const FVector DoorAnchor(Door.LocalXCm, 0.0, 125.0);
        const FVector ToDoor = DoorAnchor - EyeLocal;
        const float Dist = static_cast<float>(ToDoor.Size());
        if (Dist > MaxInteractDistanceCm)
        {
            continue;
        }

        const float Alignment = (Dist > 1.0f) ? static_cast<float>(FVector::DotProduct(LookDir, ToDoor / Dist)) : 1.0f;
        if (Alignment < 0.58f)
        {
            continue;
        }

        const float Score = Alignment * 2.0f - (Dist / FMath::Max(1.0f, MaxInteractDistanceCm)) * 0.75f;
        if (Score > BestScore)
        {
            BestScore = Score;
            FocusedTarget.TargetType = ESpacewarInteractTargetType::BulkheadDoor;
            FocusedTarget.TargetId = Door.DoorId;
            FocusedTarget.DisplayName = Door.DoorName;
            FocusedTarget.LocalLocationCm = DoorAnchor;
            FocusedTarget.DistanceCm = Dist;

            const bool bOpen = Interior->IsDoorOpen(Door.DoorId);
            if (Door.bLocked)
            {
                FocusedTarget.ActionPrompt = FString::Printf(TEXT("%s [LOCKED]"), *Door.DoorName);
            }
            else if (!bOpen && Door.bPressureMismatch)
            {
                FocusedTarget.ActionPrompt = FString::Printf(TEXT("%s [PRESSURE INTERLOCK]"), *Door.DoorName);
            }
            else
            {
                FocusedTarget.ActionPrompt = FString::Printf(TEXT("[E] %s %s"), bOpen ? TEXT("Close") : TEXT("Open"), *Door.DoorName);
            }
        }
    }

    // 2. Evaluate physical stations inside the player's current compartment.
    for (const FSpacewarInteriorStationPoint& Station : Interior->GetStationPoints())
    {
        if (Station.Compartment != CurrentComp)
        {
            continue;
        }

        const float MaxRange = FMath::Min(MaxInteractDistanceCm, Station.InteractionRadiusCm);
        const FVector ToStation = Station.LocalLocationCm - EyeLocal;
        const float Dist = static_cast<float>(ToStation.Size());
        if (Dist > MaxRange)
        {
            continue;
        }

        const float Alignment = (Dist > 1.0f) ? static_cast<float>(FVector::DotProduct(LookDir, ToStation / Dist)) : 1.0f;
        if (Alignment < 0.58f)
        {
            continue;
        }

        const float Score = Alignment * 2.0f - (Dist / FMath::Max(1.0f, MaxRange)) * 0.75f;
        if (Score > BestScore)
        {
            BestScore = Score;
            if (Station.bIsPilotSeat)
            {
                FocusedTarget.TargetType = ESpacewarInteractTargetType::PilotSeat;
            }
            else if (Station.bIsPartsLocker)
            {
                FocusedTarget.TargetType = ESpacewarInteractTargetType::PartsLocker;
            }
            else
            {
                FocusedTarget.TargetType = ESpacewarInteractTargetType::SystemStation;
            }
            FocusedTarget.TargetId = Station.StationId;
            FocusedTarget.DisplayName = Station.StationName;
            FocusedTarget.LocalLocationCm = Station.LocalLocationCm;
            FocusedTarget.DistanceCm = Dist;
            FocusedTarget.ActionPrompt = BuildStationActionPrompt(Station);
        }
    }

    return FocusedTarget;
}

bool ASpacewarCrewCharacter::TriggerInteract()
{
    RefreshFocusedInteractable();
    if (!FocusedTarget.IsValid())
    {
        LastInteractionStatus = TEXT("No station or bulkhead in reach");
        return false;
    }

    switch (FocusedTarget.TargetType)
    {
    case ESpacewarInteractTargetType::BulkheadDoor:
        return InteractWithDoor(FocusedTarget.TargetId, false);
    case ESpacewarInteractTargetType::PilotSeat:
        return RequestReturnToPilotSeat(false);
    case ESpacewarInteractTargetType::PartsLocker:
    case ESpacewarInteractTargetType::SystemStation:
        return InteractWithStation(FocusedTarget.TargetId);
    default:
        return false;
    }
}

bool ASpacewarCrewCharacter::InteractWithDoor(int32 DoorId, bool bOverridePressureSafety)
{
    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    if (!Interior)
    {
        return false;
    }

    const bool bToggled = Interior->ToggleDoor(DoorId, bOverridePressureSafety);
    const bool bNowOpen = Interior->IsDoorOpen(DoorId);
    if (bToggled)
    {
        LastInteractionStatus = FString::Printf(TEXT("Bulkhead Door #%d %s"), DoorId, bNowOpen ? TEXT("OPENED") : TEXT("CLOSED"));
    }
    else
    {
        LastInteractionStatus = FString::Printf(TEXT("Bulkhead Door #%d blocked (locked or pressure mismatch)"), DoorId);
    }

    RefreshFocusedInteractable();
    OnInteractionExecuted.Broadcast(FocusedTarget, LastInteractionStatus);
    return bToggled;
}

bool ASpacewarCrewCharacter::InteractWithStation(int32 StationId)
{
    ASpacewarShipPawn* Ship = OwningShip.Get();
    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    if (!Ship || !Ship->InteriorComponent || !Ship->ShipSystemsComponent || !Interior)
    {
        return false;
    }

    SyncCompartmentWithSimulation();

    FSpacewarInteriorStationPoint Station;
    if (!Interior->FindStationById(StationId, Station))
    {
        return false;
    }

    if (Station.bIsPilotSeat)
    {
        return RequestReturnToPilotSeat(false);
    }

    if (Station.bIsPartsLocker)
    {
        LastInteractionStatus = FString::Printf(TEXT("Spare Parts Locker: %d parts available"), Ship->ShipSystemsComponent->SpareParts);
        OnInteractionExecuted.Broadcast(FocusedTarget, LastInteractionStatus);
        return true;
    }

    SpacewarCore::ShipComponent* Comp = Ship->ShipSystemsComponent->GetMutableManager().FindByType(Station.GetLinkedComponentType());
    if (!Comp)
    {
        return false;
    }

    bool bSuccess = false;
    if (!Comp->bDiagnosed)
    {
        bSuccess = Ship->InteriorComponent->DiagnoseStation(StationId, Ship->ShipSystemsComponent);
        LastInteractionStatus = bSuccess
            ? FString::Printf(TEXT("Diagnosed %s: %.0f%% health%s"), *Station.StationName, Comp->health * 100.0,
                Comp->bRequiresIsolationForRepair ? TEXT(" (requires isolation)") : TEXT(""))
            : FString::Printf(TEXT("Cannot diagnose %s from current compartment"), *Station.StationName);
    }
    else if (Comp->health < 0.999)
    {
        if (Comp->bRequiresIsolationForRepair && !Comp->bIsolated)
        {
            bSuccess = Ship->InteriorComponent->IsolateStation(StationId, true, Ship->ShipSystemsComponent);
            LastInteractionStatus = bSuccess
                ? FString::Printf(TEXT("Isolated %s for safe repair"), *Station.StationName)
                : FString::Printf(TEXT("Failed to isolate %s"), *Station.StationName);
        }
        else
        {
            bSuccess = Ship->InteriorComponent->RepairStation(StationId, Ship->ShipSystemsComponent, DefaultRepairStepAmount);
            LastInteractionStatus = bSuccess
                ? FString::Printf(TEXT("Repaired %s -> %.0f%% (Parts left: %d)"), *Station.StationName, Comp->health * 100.0, Ship->ShipSystemsComponent->SpareParts)
                : FString::Printf(TEXT("Cannot repair %s (check isolation or spare parts)"), *Station.StationName);
        }
    }
    else if (Comp->bIsolated)
    {
        bSuccess = Ship->InteriorComponent->IsolateStation(StationId, false, Ship->ShipSystemsComponent);
        LastInteractionStatus = bSuccess
            ? FString::Printf(TEXT("Re-enabled %s — system online"), *Station.StationName)
            : FString::Printf(TEXT("Failed to re-enable %s"), *Station.StationName);
    }
    else
    {
        bSuccess = true;
        LastInteractionStatus = FString::Printf(TEXT("%s nominal (%.0f%%)"), *Station.StationName, Comp->health * 100.0);
    }

    Interior->UpdateStationStatusVisuals();
    Interior->UpdateLightingFromShipSystems(0.0f);
    RefreshFocusedInteractable();
    OnInteractionExecuted.Broadcast(FocusedTarget, LastInteractionStatus);
    return bSuccess;
}

bool ASpacewarCrewCharacter::DiagnoseFocusedStation()
{
    RefreshFocusedInteractable();
    ASpacewarShipPawn* Ship = OwningShip.Get();
    if (!Ship || !Ship->InteriorComponent || !Ship->ShipSystemsComponent ||
        FocusedTarget.TargetType != ESpacewarInteractTargetType::SystemStation)
    {
        return false;
    }

    const bool bOk = Ship->InteriorComponent->DiagnoseStation(FocusedTarget.TargetId, Ship->ShipSystemsComponent);
    LastInteractionStatus = bOk
        ? FString::Printf(TEXT("Diagnosed %s"), *FocusedTarget.DisplayName)
        : FString::Printf(TEXT("Failed to diagnose %s"), *FocusedTarget.DisplayName);
    RefreshFocusedInteractable();
    OnInteractionExecuted.Broadcast(FocusedTarget, LastInteractionStatus);
    return bOk;
}

bool ASpacewarCrewCharacter::ToggleIsolateFocusedStation()
{
    RefreshFocusedInteractable();
    ASpacewarShipPawn* Ship = OwningShip.Get();
    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    if (!Ship || !Ship->InteriorComponent || !Ship->ShipSystemsComponent || !Interior ||
        FocusedTarget.TargetType != ESpacewarInteractTargetType::SystemStation)
    {
        return false;
    }

    FSpacewarInteriorStationPoint Station;
    if (!Interior->FindStationById(FocusedTarget.TargetId, Station))
    {
        return false;
    }

    const SpacewarCore::ShipComponent* Comp = Ship->ShipSystemsComponent->GetMutableManager().FindByType(Station.GetLinkedComponentType());
    if (!Comp)
    {
        return false;
    }

    const bool bNewIsolated = !Comp->bIsolated;
    const bool bOk = Ship->InteriorComponent->IsolateStation(FocusedTarget.TargetId, bNewIsolated, Ship->ShipSystemsComponent);
    LastInteractionStatus = bOk
        ? FString::Printf(TEXT("%s %s"), bNewIsolated ? TEXT("Isolated") : TEXT("Re-enabled"), *Station.StationName)
        : FString::Printf(TEXT("Failed to toggle isolation on %s"), *Station.StationName);
    Interior->UpdateStationStatusVisuals();
    Interior->UpdateLightingFromShipSystems(0.0f);
    RefreshFocusedInteractable();
    OnInteractionExecuted.Broadcast(FocusedTarget, LastInteractionStatus);
    return bOk;
}

bool ASpacewarCrewCharacter::RepairFocusedStation(double InRepairAmount)
{
    RefreshFocusedInteractable();
    ASpacewarShipPawn* Ship = OwningShip.Get();
    ASpacewarInteriorActor* Interior = InteriorActor.Get();
    if (!Ship || !Ship->InteriorComponent || !Ship->ShipSystemsComponent || !Interior ||
        FocusedTarget.TargetType != ESpacewarInteractTargetType::SystemStation)
    {
        return false;
    }

    const bool bOk = Ship->InteriorComponent->RepairStation(FocusedTarget.TargetId, Ship->ShipSystemsComponent, InRepairAmount);
    LastInteractionStatus = bOk
        ? FString::Printf(TEXT("Repaired %s (Parts left: %d)"), *FocusedTarget.DisplayName, Ship->ShipSystemsComponent->SpareParts)
        : FString::Printf(TEXT("Repair blocked on %s (isolate high-voltage units first or check parts)"), *FocusedTarget.DisplayName);
    Interior->UpdateStationStatusVisuals();
    Interior->UpdateLightingFromShipSystems(0.0f);
    RefreshFocusedInteractable();
    OnInteractionExecuted.Broadcast(FocusedTarget, LastInteractionStatus);
    return bOk;
}

void ASpacewarCrewCharacter::ToggleHelmetLight()
{
    bHelmetLightEnabled = !bHelmetLightEnabled;
    if (SuitHelmetLight)
    {
        SuitHelmetLight->SetIntensity(bHelmetLightEnabled ? 950.0f : 0.0f);
    }
}

void ASpacewarCrewCharacter::HandleMove(const FInputActionValue& Value)
{
    PendingMoveInput = Value.Get<FVector2D>();
}

void ASpacewarCrewCharacter::HandleLook(const FInputActionValue& Value)
{
    const FVector2D Delta = Value.Get<FVector2D>();
    const float PitchSign = bInvertPitch ? -1.0f : 1.0f;
    ApplyLocalLookDelta(FVector2D(Delta.X * MouseSensitivity, Delta.Y * MouseSensitivity * PitchSign));
}

void ASpacewarCrewCharacter::HandleInteract()
{
    TriggerInteract();
}

void ASpacewarCrewCharacter::HandleIsolate()
{
    ToggleIsolateFocusedStation();
}

void ASpacewarCrewCharacter::HandleRepair()
{
    RepairFocusedStation(DefaultRepairStepAmount);
}

void ASpacewarCrewCharacter::HandleReturnToSeat()
{
    RequestReturnToPilotSeat(false);
}

void ASpacewarCrewCharacter::HandleToggleHelmetLight()
{
    ToggleHelmetLight();
}

void ASpacewarCrewCharacter::HandleSelectCompartment0() { TeleportToCompartment(ESpacewarCompartment::Cockpit); }
void ASpacewarCrewCharacter::HandleSelectCompartment1() { TeleportToCompartment(ESpacewarCompartment::Engineering); }
void ASpacewarCrewCharacter::HandleSelectCompartment2() { TeleportToCompartment(ESpacewarCompartment::CargoBay); }
void ASpacewarCrewCharacter::HandleSelectCompartment3() { TeleportToCompartment(ESpacewarCompartment::Airlock); }
