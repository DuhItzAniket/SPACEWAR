// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SpacewarCore/StarSystem.h"
#include "SwPlanetView.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class USwSkyPainter;

/**
 * The full-size planet with its air and rings, drawn where it really is. Shading is traced per
 * pixel, so it holds from far away down to the cloud tops. Also says how much sunlight reaches the ship.
 */
UCLASS()
class SPACEWAR_API USwPlanetView : public UActorComponent
{
    GENERATED_BODY()

public:
    /** SkyRoot is centred on the ship and turned to site axes. ToSun is a unit vector in site axes. */
    void Build(USceneComponent* SkyRoot, USwSkyPainter* Painter, uint64 Seed, const SpacewarCore::PlanetSpec& Planet, const FVector& ToSun);

    /** Turns this into another system's world while the screen shows something else: new maps, colours, size, place and light. */
    void SetWorld(USwSkyPainter* Painter, const SpacewarCore::StarSystem& System);

    /** Call every frame with the ship's place in the site, in metres. */
    void Place(const SpacewarCore::Vec3d& ShipMetres);

    /** 1 in full sun, 0 in the planet's shadow, soft in between. */
    float SunVisible() const { return Sun01; }
    /** Light reflected by the day side: direction it travels (site axes), and strength 0..1. */
    FVector ShineDirection() const { return ShineWay; }
    float ShineStrength() const { return Shine01; }
    /** Colour of that light: what the world throws back of its own star's light. Brightest channel 1. */
    FLinearColor ShineColor() const { return ShineTint; }

private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Globe;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Rings;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlobeLook;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingLook;
    SpacewarCore::PlanetSpec Spec;
    FLinearColor ShineTint{0.42f, 0.62f, 1.0f};
    // The home world's numbers. SetWorld() puts in those of the next one.
    double SunHalfAngle = 0.0065;   // radians: as wide as the disc that is drawn, see HomeSunScale
    double AirHeight = 0.0022;      // as in Planet.hlsl: scale height in planet radii
    double AirAtHorizon = 4.3;      // how dim the sun gets through all of the air at the horizon
    double ShineShare = 1.0;        // how much light comes back from here, 1 = home

    double PastTheEdge(double Height) const;
    FVector SunWay = FVector::ForwardVector;
    FVector ShineWay = FVector::ForwardVector;
    float Sun01 = 1.0f;
    float Shine01 = 0.0f;
};
