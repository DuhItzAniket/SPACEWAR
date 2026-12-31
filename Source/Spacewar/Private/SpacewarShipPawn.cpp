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
#include "Misc/PackageName.h"
#include "EngineUtils.h"
#include "Spacewar.h"
#include "SpacewarAudioComponent.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCore/Persistence.h"
#include "SpacewarCrewCharacter.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarHullAssembler.h"
#include "SpacewarInteriorActor.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarMenuOverlayRenderer.h"
#include "SpacewarOrbitalStationActor.h"
#include "SpacewarProjectileActor.h"
#include "SpacewarSaveGame.h"
#include "SpacewarScalabilityManager.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarTacticalHudRenderer.h"
#include "SpacewarTransitController.h"
#include "SpacewarUniverseSubsystem.h"
#include "UObject/ConstructorHelpers.h"

ASpacewarShipPawn::ASpacewarShipPawn()
{
    PrimaryActorTick.bCanEverTick = true;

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
    CockpitCamera->SetUsingAbsoluteScale(true);
    CockpitCamera->SetFieldOfView(FirstPersonFovDeg);
    CockpitCamera->bUsePawnControlRotation = false;
    // Prevent AActor::InitializeComponents() from auto-activating CockpitCamera on spawn while in 3P mode!
    CockpitCamera->SetAutoActivate(false);
    SyncCockpitCameraPosition();

    ExternalSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ExternalSpringArm"));
    ExternalSpringArm->SetupAttachment(HullMesh);
    ExternalSpringArm->SetUsingAbsoluteScale(true);
    ExternalSpringArm->TargetArmLength = TargetChaseArmLength;
    ExternalSpringArm->SocketOffset = FVector(0.0f, 0.0f, 220.0f);
    ExternalSpringArm->SetRelativeRotation(FRotator(-6.0f, 0.0f, 0.0f));
    ExternalSpringArm->bEnableCameraLag = true;
    ExternalSpringArm->CameraLagSpeed = 6.0f;
    ExternalSpringArm->bDoCollisionTest = false;

    ExternalCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ExternalCamera"));
    ExternalCamera->SetupAttachment(ExternalSpringArm, USpringArmComponent::SocketName);
    ExternalCamera->SetUsingAbsoluteScale(true);
    ExternalCamera->SetAutoActivate(true);

    FlightComponent = CreateDefaultSubobject<USpacewarFlightComponent>(TEXT("FlightComponent"));
    ShipSystemsComponent = CreateDefaultSubobject<USpacewarShipSystemsComponent>(TEXT("ShipSystemsComponent"));
    InteriorComponent = CreateDefaultSubobject<USpacewarInteriorComponent>(TEXT("InteriorComponent"));
    CombatComponent = CreateDefaultSubobject<USpacewarCombatComponent>(TEXT("CombatComponent"));
    ExplorationComponent = CreateDefaultSubobject<USpacewarExplorationComponent>(TEXT("ExplorationComponent"));
    TransitController = CreateDefaultSubobject<USpacewarTransitController>(TEXT("TransitController"));
    AudioComponent = CreateDefaultSubobject<USpacewarAudioComponent>(TEXT("AudioComponent"));
    AudioComponent->SetupAttachment(HullMesh);

    SetCameraMode(ESpacewarCameraMode::ThirdPersonExternal);
}

void ASpacewarShipPawn::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    EnsureExteriorHullBuilt();
    SyncCockpitCameraPosition();
    SyncExteriorHullVisibility();
    if (CombatComponent)
    {
        CombatComponent->OnCombatHit.AddUniqueDynamic(this, &ASpacewarShipPawn::HandleCombatHit);
    }
}

void ASpacewarShipPawn::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    EnsureExteriorHullBuilt();
    SyncCockpitCameraPosition();
    if (CockpitCamera)
    {
        CockpitCamera->SetActive(ActiveCameraMode == ESpacewarCameraMode::FirstPersonCockpit);
    }
    if (ExternalCamera)
    {
        ExternalCamera->SetActive(ActiveCameraMode == ESpacewarCameraMode::ThirdPersonExternal);
    }
    SyncExteriorHullVisibility();
    if (CombatComponent)
    {
        CombatComponent->OnCombatHit.AddUniqueDynamic(this, &ASpacewarShipPawn::HandleCombatHit);
    }
}

void ASpacewarShipPawn::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    const float ClampedDt = FMath::Clamp(DeltaTime, 0.0005f, 0.25f);
    SmoothedDeltaTimeSec = FMath::Lerp(SmoothedDeltaTimeSec, ClampedDt, 0.15f);

    if (ExternalSpringArm)
    {
        CurrentChaseArmLength = FMath::FInterpTo(CurrentChaseArmLength, TargetChaseArmLength, DeltaTime, 8.0f);
        ExternalSpringArm->TargetArmLength = CurrentChaseArmLength;
    }

    FSpacewarMenuOverlayRenderer::TickStatusTimer(MenuState, DeltaTime);

    if (ExteriorHullRefs.IsValidAssembly())
    {
        const float DriveEff = ShipSystemsComponent
            ? static_cast<float>(ShipSystemsComponent->GetMainDriveEfficiency())
            : 1.0f;
        const bool bOverheat = ShipSystemsComponent
            && ShipSystemsComponent->GetMutableManager().GetTelemetry().bOverheatWarning;
        USpacewarHullAssembler::UpdateKestrel7Thrusters(
            ExteriorHullRefs,
            static_cast<float>(LastLinearThrottle.X),
            DriveEff,
            bOverheat);
    }

    if (IsValid(InteriorActor) && !InteriorActor->IsHidden())
    {
        InteriorActor->RefreshCockpitMFDsFromAttachedShip();
    }

    ASpacewarProjectileActor::StepVesselCombatTimers(CombatComponent, ShipSystemsComponent, DeltaTime);

    if (DiscoveryToastRemainingSec > 0.0f)
    {
        DiscoveryToastRemainingSec = FMath::Max(0.0f, DiscoveryToastRemainingSec - DeltaTime);
    }

    if (bActiveScanInProgress && ExplorationComponent && FlightComponent && ShipSystemsComponent)
    {
        SpacewarCore::ExplorationManager& Expl = ExplorationComponent->GetMutableExploration();
        const double SensorMult = ShipSystemsComponent->GetMutableManager().GetSensorRangeMultiplier();
        const bool bStepped = Expl.StepActiveScan(
            ActiveScanTargetUid,
            FlightComponent->GetFlightState().position,
            SensorMult,
            static_cast<double>(DeltaTime));

        if (const SpacewarCore::SignalSignature* Sig = Expl.FindSignal(ActiveScanTargetUid))
        {
            ActiveScanProgress = static_cast<float>(FMath::Clamp(Sig->scanProgress, 0.0, 1.0));
            if (Sig->state == SpacewarCore::DiscoveryState::Scanned || Sig->scanProgress >= 0.999)
            {
                bActiveScanInProgress = false;
                DiscoveryToastText = FString::Printf(TEXT("SCAN COMPLETE: %s (+%d CR)"),
                    *ActiveScanTargetName, Sig->explorationDataValue);
                DiscoveryToastRemainingSec = DiscoveryToastDurationSec;

                if (UGameInstance* GI = GetGameInstance())
                {
                    if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
                    {
                        Expl.SyncToArchive(Univ->GetMutableArchive());
                        ExplorationComponent->GetMutableNarrative().EvaluateProgress(
                            Expl,
                            ShipSystemsComponent->GetMutableManager(),
                            Univ->GetMutableArchive());
                    }
                }
            }
            else if (!bStepped)
            {
                bActiveScanInProgress = false;
            }
        }
        else
        {
            bActiveScanInProgress = false;
        }
    }
}

