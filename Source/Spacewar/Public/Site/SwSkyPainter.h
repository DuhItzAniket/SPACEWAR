// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SpacewarCore/StarSystem.h"
#include "SwSkyPainter.generated.h"

class UMaterialInstanceDynamic;
class UTextureRenderTarget2D;

/**
 * Paints a star system's sky and planet from its seed, a few tiles per frame. Same seed, same view.
 *
 * Begin() and PaintPlanet() may be called again at any time for another system, also while the last
 * one is not finished. The three large pictures are used again, so the old sky and world are painted
 * over at once, piece by piece: call them only while the outside world is hidden, and show it again
 * when IsPainting() says no.
 */
UCLASS()
class SPACEWAR_API USwSkyPainter : public UActorComponent
{
    GENERATED_BODY()

public:
    USwSkyPainter();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /** SkyMaterial receives the painted texture and the star seed. */
    void Begin(uint64 SystemSeed, UMaterialInstanceDynamic* SkyMaterial);

    /** PlanetMaterial receives the painted surface and the numbers of its air. It has to be the material of that kind of world. */
    void PaintPlanet(uint64 PlanetSeed, UMaterialInstanceDynamic* PlanetMaterial);
    void PaintPlanet(SpacewarCore::WorldKind Kind, uint64 PlanetSeed, UMaterialInstanceDynamic* PlanetMaterial);

    /** Hurry while the screen is dark (arrival, loading); otherwise spread the work thinly. */
    void SetHurry(bool bHurry) { TilesPerFrame = bHurry ? 40 : 3; }
    void SetPace(int32 Tiles) { TilesPerFrame = Tiles; }

    UFUNCTION(BlueprintPure, Category = "Space War|Sky")
    bool IsPainting() const { return !Paints.IsEmpty(); }

    /** What the last painted world is like, for whoever lights the ship. */
    struct FWorld
    {
        FLinearColor Air{0.18f, 0.42f, 1.0f};
        float AirHeight = 0.0022f;                  // scale height in planet radii
        float AirDensity = 88.0f;
        FLinearColor Shine{0.42f, 0.62f, 1.0f};     // colour of the light it throws back under a white sun
        float Albedo = 1.0f;                        // how much of it, 1 = the home world
    };
    const FWorld& LastWorld() const { return World; }

private:
    static constexpr int32 TilesX = 64;
    static constexpr int32 TilesY = 32;

    // Each picture takes 64 MB, so there are only ever these three.
    static constexpr int32 SkyMap = 0;
    static constexpr int32 LandMap = 1;
    static constexpr int32 ShapeMap = 2;
    UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Kept;

    // A queue: Paints[0] is being drawn onto Targets[0].
    UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Targets;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;
    int32 NextTile = 0;
    int32 TilesPerFrame = 3;

    FWorld World;

    UTextureRenderTarget2D* Enqueue(int32 Map, UMaterialInstanceDynamic* Paint);
};
