// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwSiteGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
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
    if (!Ship || Ship->IsInPassage() || !Ship->Simulation() || Ship->Simulation()->Player().state != SpacewarCore::CraftState::Flying)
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
    // The three stars within reach. The one in front of the nose gets a ring that closes as the drive winds up.
    // In a fight only the star you are leaving for is marked. A star behind the planet has no mark.
    const SpacewarCore::JumpStatus& Jump = Ship->Simulation()->Jump();
    const bool bFight = !Ship->Simulation()->Raiders().empty();
    const bool bJumpTold = Jump.bSpooling || Ship->JumpRefusedSeconds() > 0.0f;
    for (int32 i = 0; i < 3; ++i)
    {
        const bool bAimed = i == Jump.aimed;
        FVector2D At;
        if ((bFight && !(bAimed && bJumpTold)) || (Jump.hiddenMask >> i & 1u) || !OnScreen(Ship->StarPoint(i), At)) { continue; }
        FLinearColor C = bAimed ? Gold : Ice;
        C.A = bAimed ? 1.0f : 0.45f;
        Mark(At, (bAimed ? 15.0f : 10.0f) * U, C, (bAimed ? 2.5f : 1.5f) * U);
        if (bAimed && Jump.bSpooling) { Arc(At, 27.0f * U, -90, -90 + 360 * static_cast<float>(Jump.spool01), Gold, 4.0f * U); }
    }
    if (Ship->JumpRefusedSeconds() > 0.0f)
    {
        // The jump drive said no: a wide broken ring, and a mark on the reason. Red is in the way, gold is where to go.
        for (const float A : {0.0f, 90.0f, 180.0f, 270.0f}) { Arc(Nose, 58.0f * U, A + 12, A + 62, Danger, 3.0f * U); }
        const bool bPlumb = Jump.refusal == SpacewarCore::JumpRefusal::Plumb;
        const bool bPlanet = Jump.refusal == SpacewarCore::JumpRefusal::Planet;
        FVector Show = bPlumb ? Ship->SitePoint() : Ship->PlanetPoint();
        bool bShow = bPlumb || bPlanet;
        if (Jump.refusal == SpacewarCore::JumpRefusal::NoStar || Jump.refusal == SpacewarCore::JumpRefusal::Drifted)
        {
            double Best = -2.0;
            for (int32 i = 0; i < 3; ++i)
            {
                const FVector Star = Ship->StarPoint(i);
                if (!(Jump.hiddenMask >> i & 1u) && Star.GetSafeNormal().X > Best)
                {
                    Best = Star.GetSafeNormal().X;
                    Show = Star;
                    bShow = true;
                }
            }
        }
        if (bShow)
        {
            const FLinearColor C = bPlumb || bPlanet ? Danger : Gold;
            FVector2D At;
            if (OnScreen(Show, At)) { Mark(At, 20.0f * U, C, 3.0f * U); } else { PointTo(Show, C, 380 * U, 22 * U, 3.0f * U); }
        }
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
    DrawRect(FLinearColor(0.0f, 0.004f, 0.006f, 0.86f), 0, 0, Canvas->SizeX, Canvas->SizeY);
    UFont* Font = GEngine->GetLargeFont();
    const FLinearColor White(0.85f, 0.88f, 0.86f);
    const float X = Canvas->SizeX * 0.5f - 560 * U;
    const float Keys = X + 470 * U;
    const float Pad = X + 810 * U;
    const float Small = 1.08f * U;
    float Y = 34 * U;
    DrawText(Settings->bSeenControls ? TEXT("PAUSED") : TEXT("CONTROLS"), Gold, X, Y, Font, 2.1f * U);
    DrawText(TEXT("Keyboard"), Gold, Keys, Y + 18 * U, Font, Small);
    DrawText(TEXT("Controller"), Gold, Pad, Y + 18 * U, Font, Small);
    Y += 72 * U;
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
        {TEXT("Cruise drive on, off"), TEXT("C"), TEXT("Tap D-pad up")},
        {TEXT("Jump to the star ahead"), TEXT("J"), TEXT("Hold D-pad up")},
        {TEXT("Leave the seat, walk around"), TEXT("F"), TEXT("Hold A")},
        {TEXT("Sit down, use the ladder"), TEXT("F"), TEXT("A")},
        {TEXT("Cockpit or outside view"), TEXT("V"), TEXT("Y")},
        {TEXT("Flight assist on, off"), TEXT("Z"), TEXT("D-pad down")}};
    for (const auto& Row : Rows)
    {
        DrawText(Row[0], White, X, Y, Font, Small);
        DrawText(Row[1], Calm, Keys, Y, Font, Small);
        DrawText(Row[2], Calm, Pad, Y, Font, Small);
        Y += 34 * U;
    }

    // Settings: up and down choose a line, left and right change it.
    Y += 20 * U;
    DrawText(TEXT("SETTINGS"), Gold, X, Y, Font, 1.3f * U);
    DrawText(TEXT("Arrow keys or D-pad: choose and change"), Calm, Keys, Y + 4 * U, Font, Small);
    Y += 44 * U;
    static const TCHAR* Levels[] = {TEXT("Calm"), TEXT("Normal"), TEXT("Hard")};
    struct FLine { const TCHAR* Name; int32* Number; bool* Flag; const TCHAR* On; const TCHAR* Off; };
    const FLine Lines[] = {
        {TEXT("Enemies"), &Settings->Difficulty, nullptr, nullptr, nullptr},
        {TEXT("Overall volume"), &Settings->MasterVolume, nullptr, nullptr, nullptr},
        {TEXT("Engine volume"), &Settings->EngineVolume, nullptr, nullptr, nullptr},
        {TEXT("Weapon and crash volume"), &Settings->EffectsVolume, nullptr, nullptr, nullptr},
        {TEXT("Music volume"), &Settings->MusicVolume, nullptr, nullptr, nullptr},
        {TEXT("Look speed on foot"), &Settings->WalkLookSpeed, nullptr, nullptr, nullptr},
        {TEXT("Flip right stick up, down"), nullptr, &Settings->bFlipRightStick, TEXT("on"), TEXT("off")},
        {TEXT("Move the mouse up to"), nullptr, &Settings->bStickUpClimbs, TEXT("climb"), TEXT("dive")},
        {TEXT("Vibration"), nullptr, &Settings->bVibration, TEXT("on"), TEXT("off")}};
    constexpr int32 LineCount = UE_ARRAY_COUNT(Lines);
    for (int32 i = 0; i < LineCount; ++i)
    {
        const FLine& Line = Lines[i];
        const bool bChosen = i == ChosenLine;
        DrawText(Line.Name, bChosen ? Gold : White, X, Y, Font, Small);
        if (bChosen)
        {
            DrawLine(X - 26 * U, Y + 4 * U, X - 14 * U, Y + 13 * U, Gold, 3.0f * U);
            DrawLine(X - 14 * U, Y + 13 * U, X - 26 * U, Y + 22 * U, Gold, 3.0f * U);
        }
        if (Line.Flag) { DrawText(*Line.Flag ? Line.On : Line.Off, Gold, Keys, Y, Font, Small); }
        else if (i == 0) { DrawText(Levels[FMath::Clamp(*Line.Number, 0, 2)], Gold, Keys, Y, Font, Small); }
        else
        {
            for (int32 k = 0; k < 10; ++k)
            {
                DrawRect(k < *Line.Number ? Gold : FLinearColor(1, 1, 1, 0.12f), Keys + k * 22 * U, Y + 5 * U, 16 * U, 16 * U);
            }
        }
        Y += 32 * U;
    }
    Y += 14 * U;
    DrawText(TEXT("Continue: Enter, Esc, or A          Quit: Backspace, or hold View"), White, X, Y, Font, Small);

    // The press that opened this screen is still "just pressed" in its first frames.
    PausedFor += FApp::GetDeltaTime();
    if (PausedFor < 0.2)
    {
        return;
    }
    auto Any = [PC](const FKey& A, const FKey& B) { return PC->WasInputKeyJustPressed(A) || PC->WasInputKeyJustPressed(B); };
    if (Any(EKeys::Down, EKeys::Gamepad_DPad_Down)) { ChosenLine = (ChosenLine + 1) % LineCount; }
    if (Any(EKeys::Up, EKeys::Gamepad_DPad_Up)) { ChosenLine = (ChosenLine + LineCount - 1) % LineCount; }
    const int32 Change = (Any(EKeys::Right, EKeys::Gamepad_DPad_Right) ? 1 : 0) - (Any(EKeys::Left, EKeys::Gamepad_DPad_Left) ? 1 : 0);
    if (Change != 0)
    {
        const FLine& Line = Lines[ChosenLine];
        if (Line.Flag) { *Line.Flag = !*Line.Flag; }
        else { *Line.Number = FMath::Clamp(*Line.Number + Change, Line.Number == &Settings->WalkLookSpeed ? 1 : 0, ChosenLine == 0 ? 2 : 10); }
        Settings->SaveConfig();
    }
    if (Change != 0 || Any(EKeys::Down, EKeys::Gamepad_DPad_Down) || Any(EKeys::Up, EKeys::Gamepad_DPad_Up))
    {
        for (TActorIterator<ASwShipPawn> It(GetWorld()); It; ++It) { It->PlayMenuSound(); }
    }
    if (Any(EKeys::Enter, EKeys::Escape) || Any(EKeys::P, EKeys::Gamepad_FaceButton_Bottom) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
    {
        if (!Settings->bSeenControls)
        {
            Settings->bSeenControls = true;
            Settings->SaveConfig();
        }
        for (TActorIterator<ASwShipPawn> It(GetWorld()); It; ++It) { It->ApplySettings(); }
        UGameplayStatics::SetGamePaused(this, false);
    }
    QuitHeld = PC->IsInputKeyDown(EKeys::Gamepad_Special_Left) ? QuitHeld + FApp::GetDeltaTime() : 0.0;
    if (PC->WasInputKeyJustPressed(EKeys::BackSpace) || QuitHeld > 0.8)
    {
        PC->ConsoleCommand(TEXT("quit"));
    }
}
