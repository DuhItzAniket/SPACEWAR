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
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Site/SwCockpitScreens.h"
#include "Site/SwCrewCharacter.h"
#include "Site/SwSkyPainter.h"
#include "Sound/SoundWave.h"
#include "Spacewar.h"

using namespace SpacewarCore;

namespace
{
constexpr double Cm = 100.0;
constexpr int32 MaxShots = 256;
constexpr int32 MaxSparks = 360;
constexpr int32 DustCount = 420;
constexpr double DustBox = 700.0;
constexpr int32 DriftPoints = 70;
constexpr uint64 PlanetSalt = 0x51ull;       // an ocean world with rings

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
    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
    SkyLight->SetupAttachment(Root);
    Look = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Look"));
    Look->SetupAttachment(Root);
    SkyPainter = CreateDefaultSubobject<USwSkyPainter>(TEXT("SkyPainter"));
    Screens = CreateDefaultSubobject<USwCockpitScreens>(TEXT("Screens"));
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
    Sim = MakeUnique<SiteSimulation>();
    SunTurn = FRotationMatrix::MakeFromX(FVector(0.62, 0.58, -0.53).GetSafeNormal()).ToQuat();
    BuildLook();
    BuildShip();
    BuildSurroundings();
    SkyPainter->SetHurry(true);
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

void ASwShipPawn::Play(const TCHAR* Name, float Volume, float Pitch)
{
    if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Kestrel/Sounds/%s.%s"), Name, Name)))
    {
        UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
    }
}

void ASwShipPawn::UpdateSound(float DeltaTime)
{
    // Space is silent, so everything you hear comes through your own hull.
    auto Ensure = [this](TObjectPtr<UAudioComponent>& Slot, const TCHAR* Path) {
        if (!Slot)
        {
            Slot = NewObject<UAudioComponent>(this);
            Slot->SetSound(LoadObject<USoundBase>(nullptr, Path));
            Slot->bAllowSpatialization = false;
            Slot->RegisterComponent();
            Slot->SetVolumeMultiplier(0.01f);
            Slot->Play();
        }
    };
    Ensure(EngineSound, TEXT("/Game/Kestrel/Sounds/S_Engine.S_Engine"));
    Ensure(RoomSound, TEXT("/Game/Kestrel/Sounds/S_Room.S_Room"));
    const Craft& Player = Sim->Player();
    const bool bAlive = Player.state == CraftState::Flying;
    const float Thrust = bAlive ? static_cast<float>(Player.lastThrust01) : 0.0f;
    const float Where = View == ESwView::OnFoot ? 0.45f : 1.0f;
    EngineSound->SetVolumeMultiplier(bAlive ? (0.16f + 0.75f * Thrust) * Where : 0.01f);
    EngineSound->SetPitchMultiplier(0.72f + 0.55f * Thrust);
    RoomSound->SetVolumeMultiplier(View == ESwView::Chase ? 0.01f : 0.5f);
    if (Player.bBoosting && !bWasBoosting) { Play(TEXT("S_Boost"), 0.8f); }
    bWasBoosting = Player.bBoosting;
    uint32 Warning = 0;
    for (const Raider& Enemy : Sim->Raiders())
    {
        if (Enemy.phase == RaiderPhase::Telegraph) { Warning = Enemy.craft.id; }
    }
    if (Warning != 0 && Warning != WarnedRaider) { Play(TEXT("S_Warning"), 0.55f); }
    WarnedRaider = Warning;
}

void ASwShipPawn::BuildSurroundings()
{
    // Sky: painted from the home system's seed.
    UStaticMeshComponent* Dome = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), SkyRoot, FVector::ZeroVector, FRotator::ZeroRotator, FVector(600000.0));
    Dome->SetCastShadow(false);
    UMaterialInstanceDynamic* SkyLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_SkySeeded.M_SkySeeded")), this);
    Dome->SetMaterial(0, SkyLook);
    SkyPainter->Begin(kDebugUniverseSeed, SkyLook);

    UStaticMeshComponent* SunDisc = AddMesh(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), SkyRoot, -SunTurn.GetForwardVector() * 4.0e7, FRotator::ZeroRotator, FVector(2600.0));
    SunDisc->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_Sun.M_Sun")));
    SunDisc->SetCastShadow(false);

    // One huge world. Its true size and distance are kept as angles, so it stays put however far you fly.
    const FVector PlanetWay = FVector(0.72, -0.58, -0.36).GetSafeNormal();
    constexpr double PlanetDistance = 2.0e7;
    const double PlanetRadius = PlanetDistance * FMath::Sin(FMath::DegreesToRadians(31.0));
    const FQuat PlanetTilt = FRotator(0.0, 0.0, 0.0).Quaternion();
    auto PlacePlanetPart = [&](const TCHAR* Mesh, const TCHAR* Material, double Size, int32 Order) {
        UStaticMeshComponent* Part = AddMesh(Mesh, SkyRoot, PlanetWay * PlanetDistance, PlanetTilt.Rotator(), FVector(PlanetRadius / 100.0 * Size));
        UMaterialInstanceDynamic* PartLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, Material), this);
        PartLook->SetVectorParameterValue(TEXT("Eye"), FLinearColor(PlanetWay * (-PlanetDistance / PlanetRadius)));
        PartLook->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(-SunTurn.GetForwardVector()));
        PartLook->SetScalarParameterValue(TEXT("Size"), static_cast<float>(Size));
        Part->SetMaterial(0, PartLook);
        Part->SetCastShadow(false);
        Part->SetTranslucentSortPriority(Order);
        return PartLook;
    };
    SkyPainter->PaintPlanet(kDebugUniverseSeed ^ PlanetSalt, PlacePlanetPart(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), TEXT("/Game/Kestrel/Materials/M_Planet.M_Planet"), 1.045, -20));
    PlacePlanetPart(TEXT("/Game/Kestrel/Meshes/SM_Ring.SM_Ring"), TEXT("/Game/Kestrel/Materials/M_Ring.M_Ring"), 1.0, -19);

    const FVector PlumbAt = ToUnreal(Sim->Config().plumb.positionMeters);
    const TCHAR* Sphere = TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow");
    struct FShell { const TCHAR* Material; double Radius; };
    for (const FShell& Shell : {FShell{TEXT("/Game/Kestrel/Materials/M_PlumbCore.M_PlumbCore"), 60.0}, FShell{TEXT("/Game/Kestrel/Materials/M_PlumbHalo.M_PlumbHalo"), 620.0}})
    {
        UStaticMeshComponent* Mesh = AddMesh(Sphere, SiteRoot, PlumbAt, FRotator::ZeroRotator, FVector(Shell.Radius));
        Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Shell.Material));
        Mesh->SetCastShadow(false);
    }

    TArray<FTransform> Looks[4];
    for (const Rock& Stone : Sim->Rocks())
    {
        FRandomStream Random(static_cast<int32>(Stone.look));
        Looks[Stone.look % 4].Add(FTransform(Random.GetUnitVector().ToOrientationQuat(), ToUnreal(Stone.positionMeters), FVector(Stone.radiusMeters * 1.08)));
    }
    for (int32 i = 0; i < 4; ++i)
    {
        UInstancedStaticMeshComponent* Field = AddInstances(*FString::Printf(TEXT("/Game/Kestrel/Meshes/SM_Rock_%d.SM_Rock_%d"), i + 1, i + 1), SiteRoot, nullptr);
        Field->AddInstances(Looks[i], false);
    }

    auto Pool = [this](const TCHAR* Mesh, const TCHAR* Material, int32 Count) {
        UInstancedStaticMeshComponent* Component = AddInstances(Mesh, SiteRoot, Material);
        Component->SetCastShadow(false);
        TArray<FTransform> Empty;
        Empty.Init(Hidden, Count);
        Component->AddInstances(Empty, false);
        return Component;
    };
    PlayerShots = Pool(TEXT("/Game/Kestrel/Meshes/SM_Shot.SM_Shot"), TEXT("/Game/Kestrel/Materials/MI_ShotPlayer.MI_ShotPlayer"), MaxShots);
    RaiderShots = Pool(TEXT("/Game/Kestrel/Meshes/SM_Shot.SM_Shot"), TEXT("/Game/Kestrel/Materials/MI_ShotRaider.MI_ShotRaider"), MaxShots);
    SparkMeshes = Pool(TEXT("/Game/Kestrel/Meshes/SM_Shot.SM_Shot"), TEXT("/Game/Kestrel/Materials/MI_Spark.MI_Spark"), MaxSparks);
    DustMeshes = Pool(TEXT("/Game/Kestrel/Meshes/SM_Mote.SM_Mote"), TEXT("/Game/Kestrel/Materials/MI_Dust.MI_Dust"), DustCount);
    DriftMarks = Pool(TEXT("/Game/Kestrel/Meshes/SM_Mote.SM_Mote"), TEXT("/Game/Kestrel/Materials/MI_Drift.MI_Drift"), DriftPoints);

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
    for (int32 i = 0; i < 14; ++i)
    {
        UStaticMeshComponent* Mesh = AddMesh(Sphere, SiteRoot);
        UMaterialInstanceDynamic* BurstLook = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_Burst.M_Burst")), this);
        Mesh->SetMaterial(0, BurstLook);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibility(false);
        BurstMeshes.Add(Mesh);
        BurstLooks.Add(BurstLook);
    }
}