bool ASpacewarShipPawn::LoadAuthoredFlightInputAssets()
{
    auto TryLoadAction = [](const TCHAR* PkgPath, const TCHAR* ObjPath, TObjectPtr<UInputAction>& Target) -> bool
    {
        if (Target && Target->GetOutermost()->GetName() == PkgPath)
        {
            return true;
        }
        if (FPackageName::DoesPackageExist(PkgPath))
        {
            if (UInputAction* Loaded = LoadObject<UInputAction>(nullptr, ObjPath))
            {
                Target = Loaded;
                return true;
            }
        }
        return false;
    };

    const bool bThrottle = TryLoadAction(
        TEXT("/Game/Spacewar/Input/IA_MoveThrottle"),
        TEXT("/Game/Spacewar/Input/IA_MoveThrottle.IA_MoveThrottle"),
        MoveThrottleAction);
    const bool bTorque = TryLoadAction(
        TEXT("/Game/Spacewar/Input/IA_LookTorque"),
        TEXT("/Game/Spacewar/Input/IA_LookTorque.IA_LookTorque"),
        LookTorqueAction);
    const bool bCam = TryLoadAction(
        TEXT("/Game/Spacewar/Input/IA_ToggleCamera"),
        TEXT("/Game/Spacewar/Input/IA_ToggleCamera.IA_ToggleCamera"),
        ToggleCameraAction);
    const bool bAssist = TryLoadAction(
        TEXT("/Game/Spacewar/Input/IA_ToggleAssist"),
        TEXT("/Game/Spacewar/Input/IA_ToggleAssist.IA_ToggleAssist"),
        ToggleFlightAssistAction);

    bool bImc = false;
    const TCHAR* ImcPkg = TEXT("/Game/Spacewar/Input/IMC_Flight");
    if (FlightMappingContext && FlightMappingContext->GetOutermost()->GetName() == ImcPkg)
    {
        bImc = true;
    }
    else if (FPackageName::DoesPackageExist(ImcPkg))
    {
        if (UInputMappingContext* LoadedImc = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Spacewar/Input/IMC_Flight.IMC_Flight")))
        {
            FlightMappingContext = LoadedImc;
            bImc = true;
        }
    }

    bUsingAuthoredFlightInputAssets = bThrottle && bTorque && bCam && bAssist && bImc;
    return bUsingAuthoredFlightInputAssets;
}

void ASpacewarShipPawn::EnsureRuntimeInputAssets()
{
    LoadAuthoredFlightInputAssets();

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

    if (!RuntimeMappingContext)
    {
        RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_SpacewarRuntime"));

        // If authored /Game/Spacewar/Input/IMC_Flight is absent, map the 4 core 6-DOF flight actions
        // (including MouseX yaw, MouseY pitch, and Arrow keys) into RuntimeMappingContext as fallback.
        if (!FlightMappingContext)
        {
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

            // Q/E = roll (-X/+X), MouseY & Up/Down = pitch (Y), MouseX & Right/Left = yaw (Z)
            RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::E);
            MapNegated(LookTorqueAction, EKeys::Q);
            {
                FEnhancedActionKeyMapping& PitchMouse = RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::MouseY);
                UInputModifierSwizzleAxis* SwizPM = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
                SwizPM->Order = EInputAxisSwizzle::YXZ;
                UInputModifierScalar* ScalePM = NewObject<UInputModifierScalar>(RuntimeMappingContext);
                ScalePM->Scalar = FVector(0.65, 0.65, 0.65);
                PitchMouse.Modifiers.Add(SwizPM);
                PitchMouse.Modifiers.Add(ScalePM);

                FEnhancedActionKeyMapping& PitchUp = RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::Up);
                UInputModifierSwizzleAxis* SwizPU = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
                SwizPU->Order = EInputAxisSwizzle::YXZ;
                PitchUp.Modifiers.Add(SwizPU);

                FEnhancedActionKeyMapping& PitchDown = RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::Down);
                UInputModifierSwizzleAxis* SwizPD = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
                SwizPD->Order = EInputAxisSwizzle::YXZ;
                PitchDown.Modifiers.Add(SwizPD);
                PitchDown.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeMappingContext));

                FEnhancedActionKeyMapping& YawMouse = RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::MouseX);
                UInputModifierSwizzleAxis* SwizYM = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
                SwizYM->Order = EInputAxisSwizzle::ZYX;
                UInputModifierScalar* ScaleYM = NewObject<UInputModifierScalar>(RuntimeMappingContext);
                ScaleYM->Scalar = FVector(0.65, 0.65, 0.65);
                YawMouse.Modifiers.Add(SwizYM);
                YawMouse.Modifiers.Add(ScaleYM);

                FEnhancedActionKeyMapping& YawRight = RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::Right);
                UInputModifierSwizzleAxis* SwizYR = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
                SwizYR->Order = EInputAxisSwizzle::ZYX;
                YawRight.Modifiers.Add(SwizYR);

                FEnhancedActionKeyMapping& YawLeft = RuntimeMappingContext->MapKey(LookTorqueAction, EKeys::Left);
                UInputModifierSwizzleAxis* SwizYL = NewObject<UInputModifierSwizzleAxis>(RuntimeMappingContext);
                SwizYL->Order = EInputAxisSwizzle::ZYX;
                YawLeft.Modifiers.Add(SwizYL);
                YawLeft.Modifiers.Add(NewObject<UInputModifierNegate>(RuntimeMappingContext));
            }

            RuntimeMappingContext->MapKey(ToggleCameraAction, EKeys::V);
            RuntimeMappingContext->MapKey(ToggleFlightAssistAction, EKeys::Z);
        }

        // Ship tactical / interior / transit actions always mapped via RuntimeMappingContext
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
    EnsureExteriorHullBuilt();
    EnsureInteriorSpawned();
    SetCameraMode(ActiveCameraMode);
    SyncExteriorHullVisibility();

    MenuState.GraphicsPresetIndex = static_cast<int32>(USpacewarScalabilityManager::GetActiveQualityPreset());
    MenuState.bFlightAssistDefault = FlightComponent ? FlightComponent->IsFlightAssistEnabled() : true;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (USpacewarUniverseSubsystem* Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>())
        {
            AlignInitialOrbitalVista(Univ);

            // Place live game sessions in a bound elliptical orbit around the primary star if uninitialized.
            if (FlightComponent && FlightComponent->GetCurrentSpeedMps() < 1.0 && !Univ->GetActiveSystem().stars.empty())
            {
                const SpacewarCore::StarData& Primary = Univ->GetActiveSystem().stars[0];
                const double DistM = FMath::Max(1.0e8, FlightComponent->GetFlightState().position.value.Length());
                const double CircSpeed = FMath::Sqrt(FMath::Max(0.0, Primary.muM3PerS2 / DistM));
                FlightComponent->GetMutableFlightState().velocityMps = {0.0, CircSpeed * 1.06, 0.0};
            }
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
                if (RuntimeMappingContext)
                {
                    InputSys->AddMappingContext(RuntimeMappingContext, 0);
                }
                if (FlightMappingContext)
                {
                    InputSys->AddMappingContext(FlightMappingContext, 1);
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

    // Galaxy Map target cycling / Star-System Map waypoint cycling ([ / ])
    PlayerInputComponent->BindKey(EKeys::LeftBracket,  IE_Pressed, this, &ASpacewarShipPawn::HandleCycleJumpTargetPrev);
    PlayerInputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &ASpacewarShipPawn::HandleCycleJumpTargetNext);

    // Pause / Scalability Settings Overlay (Esc, Arrow keys, Enter, 1-6)
    PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASpacewarShipPawn::HandleTogglePauseMenu);
    PlayerInputComponent->BindKey(EKeys::Up,     IE_Pressed, this, &ASpacewarShipPawn::HandleMenuUp);
    PlayerInputComponent->BindKey(EKeys::Down,   IE_Pressed, this, &ASpacewarShipPawn::HandleMenuDown);
    PlayerInputComponent->BindKey(EKeys::Left,   IE_Pressed, this, &ASpacewarShipPawn::HandleMenuLeft);
    PlayerInputComponent->BindKey(EKeys::Right,  IE_Pressed, this, &ASpacewarShipPawn::HandleMenuRight);
    PlayerInputComponent->BindKey(EKeys::Enter,  IE_Pressed, this, &ASpacewarShipPawn::HandleMenuConfirm);

    // 2.5D Star-System Map zoom (= / -) & tilt (PageUp / PageDown) and chase/map scroll wheel
    PlayerInputComponent->BindKey(EKeys::Equals,          IE_Pressed, this, &ASpacewarShipPawn::HandleMapZoomIn);
    PlayerInputComponent->BindKey(EKeys::Hyphen,          IE_Pressed, this, &ASpacewarShipPawn::HandleMapZoomOut);
    PlayerInputComponent->BindKey(EKeys::PageUp,          IE_Pressed, this, &ASpacewarShipPawn::HandleMapTiltUp);
    PlayerInputComponent->BindKey(EKeys::PageDown,        IE_Pressed, this, &ASpacewarShipPawn::HandleMapTiltDown);
    PlayerInputComponent->BindKey(EKeys::MouseScrollUp,   IE_Pressed, this, &ASpacewarShipPawn::HandleScrollUp);
    PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ASpacewarShipPawn::HandleScrollDown);

    // Airlock pressurization cycle (C) & Phase 8 Expansion actions (H: Ship Class, K: Dock Waystation, B: Biome Survey)
    PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ASpacewarShipPawn::HandleCycleAirlock);
    PlayerInputComponent->BindKey(EKeys::H, IE_Pressed, this, &ASpacewarShipPawn::HandleCycleShipClass);
    PlayerInputComponent->BindKey(EKeys::K, IE_Pressed, this, &ASpacewarShipPawn::HandleDockWaystation);
    PlayerInputComponent->BindKey(EKeys::B, IE_Pressed, this, &ASpacewarShipPawn::HandleBiomeSurvey);

    // Direct compartment shortcuts when on-foot (1-4) / weapon slots when piloting (1-3) / menu rows (1-6)
    PlayerInputComponent->BindKey(EKeys::One,   IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment0);
    PlayerInputComponent->BindKey(EKeys::Two,   IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment1);
    PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment2);
    PlayerInputComponent->BindKey(EKeys::Four,  IE_Pressed, this, &ASpacewarShipPawn::HandleSelectCompartment3);
    PlayerInputComponent->BindKey(EKeys::Five,  IE_Pressed, this, &ASpacewarShipPawn::HandleMenuShortcut5);
    PlayerInputComponent->BindKey(EKeys::Six,   IE_Pressed, this, &ASpacewarShipPawn::HandleMenuShortcut6);

    // Act I Tidal Lattice Beacon branching decision keys (Y / N)
    PlayerInputComponent->BindKey(EKeys::Y, IE_Pressed, this, &ASpacewarShipPawn::HandleActOneChoiceTransmit);
    PlayerInputComponent->BindKey(EKeys::N, IE_Pressed, this, &ASpacewarShipPawn::HandleActOneChoiceEncrypt);
}

