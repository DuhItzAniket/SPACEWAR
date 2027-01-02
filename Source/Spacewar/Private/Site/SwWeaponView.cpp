// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// How the weapons look. Everything is a flat quad turned to the camera or along its flight, drawn
// through a few instanced pools; the materials come from Tools/unreal/kestrel_arms.py.
// In vacuum gas flies straight out and thins, fragments never slow down and nothing hangs in place.
#include "Site/SwWeaponView.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Spacewar.h"

using namespace SpacewarCore;

namespace
{
constexpr double Cm = 100.0;
constexpr int32 MostPuffs = 300;
constexpr int32 MostSparks = 260;
constexpr int32 MostTracers = 120;
constexpr int32 MostBolts = 260;             // blaster bolts of both sides
constexpr int32 MostFlashes = 56;
constexpr double Pixel = 0.00068;            // width of one pixel at 1 m, for a 1080p view
constexpr float IgnitionSeconds = 0.35f;     // missiles are pushed out cold
constexpr double TrailSeconds = 2.5;
constexpr double TracerSpeed = 1500.0;
constexpr float TracersPerSecond = 42.0f;
constexpr double RailFadeSeconds = 0.55;

const FVector NoseGuns[] = {{47.5, -3.1, -2.0}, {47.5, 3.1, -2.0}};
const FVector RaiderHull(31.0, 7.5, 4.5);    // half sizes of its fuselage, metres
const FVector ToSun = FVector(-0.62, -0.58, 0.53).GetSafeNormal(); // opposite to SunTurn in SwShipPawn.cpp

// Stretches of a long line, in metres from its start: short ones near the gun, long ones far away,
// so the width on screen can be held all the way.
constexpr double Stretches[] = {0, 5, 12, 22, 36, 56, 85, 130, 200, 300, 450, 680, 1000, 1500, 2100, 2700, 4000, 6000, 9500, 15000, 25000};

const FLinearColor White(1.0f, 0.97f, 0.92f);
const FLinearColor ShieldBlue(0.16f, 0.50f, 1.0f);
const FLinearColor RailBlue(0.34f, 0.48f, 1.0f);
const FLinearColor BeamTint(0.20f, 0.78f, 1.0f);
const FLinearColor OurMotor(1.0f, 0.80f, 0.58f);
const FLinearColor TheirMotor(1.0f, 0.16f, 0.035f);
const FLinearColor OurBolt(1.0f, 0.62f, 0.24f);
const FLinearColor TheirBolt(1.0f, 0.13f, 0.07f);

FVector Plain(const Vec3d& V) { return FVector(V.x, V.y, V.z); }
float Chance() { return FMath::FRand(); }

/** A quad whose Y axis runs along a direction and whose face turns to the eye as far as that allows. */
FTransform AlongQuad(const FVector& Centre, const FVector& Along, const FVector& Eye, double Length, double Width)
{
    return FTransform(FRotationMatrix::MakeFromYX(Along, Eye - Centre).ToQuat(), Centre * Cm, FVector(1.0, Length, Width));
}

/** Metal from white hot to dark red, 1 to 0. */
FLinearColor HotMetal(float Heat)
{
    const float T = FMath::Clamp(Heat, 0.0f, 1.0f);
    return FLinearColor(FMath::Pow(T, 1.2f), FMath::Pow(T, 2.5f) * 0.74f, FMath::Pow(T, 5.0f) * 0.60f);
}

float TrailWidth(float Age) { return 0.22f + 2.3f * FMath::Pow(FMath::Max(Age, 0.0f), 0.72f); }

/**
 * The rules stop shots at a smooth capsule around a raider. Carries a hit on along its flight to the
 * slimmer hull inside, or to the nearest pass if it would miss, and gives the surface direction there.
 */
FVector OnHull(const Craft& Target, const FVector& At, const FVector& Way, FVector& OutNormal)
{
    const FQuat Turn(Target.body.orientation.x, Target.body.orientation.y, Target.body.orientation.z, Target.body.orientation.w);
    const FVector P = Turn.UnrotateVector(At - Plain(Target.body.positionMeters)) / RaiderHull;
    const FVector D = Turn.UnrotateVector(Way) / RaiderHull;
    const double A = FMath::Max(D | D, 1.0e-9);
    const double B = P | D;
    const double Under = B * B - A * ((P | P) - 1.0);
    const double Depth = FMath::Max((-B - (Under > 0.0 ? FMath::Sqrt(Under) : 0.0)) / A, 0.0);
    OutNormal = Turn.RotateVector((P + D * Depth) / RaiderHull).GetSafeNormal(UE_SMALL_NUMBER, -Way);
    return At + Way * Depth;
}
} // namespace

// Setup -------------------------------------------------------------------------------------------