bool ASwShipPawn::Pressed(const FKey& Key)
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    const bool bDown = PC && PC->IsInputKeyDown(Key);
    bool& bBefore = WasDown.FindOrAdd(Key, true);
    const bool bResult = bDown && !bBefore;
    bBefore = bDown;
    return bResult;
}

PilotCommand ASwShipPawn::ReadPilot(float DeltaTime)
{
    PilotCommand Command;
    Command.bAssist = bAssistOn;
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        Stick = FVector2D::ZeroVector;
        return Command; // nobody at the helm: the ship coasts
    }
    if (Pressed(EKeys::Escape) || Pressed(EKeys::P) || Pressed(EKeys::Gamepad_Special_Right))
    {
        UGameplayStatics::SetGamePaused(this, true);
    }
    if (Pressed(EKeys::V) || Pressed(EKeys::Gamepad_FaceButton_Top))
    {
        SetView(View == ESwView::Chase ? ESwView::Cockpit : ESwView::Chase);
    }
    if (Pressed(EKeys::Z))
    {
        bAssistOn = !bAssistOn;
    }
    if (Pressed(EKeys::F) || Pressed(EKeys::Gamepad_DPad_Down))
    {
        LeaveHelm();
        return Command;
    }

    float DX = 0.0f;
    float DY = 0.0f;
    PC->GetInputMouseDelta(DX, DY);
    Stick += FVector2D(DX, DY) * 0.022f;
    Stick = Stick.GetClampedToMaxSize(1.0);
    Stick *= FMath::Exp(-1.1f * DeltaTime); // drifts back to centre when the mouse rests
    auto Key = [PC](const FKey& K) { return PC->IsInputKeyDown(K) ? 1.0 : 0.0; };
    auto Axis = [PC](const FKey& K) { const float V = PC->GetInputAnalogKeyState(K); return FMath::Abs(V) > 0.12f ? static_cast<double>(V) : 0.0; };
    auto Shape = [](double V) { const double A = FMath::Abs(V); return A < 0.03 ? 0.0 : FMath::Sign(V) * FMath::Pow(A, 1.35); };

    Command.yawRight = Shape(Stick.X) + Axis(EKeys::Gamepad_RightX) + Key(EKeys::Right) - Key(EKeys::Left);
    Command.pitchUp = Shape(Stick.Y) + Axis(EKeys::Gamepad_RightY) + Key(EKeys::Up) - Key(EKeys::Down);
    Command.rollRight = Key(EKeys::E) - Key(EKeys::Q) + Key(EKeys::Gamepad_RightShoulder) - Key(EKeys::Gamepad_LeftShoulder);
    Command.thrust.x = Key(EKeys::W) - Key(EKeys::S) + Axis(EKeys::Gamepad_LeftY);
    Command.thrust.y = Key(EKeys::D) - Key(EKeys::A) + Axis(EKeys::Gamepad_LeftX);
    Command.thrust.z = Key(EKeys::SpaceBar) - Key(EKeys::LeftControl);
    Command.bBoost = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick);
    Command.bBrake = PC->IsInputKeyDown(EKeys::X) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
    Command.bMatchTarget = PC->IsInputKeyDown(EKeys::T) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
    Command.bFire = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > 0.4f;
    return Command;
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
        if (bScriptedAutoAim && AimPoint(Aim))
        {
            const FVector Local = Aim.GetSafeNormal();
            Command.yawRight = FMath::Clamp(FMath::Atan2(Local.Y, Local.X) * 2.5, -1.0, 1.0);
            Command.pitchUp = FMath::Clamp(FMath::Atan2(Local.Z, FVector2D(Local.X, Local.Y).Size()) * 2.5, -1.0, 1.0);
            Command.bFire = Local.X > 0.985;
        }
    }
    const double Alpha = Sim->Advance(DeltaTime, Command);
    HandleEvents();
    PlaceWorld(Alpha, DeltaTime);
    UpdateEffects(DeltaTime);
    UpdateCameras(DeltaTime);
    UpdateScreens(DeltaTime);
    UpdateSound(DeltaTime);
}

