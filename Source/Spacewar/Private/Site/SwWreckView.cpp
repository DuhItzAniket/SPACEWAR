// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwWreckView.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Spacewar.h"

using namespace SpacewarCore;

// A named space, because several files of this module are compiled as one.
namespace Wreck
{
constexpr double CmPerM = 100.0;
constexpr int32 MaxBlasts = 14;
constexpr int32 MaxShells = 4;
constexpr int32 MaxGlares = 16;
constexpr int32 MaxGas = 400;
constexpr int32 MaxSparks = 500;
constexpr int32 MaxIce = 180;
constexpr int32 MaxMetal = 180;
constexpr int32 MaxStones = 80;
constexpr int32 SpareShapes = 12;        // shapes are picked at random, so each list needs some slack
constexpr int32 MaxLights = 5;
constexpr int32 MetalShapes = 5;
constexpr int32 StoneShapes = 4;
constexpr float SunOnGas = 2.6f;          // what a thick white cloud would show in full sun
constexpr float VentSeconds = 6.0f;       // loose sections blow gas for this long
constexpr float GlowSeconds = 14.0f;      // and their torn edges are dark after this
constexpr double RaiderScale = 2.2;
constexpr double ShutterSeconds = 0.014;  // sparks are streaks as long as a camera would draw them
constexpr double ThinnestLine = 0.0013;   // about two pixels, as a share of the distance

enum EPool : int32 { PoolBlast, PoolGas, PoolShell, PoolSpark, PoolGlare, PoolMetal, PoolStone = PoolMetal + MetalShapes, PoolCount = PoolStone + StoneShapes };

const FTransform Hidden(FQuat::Identity, FVector(0.0, 0.0, -1.0e7), FVector(0.001));

// Holes in the hull, in ship axes (+Y right) and metres, measured on the two models.
struct FLeakPoint { FVector Hole; FVector Way; };
const FLeakPoint KestrelLeaks[] = {
    {{-9.0, -2.0, 6.7}, {-0.20, -0.42, 0.90}}, {{14.0, 10.2, 2.0}, {0.05, 0.85, 0.52}}, {{-30.0, -6.0, 4.8}, {-0.45, -0.30, 0.84}}, {{6.0, -14.3, 1.0}, {0.10, -0.40, 0.91}}};
const FLeakPoint RaiderLeaks[] = {
    {{-6.6, -1.8, 3.9}, {-0.20, -0.30, 0.93}}, {{-17.6, 6.8, 0.7}, {-0.30, 0.66, 0.69}}, {{11.0, 1.5, -2.1}, {0.10, 0.28, -0.95}}, {{-11.0, -2.2, -2.5}, {-0.25, -0.30, -0.92}}};

FVector Metres(const Vec3d& V) { return FVector(V.x, V.y, V.z); }
Vec3d ToCore(const FVector& V) { return Vec3d{V.X, V.Y, V.Z}; }
FQuat Turned(const Quatd& Q) { return FQuat(Q.x, Q.y, Q.z, Q.w); }

FTransform Blended(const RigidState& A, const RigidState& B, double T)
{
    return FTransform(FQuat::Slerp(Turned(A.orientation), Turned(B.orientation), T), FMath::Lerp(Metres(A.positionMeters), Metres(B.positionMeters), T));
}

// Turning speed in site axes, from the pilot's roll, pitch and yaw rates.
FVector SiteTurning(const RigidState& Body)
{
    return Turned(Body.orientation).RotateVector(FVector(-Body.bodyRatesRadPs.x, -Body.bodyRatesRadPs.y, Body.bodyRatesRadPs.z));
}

// A hot body loses heat with the fourth power of its temperature: very fast at first, then slowly.
float Cooling(float Age, float Tau) { return FMath::Pow(1.0f + 3.0f * FMath::Max(Age, 0.0f) / Tau, -1.0f / 3.0f); }

float Smooth(float Low, float High, float V) { return FMath::SmoothStep(Low, High, V); }

// How much of the sun is left behind the planet, soft at the edge.
float SunAt(const FVector& Place, const PlanetSpec& Planet, const FVector& ToSun)
{
    const FVector Out = Place - Metres(Planet.centreMeters);
    const double Toward = FVector::DotProduct(Out, ToSun);
    if (Toward >= 0.0)
    {
        return 1.0f;
    }
    const double Miss = FMath::Sqrt(FMath::Max(0.0, Out.SizeSquared() - Toward * Toward));
    return Smooth(static_cast<float>(Planet.radiusMeters), static_cast<float>(Planet.radiusMeters * 1.02), static_cast<float>(Miss));
}

// Drops what is finished and keeps the rest in no particular order.
template <typename TItem>
void DropOld(TArray<TItem>& Items)
{
    for (int32 i = Items.Num() - 1; i >= 0; --i)
    {
        if (Items[i].Age >= Items[i].Life) { Items.RemoveAtSwap(i, EAllowShrinking::No); }
    }
}

// A full list gives up the item that is closest to its end.
template <typename TItem>
TItem& Claim(TArray<TItem>& Items, int32 Limit)
{
    if (Items.Num() < Limit)
    {
        return Items.AddDefaulted_GetRef();
    }
    int32 Oldest = 0;
    float Most = -1.0f;
    for (int32 i = 0; i < Items.Num(); ++i)
    {
        const float Spent = Items[i].Age / Items[i].Life;
        if (Spent > Most) { Most = Spent; Oldest = i; }
    }
    return Items[Oldest];
}
} // namespace Wreck

int32 USwWreckView::AddPool(const TCHAR* Mesh, const TCHAR* Material, int32 Floats, int32 Limit, int32 Order)
{
    UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Mesh);
    UMaterialInterface* Look = Material ? LoadObject<UMaterialInterface>(nullptr, Material) : nullptr;
    FPool& Pool = Pools.AddDefaulted_GetRef();
    Pool.Floats = Floats;
    Pool.Limit = Limit;
    if (!Shape || (Material && !Look))
    {
        // The game goes on without this effect.
        UE_LOG(LogSpacewar, Warning, TEXT("Wreck effects: missing %s."), !Shape ? Mesh : Material);
        PoolMeshes.Add(nullptr);
        return Pools.Num() - 1;
    }
    UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(GetOwner());
    Component->SetStaticMesh(Shape);
    // A plate keeps its own paint; only its torn bare metal glows. Everything else has a single slot.
    int32 Torn = Shape->GetMaterialIndex(TEXT("WreckHot"));
    Torn = Torn == INDEX_NONE ? Shape->GetMaterialIndex(TEXT("Bare")) : Torn;
    for (int32 i = 0; Look && i < FMath::Max(1, Shape->GetStaticMaterials().Num()); ++i)
    {
        if (Torn == INDEX_NONE || i == Torn) { Component->SetMaterial(i, Look); }
    }
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Near);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetCastShadow(false);
    Component->SetTranslucentSortPriority(Order);
    Component->bDisallowNanite = Order != 0; // Nanite cannot draw see-through things, however the mesh was imported
    Component->SetNumCustomDataFloats(Floats);
    Component->SetVisibility(false);
    Component->RegisterComponent();
    TArray<FTransform> Empty;
    Empty.Init(Wreck::Hidden, Limit);
    Component->AddInstances(Empty, false);
    PoolMeshes.Add(Component);
    Pool.Places.Reserve(Limit);
    Pool.Data.Reserve(Limit * Floats);
    return Pools.Num() - 1;
}

int32 USwWreckView::AddPieceSlot(int32 Mesh)
{
    UStaticMesh* Shape = PieceMeshes[Mesh];
    if (!Shape)
    {
        return INDEX_NONE;
    }
    UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(GetOwner());
    Component->SetStaticMesh(Shape);
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Site);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetVisibility(false);
    Component->RegisterComponent();
    UMaterialInstanceDynamic* Look = nullptr;
    const int32 Torn = Component->GetMaterialIndex(TEXT("WreckHot"));
    if (Torn != INDEX_NONE)
    {
        // Ask for the glowing material by name, so a piece still glows if its slot was never dressed.
        UMaterialInterface* Hot = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Kestrel/Materials/M_WreckHot.M_WreckHot"));
        Look = UMaterialInstanceDynamic::Create(Hot ? Hot : Component->GetMaterial(Torn), this);
        Look->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(Mesh) * 1.37f);
        Component->SetMaterial(Torn, Look);
    }
    PieceSlots.Add(Component);
    PieceLooks.Add(Look);
    SlotMesh.Add(Mesh);
    SlotBusy.Add(false);
    return PieceSlots.Num() - 1;
}