bool ASpacewarShipPawn::EnsureExteriorHullBuilt()
{
    if (HasAnyFlags(RF_ClassDefaultObject))
    {
        return false;
    }
    if (ExteriorHullRefs.IsValidAssembly())
    {
        return true;
    }
    if (!HullMesh)
    {
        return false;
    }

    if (USpacewarHullAssembler::BuildKestrel7Exterior(this, HullMesh, ExteriorHullRefs))
    {
        // Hide the placeholder cone without hiding attached child hierarchy (sculpted hull & cameras).
        HullMesh->SetVisibility(false, false);
        USpacewarHullAssembler::UpdateKestrel7Thrusters(ExteriorHullRefs, 0.65f, 1.0f, false);
        return true;
    }
    return false;
}

void ASpacewarShipPawn::SyncExteriorHullVisibility()
{
    const bool bOnFoot = (InteriorComponent && InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior);
    const bool bShowExterior = !bOnFoot && (ActiveCameraMode == ESpacewarCameraMode::ThirdPersonExternal);

    if (ExteriorHullRefs.IsValidAssembly())
    {
        if (HullMesh)
        {
            HullMesh->SetVisibility(false, false);
        }
        USpacewarHullAssembler::SetHullVisibility(ExteriorHullRefs, bShowExterior);
    }

    if (IsValid(InteriorActor))
    {
        const bool bShowInterior = bOnFoot || (ActiveCameraMode == ESpacewarCameraMode::FirstPersonCockpit);
        InteriorActor->SetActorHiddenInGame(!bShowInterior);
    }
}

void ASpacewarShipPawn::SyncCockpitCameraPosition()
{
    if (!CockpitCamera)
    {
        return;
    }
    // Slight aft & elevated eye position above the pilot backrest (Z=128) with -6.5 deg pitch
    // keeps all 3 live 3D cockpit MFDs cleanly above the bottom screen edge while preserving wide
    // unobstructed space visibility out the forward canopy.
    const FVector BaseEyeLocal = IsValid(InteriorActor)
        ? InteriorActor->GetPilotSeatEyeLocalLocation()
        : FVector(524.0, 0.0, 134.0);
    const FVector EyeLocal = BaseEyeLocal + FVector(-22.0, 0.0, 10.0);
    const FVector RootScale = HullMesh ? HullMesh->GetRelativeScale3D() : FVector::OneVector;
    const FVector Compensated(
        FMath::Abs(RootScale.X) > KINDA_SMALL_NUMBER ? (EyeLocal.X / RootScale.X) : EyeLocal.X,
        FMath::Abs(RootScale.Y) > KINDA_SMALL_NUMBER ? (EyeLocal.Y / RootScale.Y) : EyeLocal.Y,
        FMath::Abs(RootScale.Z) > KINDA_SMALL_NUMBER ? (EyeLocal.Z / RootScale.Z) : EyeLocal.Z);
    CockpitCamera->SetRelativeLocation(Compensated);
    CockpitCamera->SetRelativeRotation(FRotator(-6.5f, 0.0f, 0.0f));
    CockpitCamera->SetFieldOfView(FirstPersonFovDeg);
}