void ASwShipPawn::PlaceWorld(double Alpha, float DeltaTime)
{
    ShipInSite = Interpolate(Sim->PlayerPrevious(), Sim->Player().body, Alpha);
    const FTransform FromShip = ShipInSite.Inverse();
    SiteRoot->SetRelativeTransform(FromShip);
    SkyRoot->SetRelativeRotation(FromShip.GetRotation());

    PlaceRaiders(Alpha);
    PlaceShots(Alpha);
    PlaceDust(Sim->Player().body.positionMeters, Sim->Player().body.velocityMps);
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
        FTransform Place = Interpolate(Sim->RaidersPrevious()[i], Enemy.craft.body, Alpha);
        Place.SetScale3D(FVector(2.2)); // the 29 m model stands in for a 64 m hunter
        RaiderMeshes[i]->SetRelativeTransform(Place);
        const double Thrust = 0.25 + Enemy.craft.lastThrust01;
        for (int32 f = 0; f < 2; ++f)
        {
            RaiderFlames[i * 2 + f]->SetRelativeScale3D(FVector(0.75 * Thrust, 1.05, 1.05));
        }
        const bool bWarn = Enemy.phase == RaiderPhase::Telegraph || Enemy.phase == RaiderPhase::Firing;
        const double Size = bWarn ? (Enemy.phase == RaiderPhase::Telegraph ? 2.0 + 12.0 * Enemy.phaseSeconds : 7.0) : 0.01;
        RaiderGlows[i]->SetRelativeScale3D(FVector(Size));
    }
}

