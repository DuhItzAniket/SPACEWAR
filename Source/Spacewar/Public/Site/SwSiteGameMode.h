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
    void DrawPauseCard();
};
