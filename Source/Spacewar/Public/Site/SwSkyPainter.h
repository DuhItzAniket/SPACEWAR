// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SwSkyPainter.generated.h"

class UMaterialInstanceDynamic;
class UTextureRenderTarget2D;

/** Paints a star system's sky and planet from its seed, a few tiles per frame. Same seed, same view. */
UCLASS()
class SPACEWAR_API USwSkyPainter : public UActorComponent
{
    GENERATED_BODY()

public:
    USwSkyPainter();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /** SkyMaterial receives the painted texture and the star seed. */
    void Begin(uint64 SystemSeed, UMaterialInstanceDynamic* SkyMaterial);

    /** PlanetMaterial receives the painted surface. */
    void PaintPlanet(uint64 PlanetSeed, UMaterialInstanceDynamic* PlanetMaterial);

    /** Hurry while the screen is dark (arrival, loading); otherwise spread the work thinly. */
    void SetHurry(bool bHurry) { TilesPerFrame = bHurry ? 40 : 3; }

    UFUNCTION(BlueprintPure, Category = "Space War|Sky")
    bool IsPainting() const { return !Paints.IsEmpty(); }

private:
    static constexpr int32 TilesX = 64;
    static constexpr int32 TilesY = 32;

    // A queue: Paints[0] is being drawn onto Targets[0].
    UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Targets;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
    int32 NextTile = 0;
    int32 TilesPerFrame = 3;

    UTextureRenderTarget2D* Enqueue(UMaterialInstanceDynamic* Paint);
};