void ASwShipPawn::PlaceShots(double Alpha)
{
    TArray<FTransform> Mine;
    TArray<FTransform> Theirs;
    const FVector ShipVelocity = Direction(Sim->Player().body.velocityMps);
    for (const Shot& Round : Sim->Shots())
    {
        TArray<FTransform>& Into = Round.ownerId == SiteSimulation::kPlayerId ? Mine : Theirs;
        if (Into.Num() < MaxShots)
        {
            // Streaks line up with how the shot moves past the ship, which is what the eye sees.
            const FVector Along = Direction(Round.velocityMps) - ShipVelocity;
            const bool bMine = Round.ownerId == SiteSimulation::kPlayerId;
            Into.Add(FTransform(FRotationMatrix::MakeFromX(Along).ToQuat(), ToUnreal(Blend(Round.previousMeters, Round.positionMeters, Alpha)),
                bMine ? FVector(30.0, 5.5, 5.5) : FVector(18.0, 11.0, 11.0)));
        }
    }
    while (Mine.Num() < MaxShots) { Mine.Add(Hidden); }
    while (Theirs.Num() < MaxShots) { Theirs.Add(Hidden); }
    PlayerShots->BatchUpdateInstancesTransforms(0, Mine, false, true, true);
    RaiderShots->BatchUpdateInstancesTransforms(0, Theirs, false, true, true);
}

void ASwShipPawn::PlaceDust(const Vec3d& ShipMetres, const Vec3d& Velocity)
{
    // Fine dust that wraps around the ship: the cheapest way to make speed visible.
    const FVector Ship(ShipMetres.x, ShipMetres.y, ShipMetres.z);
    const FVector V(Velocity.x, Velocity.y, Velocity.z);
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
        Motes.Add(Fade > 0.01 ? FTransform(Along, P * Cm, FVector(Thick + Speed * 0.014 * Fade, Thick, Thick)) : Hidden);
    }
    DustMeshes->BatchUpdateInstancesTransforms(0, Motes, false, true, true);
}

