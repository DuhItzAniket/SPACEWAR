// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// What the pilot's hands do and feel: controls, cameras, vibration and sound.
#include "Site/SwShipPawn.h"

#include "AudioMixerBlueprintLibrary.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Site/SwCrewCharacter.h"
#include "Sound/SoundBase.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"
#include "Spacewar.h"

using namespace SpacewarCore;

namespace
{
constexpr float LeaveHoldSeconds = 0.45f;
constexpr float JumpHoldSeconds = 0.5f;

float Volume(int32 Steps) { return FMath::Square(FMath::Clamp(Steps, 0, 10) / 8.0f); } // 8 is the level everything was mixed at
constexpr double TurnForFullTrail = 45.0; // degrees per second at which the camera trails the most
} // namespace

bool ASwShipPawn::Pressed(const FKey& Key)
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    const bool bDown = PC && PC->IsInputKeyDown(Key);
    bool& bBefore = WasDown.FindOrAdd(Key, true);
    // A tap can start and end within one slow frame, so the event counts as well as the state.
    const bool bResult = !bBefore && (bDown || (PC && PC->WasInputKeyJustPressed(Key)));
    bBefore = bDown;
    return bResult;
}

void ASwShipPawn::SelectWeapon(int32 Index)
{
    const WeaponKind Chosen = static_cast<WeaponKind>((Index % kWeaponCount + kWeaponCount) % kWeaponCount);
    WeaponShown = 2.5f;
    if (Chosen != Weapon)
    {
        Weapon = Chosen;
        Play(TEXT("S_Select"), 0.55f);
        Rumble.Pulse(0.0f, 0.35f, 0.07f);
    }
}

