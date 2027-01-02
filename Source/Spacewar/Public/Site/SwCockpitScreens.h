// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SwCockpitScreens.generated.h"

class UCanvas;
class UCanvasRenderTarget2D;
class UStaticMeshComponent;

/** What the three cockpit displays need to know, in metres and seconds. */
struct FSwInstrumentData
{
    float Hull01 = 1.0f;
    float Shield01 = 1.0f;
    float Boost01 = 1.0f;
    float Thrust01 = 0.0f;
    float SpeedMps = 0.0f;
    float PlumbRangeM = 0.0f;
    float PlumbPullMps2 = 0.0f;
    float PlumbTideM = 1500.0f;  // tears the hull closer than this
    float PlumbLossM = 600.0f;   // and here nothing is left
    float NearestPassM = 0.0f;
    float TargetRangeM = -1.0f;
    float TargetHull01 = 0.0f;
    bool bAssist = true;
    bool bWarning = false;
    FVector2D ShipOnMap = FVector2D::ZeroVector;      // metres from the Plumb
    FVector2D ShipHeading = FVector2D(1.0, 0.0);
    TArray<FVector2D> Path;
    TArray<FVector2D> Hostiles;
    float PitchDeg = 0.0f;
    float RollDeg = 0.0f;
    int32 Weapon = 0;         // blaster, laser, railgun, missiles
    float BeamHeat01 = 0.0f;
    bool bBeamLocked = false;
    float RailCharge01 = 0.0f;
    float RailReload01 = 1.0f;
    int32 Missiles = 0;
    int32 MissilesMax = 8;
    float Lock01 = 0.0f;
    double AltitudeM = 1.0e9; // above the planet
    int32 Cruise = 0;         // off, spooling, on
    float Spool01 = 0.0f;
    float Heat01 = 0.0f;      // air friction
    FString SystemName;
    FString AimedName;        // the star in front of the nose
    float JumpSpool01 = 0.0f;
    bool bPassage = false;
};

/** Draws live instruments onto the physical displays in the cockpit. */
UCLASS()
class SPACEWAR_API USwCockpitScreens : public UActorComponent
{
    GENERATED_BODY()

public:
    void Attach(UStaticMeshComponent* Nav, UStaticMeshComponent* Flight, UStaticMeshComponent* Ship);
    void Refresh(const FSwInstrumentData& InData, float DeltaTime);

private:
    UFUNCTION() void DrawNav(UCanvas* Canvas, int32 Width, int32 Height);
    UFUNCTION() void DrawFlight(UCanvas* Canvas, int32 Width, int32 Height);
    UFUNCTION() void DrawShip(UCanvas* Canvas, int32 Width, int32 Height);

    UPROPERTY() TObjectPtr<UCanvasRenderTarget2D> NavTarget;
    UPROPERTY() TObjectPtr<UCanvasRenderTarget2D> FlightTarget;
    UPROPERTY() TObjectPtr<UCanvasRenderTarget2D> ShipTarget;
    FSwInstrumentData Data;
    float SinceRefresh = 1.0f;
    int32 NextScreen = 0;
};