void USwWreckView::Build(USceneComponent* SiteRoot)
{
    if (!SiteRoot || Site)
    {
        return;
    }
    Site = SiteRoot;
    Near = NewObject<USceneComponent>(GetOwner());
    Near->SetMobility(EComponentMobility::Movable);
    Near->SetupAttachment(Site);
    Near->RegisterComponent();

    // The order here must match EPool.
    AddPool(TEXT("/Game/Kestrel/Meshes/SM_Shell.SM_Shell"), TEXT("/Game/Kestrel/Materials/M_WreckBlast.M_WreckBlast"), 8, Wreck::MaxBlasts, -10);
    AddPool(TEXT("/Game/Kestrel/Meshes/SM_Puff.SM_Puff"), TEXT("/Game/Kestrel/Materials/M_WreckGas.M_WreckGas"), 11, Wreck::MaxGas, -9);
    AddPool(TEXT("/Game/Kestrel/Meshes/SM_Shell.SM_Shell"), TEXT("/Game/Kestrel/Materials/M_WreckShell.M_WreckShell"), 6, Wreck::MaxShells, -8);
    AddPool(TEXT("/Game/Kestrel/Meshes/SM_Shot.SM_Shot"), TEXT("/Game/Kestrel/Materials/M_WreckSpark.M_WreckSpark"), 3, Wreck::MaxSparks + Wreck::MaxIce, -7);
    AddPool(TEXT("/Game/Kestrel/Meshes/SM_Puff.SM_Puff"), TEXT("/Game/Kestrel/Materials/M_WreckGlare.M_WreckGlare"), 4, Wreck::MaxGlares, -6);
    for (int32 i = 1; i <= Wreck::MetalShapes; ++i)
    {
        AddPool(*FString::Printf(TEXT("/Game/Kestrel/Meshes/SM_Shard_%d.SM_Shard_%d"), i, i), TEXT("/Game/Kestrel/Materials/M_WreckShard.M_WreckShard"), 2, Wreck::MaxMetal / Wreck::MetalShapes + Wreck::SpareShapes, 0);
    }
    for (int32 i = 1; i <= Wreck::StoneShapes; ++i)
    {
        AddPool(*FString::Printf(TEXT("/Game/Kestrel/Meshes/SM_Rock_%d.SM_Rock_%d"), i, i), nullptr, 0, Wreck::MaxStones / Wreck::StoneShapes + Wreck::SpareShapes, 0);
    }
    for (const int32 Pool : {Wreck::PoolBlast, Wreck::PoolGas, Wreck::PoolShell})
    {
        UMaterialInstanceDynamic* Look = nullptr;
        if (UInstancedStaticMeshComponent* Component = PoolMeshes[Pool])
        {
            Look = UMaterialInstanceDynamic::Create(Component->GetMaterial(0), this);
            Look->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(SunWay)); // these balls never turn in the site's axes
            Component->SetMaterial(0, Look);
        }
        SunlitLooks.Add(Look);
    }

    for (const WreckModel Model : {WreckModel::Kestrel, WreckModel::Raider})
    {
        for (const WreckPart& Part : WreckParts(Model))
        {
            const FString Name = FString::Printf(TEXT("SM_Wreck_%s_%s"), Model == WreckModel::Kestrel ? TEXT("Kestrel") : TEXT("Raider"), UTF8_TO_TCHAR(Part.name));
            UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Kestrel/Meshes/%s.%s"), *Name, *Name));
            if (!Mesh)
            {
                UE_LOG(LogSpacewar, Warning, TEXT("Wreck effects: missing mesh %s, that section will not be drawn."), *Name);
            }
            PieceMeshes.Add(Mesh);
            AddPieceSlot(PieceMeshes.Num() - 1); // ready before it is needed, so nothing stalls during the flash
        }
    }

    for (int32 i = 0; i < Wreck::MaxLights; ++i)
    {
        UPointLightComponent* Light = NewObject<UPointLightComponent>(GetOwner());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetupAttachment(Near);
        Light->IntensityUnits = ELightUnits::Candelas;
        Light->SetIntensity(0.0f);
        Light->SetLightColor(FLinearColor(1.0f, 0.86f, 0.66f));
        Light->SetSourceRadius(150.0f); // a ball of gas, not a point: softer glints on the plating
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(10000.0f);
        Light->SetVisibility(false);
        Light->RegisterComponent();
        Lights.Add(Light);
    }
}

void USwWreckView::SetSun(const FVector& Way)
{
    SunWay = Way;
    for (UMaterialInstanceDynamic* Look : SunlitLooks)
    {
        if (Look) { Look->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(SunWay)); }
    }
}

void USwWreckView::Reset()
{
    Waiting.Reset();
    Blasts.Reset();
    Shells.Reset();
    Glares.Reset();
    Gases.Reset();
    Sparks.Reset();
    Metal.Reset();
    Stones.Reset();
    Flares.Reset();
    Jets.Reset();
    Hulls.Reset();
    Pieces.Reset();
    Torches.Reset();
    for (int32 i = 0; i < Pools.Num(); ++i)
    {
        Pools[i].Places.Reset();
        Pools[i].Data.Reset();
        Flush(i);
    }
    for (int32 i = 0; i < PieceSlots.Num(); ++i)
    {
        PieceSlots[i]->SetVisibility(false);
        SlotBusy[i] = false;
    }
    for (UPointLightComponent* Light : Lights)
    {
        Light->SetVisibility(false);
    }
}

void USwWreckView::OnEvent(const SiteEvent& Event)
{
    switch (Event.kind)
    {
    case SiteEventKind::RockHit:
    case SiteEventKind::RockBroken:
    case SiteEventKind::Collision:
    case SiteEventKind::WreckHit:
    case SiteEventKind::CraftBreaking:
    case SiteEventKind::InternalBlast:
    case SiteEventKind::CraftDestroyed:
    case SiteEventKind::BurnedUp:
        if (Site && Waiting.Num() < 64) { Waiting.Add(Event); } // answered in Update, where the ships are known
        break;
    case SiteEventKind::PlayerRestarted:
        Reset();
        break;
    default:
        break;
    }
}

const USwWreckView::FHull* USwWreckView::FindHull(uint32 Id) const
{
    return Hulls.FindByPredicate([Id](const FHull& H) { return H.Id == Id; });
}

bool USwWreckView::FindHolder(const FJet& Jet, FTransform& Place, FVector& Velocity) const
{
    if (Jet.Holder == EHolder::Ship)
    {
        const FHull* Hull = FindHull(Jet.Id);
        if (!Hull || Hull->bGone || !Hull->bSeen) { return false; }
        Place = Hull->Place;
        Velocity = Hull->Velocity;
        return true;
    }
    const FPiece* Piece = Pieces.FindByPredicate([&Jet](const FPiece& P) { return P.Id == Jet.Id; });
    if (!Piece) { return false; }
    Place = Piece->Place;
    Velocity = Piece->Velocity + FVector::CrossProduct(Piece->Turning, Place.TransformVectorNoScale(Jet.Hole));
    return true;
}

// ---------------------------------------------------------------------------------------------------
// Making things

USwWreckView::FSpark& USwWreckView::AddSpark(const FVector& At, const FVector& Velocity, float Size, float Life, float Temp, float Bright)
{
    FSpark& S = Wreck::Claim(Sparks, Wreck::MaxSparks + Wreck::MaxIce);
    S = {At, Velocity, 0.0f, Life, Size, Temp, Bright, 0.0f, 0.0f, 0.0f, false};
    return S;
}

void USwWreckView::AddIce(const FVector& At, const FVector& Velocity)
{
    FSpark& S = Wreck::Claim(Sparks, Wreck::MaxSparks + Wreck::MaxIce);
    S = {At, Velocity, 0.0f, Between(3.0f, 10.0f), Between(0.03f, 0.10f), 0.0f, 1.0f, 0.0f, 0.0f, Between(2.0f, 11.0f), true};
}

