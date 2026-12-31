// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarShipPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "EngineUtils.h"
#include "Spacewar.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCrewCharacter.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarInteriorActor.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarTransitController.h"
#include "SpacewarUniverseSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ASpacewarShipPawn::ASpacewarShipPawn()
{
    PrimaryActorTick.bCanEverTick = false;

    HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
    SetRootComponent(HullMesh);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (DefaultCone.Succeeded())
    {
        HullMesh->SetStaticMesh(DefaultCone.Object);
        HullMesh->SetRelativeScale3D(FVector(2.8f, 1.4f, 0.9f));
    }
    HullMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

    CockpitLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CockpitLight"));
    CockpitLight->SetupAttachment(HullMesh);
    CockpitLight->SetRelativeLocation(FVector(120.0f, 0.0f, 80.0f));
    CockpitLight->SetIntensity(800.0f);
    CockpitLight->SetAttenuationRadius(600.0f);
    CockpitLight->SetLightColor(FLinearColor(0.25f, 0.85f, 0.78f));

    CockpitCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CockpitCamera"));
    CockpitCamera->SetupAttachment(HullMesh);
    CockpitCamera->SetRelativeLocation(FVector(260.0f, 0.0f, 110.0f));
    CockpitCamera->bUsePawnControlRotation = false;

    ExternalSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ExternalSpringArm"));
    ExternalSpringArm->SetupAttachment(HullMesh);
    ExternalSpringArm->TargetArmLength = 1400.0f;
    ExternalSpringArm->bEnableCameraLag = true;
    ExternalSpringArm->CameraLagSpeed = 6.0f;
    ExternalSpringArm->bDoCollisionTest = false;

    ExternalCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ExternalCamera"));
    ExternalCamera->SetupAttachment(ExternalSpringArm, USpringArmComponent::SocketName);

    FlightComponent = CreateDefaultSubobject<USpacewarFlightComponent>(TEXT("FlightComponent"));
    ShipSystemsComponent = CreateDefaultSubobject<USpacewarShipSystemsComponent>(TEXT("ShipSystemsComponent"));
    InteriorComponent = CreateDefaultSubobject<USpacewarInteriorComponent>(TEXT("InteriorComponent"));
    CombatComponent = CreateDefaultSubobject<USpacewarCombatComponent>(TEXT("CombatComponent"));
    ExplorationComponent = CreateDefaultSubobject<USpacewarExplorationComponent>(TEXT("ExplorationComponent"));
    TransitController = CreateDefaultSubobject<USpacewarTransitController>(TEXT("TransitController"));

    SetCameraMode(ESpacewarCameraMode::ThirdPersonExternal);
}

