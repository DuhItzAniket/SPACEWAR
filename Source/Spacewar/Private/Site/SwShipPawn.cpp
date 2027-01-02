// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Site/SwCockpitScreens.h"
#include "Site/SwCrewCharacter.h"
#include "Site/SwJumpView.h"
#include "Site/SwPlanetView.h"
#include "Site/SwSkyPainter.h"
#include "Site/SwWeaponView.h"
#include "Site/SwWreckView.h"
#include "Sound/SoundWave.h"
#include "Spacewar.h"

using namespace SpacewarCore;

namespace
{
constexpr double Cm = 100.0;
constexpr int32 DustCount = 420;
constexpr double DustBox = 700.0;
constexpr int32 DriftPoints = 70;
constexpr int32 RocksPerShape = 200;

FVector ToUnreal(const Vec3d& V) { return FVector(V.x, V.y, V.z) * Cm; }
FVector Direction(const Vec3d& V) { return FVector(V.x, V.y, V.z); }
FQuat ToUnreal(const Quatd& Q) { return FQuat(Q.x, Q.y, Q.z, Q.w); }
Vec3d Blend(const Vec3d& A, const Vec3d& B, double T) { return A + (B - A) * T; }

FTransform Interpolate(const RigidState& A, const RigidState& B, double T)
{
    return FTransform(FQuat::Slerp(ToUnreal(A.orientation), ToUnreal(B.orientation), T), ToUnreal(Blend(A.positionMeters, B.positionMeters, T)));
}

struct FEngine { FVector Where; float Radius; };
const FEngine Engines[] = {
    {{-4440.0, 400.0, 50.0}, 300.0f}, {{-4440.0, -400.0, 50.0}, 300.0f}, {{-4335.0, 970.0, 30.0}, 235.0f}, {{-4335.0, -970.0, 30.0}, 235.0f}, {{-4330.0, 0.0, 255.0}, 110.0f}};

struct FRoomLight { FVector Where; FVector Aim; FVector2D Size; float Lumens; FLinearColor Color; };
const FRoomLight RoomLightTable[] = {
#include "SwInteriorLights.inl"
};

const TCHAR* const RoomNames[] = {TEXT("FlightDeck"), TEXT("Nav"), TEXT("Commons"), TEXT("Airlock"), TEXT("PassPort"), TEXT("PassStbd"), TEXT("Captain"),
    TEXT("Crew"), TEXT("Armoury"), TEXT("Med"), TEXT("DriveGallery"), TEXT("Workshop"), TEXT("Hold"), TEXT("Reactor"), TEXT("Engine")};

const FTransform Hidden(FQuat::Identity, FVector(0.0, 0.0, -1.0e7), FVector(0.001));
} // namespace

ASwShipPawn::ASwShipPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessPlayer = EAutoReceiveInput::Disabled;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    ShipRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Ship"));
    ShipRoot->SetupAttachment(Root);
    SiteRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Site"));
    SiteRoot->SetupAttachment(Root);
    SkyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Sky"));
    SkyRoot->SetupAttachment(Root);
    NearRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Near"));
    NearRoot->SetupAttachment(Root);

    ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
    ChaseCamera->SetupAttachment(Root);
    ChaseCamera->SetFieldOfView(64.0f);
    CockpitCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CockpitCamera"));
    CockpitCamera->SetupAttachment(ShipRoot);
    CockpitCamera->SetRelativeLocation(FVector(1830.0, 0.0, 318.0));
    CockpitCamera->SetFieldOfView(84.0f);
    CockpitCamera->SetAutoActivate(false);

    Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(SkyRoot);
    PlanetShine = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("PlanetShine"));
    PlanetShine->SetupAttachment(SkyRoot);
    Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill"));
    Fill->SetupAttachment(Root);
    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
    SkyLight->SetupAttachment(Root);
    Look = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Look"));
    Look->SetupAttachment(Root);
    SkyPainter = CreateDefaultSubobject<USwSkyPainter>(TEXT("SkyPainter"));
    Screens = CreateDefaultSubobject<USwCockpitScreens>(TEXT("Screens"));
    PlanetView = CreateDefaultSubobject<USwPlanetView>(TEXT("PlanetView"));
    WreckView = CreateDefaultSubobject<USwWreckView>(TEXT("WreckView"));
    WeaponView = CreateDefaultSubobject<USwWeaponView>(TEXT("WeaponView"));
    JumpView = CreateDefaultSubobject<USwJumpView>(TEXT("JumpView"));
}

ASwShipPawn::~ASwShipPawn() = default;

UStaticMeshComponent* ASwShipPawn::AddMesh(const TCHAR* Path, USceneComponent* Parent, const FVector& Where, const FRotator& Turn, const FVector& Scale)
{
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
    if (!Mesh)
    {
        UE_LOG(LogSpacewar, Error, TEXT("Missing mesh %s. Run Tools/unreal/import_kestrel.py."), Path);
    }
    UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
    Component->SetStaticMesh(Mesh);
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Parent);
    Component->SetRelativeTransform(FTransform(Turn, Where, Scale));
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->RegisterComponent();
    return Component;
}

UInstancedStaticMeshComponent* ASwShipPawn::AddInstances(const TCHAR* Path, USceneComponent* Parent, const TCHAR* Material)
{
    UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this);
    Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Path));
    if (Material)
    {
        Component->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Material));
    }
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Parent);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->RegisterComponent();
    return Component;
}

void ASwShipPawn::BeginPlay()
{
    Super::BeginPlay();
    // Home, or wherever the last session ended.
    uint64 Seed = HomeSystemSeed();
    uint64 From = 0;
    FString SeedText;
    FString FromText;
    if (!FApp::IsUnattended() && USwPilotSettings::Get()->LastSystem.Split(TEXT(" "), &SeedText, &FromText))
    {
        Seed = FCString::Strtoui64(*SeedText, nullptr, 16);
        From = FCString::Strtoui64(*FromText, nullptr, 16);
    }
    EnterSystem(Seed != 0 ? Seed : HomeSystemSeed(), From);
    BuildLook();
    BuildShip();
    BuildSurroundings();
    SkyPainter->SetHurry(true);
    LoadSounds();
    SetView(ESwView::Chase);
    PlaceWorld(0.0, 0.016f);
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        PC->SetInputMode(FInputModeGameOnly());
        PC->SetShowMouseCursor(false);
    }
}

