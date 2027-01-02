// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SpacewarCore/StarSystem.h"
#include "SwJumpView.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * The jump between stars: the three stars you can reach, standing bright in the sky, the drive
 * winding up around the hull, the passage itself and the burst of light on arrival.
 */
UCLASS()
class SPACEWAR_API USwJumpView : public UActorComponent
{
    GENERATED_BODY()

public:
    /** ShipRoot is the ship. SkyRoot is centred on the ship and turned to site axes. */
    void Build(USceneComponent* ShipRoot, USceneComponent* SkyRoot);

    /** The stars within reach from the present system. */
    void SetStars(const std::array<SpacewarCore::StarNeighbour, 3>& Stars);

    struct FState
    {
        int32 Aimed = -1;        // which star the nose points at
        float Spool01 = 0.0f;    // drive winding up before leaving
        float Passage = -1.0f;   // seconds inside the passage, negative = not in it
        float Leaving01 = 0.0f;  // the last two seconds of the passage, 0 to 1
        float Arrived = 99.0f;   // seconds since arriving
        FLinearColor From = FLinearColor::White;  // colour of the star left behind
        FLinearColor To = FLinearColor::White;    // colour of the star ahead
        bool bInside = false;    // the camera is in the cockpit or the rooms
    };
    void Update(const FState& State, float DeltaTime);

    /** How much of the normal outside world should be hidden right now: 1 inside the passage. */
    float Covers() const { return Cover; }

private:
    enum EPart : int32 { PartAmbient, PartTunnel, PartVeil, PartStar, PartCount = PartStar + 3 };

    void AddPart(EPart Part, const TCHAR* MeshPath, const TCHAR* MaterialPath, USceneComponent* Parent, int32 Order);
    void ShowPart(int32 Part, bool bShow);
    void UpdateStars(const FState& State, float DeltaTime);
    void UpdateLamps(const FState& State, float Flash, float Mix);

    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;      // one per EPart, empty where an asset is missing
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;      // one ahead, one that sweeps along the hull

    FLinearColor StarTint[3] = {FLinearColor::White, FLinearColor::White, FLinearColor::White};
    float StarShown[3] = {0.0f, 0.0f, 0.0f};   // how much each one is the aimed star, eased
    bool bHaveStars = false;
    bool bWasInPassage = false;
    float Clock = 0.0f;
    float Travel = 0.0f;                       // metres flown inside the passage
    float Phase = 0.0f;                        // runs faster as the drive winds up
    float Seed = 0.0f;                         // no two passages look the same
    float Cover = 0.0f;
};
