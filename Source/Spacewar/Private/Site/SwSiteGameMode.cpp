// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwSiteGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Kismet/GameplayStatics.h"
#include "Site/SwPilotFeel.h"
#include "Site/SwCrewCharacter.h"
#include "Site/SwShipPawn.h"

namespace
{
const FLinearColor Calm(0.62f, 0.86f, 0.82f, 0.75f);
const FLinearColor Gold(1.0f, 0.66f, 0.26f, 0.95f);
const FLinearColor Danger(1.0f, 0.22f, 0.16f, 0.95f);
const FLinearColor Ice(0.35f, 0.72f, 1.0f, 0.85f);
} // namespace

ASwSiteGameMode::ASwSiteGameMode()
{
    DefaultPawnClass = ASwShipPawn::StaticClass();
    HUDClass = ASwSiteHud::StaticClass();
}

void ASwSiteHud::Arc(const FVector2D& Centre, float Radius, float FromDeg, float ToDeg, const FLinearColor& Color, float Thickness)
{
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(ToDeg - FromDeg) / 5.0f));
    FVector2D Last = Centre;
    for (int32 i = 0; i <= Steps; ++i)
    {
        const float A = FMath::DegreesToRadians(FMath::Lerp(FromDeg, ToDeg, static_cast<float>(i) / Steps));
        const FVector2D Next = Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius;
        if (i > 0) { DrawLine(Last.X, Last.Y, Next.X, Next.Y, Color, Thickness); }
        Last = Next;
    }
}

void ASwSiteHud::Mark(const FVector2D& At, float Size, const FLinearColor& Color, float Thickness)
{
    DrawLine(At.X - Size, At.Y, At.X, At.Y - Size, Color, Thickness);
    DrawLine(At.X, At.Y - Size, At.X + Size, At.Y, Color, Thickness);
    DrawLine(At.X + Size, At.Y, At.X, At.Y + Size, Color, Thickness);
    DrawLine(At.X, At.Y + Size, At.X - Size, At.Y, Color, Thickness);
}

void ASwSiteHud::PointTo(const FVector& World, const FLinearColor& Color, float Radius, float Size, float Thickness)
{
    // Off screen: one arrowhead on a ring shows which way to turn.
    const FVector2D Dir = FVector2D(World.Y, -World.Z).GetSafeNormal();
    const FVector2D Tip = FVector2D(Canvas->SizeX * 0.5, Canvas->SizeY * 0.5) + Dir * Radius;
    const FVector2D Side(-Dir.Y, Dir.X);
    DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * Size + Side.X * Size * 0.6, Tip.Y - Dir.Y * Size + Side.Y * Size * 0.6, Color, Thickness);
    DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * Size - Side.X * Size * 0.6, Tip.Y - Dir.Y * Size - Side.Y * Size * 0.6, Color, Thickness);
}

bool ASwSiteHud::OnScreen(const FVector& World, FVector2D& At) const
{
    return GetOwningPlayerController()->ProjectWorldLocationToScreen(World, At, true) && At.X > 0 && At.Y > 0 && At.X < Canvas->SizeX && At.Y < Canvas->SizeY;
}