void ASpacewarShipPawn::EnsureRuntimeInputAssets()
{
    if (!MoveThrottleAction)
    {
        MoveThrottleAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarMoveThrottle"));
        MoveThrottleAction->ValueType = EInputActionValueType::Axis3D;
    }
    if (!LookTorqueAction)
    {
        LookTorqueAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarLookTorque"));
        LookTorqueAction->ValueType = EInputActionValueType::Axis3D;
    }
    if (!ToggleCameraAction)
    {
        ToggleCameraAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarToggleCamera"));
        ToggleCameraAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!ToggleFlightAssistAction)
    {
        ToggleFlightAssistAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarToggleAssist"));
        ToggleFlightAssistAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!ToggleMapAction)
    {
        ToggleMapAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarToggleMap"));
        ToggleMapAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!ToggleSeatAction)
    {
        ToggleSeatAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarToggleSeat"));
        ToggleSeatAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!FireWeaponAction)
    {
        FireWeaponAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarFireWeapon"));
        FireWeaponAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!SensorScanAction)
    {
        SensorScanAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarSensorScan"));
        SensorScanAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!QuickRepairAction)
    {
        QuickRepairAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarQuickRepair"));
        QuickRepairAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!ToggleGalaxyMapAction)
    {
        ToggleGalaxyMapAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarToggleGalaxyMap"));
        ToggleGalaxyMapAction->ValueType = EInputActionValueType::Boolean;
    }
    if (!LatticeTransitJumpAction)
    {
        LatticeTransitJumpAction = NewObject<UInputAction>(this, TEXT("IA_SpacewarLatticeTransitJump"));
        LatticeTransitJumpAction->ValueType = EInputActionValueType::Boolean;
    }

    if (!FlightMappingContext && !RuntimeMappingContext)
    {
        RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_SpacewarRuntime"));

        auto MapNegated = [&](UInputAction* Action, FKey Key) -> FEnhancedActionKeyMapping&
        {
            FEnhancedActionKeyMapping& M = RuntimeMappingContext->MapKey(Action, Key);
            M.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeMappingContext));
            return M;
        };

        // W/S = +X/-X forward/reverse
        RuntimeMappingContext->MapKey(MoveThrottleAction, EKeys::W);
        MapNegated(MoveThrottleAction, EKeys::S);

        // D/A = +Y/-Y right/left
        {
            FEnhancedActionKeyMapping& RightMap = RuntimeMappingContext->MapKey(MoveThrottleAction, EKeys::D);
            UInputModifierSwizzleAxis* Swiz = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
            Swiz->Order = EInputAxisSwizzle::YXZ;
            RightMap.Modifiers.Add(Swiz);

            FEnhancedActionKeyMapping& LeftMap = RuntimeMappingContext->MapKey(MoveThrottleAction, EKeys::A);
            UInputModifierSwizzleAxis* SwizL = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
            SwizL->Order = EInputAxisSwizzle::YXZ;
            LeftMap.Modifiers.Add(SwizL);
            LeftMap.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeMappingContext));
        }

        // Space/LeftControl = +Z/-Z up/down
        {
            FEnhancedActionKeyMapping& UpMap = RuntimeMappingContext->MapKey(MoveThrottleAction, EKeys::SpaceBar);
            UInputModifierSwizzleAxis* SwizU = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
            SwizU->Order = EInputAxisSwizzle::ZYX;
            UpMap.Modifiers.Add(SwizU);

            FEnhancedActionKeyMapping& DownMap = RuntimeMappingContext->MapKey(MoveThrottleAction, EKeys::LeftControl);
            UInputModifierSwizzleAxis* SwizD = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
            SwizD->Order = EInputAxisSwizzle::ZYX;
            DownMap.Modifiers.Add(SwizD);
            DownMap.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeMappingContext));
        }

        // Q/E = roll (-X/+X)
        RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::E);
        MapNegated(LookTorqueAction, EKeys::Q);

        RuntimeMappingContext->MapKey(ToggleCameraAction, EKeys::V);
        RuntimeMappingContext->MapKey(ToggleFlightAssistAction, EKeys::Z);
        RuntimeMappingContext->MapKey(ToggleMapAction, EKeys::M);
        RuntimeMappingContext->MapKey(ToggleSeatAction, EKeys::F);
        RuntimeMappingContext->MapKey(FireWeaponAction, EKeys::LeftMouseButton);
        RuntimeMappingContext->MapKey(SensorScanAction, EKeys::Tab);
        RuntimeMappingContext->MapKey(QuickRepairAction, EKeys::R);
        RuntimeMappingContext->MapKey(ToggleGalaxyMapAction, EKeys::G);
        RuntimeMappingContext->MapKey(LatticeTransitJumpAction, EKeys::J);
    }
}

void ASpacewarShipPawn::BeginPlay()
{
    Super::BeginPlay();
    EnsureRuntimeInputAssets();
    EnsureInteriorSpawned();

    if (UGameInstance* GI = GetGameInstance())
    {
        if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
        {
            if (ExplorationComponent)
            {
                ExplorationComponent->GetMutableExploration().PopulateFromStarSystem(
                    Univ->GetActiveSystem(), SpacewarCore::kDebugUniverseSeed);
            }
            if (TransitController)
            {
                TransitController->RefreshGalaxyCatalog(Univ);
            }
        }
    }

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (ULocalPlayer* LP = PC->GetLocalPlayer())
        {
            if (UEnhancedInputLocalPlayerSubsystem* InputSys = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                UInputMappingContext* ActiveIMC = FlightMappingContext ? FlightMappingContext.Get() : RuntimeMappingContext.Get();
                if (ActiveIMC)
                {
                    InputSys->AddMappingContext(ActiveIMC, 0);
                }
            }
        }
    }
}

void ASpacewarShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    EnsureRuntimeInputAssets();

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
        if (ToggleMapAction)
        {
            EIC->BindAction(ToggleMapAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleToggleMap);
        }
        if (ToggleSeatAction)
        {
            EIC->BindAction(ToggleSeatAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleToggleSeat);
        }
        if (FireWeaponAction)
        {
            EIC->BindAction(FireWeaponAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleFireWeapon);
        }
        if (SensorScanAction)
        {
            EIC->BindAction(SensorScanAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleSensorScan);
        }
        if (QuickRepairAction)
        {
            EIC->BindAction(QuickRepairAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleQuickRepair);
        }
        if (ToggleGalaxyMapAction)
        {
            EIC->BindAction(ToggleGalaxyMapAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleToggleGalaxyMap);
        }
        if (LatticeTransitJumpAction)
        {
            EIC->BindAction(LatticeTransitJumpAction, ETriggerEvent::Started, this, &ASpacewarShipPawn::HandleLatticeTransitJump);
        }
    }

    // Galaxy Map target cycling ([ / ])
    PlayerInputComponent->BindKey(EKeys::LeftBracket,  IE_Pressed, this, &ASpacewarShipPawn::HandleCycleJumpTargetPrev);
    PlayerInputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &ASpacewarShipPawn::HandleCycleJumpTargetNext);

    // Direct compartment shortcuts when walking on foot (1-4)
    PlayerInputComponent->BindKey(EKeys::One,   IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment0);
    PlayerInputComponent->BindKey(EKeys::Two,   IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment1);
    PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment2);
    PlayerInputComponent->BindKey(EKeys::Four,  IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment3);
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
    if (CockpitCamera) CockpitCamera->SetActive(bFirstPerson);
    if (ExternalCamera) ExternalCamera->SetActive(!bFirstPerson);
}