PilotCommand ASwShipPawn::ReadPilot(float DeltaTime)
{
    PilotCommand Command;
    Command.bAssist = bAssistOn;
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        // Nobody at the helm: the ship holds itself still, so there is time to walk around.
        Stick = FVector2D::ZeroVector;
        LeaveHeld = 0.0f;
        Command.bHelmEmpty = true;
        Command.bBrake = Sim->Cruise().phase != CruisePhase::On;
        return Command;
    }
    if (bForgetKeys)
    {
        // Back from the pause screen: keys still down there are not new presses here.
        bForgetKeys = false;
        WasDown.Empty();
        LeaveHeld = 0.0f;
    }
    if (Pressed(EKeys::Escape) || Pressed(EKeys::P) || Pressed(EKeys::Gamepad_Special_Right))
    {
        bForgetKeys = true;
        UGameplayStatics::SetGamePaused(this, true);
    }
    const bool bUse = Pressed(EKeys::Gamepad_FaceButton_Bottom);
    if (Sim->Player().state != CraftState::Flying)
    {
        // Remembered until it takes effect: at high frame rates some frames run no simulation step.
        const bool bPress = bUse || Pressed(EKeys::SpaceBar) || Pressed(EKeys::Enter) || Pressed(EKeys::LeftMouseButton);
        const bool bMay = Sim->Player().state == CraftState::Destroyed && Sim->SecondsUntilRestart() < Sim->Config().restartSeconds - 1.5;
        bSkipWanted |= bPress && bMay;
        Command.bSkipRestart = bSkipWanted;
        LeaveHeld = 0.0f;
        return Command;
    }
    bSkipWanted = false;
    if (Pressed(EKeys::V) || Pressed(EKeys::Gamepad_FaceButton_Top))
    {
        SetView(View == ESwView::Chase ? ESwView::Cockpit : ESwView::Chase);
    }
    if (Pressed(EKeys::Z) || Pressed(EKeys::Gamepad_DPad_Down))
    {
        bAssistOn = !bAssistOn;
        AssistShown = 2.5f;
        Play(TEXT("S_Select"), 0.5f, bAssistOn ? 1.1f : 0.8f);
        Rumble.Pulse(0.0f, 0.35f, 0.07f);
    }
    // D-pad up: a tap is the cruise drive, holding it is the jump to another star.
    const bool bUp = PC->IsInputKeyDown(EKeys::Gamepad_DPad_Up);
    const bool bTap = !bUp && UpHeld > 0.0f && UpHeld < JumpHoldSeconds;
    const bool bHeld = bUp && UpHeld < JumpHoldSeconds && UpHeld + DeltaTime >= JumpHoldSeconds;
    UpHeld = bUp ? UpHeld + DeltaTime : 0.0f;
    // Both keys are read even between the stars, so a press there is not taken for a new one on arrival.
    const bool bCruiseKey = Pressed(EKeys::C) || bTap;
    const bool bJumpKey = Pressed(EKeys::J) || bHeld;
    if (bCruiseKey && !IsInPassage())
    {
        bCruiseWanted = !bCruiseWanted;
        bJumpWanted = false;
    }
    if (bJumpKey && !IsInPassage())
    {
        bJumpWanted = !bJumpWanted;
        bCruiseWanted = false; // the jump drive needs the cruise drive's power
    }
    const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
    for (int32 i = 0; i < kWeaponCount; ++i)
    {
        if (Pressed(Numbers[i])) { SelectWeapon(i); }
    }
    if (Pressed(EKeys::Gamepad_DPad_Right) || PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) { SelectWeapon(static_cast<int32>(Weapon) + 1); }
    if (Pressed(EKeys::Gamepad_DPad_Left) || PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) { SelectWeapon(static_cast<int32>(Weapon) - 1); }

    // Holding A, so a stray press in a fight never throws you out of the seat.
    LeaveHeld = PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) && (bUse || LeaveHeld > 0.0f) ? LeaveHeld + DeltaTime : 0.0f;
    if (Pressed(EKeys::F) || LeaveHeld > LeaveHoldSeconds)
    {
        LeaveHeld = 0.0f;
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
    auto Shape = [](double V) { const double A = FMath::Abs(V); return A < 0.03 ? 0.0 : FMath::Sign(V) * FMath::Pow(A, 1.35); };
    // The engine already takes out the dead middle of the sticks; a soft curve makes small corrections easy.
    auto Axis = [PC, &Shape](const FKey& K) { return Shape(PC->GetInputAnalogKeyState(K)); };
    const double UpSign = USwPilotSettings::Get()->bStickUpClimbs ? 1.0 : -1.0;

    Command.yawRight = Shape(Stick.X) + Axis(EKeys::Gamepad_RightX) + Key(EKeys::Right) - Key(EKeys::Left);
    Command.pitchUp = UpSign * Shape(Stick.Y) + USwPilotSettings::Get()->LookUp(Axis(EKeys::Gamepad_RightY)) + Key(EKeys::Up) - Key(EKeys::Down);
    Command.rollRight = Key(EKeys::E) - Key(EKeys::Q) + Key(EKeys::Gamepad_RightShoulder) - Key(EKeys::Gamepad_LeftShoulder);
    Command.thrust.x = Key(EKeys::W) - Key(EKeys::S) + Axis(EKeys::Gamepad_LeftY);
    // The left stick is the throttle. Sliding needs a clear sideways push, so a sloppy one flies straight.
    const double Side = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    const bool bSlide = FMath::Abs(Side) > 0.6 && FMath::Abs(Side) > FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
    Command.thrust.y = Key(EKeys::D) - Key(EKeys::A) + (bSlide ? Side : 0.0);
    Command.thrust.z = Key(EKeys::SpaceBar) - Key(EKeys::LeftControl);
    Command.bBoost = PC->IsInputKeyDown(EKeys::LeftShift) || PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > 0.25f;
    if (Command.bBoost && Command.thrust.x > -0.2)
    {
        Command.thrust.x = 1.0; // the turbo pushes by itself
    }
    Command.bBrake = PC->IsInputKeyDown(EKeys::X) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
    Command.bMatchTarget = PC->IsInputKeyDown(EKeys::T) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
    Command.bFire = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) || PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > 0.3f;
    return Command;
}

FVector ASwShipPawn::EyeLocation() const
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    return PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : ChaseCamera->GetComponentLocation();
}

float ASwShipPawn::Tide01() const
{
    // How hard the Plumb is tearing at the hull: 0 outside its danger zone, 1 where the ship is lost.
    const PlumbField& Plumb = Sim->Config().plumb;
    const double Range = (Sim->Player().body.positionMeters - Plumb.positionMeters).Length();
    return Sim->Player().state != CraftState::Flying ? 0.0f
        : static_cast<float>(FMath::Clamp((Plumb.tideDamageRadiusMeters - Range) / (Plumb.tideDamageRadiusMeters - Plumb.lossRadiusMeters), 0.0, 1.0));
}

