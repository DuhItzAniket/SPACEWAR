// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SpacewarHUD.generated.h"

/**
 * Code-driven amber/phosphor-teal tactical HUD and toggleable 2D Star-System
 * Navigation Map rendered via UCanvas — zero manual UMG asset dependencies.
 */
UCLASS()
class SPACEWAR_API ASpacewarHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void DrawStarSystemMap(float CenterX, float CenterY, float RadiusPx);
};