void ASpacewarShipPawn::ToggleStarSystemMap()
{
    bShowStarSystemMap = !bShowStarSystemMap;
    if (bShowStarSystemMap && TransitController)
    {
        TransitController->SetGalaxyMapVisible(false);
    }
}

void ASpacewarShipPawn::ToggleGalaxyMap()
{
    if (!TransitController) return;
    TransitController->ToggleGalaxyMap();
    if (TransitController->IsGalaxyMapVisible())
    {
        bShowStarSystemMap = false;
    }
}

bool ASpacewarShipPawn::IsGalaxyMapVisible() const
{
    return TransitController && TransitController->IsGalaxyMapVisible();
}

int32 ASpacewarShipPawn::CycleJumpTarget(int32 Delta)
{
    if (!TransitController || !TransitController->IsGalaxyMapVisible())
    {
        return INDEX_NONE;
    }
    return TransitController->CycleJumpTarget(Delta);
}

bool ASpacewarShipPawn::ExecuteLatticeTransitJump()
{
    if (!TransitController) return false;
    USpacewarUniverseSubsystem* Univ = nullptr;
    if (UGameInstance* GI = GetGameInstance())
    {
        Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
    }
    return TransitController->ExecuteLatticeTransitJump(Univ, nullptr, ShipSystemsComponent, FlightComponent);
}

ASpacewarInteriorActor* ASpacewarShipPawn::EnsureInteriorSpawned()
{
    if (IsValid(InteriorActor))
    {
        return InteriorActor;
    }

    if (UWorld* World = GetWorld())
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.Owner = this;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        InteriorActor = World->SpawnActor<ASpacewarInteriorActor>(
            ASpacewarInteriorActor::StaticClass(),
            GetActorLocation(),
            GetActorRotation(),
            SpawnParams);
        if (InteriorActor)
        {
            InteriorActor->AttachToShip(this);
        }
    }
    return InteriorActor;
}

ASpacewarCrewCharacter* ASpacewarShipPawn::EnsureCrewCharacterSpawned()
{
    if (IsValid(CrewCharacter))
    {
        return CrewCharacter;
    }

    if (UWorld* World = GetWorld())
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.Owner = this;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        CrewCharacter = World->SpawnActor<ASpacewarCrewCharacter>(
            ASpacewarCrewCharacter::StaticClass(),
            GetActorLocation(),
            GetActorRotation(),
            SpawnParams);
    }
    return CrewCharacter;
}

void ASpacewarShipPawn::TogglePilotSeat()
{
    if (!InteriorComponent || !FlightComponent) return;
    if (InteriorComponent->GetControlMode() == ESpacewarControlMode::Piloting)
    {
        ASpacewarInteriorActor* Interior = EnsureInteriorSpawned();
        ASpacewarCrewCharacter* Crew = EnsureCrewCharacterSpawned();
        if (Interior && Crew)
        {
            Crew->EnterInteriorFromShip(this, Interior, Cast<APlayerController>(GetController()), true);
        }
        else
        {
            InteriorComponent->ExitPilotSeat(FlightComponent, true);
        }
    }
    else
    {
        if (IsValid(CrewCharacter) && CrewCharacter->IsActiveInInterior())
        {
            CrewCharacter->RequestReturnToPilotSeat(true);
        }
        else
        {
            InteriorComponent->MoveToCompartment(ESpacewarCompartment::Cockpit);
            InteriorComponent->EnterPilotSeat(FlightComponent);
        }
    }
}

void ASpacewarShipPawn::MoveInteriorCompartment(int32 CompartmentIndex)
{
    if (!InteriorComponent || CompartmentIndex < 0 || CompartmentIndex > 3) return;
    if (InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior)
    {
        InteriorComponent->MoveToCompartment(static_cast<ESpacewarCompartment>(CompartmentIndex));
    }
}

