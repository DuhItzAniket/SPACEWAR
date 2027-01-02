// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SpacewarCore/SiteSimulation.h"
#include "SwWreckView.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Everything that breaks: gas leaking from damaged ships, blasts inside a dying one, the final
 * flash, real hull sections that tumble away with glowing edges, loose plates and asteroid chips.
 * There is no air, so gas spreads and fades fast, nothing billows and everything keeps moving.
 */
UCLASS()
class SPACEWAR_API USwWreckView : public UActorComponent
{
    GENERATED_BODY()

public:
    /** SiteRoot carries site positions in centimetres. */
    void Build(USceneComponent* SiteRoot);

    /** One call per simulation event; unknown kinds are ignored. */
    void OnEvent(const SpacewarCore::SiteEvent& Event);

    /** ShipInSite is the player's drawn place; EyeSite is the camera in site centimetres. */
    void Update(const SpacewarCore::SiteSimulation& Sim, double Alpha, float DeltaTime, const FTransform& ShipInSite, const FVector& EyeSite);

    /** Clears everything, for a restart. */
    void Reset();

    /** Direction to the star in site axes. */
    void SetSun(const FVector& Way);

private:
    // Places and speeds below are site metres; the site is far too big for anything smaller than doubles.
    struct FBlast { FVector Place; FVector Velocity; float Age; float Life; float From; float Grow; float Thick; float Temp; float Cool; float Seed; float Dust; };
    struct FShell { FVector Place; FVector Velocity; float Age; float Life; float Speed; float Strength; float Seed; };
    struct FGlare { FVector Place; FVector Velocity; float Age; float Hold; float Fade; float Size; float Strength; float Temp; float Lift; float Seed; };
    struct FGas { FVector Place; FVector Velocity; FQuat Turn; float Age; float Life; float From; float Grow; float Thick; float Temp; float Seed; float Dust; };
    struct FSpark { FVector Place; FVector Velocity; float Age; float Life; float Size; float Temp; float Bright; float Tail; float Drag; float Phase; bool bIce; };
    struct FSolid { FVector Place; FVector Velocity; FVector Axis; float Spin; float Angle; float Age; float Life; float Size; float Heat; float Seed; int32 Shape; };
    struct FFlare { FVector Place; FVector Velocity; float Age; float Hold; float Fade; float Candela; float Reach; };
    enum class EHolder : uint8 { Ship, Piece };
    // A hole that blows gas. It stays on the ship or piece it belongs to.
    struct FJet { EHolder Holder; uint32 Id; FVector Hole; FVector Way; float Length; float Age; float Life; float Thick; float Temp; float Seed; float Shed; };
    // The last drawn place of every ship, so a blast still knows its ship after the simulation forgot it.
    struct FHull { uint32 Id; FTransform Place; FVector Velocity; FVector Turning; float Length; float Width; float Hull01; bool bBreaking; bool bGone; bool bSeen; float SparkWait; float ScrapeWait; };
    struct FPiece { uint32 Id; int32 Mesh; int32 Slot; FTransform Place; FVector Velocity; FVector Turning; float Radius; float SparkWait; bool bSeen; };
    struct FTorch { FVector Place; FVector Velocity; float Age; float Life; float Length; float Due; };
    struct FPool { TArray<FTransform> Places; TArray<float> Data; int32 Floats = 0; int32 Limit = 0; int32 Shown = 0; };

    int32 AddPool(const TCHAR* Mesh, const TCHAR* Material, int32 Floats, int32 Limit, int32 Order);
    int32 AddPieceSlot(int32 Mesh);
    void Happen(const SpacewarCore::SiteEvent& Event, const SpacewarCore::SiteSimulation& Sim);
    void NoteShips(const SpacewarCore::SiteSimulation& Sim, double Alpha, const FTransform& ShipInSite);
    void PlacePieces(const SpacewarCore::SiteSimulation& Sim, double Alpha, float DeltaTime);
    void Leak(float DeltaTime);
    void Move(const SpacewarCore::SiteSimulation& Sim, float DeltaTime);
    void Draw(const SpacewarCore::SiteSimulation& Sim);
    void DrawJets();
    void DrawLights();
    void Flush(int32 Pool);

    void InnerBlast(const FHull* Hull, const FVector& At, const FVector& Velocity, float Power);
    void Destroy(const FHull* Hull, const FVector& At, const FVector& Velocity);
    void BreakRock(const FVector& At, const FVector& Velocity, float Radius);
    void ChipRock(const FVector& At, const FVector& Velocity, const FVector& Out, float Power);
    void StrikeMetal(const FVector& At, const FVector& Velocity, const FVector& Out, float Speed);
    void BurnUp(const FHull* Hull, const FVector& At, const FVector& Velocity);
    FSpark& AddSpark(const FVector& At, const FVector& Velocity, float Size, float Life, float Temp, float Bright);
    void AddIce(const FVector& At, const FVector& Velocity);
    void AddGas(const FVector& At, const FVector& Velocity, float From, float Grow, float Life, float Thick, float Temp, float Dust);
    void AddSolid(const FVector& At, const FVector& Velocity, float Size, float Life, float Heat, bool bStone);
    void AddFlare(const FVector& At, const FVector& Velocity, float Candela, float Reach, float Hold, float Fade);
    const FHull* FindHull(uint32 Id) const;
    bool FindHolder(const FJet& Jet, FTransform& Place, FVector& Velocity) const;
    FVector Scatter() { return Random.GetUnitVector(); }
    float Between(float Low, float High) { return Random.FRandRange(Low, High); }

    UPROPERTY() TObjectPtr<USceneComponent> Site;
    UPROPERTY() TObjectPtr<USceneComponent> Near;   // follows the ship, so drawn places stay small numbers
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> PoolMeshes;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> SunlitLooks;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> PieceMeshes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PieceSlots;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PieceLooks;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;

    TArray<FPool> Pools;
    TArray<int32> SlotMesh;      // which mesh each piece slot shows
    TArray<bool> SlotBusy;
    TArray<SpacewarCore::SiteEvent> Waiting;
    TArray<FBlast> Blasts;
    TArray<FShell> Shells;
    TArray<FGlare> Glares;
    TArray<FGas> Gases;
    TArray<FSpark> Sparks;
    TArray<FSolid> Metal;
    TArray<FSolid> Stones;
    TArray<FFlare> Flares;
    TArray<FJet> Jets;
    TArray<FHull> Hulls;
    TArray<FPiece> Pieces;
    TArray<FTorch> Torches;
    FRandomStream Random{4177};
    FVector SunWay = FVector(-0.62, -0.58, 0.53).GetSafeNormal();
    FVector Eye = FVector::ZeroVector;
    FVector Ship = FVector::ZeroVector;
    FVector ShipVelocity = FVector::ZeroVector;
    float SunVisible = 1.0f;
    float SunShown = -1.0f;
    float Clock = 0.0f;
};