void USwWreckView::AddGas(const FVector& At, const FVector& Velocity, float From, float Grow, float Life, float Thick, float Temp, float Dust)
{
    const FVector Look = (Eye - At).GetSafeNormal(1.0e-8, FVector::ForwardVector);
    FGas& G = Wreck::Claim(Gases, Wreck::MaxGas - 40); // the rest of the cards are kept for jets
    // Gas is drawn out along its own flight, so the card's upper edge points that way.
    const FQuat Turn = FRotationMatrix::MakeFromXZ(Look, Velocity - ShipVelocity + FVector(0.0, 0.0, 0.01)).ToQuat() * (Dust > 0.5f ? FQuat(FVector::ForwardVector, Between(0.0f, UE_TWO_PI)) : FQuat::Identity);
    G = {At, Velocity, Turn, 0.0f, Life, From, Grow, Thick, Temp, Between(0.0f, 1.0f), Dust};
}

void USwWreckView::AddSolid(const FVector& At, const FVector& Velocity, float Size, float Life, float Heat, bool bStone)
{
    TArray<FSolid>& List = bStone ? Stones : Metal;
    const int32 Shapes = bStone ? Wreck::StoneShapes : Wreck::MetalShapes;
    FSolid& S = Wreck::Claim(List, bStone ? Wreck::MaxStones : Wreck::MaxMetal);
    const int32 Shape = Random.RandHelper(Shapes);
    S = {At, Velocity, Scatter(), Between(0.6f, 5.0f) / FMath::Sqrt(FMath::Max(0.25f, Size)), Between(0.0f, UE_TWO_PI), 0.0f, Life, Size, Heat, Between(0.0f, 1.0f), Shape};
}

void USwWreckView::AddFlare(const FVector& At, const FVector& Velocity, float Candela, float Reach, float Hold, float Fade)
{
    if (Flares.Num() < 16)
    {
        Flares.Add({At, Velocity, 0.0f, Hold, Fade, Candela, Reach});
    }
}

void USwWreckView::InnerBlast(const FHull* Hull, const FVector& At, const FVector& Velocity, float Power)
{
    // Push out from the ship's centre line to the plating: that is where it bursts through.
    FVector Out = Scatter();
    FVector Skin = At;
    if (Hull)
    {
        const FVector Nose = Hull->Place.GetUnitAxis(EAxis::X);
        const FVector From = At - Hull->Place.GetLocation();
        FVector Side = From - Nose * FVector::DotProduct(From, Nose);
        const double Deep = Side.Size();
        Side = Deep > 0.7 ? Side / Deep : (Out - Nose * FVector::DotProduct(Out, Nose)).GetSafeNormal(1.0e-8, Hull->Place.GetUnitAxis(EAxis::Z));
        Out = (Side + Scatter() * 0.35).GetSafeNormal();
        Skin = At + Side * FMath::Max(0.0, Hull->Width * 0.42 - Deep);
    }
    const float Strength = 95.0f * Power;
    Glares.Add({Skin, Velocity, 0.0f, 0.030f, 0.022f, 30.0f * FMath::Sqrt(Power), Strength, 4.4f, 3.0f, Between(0.0f, 1.0f)});
    AddFlare(Skin + Out * 7.0, Velocity, 20000.0f * Power, 140.0f, 0.06f, 0.11f);

    Wreck::Claim(Blasts, Wreck::MaxBlasts) = {Skin, Velocity + Out * 30.0, 0.0f, 0.5f, 2.2f * Power, 34.0f * Power, 26.0f, 5.0f, 0.045f, Between(0.0f, 1.0f), 0.0f};
    if (Hull && Jets.Num() < 40)
    {
        const FVector Hole = Hull->Place.InverseTransformPositionNoScale(Skin);
        const FVector Way = Hull->Place.InverseTransformVectorNoScale(Out);
        Jets.Add({EHolder::Ship, Hull->Id, Hole, Way, 34.0f * Power, 0.0f, 0.55f, 7.0f, 3.6f, Between(0.0f, 1.0f), 0.0f});
        Jets.Add({EHolder::Ship, Hull->Id, Hole, (Way + Scatter() * 0.12).GetSafeNormal(), 22.0f * Power, -0.1f, 4.0f, 1.3f, 0.0f, Between(0.0f, 1.0f), 0.0f});
    }
    for (int32 i = 0, Count = FMath::RoundToInt32(38.0f * Power); i < Count; ++i)
    {
        const FVector Way = (Out + Scatter() * Between(0.15f, 0.85f)).GetSafeNormal();
        AddSpark(Skin, Velocity + Way * (18.0f + 190.0f * FMath::Square(Random.FRand())), Between(0.03f, 0.14f), 0.25f + 1.5f * FMath::Square(Random.FRand()), Between(2.7f, 3.5f), 1.0f);
    }
    for (int32 i = 0; i < 5; ++i)
    {
        const FVector Way = (Out + Scatter() * 0.7).GetSafeNormal();
        AddSolid(Skin, Velocity + Way * Between(9.0f, 55.0f), 0.35f + 1.5f * FMath::Square(Random.FRand()), Between(12.0f, 20.0f), 1.0f, false);
    }
}

void USwWreckView::Destroy(const FHull* Hull, const FVector& At, const FVector& Velocity)
{
    const float Length = Hull ? Hull->Length : 64.0f;
    const float S = Length / 97.0f;
    const float Root = FMath::Sqrt(S);
    const FTransform Place = Hull ? FTransform(Hull->Place.GetRotation(), At) : FTransform(At);
    const FVector Turning = Hull ? Hull->Turning : FVector::ZeroVector;
    const FVector Nose = Place.GetUnitAxis(EAxis::X);
    const FVector Reactor = At - Nose * (Length * 0.17);

    // Two or three frames the camera cannot take, and a light that catches every hull nearby.
    Glares.Add({Reactor, Velocity, 0.0f, 0.030f, 0.013f, 420.0f * S, 2200.0f, 6.2f, Length * 0.5f, Between(0.0f, 1.0f)});
    AddFlare(Reactor + (Eye - Reactor).GetSafeNormal() * (Length * 0.35), Velocity, 7.0e5f * S * S, 1600.0f, 0.06f, 0.16f);

    for (int32 i = 0; i < 2; ++i) // a fast thin skin and a slower one behind it
    {
        Wreck::Claim(Shells, Wreck::MaxShells) = {Reactor, Velocity, i * -0.03f, 1.2f, (i ? 290.0f : 540.0f) * Root, i ? 0.045f : 0.036f, Between(0.0f, 1.0f)};
    }
    // The white-hot core, then tanks along the hull a moment later.
    Wreck::Claim(Blasts, Wreck::MaxBlasts) = {Reactor, Velocity, 0.0f, 1.5f, 15.0f * S, 118.0f * Root, 34.0f, 6.0f, 0.085f, Between(0.0f, 1.0f), 0.0f};
    for (int32 i = 0; i < 4; ++i)
    {
        const FVector Spot = Place.TransformPositionNoScale(FVector(Length * (-0.36 + 0.23 * i), Between(-0.10f, 0.10f) * Length, Between(-0.02f, 0.04f) * Length));
        const float Wait = 0.05f + 0.085f * i + Between(0.0f, 0.05f);
        Wreck::Claim(Blasts, Wreck::MaxBlasts) = {Spot, Velocity + (Spot - At) * 0.55 + Scatter() * 16.0, -Wait, Between(0.85f, 1.35f), 5.0f * S, Between(38.0f, 74.0f) * Root, 30.0f, 5.4f, 0.07f, Between(0.0f, 1.0f), 0.0f};
        Glares.Add({Spot, Velocity, -Wait, 0.02f, 0.025f, 50.0f * S, 170.0f, 4.8f, Length * 0.2f, Between(0.0f, 1.0f)});
    }

    auto InHull = [&](double Wide) {
        const double Along = Between(-0.5f, 0.5f);
        const double Side = Wide * (Along < 0.1 ? 0.24 : 0.08); // the wings are aft
        return Place.TransformPositionNoScale(FVector(Along, Between(-1.0f, 1.0f) * Side, Between(-0.05f, 0.06f)) * Length);
    };
    auto Thrown = [&](const FVector& From, double Speed) {
        const FVector Out = ((From - Reactor).GetSafeNormal() + Scatter() * 0.75).GetSafeNormal();
        return Velocity + FVector::CrossProduct(Turning, From - At) + Out * Speed;
    };
    for (int32 i = 0, Count = FMath::RoundToInt32(380.0f * Root); i < Count; ++i)
    {
        const FVector From = InHull(0.5);
        const float Fast = Random.FRand();
        AddSpark(From, Thrown(From, Root * (22.0f + 430.0f * Fast * Fast * Fast)), Between(0.04f, 0.22f), 0.6f + 4.4f * FMath::Square(Random.FRand()), Between(2.7f, 3.7f), 1.0f);
    }
    for (int32 i = 0, Count = FMath::RoundToInt32(112.0f * S + 6.0f); i < Count; ++i)
    {
        // Mostly small plates; the few big ones are slower.
        const float Big = FMath::Cube(Random.FRand());
        const FVector From = InHull(1.0);
        AddSolid(From, Thrown(From, Root * (7.0f + 105.0f * FMath::Square(Random.FRand())) / (1.0f + 0.9f * Big)), (0.45f + 3.4f * Big) * (0.6f + 0.4f * S), Between(16.0f, 23.0f), Between(0.75f, 1.0f), false);
    }
    for (int32 i = 0; i < FMath::RoundToInt32(150.0f * Root); ++i)
    {
        const FVector From = InHull(0.6);
        AddIce(From, Thrown(From, Root * (5.0f + 62.0f * FMath::Square(Random.FRand()))));
    }
    for (int32 i = 0; i < FMath::RoundToInt32(60.0f * Root); ++i)
    {
        const FVector From = InHull(0.7);
        const float Warm = Random.FRand();
        AddGas(From, Thrown(From, Root * Between(25.0f, 150.0f)), Between(1.5f, 3.5f) * S, Between(14.0f, 34.0f) * Root, Between(0.5f, 1.25f), Between(0.5f, 1.8f), Warm > 0.55f ? Between(2.0f, 3.2f) : 0.0f, 0.0f);
    }
}