void ASwSiteHud::DrawWeapon(const ASwShipPawn& Ship, const FVector2D& Nose, float U)
{
    using namespace SpacewarCore;
    const ArmsState& Arms = Ship.Simulation()->Arms();
    const WeaponKind Kind = Ship.SelectedWeapon();
    const FLinearColor Faint(1, 1, 1, 0.12f);
    const float R = 132.0f * U;
    // One arc under the nose: heat for the laser, charge for the railgun, one tick per missile.
    if (Kind == WeaponKind::Beam && (Arms.beamHeat01 > 0.01 || Arms.bBeamOverheated))
    {
        Arc(Nose, R, 60, 120, Faint, 3.0f * U);
        Arc(Nose, R, 120 - 60 * static_cast<float>(Arms.beamHeat01), 120, Arms.bBeamOverheated || Arms.beamHeat01 > 0.8 ? Danger : Gold, 4.0f * U);
    }
    else if (Kind == WeaponKind::Rail)
    {
        Arc(Nose, R, 60, 120, Faint, 3.0f * U);
        const float Charge = static_cast<float>(Arms.railCharge01);
        const float Ready = static_cast<float>(Arms.railReload01);
        Arc(Nose, R, 90 - 30 * Ready, 90 + 30 * Ready, Ready < 1.0f ? Calm * FLinearColor(1, 1, 1, 0.4f) : Calm, 3.0f * U);
        if (Charge > 0.01f) { Arc(Nose, R, 90 - 30 * Charge, 90 + 30 * Charge, FLinearColor(0.75f, 0.88f, 1.0f, 1.0f), 5.0f * U); }
    }
    else if (Kind == WeaponKind::Missile)
    {
        for (int32 i = 0; i < Arms.missilesMax; ++i)
        {
            const float A = FMath::DegreesToRadians(114.0f - 48.0f * i / FMath::Max(1, Arms.missilesMax - 1));
            const FVector2D D(FMath::Cos(A), FMath::Sin(A));
            DrawLine(Nose.X + D.X * (R - 6 * U), Nose.Y + D.Y * (R - 6 * U), Nose.X + D.X * (R + 6 * U), Nose.Y + D.Y * (R + 6 * U), i < Arms.missiles ? Calm : Ship.DrySeconds() > 0.0f ? Danger : Faint, 4.0f * U);
            if (i == Arms.missiles)
            {
                // The next one being loaded grows in its place.
                const float Grown = -6.0f + 12.0f * static_cast<float>(Arms.missileReload01);
                DrawLine(Nose.X + D.X * (R - 6 * U), Nose.Y + D.Y * (R - 6 * U), Nose.X + D.X * (R + Grown * U), Nose.Y + D.Y * (R + Grown * U), Calm * FLinearColor(1, 1, 1, 0.5f), 4.0f * U);
            }
        }
    }
    // Four small signs appear for a moment when you change weapon: bolts, beam, slug, missile.
    if (Ship.WeaponMarkSeconds() > 0.0f)
    {
        const float Show = FMath::Min(1.0f, Ship.WeaponMarkSeconds() * 2.0f);
        for (int32 i = 0; i < kWeaponCount; ++i)
        {
            const bool bChosen = i == static_cast<int32>(Kind);
            FLinearColor C = bChosen ? Gold : Calm;
            C.A = (bChosen ? 1.0f : 0.35f) * Show;
            const FVector2D At(Nose.X + (i - 1.5f) * 54 * U, Nose.Y + R + 44 * U);
            const float S = 12.0f * U;
            switch (i)
            {
            case 0:
                DrawLine(At.X - S, At.Y - 4 * U, At.X - S * 0.2f, At.Y - 4 * U, C, 3.0f * U);
                DrawLine(At.X + S * 0.2f, At.Y + 4 * U, At.X + S, At.Y + 4 * U, C, 3.0f * U);
                break;
            case 1:
                DrawLine(At.X - S * 1.2f, At.Y, At.X + S * 1.2f, At.Y, C, 2.0f * U);
                break;
            case 2:
                DrawLine(At.X - S * 1.2f, At.Y - 5 * U, At.X + S * 0.7f, At.Y - 5 * U, C, 2.0f * U);
                DrawLine(At.X - S * 1.2f, At.Y + 5 * U, At.X + S * 0.7f, At.Y + 5 * U, C, 2.0f * U);
                Arc(FVector2D(At.X + S, At.Y), 2.0f * U, 0, 360, C, 3.0f * U);
                break;
            default:
                DrawLine(At.X - S, At.Y - 5 * U, At.X + S * 0.4f, At.Y - 5 * U, C, 2.0f * U);
                DrawLine(At.X - S, At.Y + 5 * U, At.X + S * 0.4f, At.Y + 5 * U, C, 2.0f * U);
                DrawLine(At.X + S * 0.4f, At.Y - 5 * U, At.X + S * 1.2f, At.Y, C, 2.0f * U);
                DrawLine(At.X + S * 0.4f, At.Y + 5 * U, At.X + S * 1.2f, At.Y, C, 2.0f * U);
                DrawLine(At.X - S, At.Y - 5 * U, At.X - S, At.Y + 5 * U, C, 2.0f * U);
                break;
            }
        }
    }
}

void ASwSiteHud::DrawHitEdge(float Strength)
{
    if (Strength <= 0.01f)
    {
        return;
    }
    const FLinearColor Edge(1.0f, 0.15f, 0.08f, Strength * 0.45f);
    const float W = Canvas->SizeY / 108.0f;
    DrawRect(Edge, 0, 0, Canvas->SizeX, W);
    DrawRect(Edge, 0, Canvas->SizeY - W, Canvas->SizeX, W);
    DrawRect(Edge, 0, 0, W, Canvas->SizeY);
    DrawRect(Edge, Canvas->SizeX - W, 0, W, Canvas->SizeY);
}

