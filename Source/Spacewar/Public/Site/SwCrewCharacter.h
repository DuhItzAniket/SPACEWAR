// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SwCrewCharacter.generated.h"

class ASwShipPawn;
class UCameraComponent;

/** You, out of the pilot seat and walking around the ship while it keeps flying. */
UCLASS()
class SPACEWAR_API ASwCrewCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ASwCrewCharacter();
    virtual void Tick(float DeltaTime) override;

    void SetShip(ASwShipPawn* InShip) { Ship = InShip; }
    const ASwShipPawn* GetShip() const { return Ship; }
    bool IsNearHelm() const;
    /** True at the top or bottom of the ladder between the nav room and the workshop. */
    bool IsNearLadder() const;
    bool CanUseSomething() const { return IsNearHelm() || IsNearLadder(); }

    /** For automated walk tests: move toward a point until Seconds runs out. */
    UFUNCTION(BlueprintCallable, Category = "Space War|Test")
    void ScriptedWalkTo(FVector WorldPoint, float Seconds);

private:
    UPROPERTY() TObjectPtr<ASwShipPawn> Ship;
    UPROPERTY(VisibleAnywhere, Category = "Space War") TObjectPtr<UCameraComponent> Eyes;
    FVector WalkTarget = FVector::ZeroVector;
    float WalkSeconds = 0.0f;
    float StepPhase = 0.0f;
    bool bUseWasDown = true;
};