void USwWreckView::ChipRock(const FVector& At, const FVector& Velocity, const FVector& Out, float Power)
{
    for (int32 i = 0, Count = FMath::CeilToInt32(4.0f * Power); i < Count; ++i)
    {
        const FVector Way = (Out + Scatter() * 0.75).GetSafeNormal();
        AddSolid(At, Velocity + Way * Between(6.0f, 38.0f), Between(0.10f, 0.45f) * FMath::Sqrt(Power), Between(2.5f, 6.0f), 0.0f, true);
    }
    for (int32 i = 0, Count = FMath::CeilToInt32(4.0f * Power); i < Count; ++i)
    {
        const FVector Way = (Out + Scatter() * 0.55).GetSafeNormal();
        AddGas(At + Out * 0.5, Velocity + Way * Between(7.0f, 26.0f), Between(0.9f, 1.8f), Between(7.0f, 16.0f) * FMath::Sqrt(Power), Between(0.55f, 1.15f), 2.8f, 0.0f, 1.0f);
    }
    for (int32 i = 0, Count = FMath::CeilToInt32(5.0f * Power); i < Count; ++i) // molten grains where it was struck
    {
        const FVector Way = (Out + Scatter() * 0.9).GetSafeNormal();
        AddSpark(At, Velocity + Way * Between(15.0f, 90.0f), Between(0.02f, 0.06f), Between(0.15f, 0.6f), 2.5f, 0.7f);
    }
}

void USwWreckView::BreakRock(const FVector& At, const FVector& Velocity, float Radius)
{
    const float R = FMath::Clamp(Radius, 2.0f, 120.0f);
    // Ground stone thrown out from the whole body at once. Nothing holds it up, so it just thins away.
    Wreck::Claim(Blasts, Wreck::MaxBlasts) = {At, Velocity, 0.0f, 1.35f, R * 0.95f, 16.0f + R * 1.35f, 6.5f, 0.0f, 1.0f, Between(0.0f, 1.0f), 1.0f};
    for (int32 i = 0, Count = FMath::Min(40, FMath::RoundToInt32(12.0f + R * 0.7f)); i < Count; ++i)
    {
        const FVector Way = Scatter();
        const float Big = FMath::Square(Random.FRand());
        AddSolid(At + Way * R * Between(0.3f, 0.95f), Velocity + Way * (5.0f + 34.0f * Random.FRand() * (1.0f - 0.6f * Big)), R * (0.025f + 0.13f * Big), Between(9.0f, 16.0f), 0.0f, true);
    }
    for (int32 i = 0; i < 16; ++i)
    {
        const FVector Way = Scatter();
        AddGas(At + Way * R * 0.8, Velocity + Way * Between(12.0f, 46.0f), R * Between(0.15f, 0.35f), R * Between(0.4f, 0.9f) + 4.0f, Between(0.5f, 1.2f), Between(0.5f, 1.3f), 0.0f, 1.0f);
    }
}

void USwWreckView::StrikeMetal(const FVector& At, const FVector& Velocity, const FVector& Out, float Speed)
{
    const float Power = FMath::Clamp(Speed / 40.0f, 0.15f, 2.2f);
    const float Strength = 110.0f * Power;
    Glares.Add({At, Velocity, 0.0f, 0.02f, 0.03f, 14.0f * FMath::Sqrt(Power), Strength, 3.6f, 1.5f, Between(0.0f, 1.0f)});
    AddFlare(At + Out * 3.0, Velocity, 4500.0f * Power, 80.0f, 0.03f, 0.07f);
    for (int32 i = 0, Count = FMath::RoundToInt32(14.0f + 44.0f * Power); i < Count; ++i)
    {
        // Grinding metal sprays flat along the surface more than away from it.
        FVector Way = Scatter();
        Way = (Way - Out * FVector::DotProduct(Way, Out) * 0.6 + Out * 0.35).GetSafeNormal();
        AddSpark(At, Velocity + Way * (10.0f + (40.0f + Speed * 1.6f) * FMath::Square(Random.FRand())), Between(0.02f, 0.09f), 0.2f + 1.3f * FMath::Square(Random.FRand()), Between(2.3f, 3.1f), 1.0f);
    }
    if (Speed > 12.0f)
    {
        for (int32 i = 0, Count = FMath::RoundToInt32(2.0f + 7.0f * Power); i < Count; ++i)
        {
            const FVector Way = (Out * 0.8 + Scatter()).GetSafeNormal();
            AddSolid(At, Velocity + Way * Between(4.0f, 14.0f + Speed * 0.5f), 0.2f + 1.1f * FMath::Square(Random.FRand()), Between(10.0f, 18.0f), Between(0.3f, 0.8f), false);
        }
    }
}

void USwWreckView::BurnUp(const FHull* Hull, const FVector& At, const FVector& Velocity)
{
    const float Length = Hull ? Hull->Length : 97.0f;
    const FVector Fast = Velocity.GetSafeNormal(1.0e-6, FVector::ForwardVector);
    Glares.Add({At, Velocity, 0.0f, 0.03f, 0.03f, 260.0f, 560.0f, 5.2f, Length * 0.4f, Between(0.0f, 1.0f)});
    AddFlare(At + (Eye - At).GetSafeNormal() * (Length * 0.4), Velocity, 3.0e5f, 1200.0f, 0.15f, 0.5f);
    Torches.Add({At, Velocity, 0.0f, 2.6f, Length, 0.0f});
    for (int32 i = 0; i < 26; ++i) // burning sections: heavy ones hold their speed, light ones fall behind
    {
        const FVector From = At + Fast * (Between(-0.5f, 0.5f) * Length) + Scatter() * (Length * 0.12);
        FSpark& S = AddSpark(From, Velocity + Scatter() * Between(4.0f, 70.0f), Between(0.04f, 0.16f), Between(1.6f, 4.5f), Between(2.8f, 3.6f), 0.8f);
        S.Tail = Between(20.0f, 110.0f);
        S.Drag = Between(0.02f, 0.35f);
    }
}