void ASwShipPawn::PlaceDriftLine()
{
    const RigidState& Body = Sim->Player().body;
    DriftPath = Sim->PredictCoast(Body.positionMeters, Body.velocityMps, 28.0, DriftPoints);
    const Vec3d Centre = Sim->Config().plumb.positionMeters;
    double Closest = 1.0e12;
    TArray<FTransform> Marks;
    const bool bShow = View != ESwView::OnFoot && Sim->Player().state == CraftState::Flying && Body.velocityMps.Length() > 15.0;
    for (const Vec3d& Point : DriftPath)
    {
        Closest = FMath::Min(Closest, (Point - Centre).Length());
        const double Away = (Point - Body.positionMeters).Length();
        const double Size = FMath::Clamp((Away - 120.0) / 200.0, 0.0, 1.0) * Away * 0.0034;
        Marks.Add(bShow && Size > 0.05 ? FTransform(FQuat::Identity, ToUnreal(Point), FVector(Size)) : Hidden);
    }
    while (Marks.Num() < DriftPoints) { Marks.Add(Hidden); }
    DriftMarks->BatchUpdateInstancesTransforms(0, Marks, false, true, true);
    ClosestPassM = static_cast<float>(Closest);
    bPathDanger = Closest < Sim->Config().plumb.tideDamageRadiusMeters;
}