void ASwShipPawn::BuildLook()
{
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetIntensity(26.0f);
    Sun->SetLightColor(FLinearColor(1.0f, 0.955f, 0.89f));
    Sun->SetLightSourceAngle(0.6f);
    Sun->SetCastShadows(true);
    Sun->SetRelativeRotation(SunTurn);
    Sun->SetForwardShadingPriority(1);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(0.0f);
    Fill->SetLightColor(FLinearColor(0.62f, 0.76f, 1.0f));
    Fill->SetCastShadows(false);
    Fill->SetSpecularScale(0.3f);
    Fill->SetRelativeRotation(FRotator(-38.0, 24.0, 0.0));
    PlanetShine->SetMobility(EComponentMobility::Movable);
    PlanetShine->SetIntensity(1.5f);
    PlanetShine->SetLightColor(FLinearColor(0.42f, 0.62f, 1.0f));
    PlanetShine->SetCastShadows(false);
    PlanetShine->SetRelativeRotation(FRotator(38.0, 160.0, 0.0));
    SkyLight->SetMobility(EComponentMobility::Movable);
    SkyLight->bRealTimeCapture = true;
    SkyLight->SetIntensity(1.4f);

    Look->bUnbound = true;
    FPostProcessSettings& S = Look->Settings;
    S.bOverride_AutoExposureMethod = true;
    S.AutoExposureMethod = AEM_Histogram;
    S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
    S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 1.9f;
    S.AutoExposureBias = 0.0f;
    S.bOverride_BloomIntensity = true;
    S.BloomIntensity = 0.65f;
    S.bOverride_VignetteIntensity = true;
    S.VignetteIntensity = 0.32f;
    S.bOverride_MotionBlurAmount = true;
    S.MotionBlurAmount = 0.0f; // the world moves around a still ship, which would smear it
    S.bOverride_FilmGrainIntensity = true;
    S.FilmGrainIntensity = 0.06f;
}

void ASwShipPawn::BuildShip()
{
    Exterior.Add(AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Kestrel.SM_Kestrel"), ShipRoot));
    Exterior.Add(AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Kestrel_Text.SM_Kestrel_Text"), ShipRoot));
    for (const FEngine& Engine : Engines)
    {
        UStaticMeshComponent* Flame = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Flame.SM_Flame"), ShipRoot, Engine.Where);
        Flame->SetCastShadow(false);
        UMaterialInstanceDynamic* FlameLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_Flame.M_Flame")), this);
        Flame->SetMaterial(0, FlameLook);
        Flames.Add(Flame);
        FlameLooks.Add(FlameLook);
        Exterior.Add(Flame);
    }

    for (const TCHAR* Room : RoomNames)
    {
        UStaticMeshComponent* Mesh = AddMesh(*FString::Printf(TEXT("/Game/Kestrel/Interior/SM_Int_%s.SM_Int_%s"), Room, Room), ShipRoot);
        Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Mesh->SetCollisionObjectType(ECC_WorldStatic);
        Mesh->SetCollisionResponseToAllChannels(ECR_Block);
        Interior.Add(Mesh);
    }
    // Clear panes: nobody can step out through the flight deck windows or fall down the ladder hatch.
    struct FPane { FVector Centre; FVector Half; };
    for (const FPane& Pane : {FPane{{1790.0, 222.0, 330.0}, {330.0, 8.0, 150.0}}, FPane{{1790.0, -222.0, 330.0}, {330.0, 8.0, 150.0}}, FPane{{2090.0, 0.0, 330.0}, {8.0, 230.0, 150.0}}, FPane{{1790.0, 0.0, 445.0}, {330.0, 230.0, 8.0}}, FPane{{960.0, 260.0, 24.0}, {52.0, 60.0, 6.0}}})
    {
        UBoxComponent* Box = NewObject<UBoxComponent>(this);
        Box->SetupAttachment(ShipRoot);
        Box->SetRelativeLocation(Pane.Centre);
        Box->SetBoxExtent(Pane.Half);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetHiddenInGame(true);
        Box->RegisterComponent();
    }
    // The console was modelled facing its own +Y with the pilot's eye 0.86 m behind and 1.28 m up.
    const FVector ConsoleAt(1916.0, 0.0, 190.0);
    const FRotator ConsoleTurn(0.0, 90.0, 0.0);
    for (const TCHAR* Part : {TEXT("SM_Console"), TEXT("SM_Console_Text")})
    {
        UStaticMeshComponent* Mesh = AddMesh(*FString::Printf(TEXT("/Game/Kestrel/Meshes/%s.%s"), Part, Part), ShipRoot, ConsoleAt, ConsoleTurn);
        Interior.Add(Mesh);
    }
    UStaticMeshComponent* Displays[3];
    const TCHAR* DisplayNames[] = {TEXT("SM_Screen_nav"), TEXT("SM_Screen_flight"), TEXT("SM_Screen_ship")};
    for (int32 i = 0; i < 3; ++i)
    {
        Displays[i] = AddMesh(*FString::Printf(TEXT("/Game/Kestrel/Meshes/%s.%s"), DisplayNames[i], DisplayNames[i]), ShipRoot, ConsoleAt, ConsoleTurn);
        Interior.Add(Displays[i]);
    }
    Screens->Attach(Displays[0], Displays[1], Displays[2]);

    for (const FRoomLight& Entry : RoomLightTable)
    {
        URectLightComponent* Light = NewObject<URectLightComponent>(this);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetupAttachment(ShipRoot);
        Light->SetRelativeLocationAndRotation(Entry.Where, Entry.Aim.Rotation());
        Light->IntensityUnits = ELightUnits::Lumens;
        Light->SetIntensity(Entry.Lumens * 0.30f);
        Light->SetLightColor(Entry.Color);
        Light->SetSourceWidth(Entry.Size.X);
        Light->SetSourceHeight(Entry.Size.Y);
        Light->SetAttenuationRadius(1100.0f);
        Light->SetCastShadows(false);
        Light->SetSpecularScale(Entry.Where.X > 1480.0 ? 0.0f : 0.35f); // no lamp glare on the cockpit displays
        Light->SetAffectTranslucentLighting(false);
        Light->RegisterComponent();
        RoomLights.Add(Light);
    }
}

void ASwShipPawn::BuildSurroundings()
{
    // Sky: painted from the system's seed.
    UStaticMeshComponent* Dome = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), SkyRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(6.0e7)); // behind the real planet
    Dome->SetCastShadow(false);
    SkyLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_SkySeeded.M_SkySeeded")), this);
    Dome->SetMaterial(0, SkyLook);
    SkyPainter->Begin(System.seed, SkyLook);

    SunDisc = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), SkyRoot, -SunTurn.GetForwardVector() * 4.0e9, FRotator::ZeroRotator, FVector(260000.0));
    SunLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_Sun.M_Sun")), this);
    SunDisc->SetMaterial(0, SunLook);
    SunDisc->SetCastShadow(false);

    PlanetView->Build(SkyRoot, SkyPainter, System.worldSeed, Sim->Config().planet, -SunTurn.GetForwardVector());
    WreckView->Build(SiteRoot);
    WeaponView->Build(SiteRoot, ShipRoot);
    JumpView->Build(ShipRoot, SkyRoot);
    if (System.seed != HomeSystemSeed()) { PlanetView->SetWorld(SkyPainter, System); }

    const FVector PlumbAt = ToUnreal(Sim->Config().plumb.positionMeters);
    const TCHAR* Sphere = TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow");
    struct FShell { const TCHAR* Material; double Radius; };
    for (const FShell& Shell : {FShell{TEXT("/Game/Kestrel/Materials/M_PlumbCore.M_PlumbCore"), 60.0}, FShell{TEXT("/Game/Kestrel/Materials/M_PlumbHalo.M_PlumbHalo"), 620.0}})
    {
        UStaticMeshComponent* Mesh = AddMesh(Sphere, SiteRoot, PlumbAt, FRotator::ZeroRotator, FVector(Shell.Radius));
        Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Shell.Material));
        Mesh->SetCastShadow(false);
        PlumbShells.Add(Mesh);
    }
    DressSystem();

    auto Pool = [this](USceneComponent* Parent, const TCHAR* Mesh, const TCHAR* Material, int32 Count) {
        UInstancedStaticMeshComponent* Component = AddInstances(Mesh, Parent, Material);
        Component->SetCastShadow(false);
        TArray<FTransform> Empty;
        Empty.Init(Hidden, Count);
        Component->AddInstances(Empty, false);
        return Component;
    };
    DustMeshes = Pool(NearRoot, TEXT("/Game/Kestrel/Meshes/SM_Mote.SM_Mote"), TEXT("/Game/Kestrel/Materials/MI_Dust.MI_Dust"), DustCount);
    for (int32 i = 0; i < 4; ++i)
    {
        const FString Path = FString::Printf(TEXT("/Game/Kestrel/Meshes/SM_Rock_%d.SM_Rock_%d"), i + 1, i + 1);
        RockFields.Add(Pool(SiteRoot, *Path, nullptr, RocksPerShape));
        RockFields.Last()->SetCastShadow(true);
    }
    DriftMarks = Pool(SiteRoot, TEXT("/Game/Kestrel/Meshes/SM_Mote.SM_Mote"), TEXT("/Game/Kestrel/Materials/MI_Drift.MI_Drift"), DriftPoints);

    FRandomStream Random(11);
    for (int32 i = 0; i < DustCount; ++i)
    {
        DustSeeds.Add(FVector(Random.FRand(), Random.FRand(), Random.FRand()) * DustBox);
    }
    for (int32 i = 0; i < 3; ++i)
    {
        UStaticMeshComponent* Mesh = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Raider.SM_Raider"), SiteRoot);
        RaiderMeshes.Add(Mesh);
        for (const double Side : {-155.0, 155.0})
        {
            UStaticMeshComponent* Flame = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Flame.SM_Flame"), Mesh, FVector(-1310.0, Side, 15.0), FRotator::ZeroRotator, FVector(0.5, 1.05, 1.05));
            Flame->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/MI_FlameRaider.MI_FlameRaider")));
            Flame->SetCastShadow(false);
            RaiderFlames.Add(Flame);
        }
        UStaticMeshComponent* Glow = AddMesh(Sphere, Mesh, FVector(1250.0, 0.0, -70.0), FRotator::ZeroRotator, FVector(3.0));
        Glow->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/MI_Telegraph.MI_Telegraph")));
        Glow->SetCastShadow(false);
        RaiderGlows.Add(Glow);
        Mesh->SetVisibility(false, true);
    }
    DriftCalm = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/MI_Drift.MI_Drift"));
    DriftDanger = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/MI_DriftDanger.MI_DriftDanger"));
    // Glowing air, for diving into the planet's atmosphere.
    HeatMesh = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), ShipRoot);
    HeatLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_Heat.M_Heat")), this);
    HeatMesh->SetMaterial(0, HeatLook);
    HeatMesh->SetCastShadow(false);
    HeatMesh->SetVisibility(false);
    HeatLight = NewObject<UPointLightComponent>(this);
    HeatLight->SetMobility(EComponentMobility::Movable);
    HeatLight->SetupAttachment(ShipRoot);
    HeatLight->SetRelativeLocation(FVector(5600.0, 0.0, 300.0));
    HeatLight->SetIntensityUnits(ELightUnits::Candelas);
    HeatLight->SetLightColor(FLinearColor(1.0f, 0.42f, 0.14f));
    HeatLight->SetAttenuationRadius(14000.0f);
    HeatLight->SetCastShadows(false);
    HeatLight->SetVisibility(false);
    HeatLight->RegisterComponent();
}