void USwWreckView::Happen(const SiteEvent& Event, const SiteSimulation& Sim)
{
    const FVector At = Wreck::Metres(Event.positionMeters);
    const FVector Velocity = Wreck::Metres(Event.velocityMps);
    const float Size = static_cast<float>(Event.size);
    FHull* Hull = Hulls.FindByPredicate([&Event](const FHull& H) { return H.Id == Event.craftId; });

    // The rock that was touched, if any, tells which way is out and whether there is dust.
    const Rock* Stone = nullptr;
    if (Event.kind == SiteEventKind::RockHit || Event.kind == SiteEventKind::Collision || Event.kind == SiteEventKind::WreckHit)
    {
        double Least = 14.0;
        for (const Rock& Candidate : Sim.Rocks())
        {
            const double Gap = (Candidate.positionMeters - Event.positionMeters).Length() - Candidate.radiusMeters;
            if (Gap < Least) { Least = Gap; Stone = &Candidate; }
        }
    }
    FVector Out = Stone ? (At - Wreck::Metres(Stone->positionMeters)).GetSafeNormal(1.0e-8, FVector::UpVector) : Scatter();
    if (!Stone && Event.kind == SiteEventKind::WreckHit)
    {
        double Least = 1.0e12;
        for (const WreckPiece& Piece : Sim.Wreckage())
        {
            const double Away = (Piece.body.positionMeters - Event.positionMeters).Length();
            if (Away < Least) { Least = Away; Out = (At - Wreck::Metres(Piece.body.positionMeters)).GetSafeNormal(1.0e-8, FVector::UpVector); }
        }
    }

    switch (Event.kind)
    {
    case SiteEventKind::CraftBreaking:
        InnerBlast(Hull, Hull ? At - Hull->Place.GetUnitAxis(EAxis::X) * (Hull->Length * Between(-0.1f, 0.3f)) : At, Velocity, 0.9f);
        break;
    case SiteEventKind::InternalBlast:
        InnerBlast(Hull, At, Velocity, (Hull && Hull->Length < 80.0f ? 0.75f : 1.0f) * Between(0.8f, 1.2f));
        break;
    case SiteEventKind::CraftDestroyed:
        Destroy(Hull, At, Velocity);
        if (Hull) { Hull->bGone = true; }
        break;
    case SiteEventKind::BurnedUp:
        BurnUp(Hull, At, Hull ? Hull->Velocity : Velocity); // the wreck is slower than the cruise it dropped out of
        break;
    case SiteEventKind::RockBroken:
        BreakRock(At, Velocity, Size);
        break;
    case SiteEventKind::RockHit:
        if (Stone) { ChipRock(At + Out, Wreck::Metres(Stone->velocityMps), Out, FMath::Clamp(Size > 0.0f ? Size / 14.0f : 1.0f, 0.5f, 3.0f)); }
        else { ChipRock(At, Velocity, Out, 1.0f); }
        break;
    case SiteEventKind::Collision:
    case SiteEventKind::WreckHit:
        if (Hull && Event.kind == SiteEventKind::Collision)
        {
            if (Hull->ScrapeWait > 0.0f) { break; } // sliding along a rock reports many touches
            Hull->ScrapeWait = 0.07f;
        }
        StrikeMetal(At, Velocity, Out, FMath::Max(Size, 3.0f));
        if (Stone) { ChipRock(At + Out, Wreck::Metres(Stone->velocityMps), Out, FMath::Clamp(Size / 22.0f, 0.5f, 4.0f)); }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------------
// Following the simulation

void USwWreckView::NoteShips(const SiteSimulation& Sim, double Alpha, const FTransform& ShipInSite)
{
    for (FHull& Hull : Hulls) { Hull.bSeen = false; }
    auto Note = [this](const Craft& Body, const FTransform& Place, float Length, float Width) {
        FHull* Hull = Hulls.FindByPredicate([&Body](const FHull& H) { return H.Id == Body.id; });
        if (!Hull)
        {
            Hull = &Hulls.AddDefaulted_GetRef();
            *Hull = {Body.id, Place, FVector::ZeroVector, FVector::ZeroVector, Length, Width, 1.0f, false, false, true, 1.0f, 0.0f};
        }
        Hull->Place = Place;
        Hull->Velocity = Wreck::Metres(Body.body.velocityMps);
        Hull->Turning = Wreck::SiteTurning(Body.body);
        Hull->Hull01 = static_cast<float>(FMath::Clamp(Body.hull / FMath::Max(1.0, Body.hullMax), 0.0, 1.0));
        Hull->bBreaking = Body.state == CraftState::Breaking;
        Hull->bGone = Body.state == CraftState::Destroyed;
        Hull->bSeen = true;
    };
    const FTransform Mine(ShipInSite.GetRotation(), ShipInSite.GetLocation() / Wreck::CmPerM);
    Note(Sim.Player(), Mine, 97.0f, 22.0f);
    const std::vector<Raider>& Raiders = Sim.Raiders();
    const std::vector<RigidState>& Before = Sim.RaidersPrevious();
    for (size_t i = 0; i < Raiders.size(); ++i)
    {
        const RigidState& Now = Raiders[i].craft.body;
        Note(Raiders[i].craft, Wreck::Blended(i < Before.size() ? Before[i] : Now, Now, Alpha), 64.0f, 14.0f);
    }
}

void USwWreckView::PlacePieces(const SiteSimulation& Sim, double Alpha, float DeltaTime)
{
    for (FPiece& Piece : Pieces) { Piece.bSeen = false; }
    for (const WreckPiece& Body : Sim.Wreckage())
    {
        const bool bMine = Body.model == WreckModel::Kestrel;
        const std::vector<WreckPart>& Parts = WreckParts(Body.model);
        if (Body.part < 0 || Body.part >= static_cast<int32>(Parts.size())) { continue; }
        FPiece* Piece = Pieces.FindByPredicate([&Body](const FPiece& P) { return P.Id == Body.id; });
        if (!Piece)
        {
            const int32 Mesh = Body.part + (bMine ? 0 : static_cast<int32>(WreckParts(WreckModel::Kestrel).size()));
            int32 Slot = INDEX_NONE;
            for (int32 i = 0; i < PieceSlots.Num() && Slot == INDEX_NONE; ++i)
            {
                if (!SlotBusy[i] && SlotMesh[i] == Mesh) { Slot = i; }
            }
            if (Slot == INDEX_NONE && PieceMeshes.IsValidIndex(Mesh)) { Slot = AddPieceSlot(Mesh); }
            if (Slot != INDEX_NONE)
            {
                SlotBusy[Slot] = true;
                PieceSlots[Slot]->SetVisibility(true);
            }
            Piece = &Pieces.AddDefaulted_GetRef();
            *Piece = {Body.id, Mesh, Slot, FTransform::Identity, FVector::ZeroVector, FVector::ZeroVector, static_cast<float>(Body.radiusMeters), Between(0.1f, 0.6f), true};
            // Broken pipes at the torn ends: two on the big sections, one on the small ones.
            for (int32 i = 0; i < (Body.radiusMeters > 8.5 ? 2 : 1); ++i)
            {
                const FVector Way = (FVector(Random.FRand() < 0.5f ? -1.0 : 1.0, 0.0, 0.0) + Scatter() * 0.8).GetSafeNormal();
                Jets.Add({EHolder::Piece, Body.id, Way * Body.radiusMeters * 0.55, Way, static_cast<float>(Body.radiusMeters) * Between(2.2f, 3.6f), 0.0f, Wreck::VentSeconds * Between(0.7f, 1.0f), 2.2f, 0.0f, Between(0.0f, 1.0f), 0.0f});
            }
        }
        Piece->bSeen = true;
        Piece->Place = Wreck::Blended(Body.previous, Body.body, Alpha);
        Piece->Velocity = Wreck::Metres(Body.body.velocityMps);
        Piece->Turning = Wreck::SiteTurning(Body.body);
        const float Age = static_cast<float>(Body.ageSeconds);
        if (Piece->Slot != INDEX_NONE)
        {
            // The mesh keeps the whole ship's coordinates, so shift it back by the section's centre.
            const FVector Shift = Piece->Place.TransformVectorNoScale(Wreck::Metres(Parts[Body.part].centreMeters));
            PieceSlots[Piece->Slot]->SetRelativeTransform(FTransform(Piece->Place.GetRotation(), (Piece->Place.GetLocation() - Shift) * Wreck::CmPerM, FVector(bMine ? 1.0 : Wreck::RaiderScale)));
            if (UMaterialInstanceDynamic* Look = PieceLooks[Piece->Slot])
            {
                const float End = Wreck::Cooling(Wreck::GlowSeconds, 2.0f);
                Look->SetScalarParameterValue(TEXT("Heat"), FMath::Max(0.0f, (Wreck::Cooling(Age, 2.0f) - End) / (1.0f - End)));
            }
        }
        Piece->SparkWait -= DeltaTime;
        if (Age < Wreck::VentSeconds && Piece->SparkWait <= 0.0f)
        {
            // A short still runs arcs now and then.
            Piece->SparkWait = Between(0.25f, 1.3f) * (1.0f + Age * 0.5f);
            const FVector Arm = Scatter() * (Body.radiusMeters * 0.5);
            const FVector From = Piece->Velocity + FVector::CrossProduct(Piece->Turning, Arm);
            for (int32 i = 0; i < 7; ++i)
            {
                AddSpark(Piece->Place.GetLocation() + Arm, From + (Arm.GetSafeNormal() + Scatter() * 0.7) * Between(6.0f, 45.0f), Between(0.02f, 0.06f), Between(0.2f, 0.9f), Between(2.5f, 3.2f), 1.0f);
            }
        }
    }
    for (int32 i = Pieces.Num() - 1; i >= 0; --i)
    {
        if (!Pieces[i].bSeen)
        {
            if (Pieces[i].Slot != INDEX_NONE)
            {
                PieceSlots[Pieces[i].Slot]->SetVisibility(false);
                SlotBusy[Pieces[i].Slot] = false;
            }
            Pieces.RemoveAtSwap(i);
        }
    }
}

void USwWreckView::Leak(float DeltaTime)
{
    for (FHull& Hull : Hulls)
    {
        Hull.ScrapeWait = FMath::Max(0.0f, Hull.ScrapeWait - DeltaTime);
        if (!Hull.bSeen || Hull.bGone || Hull.Hull01 >= 0.45f)
        {
            continue;
        }
        Hull.SparkWait -= DeltaTime;
        if (Hull.SparkWait > 0.0f)
        {
            continue;
        }
        const float Worse = (0.45f - Hull.Hull01) / 0.45f;
        Hull.SparkWait = Between(0.35f, 2.2f) / (0.6f + 2.5f * Worse + (Hull.bBreaking ? 6.0f : 0.0f));
        const bool bBig = Hull.Length > 80.0f;
        const Wreck::FLeakPoint& Point = (bBig ? Wreck::KestrelLeaks : Wreck::RaiderLeaks)[Random.RandHelper(FMath::Clamp(1 + FMath::FloorToInt32(Worse * 3.99f), 1, 4))];
        const FVector Hole = Hull.Place.TransformPositionNoScale(Point.Hole);
        const FVector Way = Hull.Place.TransformVectorNoScale(Point.Way);
        for (int32 i = 0, Count = Random.RandRange(2, 7); i < Count; ++i)
        {
            AddSpark(Hole, Hull.Velocity + (Way + Scatter() * 0.6) * Between(8.0f, 60.0f), Between(0.015f, 0.05f), Between(0.2f, 0.9f), Between(2.4f, 3.1f), 1.0f);
        }
    }
    for (int32 i = Hulls.Num() - 1; i >= 0; --i)
    {
        if (!Hulls[i].bSeen) { Hulls.RemoveAtSwap(i); }
    }
}

void USwWreckView::Move(const SiteSimulation& Sim, float DeltaTime)
{
    // Everything here falls toward the Plumb like the ships and wreckage do.
    const PlumbField& Plumb = Sim.Config().plumb;
    auto Drift = [&Plumb, DeltaTime](auto& Item) {
        Item.Age += DeltaTime;
        Item.Velocity += Wreck::Metres(Plumb.AccelerationAt(Wreck::ToCore(Item.Place))) * DeltaTime;
        Item.Place += Item.Velocity * DeltaTime;
    };
    for (FBlast& B : Blasts) { Drift(B); }
    for (FShell& S : Shells) { Drift(S); }
    for (FGlare& G : Glares) { Drift(G); }
    for (FFlare& F : Flares) { Drift(F); }
    for (FGas& G : Gases) { Drift(G); }
    for (FSolid& S : Metal) { Drift(S); S.Angle += S.Spin * DeltaTime; }
    for (FSolid& S : Stones) { Drift(S); S.Angle += S.Spin * DeltaTime; }
    for (FSpark& S : Sparks)
    {
        Drift(S);
        if (S.Drag > 0.0f) { S.Velocity *= FMath::Exp(-S.Drag * DeltaTime); }
    }
    for (FTorch& T : Torches)
    {
        Drift(T);
        T.Due += DeltaTime * 30.0f * (1.0f - T.Age / T.Life);
        const FVector Fast = T.Velocity.GetSafeNormal(1.0e-6, FVector::ForwardVector);
        for (; T.Due >= 1.0f; T.Due -= 1.0f)
        {
            // The air tears plasma off and leaves it behind.
            const FVector From = T.Place + Fast * (Between(-0.5f, 0.4f) * T.Length) + Scatter() * (T.Length * 0.14);
            AddGas(From, T.Velocity - Fast * Between(60.0f, 420.0f) + Scatter() * 25.0, Between(3.0f, 7.0f), Between(20.0f, 60.0f), Between(0.3f, 0.7f), 0.7f, Between(2.6f, 3.6f), 0.0f);
            AddSpark(From, T.Velocity - Fast * Between(30.0f, 300.0f) + Scatter() * 35.0, Between(0.1f, 0.5f), Between(0.5f, 1.8f), Between(2.8f, 3.9f), 1.0f).Tail = Between(8.0f, 60.0f);
        }
    }
    for (FJet& Jet : Jets)
    {
        Jet.Age += DeltaTime;
        FTransform Place;
        FVector Velocity;
        if (Jet.Holder != EHolder::Piece || !FindHolder(Jet, Place, Velocity)) { continue; }
        // Some of the gas freezes as it leaves and flies on as flakes.
        Jet.Shed += DeltaTime * 7.0f * FMath::Max(0.0f, 1.0f - Jet.Age / Jet.Life);
        for (; Jet.Shed >= 1.0f; Jet.Shed -= 1.0f)
        {
            const FVector Way = (Place.TransformVectorNoScale(Jet.Way) + Scatter() * 0.12).GetSafeNormal();
            AddIce(Place.TransformPositionNoScale(Jet.Hole), Velocity + Way * Between(8.0f, 40.0f));
        }
    }
    Wreck::DropOld(Blasts);
    Wreck::DropOld(Shells);
    Wreck::DropOld(Gases);
    Wreck::DropOld(Sparks);
    Wreck::DropOld(Metal);
    Wreck::DropOld(Stones);
    Wreck::DropOld(Torches);
    Glares.RemoveAllSwap([](const FGlare& G) { return G.Age > G.Hold + G.Fade * 6.0f; }, EAllowShrinking::No);
    Flares.RemoveAllSwap([](const FFlare& F) { return F.Age > F.Hold + F.Fade * 6.0f; }, EAllowShrinking::No);
    Jets.RemoveAllSwap([this](const FJet& J) {
        FTransform Place;
        FVector Velocity;
        return J.Age >= J.Life || !FindHolder(J, Place, Velocity);
    }, EAllowShrinking::No);
}

// ---------------------------------------------------------------------------------------------------
// Drawing

void USwWreckView::Flush(int32 Index)
{
    FPool& Pool = Pools[Index];
    UInstancedStaticMeshComponent* Component = PoolMeshes[Index];
    const int32 Live = Pool.Places.Num();
    if (!Component || (Live == 0 && Pool.Shown == 0))
    {
        return; // nothing on screen: costs nothing
    }
    // Only touch what is used now or was used last time.
    const int32 Count = FMath::Max(Live, Pool.Shown);
    while (Pool.Places.Num() < Count) { Pool.Places.Add(Wreck::Hidden); }
    Pool.Data.SetNumZeroed(Count * Pool.Floats, EAllowShrinking::No);
    if (Pool.Floats > 0)
    {
        Component->SetCustomData(0, Count - 1, TConstArrayView<float>(Pool.Data), false);
    }
    // The changed instances are sent on their own; rebuilding every pool each frame would cost far more.
    Component->BatchUpdateInstancesTransforms(0, TArrayView<const FTransform>(Pool.Places.GetData(), Count), false, false, true);
    if ((Live > 0) != (Pool.Shown > 0))
    {
        Component->SetVisibility(Live > 0);
    }
    Pool.Shown = Live;
}

void USwWreckView::DrawJets()
{
    FPool& Pool = Pools[Wreck::PoolGas];
    auto Card = [&](const FVector& Hole, const FVector& Way, float Length, float Thick, float Temp, float Seed) {
        const FVector Middle = Hole + Way * (Length * 0.5);
        const FVector Look = (Eye - Middle).GetSafeNormal(1.0e-8, FVector::ForwardVector);
        const FVector Flat = Way - Look * FVector::DotProduct(Way, Look);
        const float Tilt = static_cast<float>(Flat.Size());
        const FQuat Turn = (Tilt > 0.01f ? FRotationMatrix::MakeFromXZ(Look, Flat) : FRotationMatrix::MakeFromX(Look)).ToQuat();
        const float Near01 = Wreck::Smooth(0.15f, 0.9f, static_cast<float>(FVector::Dist(Eye, Middle)) / Length);
        if (Thick * Near01 < 0.01f || Pool.Places.Num() >= Pool.Limit) { return; }
        Pool.Places.Add(FTransform(Turn, (Middle - Ship) * Wreck::CmPerM, FVector(1.0, 0.48 * Length, (Tilt + 0.48) * Length)));
        const FVector Sun = Turn.UnrotateVector(SunWay);
        Pool.Data.Append({0.0f, Seed, Thick * Near01, Temp, static_cast<float>(Sun.X), static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), 2.0f, Tilt, Clock, Length * 24.0f});
    };

    for (const FHull& Hull : Hulls)
    {
        if (Hull.bGone || Hull.Hull01 >= 0.45f) { continue; }
        const float Worse = (0.45f - Hull.Hull01) / 0.45f;
        const bool bBig = Hull.Length > 80.0f;
        for (int32 i = 0; i < 4; ++i)
        {
            const float Open = FMath::Clamp(Worse * 3.99f + 1.0f - i, 0.0f, 1.0f); // the next hole opens as the last one is full
            if (Open <= 0.0f) { continue; }
            const Wreck::FLeakPoint& Point = (bBig ? Wreck::KestrelLeaks : Wreck::RaiderLeaks)[i];
            // Pressure comes in bursts through a torn pipe.
            const float Beat = 0.72f + 0.28f * FMath::PerlinNoise1D(Clock * 7.0f + i * 17.3f + Hull.Id * 3.1f);
            const float Length = (bBig ? 17.0f : 15.0f) * (0.55f + 0.75f * Worse) * (0.5f + 0.5f * Open) * (0.85f + 0.3f * Beat);
            Card(Hull.Place.TransformPositionNoScale(Point.Hole), Hull.Place.TransformVectorNoScale(Point.Way).GetSafeNormal(), Length, (0.8f + 1.8f * Worse) * Open * Beat, 0.0f, 0.13f + 0.21f * i);
        }
    }
    for (const FTorch& Torch : Torches)
    {
        // In the planet's air each section wears a long tail of plasma, straight back along its path.
        const float Left = 1.0f - Torch.Age / Torch.Life;
        for (int32 i = 0; i < Pieces.Num(); ++i)
        {
            const FVector Back = -Pieces[i].Velocity.GetSafeNormal(1.0e-6, FVector::ForwardVector);
            const float Flicker = 0.85f + 0.15f * FMath::PerlinNoise1D(Clock * 23.0f + i * 7.7f);
            Card(Pieces[i].Place.GetLocation() - Back * (Pieces[i].Radius * 0.6), Back, Pieces[i].Radius * 9.0f * Flicker, 0.75f * Left * FMath::Min(1.0f, Torch.Age * 8.0f), 2.75f - 0.6f * (1.0f - Left), 0.09f * i);
        }
    }
    for (const FJet& Jet : Jets)
    {
        FTransform Place;
        FVector Velocity;
        if (Jet.Age < 0.0f || !FindHolder(Jet, Place, Velocity)) { continue; }
        const float Left = 1.0f - Jet.Age / Jet.Life;
        const float Beat = 0.75f + 0.25f * FMath::PerlinNoise1D(Clock * 8.0f + Jet.Seed * 91.0f);
        Card(Place.TransformPositionNoScale(Jet.Hole), Place.TransformVectorNoScale(Jet.Way), Jet.Length * (0.45f + 0.55f * FMath::Min(1.0f, Jet.Age * 9.0f)) * (0.55f + 0.45f * Left), Jet.Thick * Left * Left * Beat,
            Jet.Temp * FMath::Exp(-Jet.Age * 3.4f), Jet.Seed);
    }
}

void USwWreckView::Draw(const SiteSimulation& Sim)
{
    for (FPool& Pool : Pools)
    {
        Pool.Places.Reset();
        Pool.Data.Reset();
    }
    SunVisible = Wreck::SunAt(Ship, Sim.Config().planet, SunWay);
    if (FMath::Abs(SunVisible - SunShown) > 0.01f)
    {
        SunShown = SunVisible;
        for (UMaterialInstanceDynamic* Look : SunlitLooks)
        {
            if (Look) { Look->SetScalarParameterValue(TEXT("SunPower"), Wreck::SunOnGas * SunVisible); }
        }
    }

    // Translucent things are drawn in the order given, so the far ones go first.
    Blasts.Sort([this](const FBlast& A, const FBlast& B) { return FVector::DistSquared(A.Place, Eye) > FVector::DistSquared(B.Place, Eye); });
    for (const FBlast& B : Blasts)
    {
        if (B.Age < 0.0f) { continue; }
        const float T = B.Age / B.Life;
        const double R = B.From + B.Grow * B.Age;
        const FVector From = (Eye - B.Place) / R;
        // Gas thins with the square of its size along the line of sight.
        float Thick = B.Thick * FMath::Square(B.From / static_cast<float>(R)) * (1.0f - Wreck::Smooth(0.25f, 0.95f, T));
        if (B.Dust > 0.5f) { Thick = B.Thick * FMath::Pow(B.From / static_cast<float>(R), 1.7f) * (1.0f - Wreck::Smooth(0.35f, 1.0f, T)); }
        Thick *= 0.3f + 0.7f * Wreck::Smooth(0.5f, 1.3f, static_cast<float>(From.Size())); // never blind the camera for long
        FPool& Pool = Pools[Wreck::PoolBlast];
        Pool.Places.Add(FTransform(FQuat::Identity, (B.Place - Ship) * Wreck::CmPerM, FVector(R)));
        Pool.Data.Append({T, B.Seed, Thick, B.Temp / FMath::Sqrt(1.0f + B.Age / B.Cool), static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(From.Z), B.Dust});
    }

    Gases.Sort([this](const FGas& A, const FGas& B) { return FVector::DistSquared(A.Place, Eye) > FVector::DistSquared(B.Place, Eye); });
    FPool& Gas = Pools[Wreck::PoolGas];
    for (FGas& G : Gases)
    {
        const float T = G.Age / G.Life;
        const float R = G.From + G.Grow * G.Age;
        const FVector Way = Eye - G.Place;
        const double Away = Way.Size();
        const float Thick = G.Thick * FMath::Pow(G.From / R, 1.25f) * (1.0f - Wreck::Smooth(0.3f, 1.0f, T)) * Wreck::Smooth(0.6f, 2.2f, static_cast<float>(Away) / R);
        if (Thick < 0.004f || Gas.Places.Num() >= Gas.Limit - 40) { continue; }
        // Keep facing the eye without ever spinning about the line of sight.
        G.Turn = (FQuat::FindBetweenNormals(G.Turn.GetAxisX(), Way / FMath::Max(Away, 1.0e-3)) * G.Turn).GetNormalized();
        const FVector Sun = G.Turn.UnrotateVector(SunWay);
        Gas.Places.Add(FTransform(G.Turn, (G.Place - Ship) * Wreck::CmPerM, FVector(1.0, 2.0 * R, (G.Dust > 0.5f ? 2.0 : 3.6) * R)));
        Gas.Data.Append({T, G.Seed, Thick, G.Temp / FMath::Sqrt(1.0f + G.Age / 0.12f), static_cast<float>(Sun.X), static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), G.Dust, 1.0f, 0.0f, R * 100.0f});
    }
    DrawJets();

    for (const FShell& S : Shells)
    {
        if (S.Age < 0.0f) { continue; }
        const double R = 4.0 + S.Speed * S.Age;
        const float T = S.Age / S.Life;
        const FVector From = (Eye - S.Place) / R;
        FPool& Pool = Pools[Wreck::PoolShell];
        Pool.Places.Add(FTransform(FQuat::Identity, (S.Place - Ship) * Wreck::CmPerM, FVector(R)));
        Pool.Data.Append({T, S.Seed, S.Strength * FMath::Square(1.0f - T) * Wreck::Smooth(0.0f, 0.05f, T), static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(From.Z)});
    }

    FPool& Lines = Pools[Wreck::PoolSpark];
    for (const FSpark& S : Sparks)
    {
        const FVector Past = S.Velocity - ShipVelocity; // what the eye sees, as the camera rides with the ship
        const double Speed = Past.Size();
        const double Away = FVector::Dist(S.Place, Eye);
        const double Thick = FMath::Max<double>(S.Size, Away * Wreck::ThinnestLine);
        const float Thin = static_cast<float>(S.Size / Thick); // a grain smaller than a pixel dims instead of flickering
        float Bright = 0.0f;
        float Temp = 0.0f;
        double Long = Thick * 1.6;
        const float T = S.Age / S.Life;
        if (S.bIce)
        {
            // A spinning flake throws the sun at you for an instant on each turn.
            const float Glint = FMath::Pow(FMath::Abs(FMath::Sin(S.Age * S.Phase + S.Phase * 40.0f)), 26.0f);
            Bright = SunVisible * (0.12f + 12.0f * Glint) * FMath::Sqrt(Thin) * (1.0f - T * T) * Wreck::Smooth(0.0f, 0.35f, S.Age);
        }
        else
        {
            Temp = S.Temp * Wreck::Cooling(S.Age, S.Life / 4.0f);
            Bright = 30.0f * S.Bright * Thin * (1.0f - Wreck::Smooth(0.75f, 1.0f, T));
            Long += Speed * Wreck::ShutterSeconds + S.Tail * FMath::Min(1.0f, S.Age * 4.0f);
            if (S.Tail > 0.0f) { Temp = S.Temp * (1.0f - 0.55f * T); } // air keeps a burning piece hot
        }
        if (Bright < 0.02f || (!S.bIce && Temp < 0.7f) || Lines.Places.Num() >= Lines.Limit) { continue; }
        const FVector Along = S.Tail > 0.0f ? S.Velocity : Past;
        const FQuat Turn = Speed > 0.5 ? FRotationMatrix::MakeFromX(Along).ToQuat() : FQuat::Identity;
        // The head of the streak is where the grain is; the mesh is 1 m long and 0.18 m thick.
        const FVector Middle = S.Place - Turn.GetAxisX() * ((Long - Thick) * 0.5);
        Lines.Places.Add(FTransform(Turn, (Middle - Ship) * Wreck::CmPerM, FVector(Long, Thick / 0.18, Thick / 0.18)));
        Lines.Data.Append({Temp, Bright, S.bIce ? 1.0f : 0.0f});
    }

    FPool& Flash = Pools[Wreck::PoolGlare];
    for (const FGlare& G : Glares)
    {
        if (G.Age < 0.0f || Flash.Places.Num() >= Flash.Limit) { continue; }
        const float Bright = G.Age < G.Hold ? 1.0f : FMath::Exp(-(G.Age - G.Hold) / G.Fade);
        const FVector Way = Eye - G.Place;
        const double Away = FMath::Max(1.0, Way.Size());
        const FVector Look = Way / Away;
        const double Lift = FMath::Min<double>(G.Lift, Away * 0.6); // in front of the plating it burst through
        Flash.Places.Add(FTransform(FRotationMatrix::MakeFromX(Look).ToQuat(), (G.Place + Look * Lift - Ship) * Wreck::CmPerM, FVector(1.0, 2.0 * G.Size, 2.0 * G.Size)));
        Flash.Data.Append({G.Strength * Bright, G.Seed, G.Temp * (0.55f + 0.45f * Bright), G.Size > 200.0f ? 0.35f : 1.0f});
    }

    auto Tumble = [this](const TArray<FSolid>& List, int32 First, bool bHot) {
        for (const FSolid& S : List)
        {
            FPool& Pool = Pools[First + S.Shape];
            if (Pool.Places.Num() >= Pool.Limit) { continue; }
            const double Size = S.Size * (1.0f - Wreck::Smooth(0.88f, 1.0f, S.Age / S.Life)); // gone in the distance
            Pool.Places.Add(FTransform(FQuat(S.Axis, S.Angle), (S.Place - Ship) * Wreck::CmPerM, FVector(FMath::Max(0.001, Size))));
            if (bHot)
            {
                // Thin plates are dark within seconds, thick ones take the whole flight.
                const float Warm = S.Heat * FMath::Max(0.0f, (Wreck::Cooling(S.Age, 0.4f + 1.1f * S.Size) - 0.24f) / 0.76f);
                Pool.Data.Append({Warm, S.Seed});
            }
        }
    };
    Tumble(Metal, Wreck::PoolMetal, true);
    Tumble(Stones, Wreck::PoolStone, false);
    for (int32 i = 0; i < Pools.Num(); ++i) { Flush(i); }
}