void ASwShipPawn::UpdateCameras(float DeltaTime)
{
    const Craft& Player = Sim->Player();
    const Vec3d& Rates = Player.body.bodyRatesRadPs;
    CameraLag = FMath::VInterpTo(CameraLag, FVector(Rates.x, Rates.y, Rates.z), DeltaTime, 3.5f);
    const bool bCruising = Sim->Cruise().phase == CruisePhase::On || IsInPassage();
    const float Push = bCruising ? 1.9f : static_cast<float>(Player.lastThrust01) * (Player.bBoosting ? 1.9f : 1.0f);
    CameraPush = FMath::VInterpTo(CameraPush, FVector(Push, 0.0, 0.0), DeltaTime, Player.bBoosting ? 4.0f : 2.5f);

    const float Time = GetWorld()->GetTimeSeconds();
    // Turbo, cruise and air shake the view a little for as long as they last.
    const float Rough = (Player.bBoosting ? 0.17f : 0.0f) + 0.40f * Tide01() + (bCruising ? 0.06f : 0.0f) + 0.55f * static_cast<float>(Sim->AirHeat01());
    const float Shake = FMath::Min(1.0f, FMath::Max(Trauma * Trauma, Rough * Rough * 2.0f));
    auto Noise = [Time](float Offset) { return FMath::PerlinNoise1D(Time * 19.0f + Offset * 37.3f); };
    const FRotator Jolt(Noise(1.0f) * 2.2f * Shake, Noise(2.0f) * 2.2f * Shake, Noise(3.0f) * 3.5f * Shake);

    if (View == ESwView::Chase)
    {
        // The camera trails each turn and aims behind it, so the ship moves across the frame in the
        // direction you steer: it rises when you climb. (Aiming at a point fixed to the ship did the opposite.)
        const FVector2D Turn(FMath::Clamp(FMath::RadiansToDegrees(CameraLag.Y), -TurnForFullTrail * 1.6, TurnForFullTrail * 1.6),
            FMath::Clamp(FMath::RadiansToDegrees(CameraLag.Z), -TurnForFullTrail * 1.6, TurnForFullTrail * 1.6));
        const FRotator Trail(-Turn.X * 0.12, -Turn.Y * 0.14, 0.0);
        const double Away = 1.0 + 1.3 * WreckWatch; // pulls back to show the whole wreck
        const FVector Back(-12600.0 * Away - 1600.0 * CameraPush.X, 0.0, 3650.0 * Away);
        const FVector At = FRotator(0.0, WreckWatch * 24.0, 0.0).RotateVector(Trail.RotateVector(Back));
        const FVector Focus(6000.0 * (1.0 - WreckWatch), 0.0, 1250.0 * (1.0 - WreckWatch));
        const FRotator Level = (Focus - FRotator(0.0, WreckWatch * 24.0, 0.0).RotateVector(Back)).Rotation();
        ChaseCamera->SetRelativeLocationAndRotation(At, Level + FRotator(-Turn.X * 0.195, -Turn.Y * 0.195, FMath::RadiansToDegrees(-CameraLag.X) * 0.16) + Jolt);
        ChaseCamera->SetFieldOfView(64.0f + 7.0f * CameraPush.X);
    }
    else if (View == ESwView::Cockpit)
    {
        const FVector Lean(-3.0 * CameraPush.X, -CameraLag.Z * 2.6, -CameraLag.Y * 1.8);
        CockpitCamera->SetRelativeLocationAndRotation(FVector(1830.0, 0.0, 318.0) + Lean,
            FRotator(-4.0 + CameraLag.Y * 3.0, CameraLag.Z * 5.0, CameraLag.X * 1.5) + Jolt * 0.6f);
        CockpitCamera->SetFieldOfView(84.0f + 3.0f * CameraPush.X);
    }
}

