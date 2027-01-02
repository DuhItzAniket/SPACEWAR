// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "SwSiteGameMode.generated.h"

/** Starts the player aboard the Kestrel at a site. */
UCLASS()
class SPACEWAR_API ASwSiteGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASwSiteGameMode();
};

/** Thin aiming marks only: no boxes and no words in flight. The pause card lists the controls. */
UCLASS()
class SPACEWAR_API ASwSiteHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void Arc(const FVector2D& Centre, float Radius, float FromDeg, float ToDeg, const FLinearColor& Color, float Thickness);
    void Mark(const FVector2D& At, float Size, const FLinearColor& Color, float Thickness);
    void PointTo(const FVector& World, const FLinearColor& Color, float Radius, float Size, float Thickness);
    bool OnScreen(const FVector& World, FVector2D& At) const;
    void DrawWeapon(const class ASwShipPawn& Ship, const FVector2D& Nose, float U);
    void DrawHitEdge(float Strength);
    void DrawPauseCard();
    double QuitHeld = 0.0;
    double PausedFor = 0.0;
    int32 ChosenLine = 0;
};