void ASwShipPawn::SetScriptedCommand(FVector Thrust, FVector PitchYawRoll, bool bFire, bool bBrake, bool bBoost, bool bAutoAim)
{
    bScripted = true;
    bScriptedAutoAim = bAutoAim;
    ScriptedCommand = PilotCommand{};
    ScriptedCommand.thrust = {Thrust.X, Thrust.Y, Thrust.Z};
    ScriptedCommand.pitchUp = PitchYawRoll.X;
    ScriptedCommand.yawRight = PitchYawRoll.Y;
    ScriptedCommand.rollRight = PitchYawRoll.Z;
    ScriptedCommand.bFire = bFire;
    ScriptedCommand.bBrake = bBrake;
    ScriptedCommand.bBoost = bBoost;
}

void ASwShipPawn::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!Sim)
    {
        return;
    }
    if (bArriving)
    {
        // Stay dark until the sky and planet are painted, then open on the finished view.
        APlayerController* PC = Cast<APlayerController>(GetController());
        if (PC && PC->PlayerCameraManager)
        {
            PC->PlayerCameraManager->SetManualCameraFade(1.0f, FLinearColor::Black, false);
            if (!SkyPainter->IsPainting())
            {
                bArriving = false;
                SkyPainter->SetHurry(false);
                PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 2.5f, FLinearColor::Black, false, false);
                if (!USwPilotSettings::Get()->bSeenControls && !FApp::IsUnattended() && !bScripted)
                {
                    bForgetKeys = true;
                    UGameplayStatics::SetGamePaused(this, true); // the very first time, the controls come first
                }
                UE_LOG(LogSpacewar, Log, TEXT("Arrival painted after %.1f s."), GetWorld()->GetTimeSeconds());
            }
        }
        return;
    }
    PilotCommand Command = ReadPilot(DeltaTime);
    if (bScripted)
    {
        Command = ScriptedCommand;
        FVector Aim;
        float A01 = 0.0f;
        float B01 = 0.0f;
        bool bThreat = false;
        if (bScriptedAutoAim && (AimPoint(Aim) || TargetPoint(Aim, A01, B01, bThreat)))
        {
            const FVector Local = Aim.GetSafeNormal();
            Command.yawRight = FMath::Clamp(FMath::Atan2(Local.Y, Local.X) * 2.5, -1.0, 1.0);
            Command.pitchUp = FMath::Clamp(FMath::Atan2(Local.Z, FVector2D(Local.X, Local.Y).Size()) * 2.5, -1.0, 1.0);
            Command.bFire = Local.X > 0.985;
            if (Weapon == WeaponKind::Missile) { Command.bFire = Sim->Arms().lock01 >= 1.0 && FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.2f) < 0.3f; } // fresh presses
        }
    }
    Command.weapon = Weapon;
    Command.bCruise = bCruiseWanted;
    Command.bJump = bJumpWanted;
    StepPassage(DeltaTime);
    // Between the stars time stands still outside; inside the ship life goes on.
    const double Alpha = Passage < 0.0f ? Sim->Advance(DeltaTime, Command) : 1.0;
    HandleEvents();
    PlaceWorld(Alpha, DeltaTime);
    UpdateEffects(DeltaTime);
    UpdateCameras(DeltaTime);
    const FVector EyeSite = ShipInSite.TransformPosition(EyeLocation());
    WreckView->Update(*Sim, Alpha, DeltaTime, ShipInSite, EyeSite);
    WeaponView->Update(*Sim, Alpha, DeltaTime, ShipInSite, EyeSite);
    UpdateJumpView(DeltaTime);
    UpdateFeel(DeltaTime);
    UpdateScreens(DeltaTime);
    UpdateSound(DeltaTime);
}