void ASwSiteHud::DrawHUD()
{
    Super::DrawHUD();
    APlayerController* PC = GetOwningPlayerController();
    if (!PC || !Canvas)
    {
        return;
    }
    if (UGameplayStatics::IsGamePaused(this))
    {
        DrawPauseCard();
        return;
    }
    PausedFor = 0.0;
    const float U = Canvas->SizeY / 1080.0f;
    const FVector2D Middle(Canvas->SizeX * 0.5, Canvas->SizeY * 0.5);

    if (const ASwCrewCharacter* Crew = Cast<ASwCrewCharacter>(PC->GetPawn()))
    {
        // A ring closes around the centre dot when the pilot seat or the ladder is in reach.
        Arc(Middle, 2.0f * U, 0, 360, Calm, 2.0f * U);
        if (Crew->CanUseSomething()) { Arc(Middle, 15.0f * U, 0, 360, Gold, 2.0f * U); }
        if (Crew->GetShip()) { DrawHitEdge(Crew->GetShip()->HitFlash()); }
        return;
    }
    const ASwShipPawn* Ship = Cast<ASwShipPawn>(PC->GetPawn());
    if (!Ship || !Ship->Simulation() || Ship->Simulation()->Player().state != SpacewarCore::CraftState::Flying)
    {
        return;
    }
    const SpacewarCore::Craft& Player = Ship->Simulation()->Player();
    DrawHitEdge(Ship->HitFlash());

    FVector2D Nose;
    const bool bNose = PC->ProjectWorldLocationToScreen(Ship->NosePoint(), Nose, true);
    if (!bNose) { Nose = Middle; }
    for (const FVector2D& D : {FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1)})
    {
        DrawLine(Nose.X + D.X * 8 * U, Nose.Y + D.Y * 8 * U, Nose.X + D.X * 17 * U, Nose.Y + D.Y * 17 * U, Calm, 2.0f * U);
    }
    const FVector2D Stick(Nose.X + Ship->StickPosition().X * 92 * U, Nose.Y - Ship->StickPosition().Y * 92 * U);
    if (Ship->StickPosition().Size() > 0.06)
    {
        DrawLine(Nose.X, Nose.Y, Stick.X, Stick.Y, Calm * FLinearColor(1, 1, 1, 0.35f), 1.5f * U);
        Arc(Stick, 4.0f * U, 0, 360, Calm, 2.0f * U);
    }
    if (Ship->GetView() == ESwView::Chase)
    {
        // Left arc: hull. Right arc: shield. Inner right arc: boost.
        const float Hull = Player.hull / Player.hullMax;
        const float Shield = Player.shield / Player.shieldMax;
        const float R = 132.0f * U;
        const FLinearColor Faint(1, 1, 1, 0.10f);
        Arc(Nose, R, 150, 210, Faint, 3.0f * U);
        Arc(Nose, R, 210 - 60 * Hull, 210, Hull > 0.35f ? Calm : Danger, 4.0f * U);
        Arc(Nose, R, -30, 30, Faint, 3.0f * U);
        Arc(Nose, R, 30 - 60 * Shield, 30, FLinearColor(0.35f, 0.72f, 1.0f, 0.85f), 4.0f * U);
        if (Player.boostCharge < 0.995) { Arc(Nose, R - 11 * U, 30 - 60 * static_cast<float>(Player.boostCharge), 30, Gold, 2.5f * U); }
    }

    DrawWeapon(*Ship, Nose, U);
    if (Ship->LeaveSeat01() > 0.05f) { Arc(Middle, 40.0f * U, -90, -90 + 360 * FMath::Min(1.0f, Ship->LeaveSeat01()), Gold, 3.0f * U); }

    const SpacewarCore::CruiseStatus& Cruise = Ship->Simulation()->Cruise();
    if (Cruise.phase == SpacewarCore::CruisePhase::Spooling) { Arc(Nose, 46.0f * U, -90, -90 + 360 * static_cast<float>(Cruise.spool01), Ice, 3.0f * U); }
    if (Ship->RefusedSeconds() > 0.0f)
    {
        // The cruise drive said no: a broken ring here, and a red diamond on what is in its way.
        for (const float A : {0.0f, 90.0f, 180.0f, 270.0f}) { Arc(Nose, 46.0f * U, A + 12, A + 62, Danger, 3.0f * U); }
        FVector2D At;
        if (OnScreen(Ship->SitePoint(), At)) { Mark(At, 16.0f * U, Danger, 3.0f * U); } else { PointTo(Ship->SitePoint(), Danger, 360 * U, 20 * U, 3.0f * U); }
    }
    if (!Ship->IsAssistOn() || Ship->AssistSeconds() > 0.0f)
    {
        // A small ring with a stroke through it while flight assist is off.
        const FVector2D At(Nose.X - 118 * U, Nose.Y + 118 * U);
        FLinearColor C = Ship->IsAssistOn() ? Calm : Gold;
        C.A = Ship->AssistSeconds() > 0.0f ? 1.0f : 0.45f;
        Arc(At, 9.0f * U, 0, 360, C, 2.0f * U);
        if (!Ship->IsAssistOn()) { DrawLine(At.X - 10 * U, At.Y + 10 * U, At.X + 10 * U, At.Y - 10 * U, C, 2.0f * U); }
    }
    for (const ASwShipPawn::FOther& Other : Ship->OtherRaiders())
    {
        FVector2D At;
        if (OnScreen(Other.World, At)) { Arc(At, 14.0f * U, 0, 360, Danger * FLinearColor(1, 1, 1, Other.bThreat ? 1.0f : 0.5f), (Other.bThreat ? 3.5f : 1.5f) * U); }
        else { PointTo(Other.World, Danger * FLinearColor(1, 1, 1, Other.bThreat ? 1.0f : 0.5f), 330 * U, 13 * U, (Other.bThreat ? 3.5f : 2.0f) * U); }
    }
    const FVector Home = Ship->SitePoint();
    if (Home.Size() > 2.0e6)
    {
        // Far from the Plumb a small gold diamond shows the way back.
        FVector2D At;
        if (OnScreen(Home, At)) { Mark(At, 9.0f * U, Gold, 2.0f * U); } else { PointTo(Home, Gold, 360 * U, 14 * U, 2.0f * U); }
    }
    for (const FVector& Incoming : Ship->IncomingMissiles())
    {
        // A missile is coming: a blinking red diamond on it, or an arrow toward it.
        FLinearColor C = Danger;
        C.A = FMath::Fmod(GetWorld()->GetTimeSeconds() * 5.0f, 1.0f) < 0.6f ? 1.0f : 0.25f;
        FVector2D At;
        if (OnScreen(Incoming, At)) { Mark(At, 13.0f * U, C, 3.0f * U); } else { PointTo(Incoming, C, 250 * U, 24 * U, 4.0f * U); }
    }

    FVector Target;
    float Hull01 = 0.0f;
    float Shield01 = 0.0f;
    bool bThreat = false;
    if (Ship->TargetPoint(Target, Hull01, Shield01, bThreat))
    {
        FVector2D At;
        const bool bAhead = OnScreen(Target, At);
        if (bAhead)
        {
            const float S = (bThreat ? 30.0f : 24.0f) * U;
            for (const FVector2D& D : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
            {
                DrawLine(At.X + D.X * S, At.Y + D.Y * S, At.X + D.X * S * 0.55, At.Y + D.Y * S, Danger, (bThreat ? 3.5f : 2.0f) * U);
                DrawLine(At.X + D.X * S, At.Y + D.Y * S, At.X + D.X * S, At.Y + D.Y * S * 0.55, Danger, (bThreat ? 3.5f : 2.0f) * U);
            }
            DrawLine(At.X - S, At.Y + S + 8 * U, At.X - S + 2 * S * Hull01, At.Y + S + 8 * U, Danger, 3.0f * U);
            DrawLine(At.X - S, At.Y + S + 13 * U, At.X - S + 2 * S * Shield01, At.Y + S + 13 * U, FLinearColor(0.35f, 0.72f, 1.0f, 0.8f), 2.0f * U);
            const float Lock = static_cast<float>(Ship->Simulation()->Arms().lock01);
            if (Ship->SelectedWeapon() == SpacewarCore::WeaponKind::Missile && Lock > 0.01f)
            {
                Arc(At, S * 1.75f, -90, -90 + 360 * FMath::Min(1.0f, Lock), Lock >= 1.0f ? Gold : Calm, (Lock >= 1.0f ? 3.5f : 2.0f) * U);
            }
            FVector Aim;
            FVector2D Lead;
            if (Ship->AimPoint(Aim) && PC->ProjectWorldLocationToScreen(Aim, Lead, true))
            {
                Arc(Lead, 11.0f * U, 0, 360, Gold, 2.0f * U);
                Arc(Lead, 1.5f * U, 0, 360, Gold, 2.0f * U);
            }
        }
        else
        {
            PointTo(Target, Danger, 300 * U, 20 * U, 3.0f * U);
        }
    }
}