void ASwShipPawn::HandleEvents()
{
    for (const SiteEvent& Event : Sim->TakeEvents())
    {
        const FVector Where = ToUnreal(Event.positionMeters);
        const bool bMine = Event.craftId == SiteSimulation::kPlayerId;
        switch (Event.kind)
        {
        case SiteEventKind::ShotFired:
            if (bMine)
            {
                Trauma = FMath::Min(1.0f, Trauma + 0.035f);
                Play(*FString::Printf(TEXT("S_Blaster_%d"), FMath::RandRange(1, 3)), 0.42f, FMath::FRandRange(0.94f, 1.06f));
            }
            else { Play(TEXT("S_RaiderShot"), 0.22f, FMath::FRandRange(0.95f, 1.05f)); }
            break;
        case SiteEventKind::ShieldHit:
            AddBurst(Where, bMine ? 1500.0f : 900.0f, 0.35f, FLinearColor(0.25f, 0.75f, 1.0f), 6);
            if (bMine) { Trauma = FMath::Min(1.0f, Trauma + 0.28f); Flash = 1.0f; Play(TEXT("S_ShieldHit"), 0.8f, FMath::FRandRange(0.92f, 1.08f)); }
            break;
        case SiteEventKind::HullHit:
            AddBurst(Where, 1300.0f, 0.45f, FLinearColor(1.0f, 0.45f, 0.12f), 18);
            if (bMine) { Trauma = FMath::Min(1.0f, Trauma + 0.45f); Flash = 1.0f; Play(TEXT("S_HullHit"), 1.0f, FMath::FRandRange(0.90f, 1.06f)); }
            break;
        case SiteEventKind::Collision:
            AddBurst(Where, 1800.0f, 0.5f, FLinearColor(1.0f, 0.6f, 0.3f), 30);
            if (bMine) { Trauma = 1.0f; }
            break;
        case SiteEventKind::RockHit:
            AddBurst(Where, 700.0f, 0.35f, FLinearColor(1.0f, 0.62f, 0.3f), 8);
            break;
        case SiteEventKind::CraftDestroyed:
        case SiteEventKind::PlayerLostToPlumb:
            Play(TEXT("S_Explosion"), bMine ? 1.0f : 0.6f, bMine ? 0.85f : 1.0f);
            AddBurst(Where, 9000.0f, 0.5f, FLinearColor(1.0f, 0.80f, 0.55f), 90);
            for (int32 i = 0; i < 6; ++i) // a chain of smaller blasts running through the wreck
            {
                const float Spread = bMine ? 4200.0f : 3000.0f;
                AddBurst(Where + FMath::VRand() * FMath::FRandRange(0.2f, 1.0f) * Spread, FMath::FRandRange(3600.0f, 7600.0f), FMath::FRandRange(0.8f, 1.9f), FLinearColor(1.0f, FMath::FRandRange(0.28f, 0.46f), 0.08f), 14);
                Bursts.Last().Age = -0.11f * i;
            }
            Trauma = FMath::Min(1.0f, Trauma + (bMine ? 1.0f : 0.35f));
            if (bMine)
            {
                if (Crew) { TakeHelm(); }
                SetView(ESwView::Chase);
                ApplyVisibility();
                if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->PlayerCameraManager)
                {
                    PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 2.8f, FLinearColor::Black, false, true);
                }
            }
            break;
        case SiteEventKind::PlayerRestarted:
            Stick = FVector2D::ZeroVector;
            Trauma = 0.0f;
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

void ASwShipPawn::AddBurst(const FVector& SiteCm, float SizeCm, float Life, const FLinearColor& Color, int32 SparkCount)
{
    if (Bursts.Num() >= BurstMeshes.Num())
    {
        Bursts.RemoveAt(0);
    }
    // Blasts keep travelling with the fight instead of stopping dead in space.
    const FVector Base = Direction(Sim->Player().body.velocityMps) * Cm;
    Bursts.Add({SiteCm, Base, 0.0f, Life, SizeCm, Color});
    for (int32 i = 0; i < SparkCount && Sparks.Num() < MaxSparks; ++i)
    {
        Sparks.Add({SiteCm, Base + FMath::VRand() * FMath::Pow(FMath::FRand(), 1.6f) * 2.2f * SizeCm, 0.0f, Life * FMath::FRandRange(0.8f, 2.6f), SizeCm * FMath::FRandRange(0.0006f, 0.002f)});
    }
}

void ASwShipPawn::UpdateEffects(float DeltaTime)
{
    const Craft& Player = Sim->Player();
    const float Thrust = static_cast<float>(Player.lastThrust01);
    for (int32 i = 0; i < Flames.Num(); ++i)
    {
        const double R = Engines[i].Radius / Cm;
        const double Flicker = 1.0 + 0.05 * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.0 + i * 2.1);
        // No thrust means no flame.
        Flames[i]->SetRelativeScale3D(FVector(FMath::Max(0.001, R * (0.25 + 1.0 * Thrust) * FMath::Min(1.0f, Thrust * 6.0f) * Flicker), R * 0.84, R * 0.84));
        FlameLooks[i]->SetScalarParameterValue(TEXT("Power"), Thrust);
    }

    for (int32 i = Bursts.Num() - 1; i >= 0; --i)
    {
        Bursts[i].Age += DeltaTime;
        Bursts[i].Position += Bursts[i].Velocity * DeltaTime;
        if (Bursts[i].Age >= Bursts[i].Life) { Bursts.RemoveAt(i); }
    }
    for (int32 i = 0; i < BurstMeshes.Num(); ++i)
    {
        const bool bShown = i < Bursts.Num();
        BurstMeshes[i]->SetVisibility(bShown);
        if (bShown)
        {
            const float T = Bursts[i].Age / Bursts[i].Life;
            BurstMeshes[i]->SetRelativeLocation(Bursts[i].Position);
            if (T < 0.0f) { BurstMeshes[i]->SetVisibility(false); continue; }
            BurstMeshes[i]->SetRelativeScale3D(FVector(Bursts[i].Size / Cm * (0.15 + 0.85 * FMath::Sqrt(T))));
            BurstLooks[i]->SetScalarParameterValue(TEXT("Age"), T);
            BurstLooks[i]->SetVectorParameterValue(TEXT("Tint"), Bursts[i].Color);
        }
    }
    TArray<FTransform> Hot;
    for (int32 i = Sparks.Num() - 1; i >= 0; --i)
    {
        FSpark& S = Sparks[i];
        S.Age += DeltaTime;
        if (S.Age >= S.Life) { Sparks.RemoveAtSwap(i); continue; }
        S.Position += S.Velocity * DeltaTime;
        const double Left = 1.0 - S.Age / S.Life;
        Hot.Add(FTransform(FRotationMatrix::MakeFromX(S.Velocity - Direction(Player.body.velocityMps) * Cm).ToQuat(), S.Position, FVector(S.Size * 4.5, S.Size * 1.5, S.Size * 1.5) * Left));
    }
    while (Hot.Num() < MaxSparks) { Hot.Add(Hidden); }
    Hot.SetNum(MaxSparks);
    SparkMeshes->BatchUpdateInstancesTransforms(0, Hot, false, true, true);

    Trauma = FMath::Max(0.0f, Trauma - DeltaTime * 1.3f);
    Flash = FMath::Max(0.0f, Flash - DeltaTime * 2.5f);
}