void ASwShipPawn::PlaceWorld(double Alpha, float DeltaTime)
{
    ShipInSite = Interpolate(Sim->PlayerPrevious(), Sim->Player().body, Alpha);
    const FTransform FromShip = ShipInSite.Inverse();
    SiteRoot->SetRelativeTransform(FromShip);
    NearRoot->SetRelativeRotation(FromShip.GetRotation());
    SkyRoot->SetRelativeRotation(FromShip.GetRotation());

    const FVector Metres = ShipInSite.GetLocation() / Cm;
    PlanetView->Place({Metres.X, Metres.Y, Metres.Z});
    const float Open = 1.0f - JumpView->Covers(); // none of this light reaches the ship inside the passage
    Sun->SetIntensity(26.0f * static_cast<float>(System.star.brightness) * PlanetView->SunVisible() * Open);
    PlanetShine->SetIntensity(FMath::Max(6.0f * PlanetView->ShineStrength(), 1.8f * (1.0f - PlanetView->SunVisible())) * Open); // never quite black: starlight
    PlanetShine->SetRelativeRotation(PlanetView->ShineDirection().Rotation());
    PlanetShine->SetLightColor(PlanetView->ShineColor());
    // Some suns stand below or ahead, and the chase camera looks at the dark side of the ship: a faint cool
    // light from over the shoulder keeps its shape readable, as a film crew would.
    const FVector ToSun = FromShip.GetRotation().RotateVector(-SunTurn.GetForwardVector());
    const float Seen = static_cast<float>(FVector::DotProduct(ToSun, FVector(-0.55, 0.0, 0.835)));
    const float Dark = FMath::SmoothStep(-0.35f, 0.25f, -Seen + 0.1f);
    Fill->SetIntensity(View == ESwView::Chase ? 2.4f * Dark * Open : 0.0f);
    // In a planet's shadow the eye opens up: starlight alone still shows the shape of the ship.
    SkyLight->SetIntensity(FMath::Lerp(7.0f, 1.4f, FMath::Clamp(PlanetView->SunVisible() + PlanetView->ShineStrength() + JumpView->Covers(), 0.0f, 1.0f)));

    PlaceRaiders(Alpha);
    PlaceRocks(Alpha);
    PlaceDust(DeltaTime);
    PlaceDriftLine();
}

void ASwShipPawn::PlaceRaiders(double Alpha)
{
    const std::vector<Raider>& All = Sim->Raiders();
    for (int32 i = 0; i < RaiderMeshes.Num(); ++i)
    {
        const bool bShown = i < static_cast<int32>(All.size());
        if (RaiderMeshes[i]->IsVisible() != bShown)
        {
            RaiderMeshes[i]->SetVisibility(bShown, true);
        }
        if (!bShown)
        {
            continue;
        }
        const Raider& Enemy = All[i];
        const std::vector<RigidState>& Before = Sim->RaidersPrevious();
        FTransform Place = Interpolate(i < static_cast<int32>(Before.size()) ? Before[i] : Enemy.craft.body, Enemy.craft.body, Alpha);
        Place.SetScale3D(FVector(2.2)); // the 29 m model stands in for a 64 m hunter
        RaiderMeshes[i]->SetRelativeTransform(Place);
        const bool bAlive = Enemy.craft.state == CraftState::Flying;
        const double Thrust = FMath::Max(0.001, (bAlive ? 0.25 : 0.0) + Enemy.craft.lastThrust01);
        for (int32 f = 0; f < 2; ++f)
        {
            RaiderFlames[i * 2 + f]->SetRelativeScale3D(FVector(0.75 * Thrust, 1.05, 1.05));
        }
        const bool bWarn = bAlive && (Enemy.phase == RaiderPhase::Telegraph || Enemy.phase == RaiderPhase::Firing);
        const double Size = bWarn ? (Enemy.phase == RaiderPhase::Telegraph ? 1.5 + 7.0 * FMath::Min(Enemy.phaseSeconds, 0.7) : 4.5) : 0.01;
        RaiderGlows[i]->SetRelativeScale3D(FVector(Size));
    }
}

void ASwShipPawn::PlaceRocks(double Alpha)
{
    TArray<FTransform> Places[4];
    for (const Rock& Stone : Sim->Rocks())
    {
        TArray<FTransform>& Into = Places[Stone.look % 4];
        if (Into.Num() < RocksPerShape)
        {
            Into.Add(FTransform(FQuat::Slerp(ToUnreal(Stone.previousOrientation), ToUnreal(Stone.orientation), Alpha),
                ToUnreal(Blend(Stone.previousMeters, Stone.positionMeters, Alpha)), FVector(FMath::Max(0.001, Stone.radiusMeters))));
        }
    }
    for (int32 i = 0; i < 4; ++i)
    {
        while (Places[i].Num() < RocksPerShape) { Places[i].Add(Hidden); }
        RockFields[i]->BatchUpdateInstancesTransforms(0, Places[i], false, false, true);
    }
}