void ASwShipPawn::UpdateFeel(float DeltaTime)
{
    const Craft& Player = Sim->Player();
    const ArmsState& Arms = Sim->Arms();
    const bool bAlive = Player.state == CraftState::Flying;
    const bool bSeated = View != ESwView::OnFoot;
    const float Hands = bSeated ? 1.0f : 0.35f; // on foot you feel the ship through the deck only
    WeaponShown = FMath::Max(0.0f, WeaponShown - DeltaTime);
    AssistShown = FMath::Max(0.0f, AssistShown - DeltaTime);
    RefusedShown = FMath::Max(0.0f, RefusedShown - DeltaTime);
    DryShown = FMath::Max(0.0f, DryShown - DeltaTime);
    JumpRefusedShown = FMath::Max(0.0f, JumpRefusedShown - DeltaTime);
    if (Sim->Jump().bSpooling) { Rumble.Hold(0.55f * static_cast<float>(Sim->Jump().spool01), 0.45f * static_cast<float>(Sim->Jump().spool01)); }
    if (IsInPassage()) { Rumble.Hold(0.16f + 0.08f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.7f), 0.0f); }
    if (bAlive)
    {
        WreckWatch = 0.0f;
        bRestartFade = false;
        // The drive hums in your hands; the turbo kicks first and then roars.
        Rumble.Hold(0.10f * static_cast<float>(Player.lastThrust01) * Hands, 0.0f);
        if (Player.bBoosting)
        {
            TurboSeconds += DeltaTime;
            Rumble.Hold((0.50f + 0.45f * FMath::Exp(-TurboSeconds * 3.0f)) * Hands, 0.28f * Hands);
        }
        else { TurboSeconds = 0.0f; }
        // The closer to the Plumb, the harder its pull works on the hull.
        const double Range = (Player.body.positionMeters - Sim->Config().plumb.positionMeters).Length();
        const float Pull = FMath::Clamp(static_cast<float>((3200.0 - Range) / 2200.0), 0.0f, 1.0f);
        Rumble.Hold(0.75f * Pull * Pull * (0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 11.0f)), 0.0f);
        const float Heat = static_cast<float>(Sim->AirHeat01());
        Rumble.Hold(0.8f * Heat, 0.6f * Heat);
        // The screen edge pulses red while something you cannot see eats the hull.
        const bool bBurning = Sim->Config().planet.bAir && Sim->AltitudeMeters() < Sim->Config().planet.burnMeters;
        if (Tide01() > 0.0f || bBurning)
        {
            Flash = FMath::Max(Flash, 0.35f + 0.35f * FMath::Sin(GetWorld()->GetTimeSeconds() * 7.0f));
        }
        if (Sim->Beam().bOn) { Rumble.Hold(0.0f, 0.30f + 0.25f * static_cast<float>(Arms.beamHeat01)); }
        if (Arms.railCharge01 > 0.01) { Rumble.Hold(0.0f, 0.55f * static_cast<float>(Arms.railCharge01)); }
        const CruiseStatus& Cruise = Sim->Cruise();
        if (Cruise.phase == CruisePhase::Spooling) { Rumble.Hold(0.35f * static_cast<float>(Cruise.spool01) * Hands, 0.2f * static_cast<float>(Cruise.spool01) * Hands); }
        else if (Cruise.phase == CruisePhase::On) { Rumble.Hold(0.13f * Hands, 0.0f); }
    }
    else
    {
        WreckWatch = FMath::FInterpTo(WreckWatch, Player.state == CraftState::Destroyed ? 1.0f : 0.25f, DeltaTime, 0.5f);
        APlayerController* PC = GetWorld()->GetFirstPlayerController();
        if (Player.state == CraftState::Destroyed && !bRestartFade && Sim->SecondsUntilRestart() < 1.1 && PC && PC->PlayerCameraManager)
        {
            bRestartFade = true;
            PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 1.0f, FLinearColor::Black, false, true);
        }
    }
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    Rumble.Update(PC, DeltaTime);
}

void ASwShipPawn::Play(const TCHAR* Name, float Volume, float Pitch)
{
    if (USoundBase* Sound = FindSound(Name))
    {
        const USwPilotSettings* Settings = USwPilotSettings::Get();
        const float Level = Volume * ::Volume(Settings->MasterVolume) * ::Volume(Settings->EffectsVolume);
        if (Level > 0.002f) { UGameplayStatics::PlaySound2D(this, Sound, Level, Pitch); }
    }
}