void ASwShipPawn::UpdateCameras(float DeltaTime)
{
    const Craft& Player = Sim->Player();
    const Vec3d& Rates = Player.body.bodyRatesRadPs;
    CameraLag = FMath::VInterpTo(CameraLag, FVector(Rates.x, Rates.y, Rates.z), DeltaTime, 3.5f);
    const float Push = static_cast<float>(Player.lastThrust01) * (Player.bBoosting ? 1.7f : 1.0f);
    CameraPush = FMath::VInterpTo(CameraPush, FVector(Push, 0.0, 0.0), DeltaTime, 2.5f);

    const float Time = GetWorld()->GetTimeSeconds();
    const float Shake = Trauma * Trauma;
    auto Noise = [Time](float Offset) { return FMath::PerlinNoise1D(Time * 19.0f + Offset * 37.3f); };
    const FRotator Jolt(Noise(1.0f) * 2.2f * Shake, Noise(2.0f) * 2.2f * Shake, Noise(3.0f) * 3.5f * Shake);

    if (View == ESwView::Chase)
    {
        // The camera trails each turn, so the big ship swings across the frame with real weight.
        const FRotator Trail(FMath::RadiansToDegrees(-CameraLag.Y) * 0.30, FMath::RadiansToDegrees(-CameraLag.Z) * 0.36, FMath::RadiansToDegrees(-CameraLag.X) * 0.16);
        const FVector Back(-12600.0 - 1600.0 * CameraPush.X, 0.0, 3650.0);
        const FVector At = Trail.RotateVector(Back);
        const FVector Focus(6000.0, 0.0, 1250.0);
        ChaseCamera->SetRelativeLocationAndRotation(At, (Focus - At).Rotation() + FRotator(0.0, 0.0, Trail.Roll) + Jolt);
        ChaseCamera->SetFieldOfView(64.0f + 7.0f * CameraPush.X);
    }
    else if (View == ESwView::Cockpit)
    {
        const FVector Lean(-3.0 * CameraPush.X, -CameraLag.Z * 2.6, -CameraLag.Y * 1.8);
        CockpitCamera->SetRelativeLocationAndRotation(FVector(1830.0, 0.0, 318.0) + Lean,
            FRotator(-4.0 + CameraLag.Y * 3.0, CameraLag.Z * 5.0, CameraLag.X * 1.5) + Jolt * 0.6f);
    }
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
    Data.ShipOnMap = FVector2D(Offset.x, Offset.y);
    const Vec3d Nose = Player.body.orientation.Forward();
    Data.ShipHeading = FVector2D(Nose.x, Nose.y).GetSafeNormal();
    for (const Vec3d& Point : DriftPath) { Data.Path.Add(FVector2D(Point.x - Centre.x, Point.y - Centre.y)); }
    for (const Raider& Enemy : Sim->Raiders()) { Data.Hostiles.Add(FVector2D(Enemy.craft.body.positionMeters.x - Centre.x, Enemy.craft.body.positionMeters.y - Centre.y)); }
    if (const Raider* Enemy = Sim->NearestRaider())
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
    const bool bAlive = Sim && Sim->Player().state == CraftState::Flying;
    for (UStaticMeshComponent* Mesh : Exterior) { Mesh->SetVisibility(!bInside && bAlive); }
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
    const Raider* Enemy = Sim ? Sim->NearestRaider() : nullptr;
    if (!Enemy || Sim->Player().state != CraftState::Flying)
    {
        return false;
    }
    Vec3d Aim;
    double Seconds = 0.0;
    const RigidState& Body = Sim->Player().body;
    Sim->SolveAim(Body.positionMeters, Body.velocityMps, Enemy->craft.body.positionMeters, Enemy->craft.body.velocityMps, SiteSimulation::kPlayerShotSpeed, Aim, Seconds);
    OutWorld = ShipInSite.GetRotation().UnrotateVector(Direction(Aim)) * 140000.0;
    return true;
}

bool ASwShipPawn::TargetPoint(FVector& OutWorld, float& OutHull01, float& OutShield01, bool& bOutThreat) const
{
    const Raider* Enemy = Sim ? Sim->NearestRaider() : nullptr;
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
        static_cast<int32>(Sim->Raiders().size()), Sim->RaidersDestroyed(), Sim->PlayerLosses(), Player.body.positionMeters.Length(), static_cast<int32>(View), ShipInSite.Rotator().Yaw);
}
