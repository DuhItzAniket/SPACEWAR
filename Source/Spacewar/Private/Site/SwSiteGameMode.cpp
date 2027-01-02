// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwSiteGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Site/SwCrewCharacter.h"
#include "Site/SwShipPawn.h"

namespace
{
const FLinearColor Calm(0.62f, 0.86f, 0.82f, 0.75f);
const FLinearColor Gold(1.0f, 0.66f, 0.26f, 0.95f);
const FLinearColor Danger(1.0f, 0.22f, 0.16f, 0.95f);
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
    const float U = Canvas->SizeY / 1080.0f;
    const FVector2D Middle(Canvas->SizeX * 0.5, Canvas->SizeY * 0.5);

    if (const ASwCrewCharacter* Crew = Cast<ASwCrewCharacter>(PC->GetPawn()))
    {
        // A ring closes around the centre dot when the pilot seat or the ladder is in reach.
        Arc(Middle, 2.0f * U, 0, 360, Calm, 2.0f * U);
        if (Crew->CanUseSomething()) { Arc(Middle, 15.0f * U, 0, 360, Gold, 2.0f * U); }
        return;
    }
    const ASwShipPawn* Ship = Cast<ASwShipPawn>(PC->GetPawn());
    if (!Ship || !Ship->Simulation() || Ship->Simulation()->Player().state != SpacewarCore::CraftState::Flying)
    {
        return;
    }
    const SpacewarCore::Craft& Player = Ship->Simulation()->Player();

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

    FVector Target;
    float Hull01 = 0.0f;
    float Shield01 = 0.0f;
    bool bThreat = false;
    if (Ship->TargetPoint(Target, Hull01, Shield01, bThreat))
    {
        FVector2D At;
        const bool bAhead = PC->ProjectWorldLocationToScreen(Target, At, true) && At.X > 0 && At.Y > 0 && At.X < Canvas->SizeX && At.Y < Canvas->SizeY;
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
            // Off screen: one arrowhead on a ring shows which way to turn.
            const FVector2D Dir = FVector2D(Target.Y, -Target.Z).GetSafeNormal();
            const FVector2D Tip = Middle + Dir * 300 * U;
            const FVector2D Side(-Dir.Y, Dir.X);
            DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * 20 * U + Side.X * 12 * U, Tip.Y - Dir.Y * 20 * U + Side.Y * 12 * U, Danger, 3.0f * U);
            DrawLine(Tip.X, Tip.Y, Tip.X - Dir.X * 20 * U - Side.X * 12 * U, Tip.Y - Dir.Y * 20 * U - Side.Y * 12 * U, Danger, 3.0f * U);
        }
    }
    if (Ship->HitFlash() > 0.01f)
    {
        const FLinearColor Edge(1.0f, 0.15f, 0.08f, Ship->HitFlash() * 0.45f);
        const float W = 10.0f * U;
        DrawRect(Edge, 0, 0, Canvas->SizeX, W);
        DrawRect(Edge, 0, Canvas->SizeY - W, Canvas->SizeX, W);
        DrawRect(Edge, 0, 0, W, Canvas->SizeY);
        DrawRect(Edge, Canvas->SizeX - W, 0, W, Canvas->SizeY);
    }
}

void ASwSiteHud::DrawPauseCard()
{
    APlayerController* PC = GetOwningPlayerController();
    const float U = Canvas->SizeY / 1080.0f;
    DrawRect(FLinearColor(0.0f, 0.004f, 0.006f, 0.82f), 0, 0, Canvas->SizeX, Canvas->SizeY);
    UFont* Font = GEngine->GetLargeFont();
    const float X = Canvas->SizeX * 0.5f - 390 * U;
    float Y = 190 * U;
    DrawText(TEXT("PAUSED"), Gold, X, Y, Font, 2.4f * U);
    Y += 110 * U;
    static const TCHAR* Rows[][2] = {
        {TEXT("Mouse"), TEXT("Steer")}, {TEXT("W  S"), TEXT("Thrust forward, back")}, {TEXT("A  D  Space  Ctrl"), TEXT("Slide left, right, up, down")},
        {TEXT("Q  E"), TEXT("Roll")}, {TEXT("Shift"), TEXT("Boost")}, {TEXT("X"), TEXT("Brake")}, {TEXT("T"), TEXT("Match the enemy's speed")},
        {TEXT("Left mouse"), TEXT("Fire. Aim at the gold ring")}, {TEXT("V"), TEXT("Cockpit or outside view")}, {TEXT("F"), TEXT("Leave the seat, or sit down again")},
        {TEXT("Z"), TEXT("Flight assist on or off")}, {TEXT("Enter"), TEXT("Continue")}, {TEXT("Backspace"), TEXT("Quit")}};
    for (const auto& Row : Rows)
    {
        DrawText(Row[0], Calm, X, Y, Font, 1.25f * U);
        DrawText(Row[1], FLinearColor(0.85f, 0.88f, 0.86f), X + 330 * U, Y, Font, 1.25f * U);
        Y += 45 * U;
    }
    if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
    {
        UGameplayStatics::SetGamePaused(this, false);
    }
    if (PC->WasInputKeyJustPressed(EKeys::BackSpace))
    {
        PC->ConsoleCommand(TEXT("quit"));
    }
}