USoundBase* ASwShipPawn::FindSound(const FString& Name)
{
    if (const TObjectPtr<USoundBase>* Known = Sounds.Find(Name))
    {
        return *Known;
    }
    USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Kestrel/Sounds/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (!Sound)
    {
        UE_LOG(LogSpacewar, Warning, TEXT("Missing sound %s. Run Tools/unreal/import_kestrel.py with SPACEWAR_PARTS=sounds."), *Name);
    }
    return Sounds.Add(Name, Sound);
}

void ASwShipPawn::LoadSounds()
{
    // All at once behind the dark opening, so nothing is read from disk in the middle of a fight.
    for (const TCHAR* Name : {TEXT("S_Engine"), TEXT("S_Room"), TEXT("S_Turbo"), TEXT("S_Cruise"), TEXT("S_Beam"), TEXT("S_Defence"), TEXT("S_Air"), TEXT("S_Vent"), TEXT("S_Groan"),
             TEXT("S_Boost"), TEXT("S_CruiseSpool"), TEXT("S_CruiseGo"), TEXT("S_CruiseEnd"), TEXT("S_RailCharge"), TEXT("S_RailFire"), TEXT("S_RailHit"), TEXT("S_MissileLock"),
             TEXT("S_MissileAlarm"), TEXT("S_MissileLaunch"), TEXT("S_MissileHit"), TEXT("S_BeamHot"), TEXT("S_Warning"), TEXT("S_Refuse"), TEXT("S_Select"),
             TEXT("S_Scrape"), TEXT("S_Explosion"), TEXT("S_Breakup"), TEXT("S_JumpSpool"), TEXT("S_JumpGo"), TEXT("S_Tunnel"), TEXT("S_JumpArrive"), TEXT("S_StarAim"),
             TEXT("S_Ambient_1"), TEXT("S_Ambient_2"), TEXT("S_Ambient_3"), TEXT("S_Menu")})
    {
        FindSound(Name);
    }
    const TPair<const TCHAR*, int32> Families[] = {{TEXT("S_Blaster"), 6}, {TEXT("S_RaiderShot"), 3}, {TEXT("S_ShieldHit"), 3}, {TEXT("S_HullHit"), 3},
        {TEXT("S_Crash"), 3}, {TEXT("S_Blast"), 3}, {TEXT("S_Step"), 8}};
    for (const auto& [Family, Count] : Families)
    {
        for (int32 i = 1; i <= Count; ++i) { FindSound(*FString::Printf(TEXT("%s_%d"), Family, i)); }
    }

    // Whatever the sliders say, the loudest moment stays clean.
    USubmixEffectDynamicsProcessorPreset* Limiter = NewObject<USubmixEffectDynamicsProcessorPreset>(this);
    FSubmixEffectDynamicsProcessorSettings Keep;
    Keep.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter;
    Keep.ThresholdDb = -1.5f;
    Keep.KneeBandwidthDb = 2.0f;
    Keep.LookAheadMsec = 5.0f;
    Keep.AttackTimeMsec = 2.0f;
    Keep.ReleaseTimeMsec = 120.0f;
    Limiter->SetSettings(Keep);
    UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(this, Limiter);
    MasterLimiter = Limiter;
}

void ASwShipPawn::PlayOneOf(const TCHAR* Family, int32 Count, float Volume, float Pitch)
{
    // Never the same recording twice in a row: that is what makes a game sound like a game.
    int32& Last = LastPlayed.FindOrAdd(Family, 0);
    const int32 Pick = FMath::RandRange(1, Count);
    Last = Pick == Last ? Pick % Count + 1 : Pick;
    Play(*FString::Printf(TEXT("%s_%d"), Family, Last), Volume, Pitch);
}