bool ASpacewarShipPawn::FirePrimaryWeapon()
{
    if (!CombatComponent) return false;
    const FVector Forward = GetActorForwardVector();
    const bool bFired = CombatComponent->FireWeaponSlot(0, Forward);
    if (!bFired) return false;

    if (UWorld* World = GetWorld())
    {
        ASpacewarEnemyShipActor* BestTarget = nullptr;
        double BestDist = 6.5e5; // 6.5 km engagement range in cm
        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            ASpacewarEnemyShipActor* Candidate = *It;
            if (!Candidate || !Candidate->IsActive()) continue;
            const FVector ToTarget = Candidate->GetActorLocation() - GetActorLocation();
            const double Dist = ToTarget.Size();
            if (Dist < BestDist && FVector::DotProduct(Forward, ToTarget.GetSafeNormal()) > 0.85)
            {
                BestDist = Dist;
                BestTarget = Candidate;
            }
        }
        if (BestTarget)
        {
            const FVector IncomingFrom = (GetActorLocation() - BestTarget->GetActorLocation()).GetSafeNormal();
            BestTarget->ApplyDamageFromPlayer(IncomingFrom, 45.0, 0.45);
            UE_LOG(LogSpacewar, Log, TEXT("Primary railgun hit '%s' at %.0f m"), *BestTarget->GetCallsign(), BestDist / 100.0);
        }
    }
    return true;
}

int32 ASpacewarShipPawn::TriggerSensorScan()
{
    if (!ExplorationComponent || !FlightComponent || !ShipSystemsComponent) return 0;
    return ExplorationComponent->RunPassiveSensorSweep(FlightComponent, ShipSystemsComponent);
}

bool ASpacewarShipPawn::TriggerQuickRepair()
{
    if (!InteriorComponent || !ShipSystemsComponent) return false;
    if (InteriorComponent->GetControlMode() != ESpacewarControlMode::OnFootInterior) return false;

    const SpacewarCore::CompartmentId CurrentComp =
        static_cast<SpacewarCore::CompartmentId>(InteriorComponent->GetCurrentCompartment());
    for (const SpacewarCore::ShipComponent& Comp : ShipSystemsComponent->GetMutableManager().GetComponents())
    {
        if (Comp.compartment == CurrentComp && Comp.health < 0.999)
        {
            if (const SpacewarCore::InteractableStation* St = InteriorComponent->GetSimulation().FindStationByComponent(Comp.type))
            {
                InteriorComponent->DiagnoseStation(static_cast<int32>(St->id), ShipSystemsComponent);
                InteriorComponent->IsolateStation(static_cast<int32>(St->id), true, ShipSystemsComponent);
                const bool bRepaired = InteriorComponent->RepairStation(static_cast<int32>(St->id), ShipSystemsComponent, 0.5);
                InteriorComponent->IsolateStation(static_cast<int32>(St->id), false, ShipSystemsComponent);
                return bRepaired;
            }
        }
    }
    return false;
}

void ASpacewarShipPawn::HandleMoveThrottle(const FInputActionValue& Value)
{
    if (FlightComponent && (!InteriorComponent || InteriorComponent->GetControlMode() == ESpacewarControlMode::Piloting))
    {
        FlightComponent->SetLinearThrottle(Value.Get<FVector>());
    }
}

void ASpacewarShipPawn::HandleLookTorque(const FInputActionValue& Value)
{
    if (FlightComponent && (!InteriorComponent || InteriorComponent->GetControlMode() == ESpacewarControlMode::Piloting))
    {
        FlightComponent->SetAngularInput(Value.Get<FVector>());
    }
}

void ASpacewarShipPawn::HandleToggleCamera() { ToggleCameraMode(); }
void ASpacewarShipPawn::HandleToggleAssist() { if (FlightComponent) FlightComponent->ToggleFlightAssist(); }
void ASpacewarShipPawn::HandleToggleMap() { ToggleStarSystemMap(); }
void ASpacewarShipPawn::HandleToggleGalaxyMap() { ToggleGalaxyMap(); }
void ASpacewarShipPawn::HandleCycleJumpTargetPrev() { CycleJumpTarget(-1); }
void ASpacewarShipPawn::HandleCycleJumpTargetNext() { CycleJumpTarget(1); }
void ASpacewarShipPawn::HandleLatticeTransitJump() { ExecuteLatticeTransitJump(); }
void ASpacewarShipPawn::HandleToggleSeat() { TogglePilotSeat(); }
void ASpacewarShipPawn::HandleFireWeapon() { FirePrimaryWeapon(); }
void ASpacewarShipPawn::HandleSensorScan() { TriggerSensorScan(); }
void ASpacewarShipPawn::HandleQuickRepair() { TriggerQuickRepair(); }
void ASpacewarShipPawn::HandleSelectCompartment0() { MoveInteriorCompartment(0); }
void ASpacewarShipPawn::HandleSelectCompartment1() { MoveInteriorCompartment(1); }
void ASpacewarShipPawn::HandleSelectCompartment2() { MoveInteriorCompartment(2); }
void ASpacewarShipPawn::HandleSelectCompartment3() { MoveInteriorCompartment(3); }