void ASwSiteHud::DrawPauseCard()
{
    APlayerController* PC = GetOwningPlayerController();
    USwPilotSettings* Settings = USwPilotSettings::Get();
    const float U = Canvas->SizeY / 1080.0f;
    DrawRect(FLinearColor(0.0f, 0.004f, 0.006f, 0.84f), 0, 0, Canvas->SizeX, Canvas->SizeY);
    UFont* Font = GEngine->GetLargeFont();
    const FLinearColor White(0.85f, 0.88f, 0.86f);
    const float X = Canvas->SizeX * 0.5f - 560 * U;
    const float Keys = X + 470 * U;
    const float Pad = X + 810 * U;
    float Y = 84 * U;
    DrawText(Settings->bSeenControls ? TEXT("PAUSED") : TEXT("CONTROLS"), Gold, X, Y, Font, 2.2f * U);
    DrawText(TEXT("Keyboard"), Gold, Keys, Y + 18 * U, Font, 1.15f * U);
    DrawText(TEXT("Controller"), Gold, Pad, Y + 18 * U, Font, 1.15f * U);
    Y += 84 * U;
    static const TCHAR* Rows[][3] = {
        {TEXT("Steer"), TEXT("Mouse"), TEXT("Right stick")},
        {TEXT("Accelerate, reverse"), TEXT("W  S"), TEXT("Left stick up, down")},
        {TEXT("Slide sideways"), TEXT("A  D"), TEXT("Left stick left, right")},
        {TEXT("Slide up, down"), TEXT("Space  Ctrl"), TEXT("")},
        {TEXT("Turbo"), TEXT("Shift"), TEXT("Left trigger")},
        {TEXT("Fire"), TEXT("Left mouse"), TEXT("Right trigger")},
        {TEXT("Change weapon"), TEXT("1 2 3 4, or wheel"), TEXT("D-pad left, right")},
        {TEXT("Brake"), TEXT("X"), TEXT("B")},
        {TEXT("Match the enemy's speed"), TEXT("T"), TEXT("X")},
        {TEXT("Roll"), TEXT("Q  E"), TEXT("LB  RB")},
        {TEXT("Cruise drive on, off"), TEXT("C"), TEXT("D-pad up")},
        {TEXT("Leave the seat, walk around"), TEXT("F"), TEXT("Hold A")},
        {TEXT("Sit down, use the ladder"), TEXT("F"), TEXT("A")},
        {TEXT("Cockpit or outside view"), TEXT("V"), TEXT("Y")},
        {TEXT("Flight assist on, off"), TEXT("Z"), TEXT("D-pad down")}};
    for (const auto& Row : Rows)
    {
        DrawText(Row[0], White, X, Y, Font, 1.2f * U);
        DrawText(Row[1], Calm, Keys, Y, Font, 1.2f * U);
        DrawText(Row[2], Calm, Pad, Y, Font, 1.2f * U);
        Y += 41 * U;
    }
    Y += 22 * U;
    auto Choice = [&](const TCHAR* Name, const TCHAR* Value, const TCHAR* Press) {
        DrawText(Name, White, X, Y, Font, 1.2f * U);
        DrawText(Value, Gold, Keys, Y, Font, 1.2f * U);
        DrawText(Press, Calm, Pad, Y, Font, 1.2f * U);
        Y += 41 * U;
    };
    Choice(TEXT("Push the stick up to"), Settings->bStickUpClimbs ? TEXT("climb") : TEXT("dive"), TEXT("change: I, or Y"));
    Choice(TEXT("Vibration"), Settings->bVibration ? TEXT("on") : TEXT("off"), TEXT("change: R, or X"));
    Y += 16 * U;
    DrawText(TEXT("Continue: Enter, Esc, or A          Quit: Backspace, or hold View"), White, X, Y, Font, 1.2f * U);

    // The press that opened this screen is still "just pressed" in its first frames.
    PausedFor += FApp::GetDeltaTime();
    if (PausedFor < 0.2)
    {
        return;
    }
    if (PC->WasInputKeyJustPressed(EKeys::I) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))
    {
        Settings->bStickUpClimbs = !Settings->bStickUpClimbs;
        Settings->SaveConfig();
    }
    if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))
    {
        Settings->bVibration = !Settings->bVibration;
        Settings->SaveConfig();
    }
    if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::P) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
    {
        if (!Settings->bSeenControls)
        {
            Settings->bSeenControls = true;
            Settings->SaveConfig();
        }
        UGameplayStatics::SetGamePaused(this, false);
    }
    QuitHeld = PC->IsInputKeyDown(EKeys::Gamepad_Special_Left) ? QuitHeld + FApp::GetDeltaTime() : 0.0;
    if (PC->WasInputKeyJustPressed(EKeys::BackSpace) || QuitHeld > 0.8)
    {
        PC->ConsoleCommand(TEXT("quit"));
    }
}