void ASwShipPawn::PlaceDust(float DeltaTime)
{
    // Fine dust that wraps around the ship: the cheapest way to make speed visible. At cruise speed
    // the true motion would only flicker, so the dust passes no faster than the eye can follow.
    const FVector True = Direction(Sim->Player().body.velocityMps);
    const FVector V = True.GetClampedToMaxSize(1600.0);
    DustAt += V * DeltaTime;
    const FVector Ship = DustAt;
    const double Speed = V.Size();
    const FQuat Along = Speed > 1.0 ? FRotationMatrix::MakeFromX(V).ToQuat() : FQuat::Identity;
    TArray<FTransform> Motes;
    Motes.Reserve(DustCount);
    for (const FVector& Seed : DustSeeds)
    {
        FVector P;
        for (int32 a = 0; a < 3; ++a)
        {
            P[a] = Ship[a] + FMath::Fmod(FMath::Fmod(Seed[a] - Ship[a], DustBox) + DustBox, DustBox) - DustBox * 0.5;
        }
        const double Away = FVector::Dist(P, Ship);
        const double Fade = FMath::Clamp((DustBox * 0.5 - Away) / 90.0, 0.0, 1.0) * FMath::Clamp((Away - 50.0) / 40.0, 0.0, 1.0);
        const double Thick = 0.14 * Fade;
        Motes.Add(Fade > 0.01 ? FTransform(Along, (P - Ship) * Cm, FVector(Thick + Speed * 0.014 * Fade, Thick, Thick)) : Hidden);
    }
    DustMeshes->BatchUpdateInstancesTransforms(0, Motes, false, false, true);
}

void ASwShipPawn::PlaceDriftLine()
{
    const RigidState& Body = Sim->Player().body;
    DriftPath = Sim->PredictCoast(Body.positionMeters, Body.velocityMps, 28.0, DriftPoints);
    const Vec3d Centre = Sim->Config().plumb.positionMeters;
    double Closest = 1.0e12;
    TArray<FTransform> Marks;
    const bool bShow = View != ESwView::OnFoot && Sim->Player().state == CraftState::Flying && Body.velocityMps.Length() > 15.0
        && Sim->Cruise().phase != CruisePhase::On && Body.positionMeters.Length() < SiteSimulation::kSiteRadiusMeters;
    for (const Vec3d& Point : DriftPath)
    {
        Closest = FMath::Min(Closest, (Point - Centre).Length());
        const double Away = (Point - Body.positionMeters).Length();
        const double Size = FMath::Clamp((Away - 120.0) / 200.0, 0.0, 1.0) * Away * 0.0034;
        Marks.Add(bShow && Size > 0.05 ? FTransform(FQuat::Identity, ToUnreal(Point), FVector(Size)) : Hidden);
    }
    while (Marks.Num() < DriftPoints) { Marks.Add(Hidden); }
    DriftMarks->BatchUpdateInstancesTransforms(0, Marks, false, false, true);
    ClosestPassM = static_cast<float>(Closest);
    const bool bDanger = Closest < Sim->Config().plumb.tideDamageRadiusMeters;
    if (bDanger != bPathDanger) { DriftMarks->SetMaterial(0, bDanger && DriftDanger ? DriftDanger : DriftCalm); } // red: this way ends in the Plumb
    bPathDanger = bDanger;
}

void ASwShipPawn::HandleEvents()
{
    auto Jolt = [this](float Amount) { Trauma = FMath::Min(1.0f, Trauma + Amount); };
    auto Vary = []() { return FMath::FRandRange(0.93f, 1.06f); };
    const std::vector<SiteEvent> Events = Sim->TakeEvents();
    // A crash reports itself and the damage it did, one after the other at the same point: one sound is enough.
    auto FromCrash = [&Events](const SiteEvent& Event) -> const SiteEvent* {
        for (const SiteEvent& Other : Events)
        {
            if (Other.kind == SiteEventKind::Collision && Other.craftId == Event.craftId && (Other.positionMeters - Event.positionMeters).Length() < 0.01) { return &Other; }
        }
        return nullptr;
    };
    for (const SiteEvent& Event : Events)
    {
        WreckView->OnEvent(Event);
        WeaponView->OnEvent(Event);
        const FVector Where = ToUnreal(Event.positionMeters);
        const bool bMine = Event.craftId == SiteSimulation::kPlayerId;
        const double Away = (Event.positionMeters - Sim->Player().body.positionMeters).Length();
        const float Near = static_cast<float>(FMath::Clamp(1.0 - Away / 2500.0, 0.0, 1.0)); // how much of it reaches our own hull
        switch (Event.kind)
        {
        case SiteEventKind::ShotFired:
            if (bMine)
            {
                Jolt(0.035f);
                Rumble.Pulse(0.14f, 0.55f, 0.18f); // long enough that rapid fire feels like one steady purr
                PlayOneOf(TEXT("S_Blaster"), 6, 0.42f, Vary());
            }
            else { PlayOneOf(TEXT("S_RaiderShot"), 3, 0.26f, Vary()); }
            break;
        case SiteEventKind::RailFired:
            Jolt(0.5f);
            Rumble.Pulse(1.0f, 1.0f, 0.38f);
            Play(TEXT("S_RailFire"), 0.8f, Vary());
            break;
        case SiteEventKind::RailHit:
            Play(TEXT("S_RailHit"), 0.35f + 0.45f * Near, Vary());
            break;
        case SiteEventKind::MissileLaunched:
            if (bMine) { Jolt(0.12f); Rumble.Pulse(0.65f, 0.3f, 0.22f); Play(TEXT("S_MissileLaunch"), 0.40f, Vary()); }
            else { Play(TEXT("S_MissileLaunch"), 0.15f, Vary()); }
            break;
        case SiteEventKind::MissileHit:
        case SiteEventKind::MissileShotDown:
            Play(TEXT("S_MissileHit"), bMine && Event.kind == SiteEventKind::MissileHit ? 0.9f : 0.12f + 0.28f * Near, Vary());
            Rumble.Pulse(0.5f * Near, 0.2f * Near, 0.3f);
            break;
        case SiteEventKind::BeamOverheated:
            Play(TEXT("S_BeamHot"), 0.40f);
            WeaponShown = 2.0f;
            break;
        case SiteEventKind::ShieldHit:
        case SiteEventKind::HullHit:
            if (!bMine || Sim->Player().state == CraftState::Destroyed) { break; }
            if (const SiteEvent* Crash = FromCrash(Event))
            {
                Flash = FMath::Max(Flash, FMath::Clamp(static_cast<float>(Crash->size) / 70.0f, 0.15f, 1.0f));
            }
            else
            {
                const bool bShield = Event.kind == SiteEventKind::ShieldHit;
                Jolt(bShield ? 0.28f : 0.45f);
                Flash = 1.0f;
                Rumble.Pulse(bShield ? 0.35f : 0.9f, bShield ? 0.7f : 0.5f, bShield ? 0.16f : 0.28f);
                PlayOneOf(bShield ? TEXT("S_ShieldHit") : TEXT("S_HullHit"), 3, bShield ? 0.8f : 1.0f, Vary());
            }
            break;
        case SiteEventKind::DryFire:
            DryShown = 1.2f;
            Rumble.Pulse(0.0f, 0.35f, 0.08f);
            Play(TEXT("S_Refuse"), 0.4f, 1.25f);
            break;
        case SiteEventKind::Collision:
            if (bMine)
            {
                const float Hard = FMath::Clamp(static_cast<float>(Event.size) / 70.0f, 0.12f, 1.0f);
                Jolt(Hard);
                Rumble.Pulse(FMath::Min(1.0f, 0.3f + Hard), 0.5f * Hard, 0.25f + 0.45f * Hard);
                if (Event.size > 12.0) { PlayOneOf(TEXT("S_Crash"), 3, 0.35f + 0.5f * Hard, Vary()); }
                else if (GetWorld()->GetTimeSeconds() - ScrapeSeconds > 0.8f)
                {
                    ScrapeSeconds = GetWorld()->GetTimeSeconds();
                    Play(TEXT("S_Scrape"), 0.4f, Vary());
                }
            }
            break;
        case SiteEventKind::CraftBreaking:
            if (bMine) { bCruiseWanted = bJumpWanted = false; }
            if (bMine) { Play(TEXT("S_Breakup"), 0.95f); } // its main blast comes two seconds in, when the ship parts
            break;
        case SiteEventKind::InternalBlast:
            if (bMine) { Jolt(0.5f); Rumble.Pulse(0.8f, 0.6f, 0.2f); }
            PlayOneOf(TEXT("S_Blast"), 3, bMine ? 0.7f : 0.15f * Near, Vary());
            break;
        case SiteEventKind::CraftDestroyed:
            Play(TEXT("S_Explosion"), bMine ? 0.45f : 0.25f + 0.5f * Near, Vary());
            Jolt(bMine ? 1.0f : 0.5f * Near);
            Rumble.Pulse(bMine ? 1.0f : 0.7f * Near, bMine ? 1.0f : 0.3f * Near, bMine ? 1.2f : 0.5f);
            if (bMine)
            {
                bCruiseWanted = bJumpWanted = false;
                if (Crew) { TakeHelm(); }
                SetView(ESwView::Chase);
            }
            break;
        case SiteEventKind::CruiseStarted:
            Play(TEXT("S_CruiseGo"), 0.8f);
            Rumble.Pulse(1.0f, 0.5f, 0.6f);
            Jolt(0.35f);
            break;
        case SiteEventKind::CruiseEnded:
            Play(TEXT("S_CruiseEnd"), 0.7f);
            Rumble.Pulse(0.7f, 0.2f, 0.4f);
            bCruiseWanted = false;
            break;
        case SiteEventKind::CruiseRefused:
            Play(TEXT("S_Refuse"), 0.55f);
            Rumble.Pulse(0.0f, 0.5f, 0.2f);
            RefusedShown = 2.0f;
            bCruiseWanted = false;
            break;
        case SiteEventKind::JumpStarted:
            Play(TEXT("S_JumpGo"), 0.9f);
            Rumble.Pulse(1.0f, 1.0f, 1.3f);
            Jolt(1.0f);
            bJumpWanted = false;
            break;
        case SiteEventKind::JumpRefused:
            Play(TEXT("S_Refuse"), 0.55f);
            Rumble.Pulse(0.0f, 0.5f, 0.2f);
            JumpRefusedShown = 2.5f;
            bJumpWanted = false;
            break;
        case SiteEventKind::PlayerRestarted:
            Stick = FVector2D::ZeroVector;
            Trauma = 0.0f;
            WreckWatch = 0.0f;
            bCruiseWanted = bJumpWanted = false;
            bRestartFade = false;
            bAssistOn = true;
            WreckView->Reset();
            WeaponView->Reset();
            ApplyVisibility();
            if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->PlayerCameraManager)
            {
                PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 1.2f, FLinearColor::Black, false, false);
            }
            break;
        default:
            break;
        }
    }
}