void USwWreckView::DrawLights()
{
    auto Power = [](const FFlare& F) { return F.Age < 0.0f ? 0.0f : F.Candela * (F.Age < F.Hold ? 1.0f : FMath::Exp(-(F.Age - F.Hold) / F.Fade)); };
    Flares.Sort([&Power](const FFlare& A, const FFlare& B) { return Power(A) > Power(B); });
    for (int32 i = 0; i < Lights.Num(); ++i)
    {
        UPointLightComponent* Light = Lights[i];
        const bool bOn = i < Flares.Num() && Power(Flares[i]) > 20.0f;
        if (Light->IsVisible() != bOn) { Light->SetVisibility(bOn); }
        if (!bOn) { continue; }
        Light->SetRelativeLocation((Flares[i].Place - Ship) * Wreck::CmPerM);
        Light->SetAttenuationRadius(Flares[i].Reach * 100.0f);
        Light->SetIntensity(Power(Flares[i]));
    }
}

void USwWreckView::Update(const SiteSimulation& Sim, double Alpha, float DeltaTime, const FTransform& ShipInSite, const FVector& EyeSite)
{
    if (!Site)
    {
        return;
    }
    const float Step = FMath::Clamp(DeltaTime, 0.0f, 0.25f); // the simulation slows down the same way after a hitch
    Clock = FMath::Fmod(Clock + Step, 500.0f);
    Eye = EyeSite / Wreck::CmPerM;
    Ship = ShipInSite.GetLocation() / Wreck::CmPerM;
    ShipVelocity = Wreck::Metres(Sim.Player().body.velocityMps);
    Near->SetRelativeLocation(ShipInSite.GetLocation());

    NoteShips(Sim, Alpha, ShipInSite);
    PlacePieces(Sim, Alpha, Step);
    Move(Sim, Step);
    for (const SiteEvent& Event : Waiting) { Happen(Event, Sim); } // after Move, so a flash is seen from its first instant
    Waiting.Reset();
    Leak(Step);
    Draw(Sim);
    DrawLights();
}