void ASpacewarShipPawn::SnapExternalCameraToShip()
{
    if (!ExternalSpringArm)
    {
        return;
    }
    const bool bSavedLag = ExternalSpringArm->bEnableCameraLag;
    const bool bSavedRotLag = ExternalSpringArm->bEnableCameraRotationLag;
    ExternalSpringArm->bEnableCameraLag = false;
    ExternalSpringArm->bEnableCameraRotationLag = false;
    ExternalSpringArm->TickComponent(0.0f, LEVELTICK_All, nullptr);
    ExternalSpringArm->bEnableCameraLag = bSavedLag;
    ExternalSpringArm->bEnableCameraRotationLag = bSavedRotLag;
}

void ASpacewarShipPawn::AlignInitialOrbitalVista(USpacewarUniverseSubsystem* Univ)
{
    if (!Univ || !FlightComponent)
    {
        return;
    }

    SpacewarCore::FlightState& FS = FlightComponent->GetMutableFlightState();
    if (Univ->GetOriginFrame().GetOrigin().value.LengthSquared() < 1.0)
    {
        Univ->GetOriginFrame().ForceOrigin(FS.position);
    }

    const SpacewarCore::ScaleModel Scale{FlightComponent->OrbitalDistanceCompression, 1.0e-3};
    const SpacewarCore::UnrealRenderCoordCm StartCm = Univ->GetOriginFrame().SystemToUnrealCm(FS.position, Scale);
    const FVector StartLoc(StartCm.value.x, StartCm.value.y, StartCm.value.z);

    // Canonical Dorvi-293 opening vista heading at Origin=(1.0 AU, 0, 0):
    // Yaw +145 deg frames Dorvi-293 A (+180), Vespera Raider (+166), Waystation (+136.8),
    // Hero Ringed Planet Dorvi-293 I (+128.8), and HZ Super-Earth Dorvi-293 II (+108.9) in 90 deg FOV.
    const FRotator InitialVistaRot(0.0, 145.0, 0.0);
    const FQuat InitialVistaQuat = InitialVistaRot.Quaternion();
    FS.orientation = SpacewarCore::Quatd(
        InitialVistaQuat.W,
        InitialVistaQuat.X,
        InitialVistaQuat.Y,
        InitialVistaQuat.Z).Normalized();

    SetActorLocationAndRotation(StartLoc, InitialVistaRot, false, nullptr, ETeleportType::TeleportPhysics);
    SnapExternalCameraToShip();
}

void ASpacewarShipPawn::SetChaseCameraDistanceCm(float InDistanceCm)
{
    TargetChaseArmLength = FMath::Clamp(InDistanceCm, 600.0f, 2600.0f);
    if (ExternalSpringArm)
    {
        CurrentChaseArmLength = TargetChaseArmLength;
        ExternalSpringArm->TargetArmLength = TargetChaseArmLength;
    }
}

void ASpacewarShipPawn::SetFirstPersonFovDeg(float InFovDeg)
{
    FirstPersonFovDeg = FMath::Clamp(InFovDeg, 65.0f, 120.0f);
    if (CockpitCamera)
    {
        CockpitCamera->SetFieldOfView(FirstPersonFovDeg);
    }
}

FVector ASpacewarShipPawn::GetActiveCameraWorldLocation() const
{
    if (ActiveCameraMode == ESpacewarCameraMode::FirstPersonCockpit && CockpitCamera)
    {
        return CockpitCamera->GetComponentLocation();
    }
    if (ExternalCamera)
    {
        return ExternalCamera->GetComponentLocation();
    }
    return GetActorLocation();
}

void ASpacewarShipPawn::HandleOriginShifted(const FVector& ShiftCm, bool bSnapCameraInsteadOfOffset)
{
    if (!ExternalSpringArm)
    {
        return;
    }
    if (bSnapCameraInsteadOfOffset)
    {
        SnapExternalCameraToShip();
        return;
    }
    // Shifts USpringArmComponent's internal PreviousDesiredLoc / PreviousArmOrigin lag history
    // by ShiftCm so 3P chase camera lag stays continuous across floating-origin rebases.
    ExternalSpringArm->ApplyWorldOffset(ShiftCm, true);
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
    if (bFirstPerson && !HasAnyFlags(RF_ClassDefaultObject) && GetWorld() && !IsValid(InteriorActor))
    {
        EnsureInteriorSpawned();
    }
    SyncCockpitCameraPosition();
    if (CockpitCamera) CockpitCamera->SetActive(bFirstPerson);
    if (ExternalCamera) ExternalCamera->SetActive(!bFirstPerson);
    SyncExteriorHullVisibility();

    if (AudioComponent)
    {
        const bool bOnFoot = (InteriorComponent && InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior);
        AudioComponent->SetExternalVacuumView(!bFirstPerson && !bOnFoot);
    }
}

void ASpacewarShipPawn::ToggleStarSystemMap()
{
    bShowStarSystemMap = !bShowStarSystemMap;
    if (bShowStarSystemMap)
    {
        MenuState.bMenuOpen = false;
        if (TransitController)
        {
            TransitController->SetGalaxyMapVisible(false);
        }
    }
}

int32 ASpacewarShipPawn::CycleStarSystemWaypoint(int32 Delta)
{
    USpacewarUniverseSubsystem* Univ = nullptr;
    if (UGameInstance* GI = GetGameInstance())
    {
        Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
    }
    SystemMapViewState.SelectedWaypointIndex = FSpacewarTacticalHudRenderer::CycleSystemWaypoint(
        Univ, SystemMapViewState.SelectedWaypointIndex, Delta);
    return SystemMapViewState.SelectedWaypointIndex;
}

void ASpacewarShipPawn::AdjustStarSystemMapZoom(float DeltaZoom)
{
    SystemMapViewState.Zoom = FMath::Clamp(SystemMapViewState.Zoom + DeltaZoom, 0.5f, 3.0f);
}

void ASpacewarShipPawn::AdjustStarSystemMapTilt(float DeltaTiltDeg)
{
    SystemMapViewState.TiltDeg = FMath::Clamp(SystemMapViewState.TiltDeg + DeltaTiltDeg, 25.0f, 75.0f);
}

void ASpacewarShipPawn::TogglePauseMenu()
{
    FSpacewarMenuOverlayRenderer::ToggleMenu(MenuState);
    if (MenuState.bMenuOpen)
    {
        bShowStarSystemMap = false;
        if (TransitController)
        {
            TransitController->SetGalaxyMapVisible(false);
        }
        MenuState.GraphicsPresetIndex = static_cast<int32>(USpacewarScalabilityManager::GetActiveQualityPreset());
        MenuState.bFlightAssistDefault = FlightComponent ? FlightComponent->IsFlightAssistEnabled() : true;
    }
}

bool ASpacewarShipPawn::TriggerAirlockPressurizationCycle()
{
    ASpacewarInteriorActor* Interior = EnsureInteriorSpawned();
    if (!Interior)
    {
        return false;
    }
    return Interior->CycleAirlockPressurization(InteriorComponent);
}

FString ASpacewarShipPawn::GetActiveShipClassName() const
{
    const SpacewarCore::ShipClassSpec Spec = SpacewarCore::ShipClassRegistry::GetSpec(ActiveShipClass);
    return UTF8_TO_TCHAR(Spec.displayName.c_str());
}