void ASwShipPawn::Loop(const TCHAR* Name, float Volume, float Pitch)
{
    const USwPilotSettings* Settings = USwPilotSettings::Get();
    const FString Which(Name);
    const bool bMusic = Which.StartsWith(TEXT("S_Ambient"));
    const bool bEngine = Which == TEXT("S_Engine") || Which == TEXT("S_Turbo") || Which == TEXT("S_Cruise") || Which == TEXT("S_Room") || Which == TEXT("S_Air") || Which == TEXT("S_Tunnel");
    // The first-time slider places, music 5 and engine 7, are the levels everything was mixed at.
    const float Level = bMusic ? FMath::Min(2.0f, 2.56f * ::Volume(Settings->MusicVolume)) : bEngine ? 1.306f * ::Volume(Settings->EngineVolume) : ::Volume(Settings->EffectsVolume);
    Volume *= ::Volume(Settings->MasterVolume) * Level;
    TObjectPtr<UAudioComponent>& Slot = Loops.FindOrAdd(Name);
    if (!Slot)
    {
        if (Volume < 0.005f || !FindSound(Name))
        {
            return;
        }
        Slot = NewObject<UAudioComponent>(this);
        Slot->SetSound(FindSound(Name));
        Slot->bAllowSpatialization = false;
        Slot->bAutoDestroy = false;
        Slot->RegisterComponent();
    }
    if (Volume < 0.005f)
    {
        if (Slot->IsPlaying()) { Slot->FadeOut(bMusic ? 4.0f : Which == TEXT("S_Tunnel") ? 0.6f : Which == TEXT("S_Turbo") || Which == TEXT("S_Cruise") ? 0.35f : 0.15f, 0.0f); }
        return;
    }
    // Needed again while it is still fading out: start over, or it would fall silent first.
    if (!Slot->IsPlaying() || Slot->GetPlayState() == EAudioComponentPlayState::FadingOut) { Slot->FadeIn(bMusic ? 5.0f : 0.06f, 1.0f); }
    Slot->SetVolumeMultiplier(Volume);
    Slot->SetPitchMultiplier(Pitch);
}

void ASwShipPawn::Announce(const TCHAR* Name, float Volume, bool bOn, bool bAgain)
{
    TObjectPtr<UAudioComponent>& Slot = Loops.FindOrAdd(Name);
    bool& bWas = Announced.FindOrAdd(Name, false);
    if (bOn && (!bWas || bAgain) && FindSound(Name))
    {
        if (!Slot)
        {
            Slot = NewObject<UAudioComponent>(this);
            Slot->SetSound(FindSound(Name));
            Slot->bAllowSpatialization = false;
            Slot->bAutoDestroy = false;
            Slot->RegisterComponent();
        }
        Slot->SetVolumeMultiplier(Volume * ::Volume(USwPilotSettings::Get()->MasterVolume) * ::Volume(USwPilotSettings::Get()->EffectsVolume));
        Slot->Play();
    }
    else if (!bOn && bWas && Slot)
    {
        Slot->FadeOut(0.1f, 0.0f);
    }
    bWas = bOn;
}