void ASwShipPawn::UpdateEffects(float DeltaTime)
{
    const Craft& Player = Sim->Player();
    const bool bCruising = Sim->Cruise().phase == CruisePhase::On;
    const float Thrust = Player.state != CraftState::Flying ? 0.0f : bCruising ? 1.0f : static_cast<float>(Player.lastThrust01);
    Turbo = FMath::FInterpTo(Turbo, Player.bBoosting || bCruising ? 1.0f : 0.0f, DeltaTime, 6.0f); // the turbo flame is longer and whiter
    for (int32 i = 0; i < Flames.Num(); ++i)
    {
        const double R = Engines[i].Radius / Cm;
        const double Flicker = 1.0 + 0.05 * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.0 + i * 2.1);
        // No thrust means no flame.
        Flames[i]->SetRelativeScale3D(FVector(FMath::Max(0.001, R * (0.25 + 1.0 * Thrust + 0.9 * Turbo) * FMath::Min(1.0f, Thrust * 6.0f) * Flicker), R * 0.84, R * 0.84));
        FlameLooks[i]->SetScalarParameterValue(TEXT("Power"), Thrust + 0.8f * Turbo);
    }

    UpdateHeat();
    Trauma = FMath::Max(0.0f, Trauma - DeltaTime * 1.3f);
    Flash = FMath::Max(0.0f, Flash - DeltaTime * 2.5f);
}

void ASwShipPawn::UpdateHeat()
{
    const float Heat = Sim->Player().state == CraftState::Flying ? static_cast<float>(Sim->AirHeat01()) : 0.0f;
    const bool bOn = Heat > 0.02f && View == ESwView::Chase;
    const float Wild = 0.85f + 0.15f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 23.0f);
    // The glowing air streams away from wherever the ship is heading.
    const FVector Way = ShipInSite.GetRotation().UnrotateVector(Direction(Sim->Player().body.velocityMps)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
    if (HeatMesh->GetVisibleFlag() != bOn) { HeatMesh->SetVisibility(bOn); }
    if (bOn)
    {
        // Wraps the whole ship and trails behind it.
        HeatMesh->SetRelativeLocationAndRotation(Way * -600.0, FRotationMatrix::MakeFromXZ(Way, FVector::UpVector).ToQuat());
        HeatMesh->SetRelativeScale3D(FVector(64.0, 50.0, 20.0) * (0.96 + 0.05 * Wild));
        HeatLook->SetScalarParameterValue(TEXT("Heat"), Heat * Wild);
    }
    if (HeatLight->GetVisibleFlag() != bOn) { HeatLight->SetVisibility(bOn); }
    HeatLight->SetIntensity(90000.0f * Heat * Heat * Wild);
}