void USwWeaponView::Build(USceneComponent* SiteRoot, USceneComponent* ShipRoot)
{
    Site = SiteRoot;
    Ship = ShipRoot;
    Pools.SetNum(PoolCount);
    // Instances are stored in single precision, which is far too coarse in site coordinates near the
    // planet. This frame turns with the site but stays at the ship.
    Near = NewObject<USceneComponent>(GetOwner());
    Near->SetMobility(EComponentMobility::Movable);
    Near->SetupAttachment(Site);
    Near->RegisterComponent();
    const TCHAR* Quad = TEXT("/Game/Kestrel/Meshes/SM_Puff.SM_Puff");
    AddPool(PoolBeam, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsBeam.M_ArmsBeam"), 7, 40);
    AddPool(PoolRail, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsRail.M_ArmsRail"), 8, 64);
    AddPool(PoolTrail, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsTrail.M_ArmsTrail"), 11, MostPuffs + 16);
    AddPool(PoolSpark, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsStreak.M_ArmsStreak"), 4, MostSparks);
    AddPool(PoolTracer, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsStreak.M_ArmsStreak"), 4, MostTracers);
    AddPool(PoolBolt, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsStreak.M_ArmsStreak"), 4, MostBolts);
    AddPool(PoolFlash, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsFlash.M_ArmsFlash"), 10, MostFlashes + 24);
    AddPool(PoolPlume, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsPlume.M_ArmsPlume"), 5, 24);
    AddPool(PoolMissile, TEXT("/Game/Kestrel/Meshes/SM_Missile.SM_Missile"), nullptr, 0, 24);
    AddPool(PoolHullFlash, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsFlash.M_ArmsFlash"), 10, 12);
    AddPool(PoolHullArc, Quad, TEXT("/Game/Kestrel/Materials/M_ArmsArc.M_ArmsArc"), 2, 8);

    for (int32 i = 0; i < 3; ++i)
    {
        UPointLightComponent* Light = NewObject<UPointLightComponent>(GetOwner());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetupAttachment(Site);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(0.0f);
        Light->SetAttenuationRadius(22000.0f);
        Light->SetSourceRadius(40.0f);
        Light->SetCastShadows(false);
        Light->SetAffectTranslucentLighting(false);
        Light->SetVisibility(false);
        Light->RegisterComponent();
        Lights.Add(Light);
    }
    Sparks.Reserve(MostSparks);
    Puffs.Reserve(MostPuffs);
    Tracers.Reserve(MostTracers);
    Flashes.Reserve(MostFlashes);
}

void USwWeaponView::AddPool(EPool Pool, const TCHAR* Mesh, const TCHAR* Material, int32 Floats, int32 Most)
{
    FBatch& Batch = Batches[Pool];
    Batch.Floats = Floats;
    Batch.Most = Most;
    Batch.Places.Reserve(Most);
    Batch.Numbers.Reserve(Most * Floats);
    UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Mesh);
    UMaterialInterface* Look = Material ? LoadObject<UMaterialInterface>(nullptr, Material) : nullptr;
    if (!Shape || (Material && !Look))
    {
        // Without its art a pool stays empty and the rest still works.
        UE_LOG(LogSpacewar, Error, TEXT("Weapon effects: missing %s. Run Tools/unreal/import_kestrel.py."), Shape ? Material : Mesh);
        return;
    }
    UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(GetOwner());
    Component->SetStaticMesh(Shape);
    if (Look)
    {
        Component->SetMaterial(0, Look);
        Component->SetForceDisableNanite(true); // see-through quads
        Component->SetCastShadow(false);
    }
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Pool == PoolHullFlash || Pool == PoolHullArc ? Ship : Near);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetNumCustomDataFloats(Floats);
    Component->RegisterComponent();
    TArray<FTransform> Parked;
    Parked.Init(FTransform(FQuat::Identity, FVector(0.0, 0.0, -1.0e7), FVector(0.001)), Most);
    Component->AddInstances(Parked, false);
    Pools[Pool] = Component;
}

void USwWeaponView::Put(EPool Pool, const FTransform& Place, std::initializer_list<float> Numbers)
{
    FBatch& Batch = Batches[Pool];
    if (Batch.Places.Num() < Batch.Most && Pools.IsValidIndex(Pool) && Pools[Pool])
    {
        checkSlow(static_cast<int32>(Numbers.size()) == Batch.Floats);
        const bool bOnHull = Pool == PoolHullFlash || Pool == PoolHullArc;
        Batch.Places.Add(bOnHull ? Place : FTransform(Place.GetRotation(), Place.GetLocation() - ShipPlace.GetLocation(), Place.GetScale3D()));
        Batch.Numbers.Append(Numbers.begin(), static_cast<int32>(Numbers.size()));
    }
}

void USwWeaponView::Send(EPool Pool)
{
    FBatch& Batch = Batches[Pool];
    const int32 Now = Batch.Places.Num();
    UInstancedStaticMeshComponent* Component = Pools.IsValidIndex(Pool) ? Pools[Pool].Get() : nullptr;
    if (Component && (Now > 0 || Batch.Shown > 0))
    {
        if (Now > 0 && Batch.Floats > 0)
        {
            Component->SetCustomData(0, Now - 1, TConstArrayView<float>(Batch.Numbers));
        }
        // Only the ones in use and those that have just gone out need touching.
        while (Batch.Places.Num() < Batch.Shown)
        {
            Batch.Places.Add(FTransform(FQuat::Identity, FVector(0.0, 0.0, -1.0e7), FVector(0.001)));
        }
        Component->BatchUpdateInstancesTransforms(0, Batch.Places, false, false, true);
    }
    Batch.Shown = Now;
    Batch.Places.Reset();
    Batch.Numbers.Reset();
}

void USwWeaponView::Reset()
{
    Flashes.Reset();
    Sparks.Reset();
    Tracers.Reset();
    Puffs.Reset();
    Flights.Reset();
    RailLines.Reset();
    Lamps.Reset();
    Strikes.Reset();
    TracerDue.Reset();
    bBeamBefore = bBeamOnShield = bRailFired = false;
    SparkDue = ScarDue = RailFlash = 0.0f;
    for (int32 i = 0; i < PoolCount; ++i)
    {
        Batches[i].Places.Reset();
        Batches[i].Numbers.Reset();
        Send(static_cast<EPool>(i));
    }
    for (UPointLightComponent* Light : Lights) { Light->SetVisibility(false); }
}

// Particles ---------------------------------------------------------------------------------------

FVector USwWeaponView::MuzzleSite(const FVector& BodyMeters) const { return ShipPlace.TransformPosition(BodyMeters * Cm) / Cm; }

void USwWeaponView::AddFlash(EFlash Kind, const FVector& Where, const FVector& Velocity, float SizeFrom, float SizeTo, float Life, float Power, const FLinearColor& Tint, float Allow)
{
    if (Flashes.Num() >= MostFlashes) { Flashes.RemoveAt(0); }
    Flashes.Add({Where, Velocity, FVector::ZeroVector, Tint, Kind, 0.0f, Life, SizeFrom, SizeTo, Power, Allow, Chance()});
}

void USwWeaponView::AddSparks(const FVector& Where, const FVector& Velocity, const FVector& Along, double HalfAngle, int32 Count, double SlowMps, double FastMps, double Life, double Width)
{
    for (int32 i = 0; i < Count && Sparks.Num() < MostSparks; ++i)
    {
        // Few fast ones, many slow ones, as a real spray breaks up.
        const double Share = FMath::Pow(Chance(), 2.2f);
        const double Speed = FMath::Lerp(SlowMps, FastMps, Share);
        const FVector Way = FMath::VRandCone(Along, static_cast<float>(HalfAngle));
        Sparks.Add({Where, Velocity + Way * Speed, 0.0f, static_cast<float>(Life * FMath::FRandRange(0.35f, 1.0f)),
            static_cast<float>(Width * FMath::FRandRange(0.5f, 1.3f)), FMath::FRandRange(0.82f, 1.0f)});
    }
}

void USwWeaponView::AddLamp(const FVector& Where, const FVector& Velocity, const FLinearColor& Color, float Candela, float Life)
{
    if (Lamps.Num() >= 12) { Lamps.RemoveAt(0); }
    Lamps.Add({Where, Velocity, Color, Candela, 0.0f, Life});
}

void USwWeaponView::OnEvent(const SiteEvent& Event)
{
    const FVector Where = Plain(Event.positionMeters);
    const FVector Velocity = Plain(Event.velocityMps);
    switch (Event.kind)
    {
    case SiteEventKind::ShieldHit:
    case SiteEventKind::HullHit:
        // The laser asks what it is burning through: a shield that holds, or bare metal.
        if (bBeamBefore && Event.craftId == BeamTarget && (Where - BeamEnd).SizeSquared() < 60.0 * 60.0)
        {
            bBeamOnShield = Event.kind == SiteEventKind::ShieldHit;
            break;
        }
        Strikes.Add({Where, Velocity, Event.craftId, false, true, Event.kind == SiteEventKind::ShieldHit}); // a bolt, unless something bigger struck there too
        break;
    case SiteEventKind::RailFired:
        bRailFired = true;
        RailFrom = Where;
        RailFlash = 1.0f;
        break;
    case SiteEventKind::RailHit:
    case SiteEventKind::MissileHit:
        Strikes.Add({Where, Velocity, Event.craftId, Event.kind == SiteEventKind::RailHit, false, false}); // drawn in Update, which knows the target's shape
        break;
    case SiteEventKind::MissileLaunched:
        // A charge of cold gas throws it clear before the motor lights.
        AddFlash(EFlash::Gas, Where, Velocity, 0.8f, 7.0f, 0.55f, 0.55f, FLinearColor::Black, 1.0f);
        break;
    case SiteEventKind::MissileShotDown:
        AddFlash(EFlash::Glow, Where, Velocity, 17.0f, 11.0f, 0.11f, 17.0f, FLinearColor(1.0f, 0.84f, 0.62f));
        AddFlash(EFlash::Gas, Where, Velocity, 1.0f, 20.0f, 0.55f, 1.1f, FLinearColor(1.0f, 0.70f, 0.40f), 1.0f);
        AddSparks(Where, Velocity, FVector::UpVector, UE_DOUBLE_PI, 20, 30.0, 300.0, 0.9, 0.11);
        AddLamp(Where, Velocity, FLinearColor(1.0f, 0.84f, 0.64f), 30000.0f, 0.12f);
        break;
    default:
        break;
    }
}

void USwWeaponView::AddRipple(const Craft& Target, const FVector& Where, float Size, float Life, float Power)
{
    AddFlash(EFlash::Ripple, Where, Plain(Target.body.velocityMps), Size * 0.9f, Size, Life, Power, ShieldBlue, 2.5f);
    // It lies in the shield's own surface.
    const FVector Nose = Plain(Target.body.orientation.Forward());
    const FVector Offset = Where - Plain(Target.body.positionMeters);
    Flashes.Last().Facing = (Offset - Nose * FMath::Clamp(Offset | Nose, -Target.halfLengthMeters, Target.halfLengthMeters)).GetSafeNormal(UE_SMALL_NUMBER, Nose);
}

void USwWeaponView::ShowBolt(const Craft* Target, const FStrike& Strike)
{
    const FVector& V = Strike.Velocity;
    FVector Where = Strike.Where;
    const FVector Out = Target ? (Where - Plain(Target->body.positionMeters)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector) : FVector::UpVector;
    if (Strike.bShield && Target)
    {
        // The shield lights up where it was struck and a ring runs out over its surface.
        AddFlash(EFlash::Glow, Where, V, 7.0f, 4.0f, 0.10f, 7.0f, FLinearColor(0.45f, 0.72f, 1.0f), 3.0f);
        AddRipple(*Target, Where, 9.5f, 0.42f, 1.5f);
        AddSparks(Where, V, Out, 1.2, 5, 20.0, 140.0, 0.35, 0.08);
        AddLamp(Where + Out * 4.0, V, FLinearColor(0.35f, 0.62f, 1.0f), 9000.0f, 0.12f);
        return;
    }
    FVector Skin = Out;
    if (Target && Target->id != SiteSimulation::kPlayerId) { Where = OnHull(*Target, Where, -Out, Skin); }
    AddFlash(EFlash::Glow, Where, V, 9.0f, 5.0f, 0.10f, 15.0f, FLinearColor(1.0f, 0.82f, 0.58f), 6.0f);
    AddFlash(EFlash::Metal, Where, V, 1.9f, 1.9f, 0.9f, 0.9f, White, 5.0f);
    Flashes.Last().Facing = Skin;
    AddFlash(EFlash::Gas, Where + Skin, V + Skin * 30.0, 0.8f, 9.0f, 0.38f, 0.7f, FLinearColor(1.0f, 0.74f, 0.46f), 5.0f);
    AddSparks(Where + Skin * 0.5, V, Skin, 0.95, 16, 20.0, 240.0, 0.75, 0.09);
    AddLamp(Where + Skin * 4.0, V, FLinearColor(1.0f, 0.80f, 0.55f), 16000.0f, 0.12f);
}

void USwWeaponView::ShowStrikes(const SiteSimulation& Sim)
{
    for (const FStrike& Strike : Strikes)
    {
        const Craft* Target = Strike.CraftId == SiteSimulation::kPlayerId ? &Sim.Player() : nullptr;
        for (const Raider& Enemy : Sim.Raiders())
        {
            if (Enemy.craft.id == Strike.CraftId) { Target = &Enemy.craft; }
        }
        const bool bShield = Target && Target->shield > 0.5;
        const FVector& V = Strike.Velocity;
        FVector Where = Strike.Where;
        if (Strike.bBolt)
        {
            const bool bBigger = Strikes.ContainsByPredicate([&Strike](const FStrike& Other) { return !Other.bBolt && (Other.Where - Strike.Where).SizeSquared() < 60.0 * 60.0; });
            if (!bBigger) { ShowBolt(Target, Strike); }
            continue;
        }
        if (Strike.bRail)
        {
            FVector Way = (Where - Eye).GetSafeNormal();
            if (bRailFired)
            {
                // Point blank: it struck before it was ever drawn, so lay its whole path now.
                const double Flown = (Where - RailFrom).Size() / SiteSimulation::kRailSpeed;
                const FVector Path = Where - RailFrom - ShipVelocity * Flown;
                Way = Path.GetSafeNormal(UE_SMALL_NUMBER, Way);
                RailLines.Add({0, RailFrom, ShipVelocity, Way, Path.Size(), static_cast<float>(Flown), Chance()});
                bRailFired = false;
            }
            else if (RailLines.Num() > 0)
            {
                FRailLine& Line = RailLines.Last();
                Way = Line.Along;
                Line.Length = FMath::Max(Line.Length, (Where - Line.Origin - Line.Velocity * Line.Age) | Way);
            }
            FVector Skin = -Way;
            if (Target && !bShield && Strike.CraftId != SiteSimulation::kPlayerId)
            {
                const FVector Surface = OnHull(*Target, Where, Way, Skin);
                if (RailLines.Num() > 0) { RailLines.Last().Length += (Surface - Where).Size(); }
                Where = Surface;
            }
            AddFlash(EFlash::Glow, Where, V, 44.0f, 30.0f, 0.13f, 30.0f, FLinearColor(0.86f, 0.92f, 1.0f), 9.0f);
            AddLamp(Where - Way * 7.0 + Skin * 3.0, V, FLinearColor(0.85f, 0.92f, 1.0f), 120000.0f, 0.16f);
            if (bShield)
            {
                AddRipple(*Target, Where, 17.0f, 0.55f, 2.6f);
                AddSparks(Where, V, -Way, 1.2, 22, 30.0, 300.0, 0.6, 0.12);
                continue;
            }
            // The slug turns itself and the plate around it to vapour; most of it leaves on the far side.
            AddFlash(EFlash::Gas, Where + Way * 3.0, V + Way * 45.0, 2.0f, 40.0f, 0.60f, 1.1f, FLinearColor(1.0f, 0.90f, 0.78f), 3.0f);
            AddFlash(EFlash::Gas, Where - Way * 1.0, V - Way * 38.0, 1.0f, 18.0f, 0.45f, 1.1f, FLinearColor(1.0f, 0.90f, 0.78f), 3.0f);
            AddFlash(EFlash::Metal, Where, V, 5.0f, 5.0f, 1.5f, 1.3f, White, 7.0f);
            Flashes.Last().Facing = Skin;
            AddSparks(Where, V, Way, 0.30, 84, 90.0, 1100.0, 1.0, 0.16);
            AddSparks(Where, V, -Way, 0.95, 30, 30.0, 260.0, 0.8, 0.12);
            continue;
        }
        AddFlash(EFlash::Glow, Where, V, 38.0f, 26.0f, 0.15f, 24.0f, FLinearColor(1.0f, 0.90f, 0.74f), 12.0f);
        AddFlash(EFlash::Gas, Where, V, 2.5f, 54.0f, 0.80f, 1.3f, FLinearColor(1.0f, 0.72f, 0.42f), 4.0f);
        AddFlash(EFlash::Gas, Where, V, 1.5f, 24.0f, 0.50f, 1.3f, FLinearColor(1.0f, 0.82f, 0.60f), 4.0f);
        AddSparks(Where, V, FVector::UpVector, UE_DOUBLE_PI, 74, 40.0, 620.0, 1.25, 0.15);
        AddLamp(Where + (Eye - Where).GetSafeNormal() * 9.0, V, FLinearColor(1.0f, 0.86f, 0.68f), 90000.0f, 0.22f);
        if (bShield) { AddRipple(*Target, Where, 16.0f, 0.6f, 2.2f); }
    }
    Strikes.Reset();
}

// Lines -------------------------------------------------------------------------------------------

void USwWeaponView::DrawLine(EPool Pool, const FVector& From, const FVector& Along, double Start, double End, double Glow, float Extra, float Seed, float Reach)
{
    auto HalfWidth = [&](double S)
    {
        // At least a few pixels wide far away, never more than a sliver of the view close up.
        const double Away = (From + Along * S - Eye).Size();
        return FMath::Clamp(Glow, Away * Pixel * 4.6, FMath::Max(Away * 0.028, 0.02));
    };
    for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(Stretches); ++i)
    {
        const double S0 = FMath::Max(Stretches[i], Start);
        const double S1 = FMath::Min(Stretches[i + 1], End);
        if (S1 <= S0) { continue; }
        const double W0 = HalfWidth(S0);
        const double W1 = HalfWidth(S1);
        const double Wide = FMath::Max(W0, W1);
        const FTransform Place = AlongQuad(From + Along * (0.5 * (S0 + S1)), Along, Eye, S1 - S0, Wide * 2.0);
        const float A = static_cast<float>(W0 / Wide);
        const float B = static_cast<float>(W1 / Wide);
        if (Pool == PoolBeam)
        {
            Put(Pool, Place, {A, B, static_cast<float>(S0), static_cast<float>(S1), Extra, Seed, Reach});
        }
        else
        {
            // Knots in the plasma: about a metre apart near the gun, longer where a metre is under a pixel.
            const float Knots = static_cast<float>(1.0 / FMath::Max(0.9, 0.012 * (From + Along * (0.5 * (S0 + S1)) - Eye).Size()));
            Put(Pool, Place, {A, B, static_cast<float>(S0), static_cast<float>(S1), Extra, Seed, Knots, 1.0f});
        }
    }
}

void USwWeaponView::UpdateBeam(const SiteSimulation& Sim, double Alpha, float DeltaTime)
{
    const BeamState& Beam = Sim.Beam();
    if (!Beam.bOn)
    {
        bBeamBefore = false;
        SparkDue = ScarDue = 0.0f;
        return;
    }
    // The drawn ship lags the last step by a fraction of it, so the far end has to lag the same way.
    const double Lag = SiteSimulation::kStepSeconds * (1.0 - Alpha);
    const RigidState& Body = Sim.Player().body;
    FVector End = Plain(Beam.toMeters);
    FVector TargetVelocity = FVector::ZeroVector;
    const Craft* Target = nullptr;
    if (Beam.bHit)
    {
        for (const Raider& Enemy : Sim.Raiders())
        {
            if (Enemy.craft.id == Beam.hitCraftId) { Target = &Enemy.craft; }
        }
        TargetVelocity = Plain(Beam.hitVelocityMps);
        End -= TargetVelocity * Lag;
    }
    else
    {
        const FQuat Turn(Body.orientation.x, Body.orientation.y, Body.orientation.z, Body.orientation.w);
        End = MuzzleSite(Turn.UnrotateVector(End - Plain(Body.positionMeters)));
    }
    if (!bBeamBefore || BeamTarget != Beam.hitCraftId)
    {
        bBeamOnShield = Target && Target->shield > 0.5;
    }
    if (!Target) { bBeamOnShield = false; }
    bBeamBefore = true;
    BeamTarget = Beam.hitCraftId;
    BeamEnd = Plain(Beam.toMeters);

    const FVector Way = (End - MuzzleSite({47.5, 0.0, -2.0})).GetSafeNormal();
    FVector Spot = End;
    FVector Stop = End;
    FVector Skin = -Way;
    if (Beam.bHit && !bBeamOnShield)
    {
        // Carry on a little past the surface: the hull itself then cuts the beam off where it enters.
        Spot = Target ? OnHull(*Target, End + TargetVelocity * Lag, Way, Skin) - TargetVelocity * Lag : End + Way * 1.5;
        Stop = Spot + Way * (Beam.bHitMetal ? 6.0 : 30.0); // rocks are lumpy: let their own surface end it
    }

    const float Warm = static_cast<float>(FMath::Clamp(1.0 - 0.25 * Sim.Arms().beamHeat01, 0.5, 1.0));
    for (int32 Gun = 0; Gun < 2; ++Gun)
    {
        const FVector From = MuzzleSite(NoseGuns[Gun]);
        const FVector Line = Stop - From;
        const double Length = Line.Size();
        if (Length < 1.0) { continue; }
        // With nothing to hit, the light just thins out with distance instead of ending in a point.
        DrawLine(PoolBeam, From, Line / Length, 0.0, Length, 0.95, Warm, 0.31f + 0.4f * Gun, Beam.bHit ? 1.0e6f : static_cast<float>(Length));
        const FVector LocalEye = ShipPlace.InverseTransformPosition(Eye * Cm) / Cm;
        const FVector At = NoseGuns[Gun] + FVector(0.4, 0.0, 0.0);
        Put(PoolHullFlash, FTransform(FRotationMatrix::MakeFromX(LocalEye - At).ToQuat(), At * Cm, FVector(1.0, 3.6, 3.6)),
            {0.0f, 0.0f, 2.4f * (0.8f + 0.4f * Chance()), 0.2f + Gun, BeamTint.R, BeamTint.G, BeamTint.B, 0.0f, 0.0f, 0.6f});
    }
    if (!Beam.bHit) { return; }

    const double Away = (Spot - Eye).Size();
    const double Least = Away * Pixel * 9.0; // the spot stays a visible point at any range
    const float Shiver = 0.8f + 0.4f * Chance();
    SparkDue += DeltaTime;
    ScarDue += DeltaTime;
    if (bBeamOnShield)
    {
        AddFlash(EFlash::Glow, Spot, TargetVelocity, static_cast<float>(FMath::Max(5.0, Least * 1.5)), static_cast<float>(FMath::Max(5.0, Least * 1.5)), 0.001f, 5.0f * Shiver, FLinearColor(0.35f, 0.66f, 1.0f), 3.0f);
        if (ScarDue > 0.085f)
        {
            ScarDue = 0.0f;
            AddRipple(*Target, Spot + TargetVelocity * Lag, 8.5f, 0.45f, 1.0f);
        }
        AddLamp(Spot - Way * 5.0, TargetVelocity, FLinearColor(0.30f, 0.60f, 1.0f), 5000.0f * Shiver, 0.001f);
        return;
    }
    const bool bMetal = Beam.bHitMetal;
    AddFlash(EFlash::Glow, Spot, TargetVelocity, static_cast<float>(FMath::Max(7.5, Least * 2.0)), static_cast<float>(FMath::Max(7.5, Least * 2.0)), 0.001f, 28.0f * Shiver, FLinearColor(1.0f, 0.90f, 0.78f), 12.0f);
    if (ScarDue > 0.06f)
    {
        // The line it cuts stays hot behind it and cools within half a second.
        ScarDue = 0.0f;
        const float Size = static_cast<float>(FMath::Max(2.0, Least * 0.6));
        AddFlash(EFlash::Metal, Spot, TargetVelocity, Size, Size * 1.1f, 0.55f, 0.55f, White, 6.0f);
        Flashes.Last().Facing = Skin;
        if (Chance() < 0.55f)
        {
            AddFlash(EFlash::Gas, Spot, TargetVelocity - Way * 26.0, 0.6f, 8.0f, 0.34f, 0.55f, FLinearColor(1.0f, 0.62f, 0.30f), 12.0f);
        }
    }
    const float Step = bMetal ? 0.0065f : 0.014f;
    const int32 Fresh = FMath::Min(FMath::FloorToInt32(SparkDue / Step), 8);
    if (Fresh > 0)
    {
        SparkDue = 0.0f;
        AddSparks(Spot - Way * 0.6, TargetVelocity, -Way, 0.85, Fresh, 10.0, bMetal ? 150.0 : 70.0, 0.80, 0.08);
    }
    AddLamp(Spot - Way * 5.0, TargetVelocity, FLinearColor(1.0f, 0.93f, 0.84f), 7000.0f * Shiver, 0.001f);
}

void USwWeaponView::UpdateRail(const SiteSimulation& Sim, double Alpha, float DeltaTime)
{
    const FVector LocalEye = ShipPlace.InverseTransformPosition(Eye * Cm) / Cm;
    const float Charge = static_cast<float>(FMath::Clamp(Sim.Arms().railCharge01, 0.0, 1.0));
    RailFlash = RailFlash > 0.02f ? RailFlash * FMath::Exp(-DeltaTime * 17.0f) : 0.0f;
    auto HullGlow = [&](const FVector& At, double Size, float Power, const FLinearColor& Tint, float Seed)
    {
        Put(PoolHullFlash, FTransform(FRotationMatrix::MakeFromX(LocalEye - At).ToQuat(), At * Cm, FVector(1.0, Size, Size)),
            {0.0f, 0.0f, Power, Seed, Tint.R, Tint.G, Tint.B, 0.0f, 0.0f, 1.0f});
    };
    if (Charge > 0.01f)
    {
        for (int32 Gun = 0; Gun < 2; ++Gun)
        {
            const FVector Muzzle = NoseGuns[Gun];
            // Arcs climb from the breech toward the muzzle as the charge builds.
            for (int32 i = 0; i < 2; ++i)
            {
                const double Reach = 1.6 + 2.6 * Charge;
                const FVector On = Muzzle - FVector((1.0 - Charge) * 3.0 + Reach * 0.5 + 1.7 * i, 0.0, 0.0);
                const FVector Centre = On + (LocalEye - On).GetSafeNormal() * 0.55; // on the near side of the barrel
                Put(PoolHullArc, AlongQuad(Centre, FVector::ForwardVector, LocalEye, Reach, 1.1 + 0.5 * Charge), {Charge, 0.13f + 0.29f * i + 0.51f * Gun});
            }
            HullGlow(Muzzle - FVector(0.3, 0.0, 0.0), 1.6 + 3.4 * Charge * Charge, 0.5f + 5.5f * Charge * Charge * (0.85f + 0.3f * Chance()), RailBlue, 0.4f + Gun);
        }
        if (Charge > 0.55f)
        {
            // Near full charge it starts to jump between the two rails.
            const float Leap = (Charge - 0.55f) / 0.45f;
            Put(PoolHullArc, AlongQuad({47.1, 0.0, -2.0}, FVector::RightVector, LocalEye, 6.2, 2.4), {Leap * 0.8f, 0.77f});
            Put(PoolHullArc, AlongQuad({45.6, 0.0, -2.0}, FVector::RightVector, LocalEye, 6.2, 2.0), {Leap * 0.5f, 0.21f});
        }
        AddLamp(MuzzleSite({49.5, 0.0, 1.5}), FVector::ZeroVector, FLinearColor(0.50f, 0.66f, 1.0f), 800.0f * Charge * Charge * (0.8f + 0.4f * Chance()), 0.001f);
    }
    if (RailFlash > 0.0f)
    {
        for (const FVector& Muzzle : NoseGuns)
        {
            HullGlow(Muzzle + FVector(0.8, 0.0, 0.0), 13.0 + 9.0 * (1.0 - RailFlash), 20.0f * RailFlash, FLinearColor(0.62f, 0.74f, 1.0f), 0.3f);
        }
        AddLamp(MuzzleSite({53.0, 0.0, 2.0}), FVector::ZeroVector, FLinearColor(0.70f, 0.80f, 1.0f), 90000.0f * RailFlash, 0.001f);
    }

    for (const Shot& Slug : Sim.Shots())
    {
        if (Slug.kind != WeaponKind::Rail) { continue; }
        const FVector At = Plain(Slug.previousMeters + (Slug.positionMeters - Slug.previousMeters) * Alpha);
        FRailLine* Line = RailLines.FindByPredicate([&](const FRailLine& L) { return L.ShotId == Slug.id; });
        if (!Line)
        {
            // The plasma keeps the ship's own motion, as the slug does, so the slug stays on its line.
            const FVector From = bRailFired ? RailFrom : At;
            FVector Along = (Plain(Slug.velocityMps) - ShipVelocity).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
            RailLines.Add({Slug.id, From, ShipVelocity, Along, 0.0, static_cast<float>((At - From).Size() / SiteSimulation::kRailSpeed), Chance()});
            Line = &RailLines.Last();
            bRailFired = false;
            AddFlash(EFlash::Gas, From + Along * 2.0, ShipVelocity + Along * 90.0, 1.0f, 15.0f, 0.38f, 1.0f, FLinearColor(0.55f, 0.70f, 1.0f), 1.0f);
            AddSparks(From, ShipVelocity, Along, 0.30, 16, 60.0, 420.0, 0.45, 0.07);
        }
        const FVector Path = At - (Line->Origin + Line->Velocity * Line->Age);
        Line->Length = FMath::Max(Line->Length, Path.Size());
        Line->Along = Path.GetSafeNormal(UE_SMALL_NUMBER, Line->Along);
    }
    bRailFired = false; // a slug that struck within the same frame has shown its flash already
    for (int32 i = RailLines.Num() - 1; i >= 0; --i)
    {
        const FRailLine& Line = RailLines[i];
        const double Oldest = FMath::Max(0.0, (Line.Age - RailFadeSeconds) * SiteSimulation::kRailSpeed);
        if (Oldest >= Line.Length && Line.Age > 0.2f)
        {
            RailLines.RemoveAt(i);
            continue;
        }
        DrawLine(PoolRail, Line.Origin + Line.Velocity * Line.Age, Line.Along, Oldest, Line.Length, 0.42, Line.Age, Line.Seed, 0.0f);
    }
}

// Missiles ----------------------------------------------------------------------------------------

void USwWeaponView::UpdateMissiles(const SiteSimulation& Sim, double Alpha, float DeltaTime)
{
    for (FFlight& Flight : Flights) { Flight.bSeen = false; }
    for (const Missile& Round : Sim.Missiles())
    {
        const FVector At = Plain(Round.previousMeters + (Round.positionMeters - Round.previousMeters) * Alpha);
        const FVector Way = Plain(Round.pointing).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        FFlight* Flight = Flights.FindByPredicate([&](const FFlight& F) { return F.Id == Round.id; });
        if (!Flight)
        {
            Flights.Add({Round.id, Way, Plain(Round.velocityMps), At - Way * 2.3, At - Way * 2.3, 0.0f, 0.0f, false, true, Round.ownerId == SiteSimulation::kPlayerId});
            Flight = &Flights.Last();
        }
        Flight->bSeen = true;
        // The rules turn it in fixed steps; ease between them so it does not twitch.
        Flight->Pointing = FMath::Lerp(Flight->Pointing, Way, static_cast<double>(1.0f - FMath::Exp(-28.0f * DeltaTime))).GetSafeNormal(UE_SMALL_NUMBER, Way);
        Flight->Nozzle = At - Flight->Pointing * 2.3;
        Put(PoolMissile, FTransform(FRotationMatrix::MakeFromX(Flight->Pointing).ToQuat(), At * Cm), {});

        const float Burning = static_cast<float>(Round.ageSeconds) - IgnitionSeconds;
        if (Burning <= 0.0f)
        {
            Flight->Node = Flight->Nozzle;
            continue;
        }
        const FLinearColor Tint = Flight->bMine ? OurMotor : TheirMotor;
        if (!Flight->bLit)
        {
            Flight->bLit = true;
            Flight->Node = Flight->Nozzle;
            AddFlash(EFlash::Glow, Flight->Nozzle, Plain(Round.velocityMps), 7.0f, 5.0f, 0.12f, 9.0f, Tint);
            AddFlash(EFlash::Gas, Flight->Nozzle, Flight->Base - Flight->Pointing * 30.0, 0.8f, 9.0f, 0.40f, 0.8f, Tint);
        }
        const float Start = FMath::Min(Burning * 9.0f, 1.0f);
        const double Away = (Flight->Nozzle - Eye).Size();
        const double Length = 7.5 * Start;
        Put(PoolPlume, AlongQuad(Flight->Nozzle - Flight->Pointing * (Length * 0.5), -Flight->Pointing, Eye, Length, 3.4), {Tint.R, Tint.G, Tint.B, 0.45f * Start, static_cast<float>(Round.id % 97) * 0.11f});
        // Seen from behind the plume is end-on, so the glow carries it. It stays a point of light far away.
        const double Glow = FMath::Max(5.2, Away * Pixel * 17.0);
        Put(PoolFlash, FTransform(FRotationMatrix::MakeFromX(Eye - Flight->Nozzle).ToQuat(), (Flight->Nozzle - Flight->Pointing * 0.5) * Cm, FVector(1.0, Glow, Glow)),
            {0.0f, 0.0f, 6.5f * Start * (0.85f + 0.3f * Chance()), 0.37f, Tint.R, Tint.G, Tint.B, 0.0f, 0.0f, 0.5f});
    }

    // Exhaust: each piece joins two moments of the flight and stays in the frame of the fight.
    auto DrawPuff = [&](const FPuff& Puff)
    {
        const FVector Line = Puff.B - Puff.A;
        const double Length = Line.Size();
        if (Length < 0.01) { return; }
        const FVector Centre = (Puff.A + Puff.B) * 0.5;
        const double Least = (Centre - Eye).Size() * Pixel * 1.3;
        const double WA = FMath::Max<double>(TrailWidth(Puff.AgeA), Least);
        const double WB = FMath::Max<double>(TrailWidth(Puff.AgeB), Least);
        const double Wide = FMath::Max(WA, WB);
        const FTransform Place = AlongQuad(Centre, Line / Length, Eye, Length, Wide * 2.0);
        const float Side = static_cast<float>(ToSun | Place.GetRotation().GetUpVector());
        // A trail thinner than a pixel is widened to one and dimmed to match.
        const float Fade = static_cast<float>(FMath::Clamp(TrailWidth(Puff.AgeA) / WA, 0.35, 1.0));
        Put(PoolTrail, Place, {static_cast<float>(WA / Wide), static_cast<float>(WB / Wide), Puff.AgeA, Puff.AgeB, Puff.PathA, Puff.PathB, Side, Fade, Puff.Heat.R, Puff.Heat.G, Puff.Heat.B});
    };
    for (int32 i = Flights.Num() - 1; i >= 0; --i)
    {
        FFlight& Flight = Flights[i];
        if (!Flight.bLit)
        {
            if (!Flight.bSeen) { Flights.RemoveAtSwap(i); }
            continue;
        }
        const double Gap = (Flight.Nozzle - Flight.Node).Size();
        const FLinearColor Tint = Flight.bMine ? OurMotor : TheirMotor;
        const FPuff Live = {Flight.Node, Flight.Nozzle, Flight.Base, Tint, Flight.NodeAge, 0.0f, Flight.Path, Flight.Path + static_cast<float>(Gap)};
        if (!Flight.bSeen || Flight.NodeAge > 0.06f)
        {
            if (Puffs.Num() >= MostPuffs) { Puffs.RemoveAt(0, 12); }
            Puffs.Add(Live);
            if (!Flight.bSeen)
            {
                Flights.RemoveAtSwap(i);
                continue;
            }
            Flight.Node = Flight.Nozzle;
            Flight.NodeAge = 0.0f;
            Flight.Path = Live.PathB;
        }
        else
        {
            DrawPuff(Live);
        }
    }
    for (const FPuff& Puff : Puffs) { DrawPuff(Puff); }
}

// Turrets -----------------------------------------------------------------------------------------

void USwWeaponView::UpdateTurrets(const SiteSimulation& Sim, float DeltaTime)
{
    const std::vector<DefenceTurret>& All = Sim.Turrets();
    TracerDue.SetNumZeroed(static_cast<int32>(All.size()));
    const FVector LocalEye = ShipPlace.InverseTransformPosition(Eye * Cm) / Cm;
    for (int32 i = 0; i < TracerDue.Num(); ++i)
    {
        const DefenceTurret& Turret = All[i];
        if (!Turret.bFiring)
        {
            TracerDue[i] = 1.0f / TracersPerSecond; // the first round leaves at once
            continue;
        }
        const FVector Mount = Plain(Turret.mountBody);
        const FVector From = MuzzleSite(Mount);
        const FVector Line = Plain(Turret.aimMeters) - From;
        const double Range = Line.Size();
        if (Range < 1.0) { continue; }
        const FVector Way = Line / Range;
        TracerDue[i] += DeltaTime;
        while (TracerDue[i] >= 1.0f / TracersPerSecond)
        {
            TracerDue[i] -= 1.0f / TracersPerSecond;
            if (Tracers.Num() >= MostTracers) { continue; }
            const FVector Velocity = ShipVelocity + FMath::VRandCone(Way, 0.0075f) * TracerSpeed * FMath::FRandRange(0.97f, 1.03f);
            // Rounds due earlier in this frame have already flown a little.
            const float Head = FMath::Clamp(TracerDue[i], 0.0f, DeltaTime);
            Tracers.Add({From + Way * 2.0 + (Velocity - ShipVelocity) * Head, Velocity, 0.0f, static_cast<float>(FMath::Min(Range / TracerSpeed * 1.25 + 0.06, 1.3))});
        }
        const FVector Local = ShipPlace.GetRotation().UnrotateVector(Way);
        const FVector At = Mount + Local * 2.2;
        const float Beat = Chance();
        const double Size = 2.6 + 3.0 * Beat;
        Put(PoolHullFlash, FTransform(FRotationMatrix::MakeFromX(LocalEye - At).ToQuat(), At * Cm, FVector(1.0, Size, Size)),
            {0.0f, 0.0f, Beat > 0.25f ? 3.0f + 5.0f * Beat : 0.4f, Beat, 1.0f, 0.76f, 0.45f, 0.0f, 0.0f, 0.8f});
        if (Beat > 0.45f) { AddLamp(From + Way * 3.0, ShipVelocity, FLinearColor(1.0f, 0.78f, 0.48f), 1600.0f * Beat, 0.001f); }
    }
}

void USwWeaponView::DrawBolts(const SiteSimulation& Sim, double Alpha)
{
    for (const Shot& Round : Sim.Shots())
    {
        if (Round.kind != WeaponKind::Blaster) { continue; }
        const bool bMine = Round.ownerId == SiteSimulation::kPlayerId;
        const FVector Where = Plain(Round.previousMeters) + (Plain(Round.positionMeters) - Plain(Round.previousMeters)) * Alpha;
        // It lies along its path as seen from the ship, and keeps a visible width far away.
        const FVector Way = (Plain(Round.velocityMps) - ShipVelocity).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        const double Width = FMath::Clamp((Where - Eye).Size() * Pixel * 3.4, bMine ? 0.42 : 0.62, 4.0);
        const FLinearColor C = (bMine ? OurBolt : TheirBolt) * (bMine ? 62.0f : 74.0f);
        Put(PoolBolt, AlongQuad(Where, Way, Eye, (bMine ? 26.0 : 20.0) + Width * 4.0, Width * 2.0), {C.R, C.G, C.B, 1.0f});
    }
}

// Everything that flies on by itself ----------------------------------------------------------------

void USwWeaponView::Advance(float DeltaTime)
{
    auto Step = [DeltaTime](auto& Things)
    {
        for (int32 i = Things.Num() - 1; i >= 0; --i)
        {
            auto& Thing = Things[i];
            Thing.Age += DeltaTime;
            Thing.Where += Thing.Velocity * DeltaTime;
            if (Thing.Age >= Thing.Life) { Things.RemoveAtSwap(i); }
        }
    };
    Step(Flashes);
    Step(Sparks);
    Step(Tracers);
    Step(Lamps);
    for (FPuff& Puff : Puffs)
    {
        Puff.A += Puff.Velocity * DeltaTime;
        Puff.B += Puff.Velocity * DeltaTime;
        Puff.AgeA += DeltaTime;
        Puff.AgeB += DeltaTime;
    }
    Puffs.RemoveAll([](const FPuff& Puff) { return Puff.AgeB >= TrailSeconds; });
    for (FFlight& Flight : Flights)
    {
        Flight.Node += Flight.Base * DeltaTime;
        Flight.NodeAge += DeltaTime;
    }
    for (FRailLine& Line : RailLines) { Line.Age += DeltaTime; }
}

void USwWeaponView::DrawParticles()
{
    for (const FFlash& F : Flashes)
    {
        const float T = F.Age / F.Life;
        double Size = FMath::Lerp(F.SizeFrom, F.SizeTo, T);
        float Power = F.Power;
        if (F.Kind == EFlash::Glow)
        {
            Power *= (1.0f - T) * (1.0f - T);
            Size = FMath::Max(Size, (F.Where - Eye).Size() * Pixel * 10.0);
        }
        const FQuat Turn = FRotationMatrix::MakeFromX(F.Facing.IsNearlyZero() ? Eye - F.Where : F.Facing).ToQuat();
        const FVector Sun = Turn.UnrotateVector(ToSun);
        Put(PoolFlash, FTransform(Turn, F.Where * Cm, FVector(1.0, Size * 2.0, Size * 2.0)),
            {static_cast<float>(F.Kind), T, Power, F.Seed, F.Tint.R, F.Tint.G, F.Tint.B, static_cast<float>(Sun.Y), static_cast<float>(Sun.Z), F.Allow});
    }
    for (const FSpark& S : Sparks)
    {
        // A streak as long as the spark moves past the ship during one exposure.
        const FVector Relative = S.Velocity - ShipVelocity;
        const double Speed = Relative.Size();
        const double Width = FMath::Max<double>(S.Width, (S.Where - Eye).Size() * Pixel * 1.7);
        const double Length = FMath::Clamp(Speed * 0.016, Width * 2.0, 15.0);
        const float T = S.Age / S.Life;
        const FLinearColor Hot = HotMetal(S.Heat * (1.0f - 0.75f * T)) * (34.0f * FMath::Min(1.0f, (1.0f - T) * 4.0f));
        Put(PoolSpark, AlongQuad(S.Where, Speed > 0.1 ? Relative / Speed : FVector::UpVector, Eye, Length, Width * 2.0), {Hot.R, Hot.G, Hot.B, 0.0f});
    }
    for (const FTracer& R : Tracers)
    {
        const FVector Way = (R.Velocity - ShipVelocity).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
        const double Width = FMath::Max(0.13, (R.Where - Eye).Size() * Pixel * 1.5);
        const float Left = FMath::Min(1.0f, (R.Life - R.Age) * 12.0f);
        Put(PoolTracer, AlongQuad(R.Where, Way, Eye, 13.0, Width * 2.0), {17.0f * Left, 9.5f * Left, 3.6f * Left, 1.0f});
    }

    // Three real lights serve whatever is brightest right now.
    auto Now = [](const FLamp& Lamp) { return Lamp.Candela * FMath::Square(1.0f - Lamp.Age / Lamp.Life); };
    Lamps.Sort([&Now](const FLamp& A, const FLamp& B) { return Now(A) > Now(B); });
    for (int32 i = 0; i < Lights.Num(); ++i)
    {
        UPointLightComponent* Light = Lights[i];
        const bool bOn = Lamps.IsValidIndex(i) && Now(Lamps[i]) > 50.0f;
        if (Light->GetVisibleFlag() != bOn) { Light->SetVisibility(bOn); }
        if (bOn)
        {
            Light->SetRelativeLocation(Lamps[i].Where * Cm);
            Light->SetLightColor(Lamps[i].Color);
            Light->SetIntensity(Now(Lamps[i]));
        }
    }
}

void USwWeaponView::Update(const SiteSimulation& Sim, double Alpha, float DeltaTime, const FTransform& ShipInSite, const FVector& EyeSite)
{
    if (!Site || Pools.Num() != PoolCount) { return; }
    ShipPlace = ShipInSite;
    Eye = EyeSite / Cm;
    ShipVelocity = Plain(Sim.Player().body.velocityMps);
    Near->SetRelativeLocation(ShipInSite.GetLocation());

    Advance(DeltaTime);
    ShowStrikes(Sim);
    UpdateBeam(Sim, Alpha, DeltaTime);
    UpdateRail(Sim, Alpha, DeltaTime);
    UpdateMissiles(Sim, Alpha, DeltaTime);
    UpdateTurrets(Sim, DeltaTime);
    DrawBolts(Sim, Alpha);
    DrawParticles();
    for (int32 i = 0; i < PoolCount; ++i) { Send(static_cast<EPool>(i)); }
}
