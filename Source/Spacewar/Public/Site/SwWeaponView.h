// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SpacewarCore/SiteSimulation.h"

#include <initializer_list>

#include "SwWeaponView.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** Laser beam, railgun, missiles and defence turrets. Blaster bolts stay in the ship pawn. */
UCLASS()
class SPACEWAR_API USwWeaponView : public UActorComponent
{
    GENERATED_BODY()

public:
    /** SiteRoot carries site positions in centimetres; ShipRoot is the player's ship. */
    void Build(USceneComponent* SiteRoot, USceneComponent* ShipRoot);

    /** One call per simulation event; unknown kinds are ignored. */
    void OnEvent(const SpacewarCore::SiteEvent& Event);

    /** ShipInSite is the player's drawn place; EyeSite is the camera in site centimetres. */
    void Update(const SpacewarCore::SiteSimulation& Sim, double Alpha, float DeltaTime, const FTransform& ShipInSite, const FVector& EyeSite);

    /** Clears everything, for a restart. */
    void Reset();

    /** Direction to the star in site axes: gas and trails are lit from there. */
    void SetSun(const FVector& Way) { ToSun = Way; }

private:
    // Instanced pools. The first ones follow the site, the last two ride on the player's hull.
    enum EPool : int32 { PoolBeam, PoolRail, PoolTrail, PoolSpark, PoolTracer, PoolBolt, PoolFlash, PoolPlume, PoolMissile, PoolHullFlash, PoolHullArc, PoolCount };

    /** What one pool draws this frame: a place and a few material numbers per instance. */
    struct FBatch
    {
        TArray<FTransform> Places;
        TArray<float> Numbers;
        int32 Floats = 0;
        int32 Most = 0;
        int32 Shown = 0;
    };

    // All positions below are site metres and all velocities metres per second.
    enum class EFlash : uint8 { Glow, Gas, Ripple, Metal };
    struct FFlash
    {
        FVector Where;
        FVector Velocity;
        FVector Facing;        // zero: turns to the camera
        FLinearColor Tint;
        EFlash Kind;
        float Age;
        float Life;
        float SizeFrom;        // radius
        float SizeTo;
        float Power;
        float Allow;           // how deep inside a hull it still shows
        float Seed;
    };
    struct FSpark { FVector Where; FVector Velocity; float Age; float Life; float Width; float Heat; };
    struct FTracer { FVector Where; FVector Velocity; float Age; float Life; };
    struct FPuff { FVector A; FVector B; FVector Velocity; FLinearColor Heat; float AgeA; float AgeB; float PathA; float PathB; };
    struct FFlight
    {
        uint32 Id;
        FVector Pointing;
        FVector Base;          // the frame its exhaust stays in: the launching ship's velocity
        FVector Nozzle;
        FVector Node;          // where the last piece of trail ended
        float NodeAge;
        float Path;
        bool bLit;
        bool bSeen;
        bool bMine;
    };
    struct FRailLine { uint32 ShotId; FVector Origin; FVector Velocity; FVector Along; double Length; float Age; float Seed; };
    struct FStrike { FVector Where; FVector Velocity; uint32 CraftId; bool bRail; bool bBolt; bool bShield; };
    struct FLamp { FVector Where; FVector Velocity; FLinearColor Color; float Candela; float Age; float Life; };

    void AddPool(EPool Pool, const TCHAR* Mesh, const TCHAR* Material, int32 Floats, int32 Most);
    void Put(EPool Pool, const FTransform& Place, std::initializer_list<float> Numbers);
    void Send(EPool Pool);

    void AddFlash(EFlash Kind, const FVector& Where, const FVector& Velocity, float SizeFrom, float SizeTo, float Life, float Power, const FLinearColor& Tint, float Allow = 0.0f);
    void AddSparks(const FVector& Where, const FVector& Velocity, const FVector& Along, double HalfAngle, int32 Count, double SlowMps, double FastMps, double Life, double Width);
    void AddLamp(const FVector& Where, const FVector& Velocity, const FLinearColor& Color, float Candela, float Life);

    void AddRipple(const SpacewarCore::Craft& Target, const FVector& Where, float Size, float Life, float Power);
    void ShowBolt(const SpacewarCore::Craft* Target, const FStrike& Strike);
    void ShowStrikes(const SpacewarCore::SiteSimulation& Sim);

    void UpdateBeam(const SpacewarCore::SiteSimulation& Sim, double Alpha, float DeltaTime);
    void UpdateRail(const SpacewarCore::SiteSimulation& Sim, double Alpha, float DeltaTime);
    void UpdateMissiles(const SpacewarCore::SiteSimulation& Sim, double Alpha, float DeltaTime);
    void UpdateTurrets(const SpacewarCore::SiteSimulation& Sim, float DeltaTime);
    void DrawBolts(const SpacewarCore::SiteSimulation& Sim, double Alpha);
    void Advance(float DeltaTime);
    void DrawParticles();
    void DrawLine(EPool Pool, const FVector& From, const FVector& Along, double Start, double End, double Glow, float Extra, float Seed, float Reach);

    FVector MuzzleSite(const FVector& BodyMeters) const;

    UPROPERTY() TObjectPtr<USceneComponent> Site;
    UPROPERTY() TObjectPtr<USceneComponent> Ship;
    UPROPERTY() TObjectPtr<USceneComponent> Near;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Pools;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;

    FVector ToSun = FVector(-0.62, -0.58, 0.53).GetSafeNormal();
    FBatch Batches[PoolCount];
    TArray<FFlash> Flashes;
    TArray<FSpark> Sparks;
    TArray<FTracer> Tracers;
    TArray<FPuff> Puffs;
    TArray<FFlight> Flights;
    TArray<FRailLine> RailLines;
    TArray<FLamp> Lamps;
    TArray<FStrike> Strikes;       // hits reported since the last frame
    TArray<float> TracerDue;       // one per turret

    FTransform ShipPlace = FTransform::Identity; // site centimetres
    FVector Eye = FVector::ZeroVector;           // site metres
    FVector ShipVelocity = FVector::ZeroVector;

    bool bBeamBefore = false;
    bool bBeamOnShield = false;
    FVector BeamEnd = FVector::ZeroVector;
    uint32 BeamTarget = 0;
    float SparkDue = 0.0f;
    float ScarDue = 0.0f;
    bool bRailFired = false;
    FVector RailFrom = FVector::ZeroVector;
    float RailFlash = 0.0f;        // 1 at the shot, then dies away
};