void ASwShipPawn::UpdateScreens(float DeltaTime)
{
    if (View == ESwView::Chase)
    {
        return;
    }
    const Craft& Player = Sim->Player();
    const Vec3d Centre = Sim->Config().plumb.positionMeters;
    const Vec3d Offset = Player.body.positionMeters - Centre;
    FSwInstrumentData Data;
    Data.Hull01 = Player.hull / Player.hullMax;
    Data.Shield01 = Player.shield / Player.shieldMax;
    Data.Boost01 = Player.boostCharge;
    Data.Thrust01 = Player.lastThrust01;
    Data.SpeedMps = Player.body.velocityMps.Length();
    Data.PlumbRangeM = Offset.Length();
    Data.PlumbPullMps2 = Sim->Config().plumb.AccelerationAt(Player.body.positionMeters).Length();
    Data.NearestPassM = ClosestPassM;
    Data.bWarning = bPathDanger;
    Data.bAssist = bAssistOn;
    const ArmsState& Arms = Sim->Arms();
    Data.Weapon = static_cast<int32>(Weapon);
    Data.BeamHeat01 = Arms.beamHeat01;
    Data.bBeamLocked = Arms.bBeamOverheated;
    Data.RailCharge01 = Arms.railCharge01;
    Data.RailReload01 = Arms.railReload01;
    Data.Missiles = Arms.missiles;
    Data.MissilesMax = Arms.missilesMax;
    Data.Lock01 = Arms.lock01;
    Data.AltitudeM = Sim->AltitudeMeters();
    Data.Cruise = static_cast<int32>(Sim->Cruise().phase);
    Data.Spool01 = Sim->Cruise().spool01;
    Data.Heat01 = Sim->AirHeat01();
    Data.SystemName = UTF8_TO_TCHAR(System.name.c_str());
    Data.AimedName = AimedStarName();
    Data.PlumbTideM = static_cast<float>(Sim->Config().plumb.tideDamageRadiusMeters);
    Data.PlumbLossM = static_cast<float>(Sim->Config().plumb.lossRadiusMeters);
    Data.JumpSpool01 = Sim->Jump().bSpooling ? Sim->Jump().spool01 : 0.0f;
    Data.bPassage = IsInPassage();
    Data.ShipOnMap = FVector2D(Offset.x, Offset.y);
    const Vec3d Nose = Player.body.orientation.Forward();
    Data.ShipHeading = FVector2D(Nose.x, Nose.y).GetSafeNormal();
    for (const Vec3d& Point : DriftPath) { Data.Path.Add(FVector2D(Point.x - Centre.x, Point.y - Centre.y)); }
    for (const Raider& Enemy : Sim->Raiders()) { Data.Hostiles.Add(FVector2D(Enemy.craft.body.positionMeters.x - Centre.x, Enemy.craft.body.positionMeters.y - Centre.y)); }
    if (const Raider* Enemy = Sim->TargetRaider())
    {
        Data.TargetRangeM = (Enemy->craft.body.positionMeters - Player.body.positionMeters).Length();
        Data.TargetHull01 = Enemy->craft.hull / Enemy->craft.hullMax;
    }
    const FRotator Attitude = ShipInSite.Rotator();
    Data.PitchDeg = Attitude.Pitch;
    Data.RollDeg = Attitude.Roll;
    Screens->Refresh(Data, DeltaTime);
}

void ASwShipPawn::SetView(ESwView NewView)
{
    View = NewView;
    ChaseCamera->SetActive(View == ESwView::Chase);
    CockpitCamera->SetActive(View == ESwView::Cockpit);
    ApplyVisibility();
}

void ASwShipPawn::ApplyVisibility()
{
    const bool bInside = View != ESwView::Chase;
    const bool bWhole = Sim && Sim->Player().state != CraftState::Destroyed;
    for (UStaticMeshComponent* Mesh : Exterior) { Mesh->SetVisibility(!bInside && bWhole); }
    for (UStaticMeshComponent* Mesh : Interior) { Mesh->SetVisibility(bInside); }
    for (ULightComponent* Light : RoomLights) { Light->SetVisibility(bInside); }
    // Eyes adjust to the darker rooms.
    const float Exposure = View == ESwView::OnFoot ? 1.45f : View == ESwView::Cockpit ? 2.1f : 1.9f;
    Look->Settings.AutoExposureMinBrightness = Look->Settings.AutoExposureMaxBrightness = Exposure;
}

void ASwShipPawn::LeaveHelm()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || Crew || Sim->Player().state != CraftState::Flying)
    {
        return;
    }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    Crew = GetWorld()->SpawnActor<ASwCrewCharacter>(ASwCrewCharacter::StaticClass(), FVector(1700.0, 0.0, 284.0), FRotator(0.0, 180.0, 0.0), Params);
    if (Crew)
    {
        Crew->SetShip(this);
        SetView(ESwView::OnFoot);
        PC->Possess(Crew);
        PC->SetControlRotation(FRotator(0.0, 180.0, 0.0));
    }
}

void ASwShipPawn::TakeHelm()
{
    if (!Crew)
    {
        return;
    }
    AController* Pilot = Crew->GetController();
    ASwCrewCharacter* Leaving = Crew;
    Crew = nullptr;
    WasDown.Empty();
    if (Pilot)
    {
        Pilot->Possess(this);
    }
    Leaving->Destroy();
    SetView(ESwView::Cockpit);
}

bool ASwShipPawn::AimPoint(FVector& OutWorld) const
{
    const Raider* Enemy = Sim ? Sim->TargetRaider() : nullptr;
    if (!Enemy || !Sim->PlayerCanFight() || Weapon == WeaponKind::Missile)
    {
        return false;
    }
    Vec3d Aim;
    double Seconds = 0.0;
    const RigidState& Body = Sim->Player().body;
    if (Weapon == WeaponKind::Beam)
    {
        Aim = (Enemy->craft.body.positionMeters - Body.positionMeters).Normalized(); // light needs no lead
    }
    else
    {
        Sim->SolveAim(Body.positionMeters, Body.velocityMps, Enemy->craft.body.positionMeters, Enemy->craft.body.velocityMps,
            Weapon == WeaponKind::Rail ? SiteSimulation::kRailSpeed : SiteSimulation::kPlayerShotSpeed, Aim, Seconds);
    }
    OutWorld = ShipInSite.GetRotation().UnrotateVector(Direction(Aim)) * 140000.0;
    return true;
}

TArray<FVector> ASwShipPawn::IncomingMissiles() const
{
    TArray<FVector> All;
    for (const Missile& Round : Sim->Missiles())
    {
        if (Round.targetId == SiteSimulation::kPlayerId && Round.ownerId != SiteSimulation::kPlayerId)
        {
            All.Add(ShipInSite.InverseTransformPosition(ToUnreal(Round.positionMeters)));
        }
    }
    return All;
}

TArray<ASwShipPawn::FOther> ASwShipPawn::OtherRaiders() const
{
    TArray<FOther> All;
    const Raider* Target = Sim->TargetRaider();
    for (const Raider& Enemy : Sim->Raiders())
    {
        if (&Enemy != Target && Enemy.craft.state == CraftState::Flying)
        {
            All.Add({ShipInSite.InverseTransformPosition(ToUnreal(Enemy.craft.body.positionMeters)), Enemy.phase == RaiderPhase::Telegraph || Enemy.phase == RaiderPhase::Firing});
        }
    }
    return All;
}

void ASwShipPawn::PlayStep() { PlayOneOf(TEXT("S_Step"), 8, 0.5f, FMath::FRandRange(0.92f, 1.08f)); }