FString ASpacewarShipPawn::CycleSpacecraftClass(int32 Delta)
{
    ActiveShipClass = SpacewarCore::ShipClassRegistry::CycleClass(ActiveShipClass, Delta);
    const SpacewarCore::ShipClassSpec Spec = SpacewarCore::ShipClassRegistry::GetSpec(ActiveShipClass);

    if (FlightComponent)
    {
        FlightComponent->SetFlightConfig(Spec.flightConfig);
        FlightComponent->GetMutableFlightState().propellantKg = FMath::Min(
            FlightComponent->GetFlightState().propellantKg,
            Spec.maxPropellantKg);
    }
    if (TransitController)
    {
        TransitController->SetJumpRangeMultiplier(Spec.jumpRangeMultiplier);
    }

    if (!HasAnyFlags(RF_ClassDefaultObject) && HullMesh)
    {
        USpacewarHullAssembler::ClearHullAssembly(ExteriorHullRefs);
        bool bBuilt = false;
        switch (ActiveShipClass)
        {
        case SpacewarCore::ShipClassId::ClassII_DartInterceptor:
            bBuilt = USpacewarHullAssembler::BuildDartInterceptorExterior(this, HullMesh, ExteriorHullRefs);
            break;
        case SpacewarCore::ShipClassId::ClassVI_BulwarkHeavySalvager:
            bBuilt = USpacewarHullAssembler::BuildBulwarkSalvagerExterior(this, HullMesh, ExteriorHullRefs);
            break;
        case SpacewarCore::ShipClassId::ClassIV_KestrelSurveyCutter:
        default:
            bBuilt = USpacewarHullAssembler::BuildKestrel7Exterior(this, HullMesh, ExteriorHullRefs);
            break;
        }
        if (bBuilt)
        {
            HullMesh->SetVisibility(false, false);
            USpacewarHullAssembler::UpdateKestrel7Thrusters(ExteriorHullRefs, 0.65f, 1.0f, false);
            SyncExteriorHullVisibility();
        }
    }

    const FString ClassName = UTF8_TO_TCHAR(Spec.displayName.c_str());
    DiscoveryToastText = FString::Printf(TEXT("ACTIVE VESSEL: %s (%s | %d PARTS MAX)"),
        *ClassName.ToUpper(),
        UTF8_TO_TCHAR(Spec.classCode.c_str()),
        Spec.maxSpareParts);
    DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
    return ClassName;
}

bool ASpacewarShipPawn::TriggerWaystationDockAndResupply(USpacewarUniverseSubsystem* ExplicitUniv)
{
    UWorld* World = GetWorld();
    if (!World || !FlightComponent || !ShipSystemsComponent)
    {
        return false;
    }

    ASpacewarOrbitalStationActor* NearestStation = nullptr;
    double BestDist = TNumericLimits<double>::Max();
    for (TActorIterator<ASpacewarOrbitalStationActor> It(World); It; ++It)
    {
        if (!IsValid(*It)) continue;
        const double D = FVector::Dist(GetActorLocation(), It->GetActorLocation());
        if (D < BestDist)
        {
            BestDist = D;
            NearestStation = *It;
        }
    }

    if (!NearestStation || !NearestStation->IsLocationInDockingRange(GetActorLocation()))
    {
        DiscoveryToastText = NearestStation
            ? FString::Printf(TEXT("DOCKING OUT OF RANGE (%.0f m / %.0f m MAX)"),
                NearestStation->GetDistanceToLocationMeters(GetActorLocation()),
                NearestStation->GetDockingRadiusCm() / 100.0)
            : TEXT("NO ORBITAL WAYSTATION IN SECTOR");
        DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
        return false;
    }

    const SpacewarCore::ShipClassSpec Spec = SpacewarCore::ShipClassRegistry::GetSpec(ActiveShipClass);
    int32 PartsAdded = 0;
    double FuelAdded = 0.0;
    int32 RepairedCount = 0;
    const bool bDocked = NearestStation->ExecuteDockingService(
        FlightComponent,
        ShipSystemsComponent,
        Spec.maxSpareParts,
        Spec.maxPropellantKg,
        PartsAdded,
        FuelAdded,
        RepairedCount);

    if (!bDocked)
    {
        return false;
    }

    USpacewarUniverseSubsystem* Univ = ExplicitUniv;
    if (!Univ)
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
        }
    }
    if (Univ)
    {
        ActTwoCampaign.RecordWaystationDocked(Univ->GetMutableArchive());
    }

    DiscoveryToastText = FString::Printf(TEXT("DOCKED %s: +%d PARTS | +%.0f KG FUEL | %d REPAIRED"),
        *NearestStation->GetStationName().ToUpper(),
        PartsAdded,
        FuelAdded,
        RepairedCount);
    DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
    return true;
}

bool ASpacewarShipPawn::TriggerLowOrbitBiomeSurvey(USpacewarUniverseSubsystem* ExplicitUniv)
{
    USpacewarUniverseSubsystem* Univ = ExplicitUniv;
    if (!Univ)
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
        }
    }

    const SpacewarCore::StarSystemData* ActiveSys = (Univ && !Univ->GetActiveSystem().planets.empty())
        ? &Univ->GetActiveSystem()
        : nullptr;
    SpacewarCore::StarSystemData FallbackSys;
    if (!ActiveSys)
    {
        FallbackSys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
        ActiveSys = &FallbackSys;
    }
    if (ActiveSys->planets.empty())
    {
        return false;
    }

    const SpacewarCore::Vec3d ShipPos = FlightComponent
        ? FlightComponent->GetFlightState().position.value
        : SpacewarCore::Vec3d{SpacewarCore::AUToMeters(1.0), 0.0, 0.0};

    const SpacewarCore::PlanetData* NearestPlanet = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();
    for (const SpacewarCore::PlanetData& P : ActiveSys->planets)
    {
        if (P.destroyed) continue;
        const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, 0.0);
        const SpacewarCore::Vec3d Diff = PosM.value - ShipPos;
        const double D2 = Diff.x * Diff.x + Diff.y * Diff.y + Diff.z * Diff.z;
        if (D2 < BestDistSq)
        {
            BestDistSq = D2;
            NearestPlanet = &P;
        }
    }
    if (!NearestPlanet)
    {
        return false;
    }

    LastBiomeSurvey = SpacewarCore::PlanetarySurfaceSurveyor::GenerateSurvey(*NearestPlanet);
    bHasBiomeSurvey = !LastBiomeSurvey.regions.empty();
    if (!bHasBiomeSurvey)
    {
        return false;
    }

    const FString PlanetName = UTF8_TO_TCHAR(LastBiomeSurvey.planetName.c_str());
    const FString Summary = FString::Printf(
        TEXT("%s: %d Biomes | Safe Orbit %.0f km | Entry %.0f km | %.0f Sci"),
        *PlanetName,
        static_cast<int32>(LastBiomeSurvey.regions.size()),
        LastBiomeSurvey.lowOrbitAltitudeKm,
        LastBiomeSurvey.entryHazardAltitudeKm,
        LastBiomeSurvey.totalScienceYield);

    if (TransitController)
    {
        TransitController->SetLastBiomeSurveySummary(Summary);
    }
    if (Univ)
    {
        ActTwoCampaign.RecordBiomeSurveyCompleted(LastBiomeSurvey.planetName, Univ->GetMutableArchive());
    }

    DiscoveryToastText = FString::Printf(TEXT("BIOME SURVEY // %s"), *Summary.ToUpper());
    DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
    return true;
}

