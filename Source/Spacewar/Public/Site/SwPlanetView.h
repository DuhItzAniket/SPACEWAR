// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SpacewarCore/SiteSimulation.h"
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

    /** Call every frame with the ship's place in the site, in metres. */
    void Place(const SpacewarCore::Vec3d& ShipMetres);

    /** 1 in full sun, 0 in the planet's shadow, soft in between. */
    float SunVisible() const { return Sun01; }
    /** Light reflected by the day side: direction it travels (site axes), and strength 0..1. */
    FVector ShineDirection() const { return ShineWay; }
    float ShineStrength() const { return Shine01; }

private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Globe;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Rings;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlobeLook;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingLook;
    SpacewarCore::PlanetSpec Spec;
    FVector SunWay = FVector::ForwardVector;
    FVector ShineWay = FVector::ForwardVector;
    float Sun01 = 1.0f;
    float Shine01 = 0.0f;
};