void ASwShipPawn::UpdateSound(float DeltaTime)
{
    // Space is silent, so everything you hear comes through your own hull.
    const Craft& Player = Sim->Player();
    const ArmsState& Arms = Sim->Arms();
    const CruiseStatus& Cruise = Sim->Cruise();
    const bool bAlive = Player.state == CraftState::Flying;
    const float Thrust = bAlive ? static_cast<float>(Player.lastThrust01) : 0.0f;
    const float Where = View == ESwView::OnFoot ? 0.45f : 1.0f;
    const bool bCruising = bAlive && Cruise.phase == CruisePhase::On;
    Loop(TEXT("S_Engine"), bAlive ? (0.22f + 0.69f * Thrust) * Where * (bCruising ? 0.5f : 1.0f) : 0.0f, 0.72f + 0.55f * Thrust);
    Loop(TEXT("S_Room"), bAlive && View != ESwView::Chase ? 0.5f : 0.0f);
    Loop(TEXT("S_Turbo"), Player.bBoosting ? 0.45f * Where : 0.0f);
    Loop(TEXT("S_Cruise"), bCruising ? 0.6f * Where : 0.0f);
    Loop(TEXT("S_Beam"), Sim->Beam().bOn ? 0.34f : 0.0f, 1.0f + 0.08f * static_cast<float>(Arms.beamHeat01));
    bool bTurret = false;
    for (const DefenceTurret& Turret : Sim->Turrets()) { bTurret |= Turret.bFiring; }
    Loop(TEXT("S_Defence"), bTurret ? 0.45f : 0.0f);
    const float Air = bAlive ? static_cast<float>(Sim->AirHeat01()) : 0.0f;
    const float Gust = 1.0f + 0.12f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * 0.7f); // hides the loop
    Loop(TEXT("S_Air"), FMath::Min(0.6f, 0.75f * Air) * Gust, (0.9f + 0.3f * Air) * Gust);
    Loop(TEXT("S_Vent"), bAlive && View != ESwView::Chase && Player.hull < 0.4 * Player.hullMax ? 0.18f : 0.0f);
    const float Tide = Tide01();
    Loop(TEXT("S_Groan"), Tide > 0.0f ? 0.35f + 0.5f * Tide : 0.0f, 0.85f + 0.3f * Tide);

    if (Player.bBoosting && !bWasBoosting) { Play(TEXT("S_Boost"), 0.8f); Rumble.Pulse(1.0f, 0.6f, 0.35f); }
    bWasBoosting = Player.bBoosting;
    // These two are exactly as long as what they announce, and stop if it is called off.
    const bool bSpooling = bAlive && Cruise.phase == CruisePhase::Spooling;
    Announce(TEXT("S_CruiseSpool"), 0.5f, bSpooling, bSpooling && Cruise.spool01 < SpoolBefore);
    SpoolBefore = Cruise.spool01;
    Announce(TEXT("S_RailCharge"), 0.45f, bAlive && Arms.railCharge01 > 0.0, false);
    const bool bLocked = bAlive && Weapon == WeaponKind::Missile && Arms.lock01 >= 1.0;
    if (bLocked && !bWasLocked) { Play(TEXT("S_MissileLock"), 0.25f); Rumble.Pulse(0.0f, 0.45f, 0.10f); }
    bWasLocked = bLocked;
    AlarmSeconds = FMath::Max(0.0f, AlarmSeconds - DeltaTime);
    if (bAlive && IncomingMissiles().Num() > 0 && AlarmSeconds <= 0.0f)
    {
        AlarmSeconds = 0.8f;
        Play(TEXT("S_MissileAlarm"), 0.35f);
        Rumble.Pulse(0.0f, 0.4f, 0.15f);
    }

    const JumpStatus& Jump = Sim->Jump();
    Announce(TEXT("S_JumpSpool"), 0.7f, bAlive && Jump.bSpooling, bAlive && Jump.bSpooling && Jump.spool01 < JumpSpoolBefore);
    JumpSpoolBefore = Jump.spool01;
    Loop(TEXT("S_Tunnel"), IsInPassage() ? 0.7f * FMath::Clamp(Passage, 0.0f, 1.0f) : 0.0f);
    if (Jump.aimed != AimedBefore)
    {
        if (Jump.aimed >= 0 && Sim->Raiders().empty() && !IsInPassage()) { Play(TEXT("S_StarAim"), 0.3f); Rumble.Pulse(0.0f, 0.2f, 0.06f); }
        AimedBefore = Jump.aimed;
    }
    // A quiet bed of sound under it all: wonder near a world or under way, tension in a fight, calm otherwise.
    CalmFor = Sim->Raiders().empty() ? CalmFor + DeltaTime : 0.0f;
    const bool bFight = bAlive && CalmFor < 4.0f && !Sim->Raiders().empty();
    const bool bWonder = !bFight && bAlive && (bCruising || IsInPassage() || Sim->AltitudeMeters() < 0.5 * Sim->Config().planet.radiusMeters);
    Loop(TEXT("S_Ambient_1"), bWonder ? 0.35f : 0.0f);
    Loop(TEXT("S_Ambient_2"), !bFight && !bWonder ? 0.30f : 0.0f);
    Loop(TEXT("S_Ambient_3"), bFight ? 0.35f : 0.0f);

    uint32 Warning = 0;
    for (const Raider& Enemy : Sim->Raiders())
    {
        if (Enemy.phase == RaiderPhase::Telegraph) { Warning = Enemy.craft.id; }
    }
    if (Warning != 0 && Warning != WarnedRaider) { Play(TEXT("S_Warning"), 0.55f); }
    WarnedRaider = Warning;
}