bool ASpacewarShipPawn::SwitchActiveGalaxyByIndex(
    int32 GalaxyIndex,
    USpacewarUniverseSubsystem* ExplicitUniv,
    ASpacewarStarSystemActor* ExplicitSysActor)
{
    if (!TransitController)
    {
        return false;
    }
    USpacewarUniverseSubsystem* Univ = ExplicitUniv;
    if (!Univ)
    {
        if (UGameInstance* GI = GetGameInstance())
        {
            Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
        }
    }
    const uint64 PriorGalaxyId = Univ ? Univ->GetActiveSystem().galaxyId.value : 0;
    const bool bSwitched = TransitController->SwitchActiveGalaxy(
        GalaxyIndex, Univ, ExplicitSysActor, ShipSystemsComponent, FlightComponent);
    if (bSwitched && Univ)
    {
        const SpacewarCore::GalaxyID NewGalaxyId = Univ->GetActiveSystem().galaxyId;
        if (NewGalaxyId.value > 1)
        {
            ActTwoCampaign.RecordIntergalacticRelayJump(NewGalaxyId, Univ->GetMutableArchive());
        }
        if (NewGalaxyId.value != PriorGalaxyId)
        {
            DiscoveryToastText = FString::Printf(TEXT("INTERGALACTIC RELAY ARRIVAL: %s"), *Univ->GetActiveSystemName().ToUpper());
            DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
        }
    }
    return bSwitched;
}

bool ASpacewarShipPawn::CycleActiveGalaxy(
    int32 Delta,
    USpacewarUniverseSubsystem* ExplicitUniv,
    ASpacewarStarSystemActor* ExplicitSysActor)
{
    if (!TransitController)
    {
        return false;
    }
    const int32 GalaxyCount = FMath::Max(1, TransitController->GetGalaxyCatalog().Num());
    const int32 NextIdx = ((TransitController->GetActiveGalaxyIndex() + Delta) % GalaxyCount + GalaxyCount) % GalaxyCount;
    return SwitchActiveGalaxyByIndex(NextIdx, ExplicitUniv, ExplicitSysActor);
}

FSpacewarMenuCallbacks ASpacewarShipPawn::BuildMenuCallbacks()
{
    FSpacewarMenuCallbacks Callbacks;
    Callbacks.OnResume = [this]()
    {
        MenuState.bMenuOpen = false;
    };
    Callbacks.OnSaveProgress = [this](FString& OutStatus) -> bool
    {
        USpacewarUniverseSubsystem* Univ = nullptr;
        if (UGameInstance* GI = GetGameInstance())
        {
            Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
        }
        if (!Univ || !FlightComponent || !ShipSystemsComponent)
        {
            OutStatus = TEXT("SAVE UNAVAILABLE (NO ACTIVE UNIVERSE SUBSYSTEM)");
            return false;
        }

        SpacewarCore::SaveArchive Captured = SpacewarCore::PersistenceManager::CaptureState(
            Univ->GetActiveSystem(),
            FlightComponent->GetFlightState(),
            ShipSystemsComponent->GetMutableManager(),
            ShipSystemsComponent->SpareParts);

        const SpacewarCore::SaveArchive& LiveArch = Univ->GetMutableArchive();
        Captured.discoveries = LiveArch.discoveries;
        Captured.entityDeltas = LiveArch.entityDeltas;
        Captured.missionFlags = LiveArch.missionFlags;
        Univ->GetMutableArchive() = Captured;

        const std::string Serialized = SpacewarCore::PersistenceManager::SerializeToString(Captured);
        USpacewarSaveGame::SaveArchiveAsync(TEXT("SpacewarAutoSave"), 0, UTF8_TO_TCHAR(Serialized.c_str()));
        OutStatus = FString::Printf(TEXT("SAVED %s (%d BYTES)"), *Univ->GetActiveSystemName(), static_cast<int32>(Serialized.size()));
        return true;
    };
    Callbacks.OnGraphicsPresetChanged = [this](int32 NewPresetIndex, FString& OutSummary)
    {
        const ESpacewarQualityPreset Preset = USpacewarScalabilityManager::PresetFromIndex(NewPresetIndex);
        const FSpacewarScalabilitySettings Applied = USpacewarScalabilityManager::ApplyQualityPreset(Preset, true);
        OutSummary = FString::Printf(TEXT("GRAPHICS PRESET: %s (VOL %d STEPS | SCALE %.0f%%)"),
            *Applied.PresetLabel.ToUpper(),
            Applied.VolumetricSteps,
            Applied.ResolutionScalePercent);
    };
    Callbacks.OnChaseDistanceChanged = [this](float NewChaseDistanceCm)
    {
        SetChaseCameraDistanceCm(NewChaseDistanceCm);
    };
    Callbacks.OnFirstPersonFovChanged = [this](float NewFirstPersonFovDeg)
    {
        SetFirstPersonFovDeg(NewFirstPersonFovDeg);
    };
    Callbacks.OnFlightAssistDefaultChanged = [this](bool bNewDefault)
    {
        if (FlightComponent && FlightComponent->IsFlightAssistEnabled() != bNewDefault)
        {
            FlightComponent->ToggleFlightAssist();
        }
    };
    return Callbacks;
}