bool ASwShipPawn::TargetPoint(FVector& OutWorld, float& OutHull01, float& OutShield01, bool& bOutThreat) const
{
    const Raider* Enemy = Sim ? Sim->TargetRaider() : nullptr;
    if (!Enemy)
    {
        return false;
    }
    OutWorld = ShipInSite.InverseTransformPosition(ToUnreal(Enemy->craft.body.positionMeters));
    OutHull01 = Enemy->craft.hull / Enemy->craft.hullMax;
    OutShield01 = Enemy->craft.shield / Enemy->craft.shieldMax;
    bOutThreat = Enemy->phase == RaiderPhase::Telegraph || Enemy->phase == RaiderPhase::Firing;
    return true;
}

FVector ASwShipPawn::SiteToWorld(FVector SiteMetres) const { return ShipInSite.InverseTransformPosition(SiteMetres * Cm); }

FVector ASwShipPawn::GetSitePositionMetres() const { return Sim ? Direction(Sim->Player().body.positionMeters) : FVector::ZeroVector; }

FString ASwShipPawn::DescribeState() const
{
    if (!Sim) { return TEXT("no simulation"); }
    const Craft& Player = Sim->Player();
    return FString::Printf(TEXT("t=%.1f state=%s speed=%.0f hull=%.0f shield=%.0f raiders=%d wins=%d losses=%d plumb=%.0fm view=%d heading=%.0f"),
        Sim->Seconds(), Player.state == CraftState::Flying ? TEXT("flying") : TEXT("destroyed"), Player.body.velocityMps.Length(), Player.hull, Player.shield,
        static_cast<int32>(Sim->Raiders().size()), Sim->RaidersDestroyed(), Sim->PlayerLosses(), Player.body.positionMeters.Length(), static_cast<int32>(View), ShipInSite.Rotator().Yaw)
        + FString::Printf(TEXT(" pitch=%.1f weapon=%d heat=%.2f charge=%.2f missiles=%d lock=%.2f flying=%d wreck=%d rocks=%d cruise=%d alt=%.0fkm air=%.2f turrets=%d rumble=%.2f/%.2f"),
            ShipInSite.Rotator().Pitch, static_cast<int32>(Weapon), Sim->Arms().beamHeat01, Sim->Arms().railCharge01, Sim->Arms().missiles, Sim->Arms().lock01,
            static_cast<int32>(Sim->Missiles().size()), static_cast<int32>(Sim->Wreckage().size()), static_cast<int32>(Sim->Rocks().size()), static_cast<int32>(Sim->Cruise().phase),
            Sim->AltitudeMeters() / 1000.0, Sim->AirHeat01(), static_cast<int32>(Sim->Turrets().size()), Rumble.Current().X, Rumble.Current().Y)
        + FString::Printf(TEXT(" sun=%.2f/%.1f%s shine=%.2f sky=%.1f covers=%.2f"), PlanetView->SunVisible(), Sun->Intensity, Sun->ShouldRender() ? TEXT("") : TEXT("(hidden)"),
            PlanetView->ShineStrength(), SkyLight->Intensity, JumpView->Covers());
}

void ASwShipPawn::PressPad(FKey Key, float Amount)
{
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
        const bool bAxis = Key.IsAnalog();
        PC->InputKey(bAxis ? FInputKeyEventArgs(nullptr, Device, Key, Amount, GetWorld()->GetDeltaSeconds(), 1, FPlatformTime::Cycles64())
                           : FInputKeyEventArgs(nullptr, Device, Key, Amount > 0.0f ? IE_Pressed : IE_Released, Amount, false, FPlatformTime::Cycles64()));
    }
}

FVector2D ASwShipPawn::ShipPointOnScreen(FVector ShipCm) const
{
    FVector2D At = FVector2D::ZeroVector;
    int32 W = 1;
    int32 H = 1;
    if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        PC->ProjectWorldLocationToScreen(ShipCm, At, true);
        PC->GetViewportSize(W, H);
    }
    return FVector2D(At.X / W, At.Y / H);
}

void ASwShipPawn::PlaceShipForTest(FVector SiteMetres, FVector NoseToward, FVector VelocityMps)
{
    RigidState& Body = Sim->MutablePlayer().body;
    Body.positionMeters = {SiteMetres.X, SiteMetres.Y, SiteMetres.Z};
    Body.velocityMps = {VelocityMps.X, VelocityMps.Y, VelocityMps.Z};
    const FQuat Turn = FRotationMatrix::MakeFromXZ((NoseToward - SiteMetres).GetSafeNormal(), FVector::UpVector).ToQuat();
    Body.orientation = {Turn.W, Turn.X, Turn.Y, Turn.Z};
}

void ASwShipPawn::HurtForTest(float Hull, bool bEnemy)
{
    Craft* Target = bEnemy ? (Sim->MutableRaiders().empty() ? nullptr : &Sim->MutableRaiders()[0].craft) : &Sim->MutablePlayer();
    if (Target)
    {
        Target->shield = 0.0;
        Target->hull = Hull;
        Sim->Hit(*Target, Hull <= 0.0f ? 1.0 : 0.01, Target->body.positionMeters);
    }
}

void ASwShipPawn::StageForTest(float AheadMetres, bool bMissile)
{
    const RigidState& Body = Sim->Player().body;
    const Vec3d At = Body.positionMeters + Body.orientation.Rotate({AheadMetres, 0.25 * AheadMetres * (bMissile ? 1.0 : 0.1), 0.06 * AheadMetres});
    if (bMissile)
    {
        if (!Sim->MutableRaiders().empty())
        {
            Craft& Enemy = Sim->MutableRaiders()[0].craft;
            Enemy.body.positionMeters = At;
            const Vec3d Way = (Body.positionMeters - At).Normalized();
            const FQuat Turn = FRotationMatrix::MakeFromX(Direction(Way)).ToQuat();
            Enemy.body.orientation = {Turn.W, Turn.X, Turn.Y, Turn.Z};
            Sim->LaunchMissile(Enemy, {20.0, 0.0, -4.0}, SiteSimulation::kPlayerId);
        }
        return;
    }
    Sim->MutableRaiders().clear();
    Sim->SpawnRaider(At, Body.velocityMps);
}

void ASwShipPawn::StageRockForTest(FVector ShipMetres, float RadiusMetres)
{
    const RigidState& Body = Sim->Player().body;
    Sim->AddRock(Body.positionMeters + Body.orientation.Rotate({ShipMetres.X, ShipMetres.Y, ShipMetres.Z}), RadiusMetres, 7);
}

bool ASwShipPawn::IsPaintingWorld() const { return SkyPainter->IsPainting(); }

FVector ASwShipPawn::PlanetCentreMetres() const { return Direction(System.site.planet.centreMeters); }

float ASwShipPawn::PlanetRadiusMetres() const { return static_cast<float>(System.site.planet.radiusMeters); }