void ASpacewarShipPawn::ToggleGalaxyMap()
{
    if (!TransitController) return;
    TransitController->ToggleGalaxyMap();
    if (TransitController->IsGalaxyMapVisible())
    {
        bShowStarSystemMap = false;
        MenuState.bMenuOpen = false;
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
            SyncCockpitCameraPosition();
            SyncExteriorHullVisibility();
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
        if (CrewCharacter)
        {
            CrewCharacter->OnReturnedToPilotSeat.AddUniqueDynamic(this, &ASpacewarShipPawn::HandleCrewReturnedToPilotSeat);
        }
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
        SyncExteriorHullVisibility();
        if (AudioComponent)
        {
            AudioComponent->SetExternalVacuumView(false);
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
        SyncExteriorHullVisibility();
        if (AudioComponent)
        {
            AudioComponent->SetExternalVacuumView(ActiveCameraMode == ESpacewarCameraMode::ThirdPersonExternal);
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

void ASpacewarShipPawn::SelectWeaponSlot(int32 SlotIndex)
{
    ActiveWeaponSlot = FMath::Clamp(SlotIndex, 0, 2);
}

bool ASpacewarShipPawn::FirePrimaryWeapon()
{
    if (!CombatComponent) return false;
    const FVector Forward = GetActorForwardVector().GetSafeNormal();

    ASpacewarEnemyShipActor* LockedTarget = nullptr;
    if (UWorld* World = GetWorld())
    {
        double BestDist = 1.2e6; // 12 km sensor/lock engagement envelope in cm
        for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
        {
            ASpacewarEnemyShipActor* Candidate = *It;
            if (!Candidate || !Candidate->IsActive()) continue;
            const FVector ToTarget = Candidate->GetActorLocation() - GetActorLocation();
            const double Dist = ToTarget.Size();
            if (Dist < BestDist && FVector::DotProduct(Forward, ToTarget.GetSafeNormal()) > 0.35)
            {
                BestDist = Dist;
                LockedTarget = Candidate;
            }
        }
    }

    FVector FlightVelMps = FVector::ZeroVector;
    if (FlightComponent)
    {
        const SpacewarCore::Vec3d& V = FlightComponent->GetFlightState().velocityMps;
        FlightVelMps = FVector(V.x, V.y, V.z);
    }

    const FVector MuzzleLocCm = GetActorLocation() + Forward * 480.0;
    ASpacewarProjectileActor* SpawnedProj = ASpacewarProjectileActor::FireFromCombatComponent(
        CombatComponent,
        this,
        ActiveWeaponSlot,
        MuzzleLocCm,
        FlightVelMps,
        Forward,
        LockedTarget);

    if (!SpawnedProj)
    {
        return false;
    }

    LastFiredProjectile = SpawnedProj;
    if (AudioComponent)
    {
        AudioComponent->TriggerWeaponFire(ActiveWeaponSlot);
    }
    return true;
}

int32 ASpacewarShipPawn::TriggerSensorScan()
{
    if (!ExplorationComponent || !FlightComponent || !ShipSystemsComponent) return 0;
    const int32 NewlyFound = ExplorationComponent->RunPassiveSensorSweep(FlightComponent, ShipSystemsComponent);

    if (NewlyFound > 0)
    {
        DiscoveryToastText = FString::Printf(TEXT("LIDAR SWEEP: %d NEW CONTACT(S) DETECTED"), NewlyFound);
        DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
    }

    // Begin or advance progressive active scan on nearest discovered-but-unscanned contact.
    SpacewarCore::ExplorationManager& Expl = ExplorationComponent->GetMutableExploration();
    const SpacewarCore::Vec3d& ShipPos = FlightComponent->GetFlightState().position.value;
    const SpacewarCore::SignalSignature* BestSig = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();

    for (const SpacewarCore::SignalSignature& Sig : Expl.GetSignals())
    {
        if (Sig.state != SpacewarCore::DiscoveryState::Discovered) continue;
        const SpacewarCore::Vec3d Diff = Sig.position.value - ShipPos;
        const double DistSq = Diff.x * Diff.x + Diff.y * Diff.y + Diff.z * Diff.z;
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            BestSig = &Sig;
        }
    }

    if (BestSig)
    {
        ActiveScanTargetUid = BestSig->uid;
        ActiveScanTargetName = UTF8_TO_TCHAR(BestSig->name.c_str());
        ActiveScanProgress = static_cast<float>(BestSig->scanProgress);
        bActiveScanInProgress = true;
    }
    return NewlyFound;
}

bool ASpacewarShipPawn::RecordActOneDecision(bool bTransmitToHeliosphere)
{
    if (!ExplorationComponent || !ShipSystemsComponent) return false;
    UGameInstance* GI = GetGameInstance();
    USpacewarUniverseSubsystem* Univ = GI ? GI->GetSubsystem<USpacewarUniverseSubsystem>() : nullptr;
    if (!Univ) return false;

    FString Recorded;
    if (!FSpacewarTacticalHudRenderer::ShouldShowActOneDecisionBanner(this, Univ, Recorded))
    {
        return false;
    }

    const std::string ChoiceValue = bTransmitToHeliosphere ? "transmit_heliosphere" : "encrypt_blackbox";
    ExplorationComponent->GetMutableNarrative().RecordBranchDecision(
        "act1_beacon_choice", ChoiceValue, Univ->GetMutableArchive());
    ExplorationComponent->GetMutableNarrative().EvaluateProgress(
        ExplorationComponent->GetMutableExploration(),
        ShipSystemsComponent->GetMutableManager(),
        Univ->GetMutableArchive());

    DiscoveryToastText = bTransmitToHeliosphere
        ? TEXT("ACT I DECISION: PHASE LOG TRANSMITTED TO HELIOSPHERE COMPACT")
        : TEXT("ACT I DECISION: PHASE LOG ENCRYPTED TO KESTREL-7 BLACK BOX");
    DiscoveryToastRemainingSec = DiscoveryToastDurationSec;
    return true;
}

FSpacewarTacticalHudState ASpacewarShipPawn::BuildTacticalHudState(const USpacewarUniverseSubsystem* ExplicitUniv) const
{
    FSpacewarTacticalHudState State;
    State.ActiveWeaponSlot = ActiveWeaponSlot;
    State.ActiveScanTargetName = ActiveScanTargetName;
    State.ActiveScanProgress = ActiveScanProgress;
    State.bActiveScanInProgress = bActiveScanInProgress;
    State.DiscoveryToastText = DiscoveryToastText;
    State.DiscoveryToastAlpha = (DiscoveryToastDurationSec > KINDA_SMALL_NUMBER)
        ? FMath::Clamp(DiscoveryToastRemainingSec / 1.25f, 0.0f, 1.0f)
        : 0.0f;
    State.WorldTimeSec = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.0f;
    State.bOnFootInInterior = (InteriorComponent && InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior);

    if (FlightComponent)
    {
        const USpacewarUniverseSubsystem* Univ = ExplicitUniv;
        if (!Univ)
        {
            if (UGameInstance* GI = GetGameInstance())
            {
                Univ = GI->GetSubsystem<USpacewarUniverseSubsystem>();
            }
        }
        const SpacewarCore::OrbitalTelemetry CoreOrbital = FlightComponent->ComputeCurrentOrbitalTelemetry(Univ);
        State.Orbital = FSpacewarTacticalHudRenderer::BuildOrbitalHudTelemetry(
            CoreOrbital, FlightComponent->GetPrimaryBodyName(Univ));
    }
    return State;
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
    if (MenuState.bMenuOpen)
    {
        LastLinearThrottle = FVector::ZeroVector;
        if (FlightComponent) FlightComponent->SetLinearThrottle(FVector::ZeroVector);
        return;
    }
    if (FlightComponent && (!InteriorComponent || InteriorComponent->GetControlMode() == ESpacewarControlMode::Piloting))
    {
        LastLinearThrottle = Value.Get<FVector>();
        FlightComponent->SetLinearThrottle(LastLinearThrottle);
    }
}

void ASpacewarShipPawn::HandleLookTorque(const FInputActionValue& Value)
{
    if (MenuState.bMenuOpen)
    {
        if (FlightComponent) FlightComponent->SetAngularInput(FVector::ZeroVector);
        return;
    }
    if (FlightComponent && (!InteriorComponent || InteriorComponent->GetControlMode() == ESpacewarControlMode::Piloting))
    {
        FlightComponent->SetAngularInput(Value.Get<FVector>());
    }
}

void ASpacewarShipPawn::HandleToggleCamera() { if (!MenuState.bMenuOpen) ToggleCameraMode(); }
void ASpacewarShipPawn::HandleToggleAssist() { if (!MenuState.bMenuOpen && FlightComponent) FlightComponent->ToggleFlightAssist(); }
void ASpacewarShipPawn::HandleToggleMap() { if (!MenuState.bMenuOpen) ToggleStarSystemMap(); }
void ASpacewarShipPawn::HandleToggleGalaxyMap() { if (!MenuState.bMenuOpen) ToggleGalaxyMap(); }
void ASpacewarShipPawn::HandleCycleJumpTargetPrev()
{
    if (MenuState.bMenuOpen) return;
    if (IsGalaxyMapVisible()) { CycleJumpTarget(-1); }
    else if (IsStarSystemMapVisible()) { CycleStarSystemWaypoint(-1); }
}
void ASpacewarShipPawn::HandleCycleJumpTargetNext()
{
    if (MenuState.bMenuOpen) return;
    if (IsGalaxyMapVisible()) { CycleJumpTarget(1); }
    else if (IsStarSystemMapVisible()) { CycleStarSystemWaypoint(1); }
}
void ASpacewarShipPawn::HandleLatticeTransitJump() { if (!MenuState.bMenuOpen) ExecuteLatticeTransitJump(); }
void ASpacewarShipPawn::HandleToggleSeat() { if (!MenuState.bMenuOpen) TogglePilotSeat(); }
void ASpacewarShipPawn::HandleFireWeapon() { if (!MenuState.bMenuOpen) FirePrimaryWeapon(); }
void ASpacewarShipPawn::HandleSensorScan() { if (!MenuState.bMenuOpen) TriggerSensorScan(); }
void ASpacewarShipPawn::HandleQuickRepair() { if (!MenuState.bMenuOpen) TriggerQuickRepair(); }
void ASpacewarShipPawn::HandleSelectCompartment0()
{
    if (MenuState.bMenuOpen)
    {
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(MenuState, 1, BuildMenuCallbacks(), true);
        return;
    }
    if (IsGalaxyMapVisible()) { SwitchActiveGalaxyByIndex(0); return; }
    if (InteriorComponent && InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior)
    {
        MoveInteriorCompartment(0);
    }
    else
    {
        SelectWeaponSlot(0);
    }
}

void ASpacewarShipPawn::HandleSelectCompartment1()
{
    if (MenuState.bMenuOpen)
    {
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(MenuState, 2, BuildMenuCallbacks(), true);
        return;
    }
    if (IsGalaxyMapVisible()) { SwitchActiveGalaxyByIndex(1); return; }
    if (InteriorComponent && InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior)
    {
        MoveInteriorCompartment(1);
    }
    else
    {
        SelectWeaponSlot(1);
    }
}

void ASpacewarShipPawn::HandleSelectCompartment2()
{
    if (MenuState.bMenuOpen)
    {
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(MenuState, 3, BuildMenuCallbacks(), true);
        return;
    }
    if (IsGalaxyMapVisible()) { SwitchActiveGalaxyByIndex(2); return; }
    if (InteriorComponent && InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior)
    {
        MoveInteriorCompartment(2);
    }
    else
    {
        SelectWeaponSlot(2);
    }
}

void ASpacewarShipPawn::HandleSelectCompartment3()
{
    if (MenuState.bMenuOpen)
    {
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(MenuState, 4, BuildMenuCallbacks(), true);
        return;
    }
    if (IsGalaxyMapVisible()) { SwitchActiveGalaxyByIndex(3); return; }
    MoveInteriorCompartment(3);
}

void ASpacewarShipPawn::HandleMenuShortcut5()
{
    if (MenuState.bMenuOpen)
    {
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(MenuState, 5, BuildMenuCallbacks(), true);
        return;
    }
    if (IsGalaxyMapVisible()) { SwitchActiveGalaxyByIndex(4); }
}

void ASpacewarShipPawn::HandleMenuShortcut6()
{
    if (MenuState.bMenuOpen)
    {
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(MenuState, 6, BuildMenuCallbacks(), true);
    }
}

void ASpacewarShipPawn::HandleTogglePauseMenu() { TogglePauseMenu(); }
void ASpacewarShipPawn::HandleMenuUp() { if (MenuState.bMenuOpen) FSpacewarMenuOverlayRenderer::MoveSelection(MenuState, -1); }
void ASpacewarShipPawn::HandleMenuDown() { if (MenuState.bMenuOpen) FSpacewarMenuOverlayRenderer::MoveSelection(MenuState, 1); }
void ASpacewarShipPawn::HandleMenuLeft() { if (MenuState.bMenuOpen) FSpacewarMenuOverlayRenderer::ActivateSelectedRow(MenuState, BuildMenuCallbacks(), -1); }
void ASpacewarShipPawn::HandleMenuRight() { if (MenuState.bMenuOpen) FSpacewarMenuOverlayRenderer::ActivateSelectedRow(MenuState, BuildMenuCallbacks(), 1); }
void ASpacewarShipPawn::HandleMenuConfirm() { if (MenuState.bMenuOpen) FSpacewarMenuOverlayRenderer::ActivateSelectedRow(MenuState, BuildMenuCallbacks(), 1); }

void ASpacewarShipPawn::HandleMapZoomIn() { if (!MenuState.bMenuOpen && IsStarSystemMapVisible()) AdjustStarSystemMapZoom(0.25f); }
void ASpacewarShipPawn::HandleMapZoomOut() { if (!MenuState.bMenuOpen && IsStarSystemMapVisible()) AdjustStarSystemMapZoom(-0.25f); }
void ASpacewarShipPawn::HandleMapTiltUp()
{
    if (MenuState.bMenuOpen) return;
    if (IsGalaxyMapVisible()) { CycleActiveGalaxy(1); }
    else if (IsStarSystemMapVisible()) { AdjustStarSystemMapTilt(5.0f); }
}
void ASpacewarShipPawn::HandleMapTiltDown()
{
    if (MenuState.bMenuOpen) return;
    if (IsGalaxyMapVisible()) { CycleActiveGalaxy(-1); }
    else if (IsStarSystemMapVisible()) { AdjustStarSystemMapTilt(-5.0f); }
}

void ASpacewarShipPawn::HandleScrollUp()
{
    if (MenuState.bMenuOpen) return;
    if (IsStarSystemMapVisible()) { AdjustStarSystemMapZoom(0.20f); }
    else if (ActiveCameraMode == ESpacewarCameraMode::ThirdPersonExternal)
    {
        TargetChaseArmLength = FMath::Clamp(TargetChaseArmLength - 150.0f, 600.0f, 2600.0f);
    }
}

void ASpacewarShipPawn::HandleScrollDown()
{
    if (MenuState.bMenuOpen) return;
    if (IsStarSystemMapVisible()) { AdjustStarSystemMapZoom(-0.20f); }
    else if (ActiveCameraMode == ESpacewarCameraMode::ThirdPersonExternal)
    {
        TargetChaseArmLength = FMath::Clamp(TargetChaseArmLength + 150.0f, 600.0f, 2600.0f);
    }
}

void ASpacewarShipPawn::HandleCycleAirlock()
{
    if (!MenuState.bMenuOpen)
    {
        TriggerAirlockPressurizationCycle();
    }
}

void ASpacewarShipPawn::HandleCycleShipClass()
{
    if (!MenuState.bMenuOpen)
    {
        CycleSpacecraftClass(1);
    }
}

void ASpacewarShipPawn::HandleDockWaystation()
{
    if (!MenuState.bMenuOpen)
    {
        TriggerWaystationDockAndResupply();
    }
}

void ASpacewarShipPawn::HandleBiomeSurvey()
{
    if (!MenuState.bMenuOpen)
    {
        TriggerLowOrbitBiomeSurvey();
    }
}

void ASpacewarShipPawn::HandleActOneChoiceTransmit() { if (!MenuState.bMenuOpen) RecordActOneDecision(true); }
void ASpacewarShipPawn::HandleActOneChoiceEncrypt() { if (!MenuState.bMenuOpen) RecordActOneDecision(false); }

void ASpacewarShipPawn::HandleCombatHit(const FString& QuadrantName, double Damage)
{
    if (AudioComponent)
    {
        const float Severity = FMath::Clamp(static_cast<float>(Damage / 80.0), 0.15f, 1.0f);
        AudioComponent->TriggerShieldImpact(Severity, Damage > 15.0);
    }
}

void ASpacewarShipPawn::HandleCrewReturnedToPilotSeat(ASpacewarCrewCharacter* InCrew, ASpacewarShipPawn* InShip)
{
    SyncExteriorHullVisibility();
    if (AudioComponent)
    {
        AudioComponent->SetExternalVacuumView(ActiveCameraMode == ESpacewarCameraMode::ThirdPersonExternal);
    }
}
