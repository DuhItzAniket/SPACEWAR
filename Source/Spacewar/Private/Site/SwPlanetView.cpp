// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwPlanetView.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Site/SwSkyPainter.h"
#include "Spacewar.h"
#include "SpacewarCore/DeterministicRng.h"

using namespace SpacewarCore;

namespace
{
constexpr double Cm = 100.0;
// Everything the shader draws lies inside this many planet radii. The air itself ends at 1.021.
constexpr double ShellRadii = 1.035;
// The sky behind is opaque, so these only have to come before the see-through things of the site.
constexpr int32 GlobeOrder = -20;
constexpr int32 RingOrder = -19;
// How much of a star's tint shows on its world. Less than all of it: eyes get used to the light they live in.
constexpr float TintShown = 0.6f;
} // namespace

/** Sunlight left after passing the ground at this height (in planet radii). */
double USwPlanetView::PastTheEdge(double Height) const
{
    return Height <= 0.0 ? 0.0 : FMath::Exp(-AirAtHorizon * FMath::Exp(-Height / AirHeight));
}

void USwPlanetView::Build(USceneComponent* SkyRoot, USwSkyPainter* Painter, uint64 Seed, const PlanetSpec& Planet, const FVector& ToSun)
{
    Spec = Planet;
    SunWay = ToSun.GetSafeNormal();
    auto Make = [this, SkyRoot](const TCHAR* MeshPath, const TCHAR* MaterialPath, double Radius, int32 Order, bool bInsideOut, TObjectPtr<UMaterialInstanceDynamic>& Look) {
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
        UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
        if (!Mesh || !Material)
        {
            UE_LOG(LogSpacewar, Error, TEXT("The planet needs %s and %s. Run Tools/unreal/import_kestrel.py."), MeshPath, MaterialPath);
        }
        UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
        Part->SetStaticMesh(Mesh);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetupAttachment(SkyRoot);
        Part->SetRelativeScale3D(FVector(Radius)); // both meshes are modelled with one metre for one planet radius
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->bAffectDistanceFieldLighting = false;
        Part->bAffectDynamicIndirectLighting = false;
        Part->bReceivesDecals = false;
        // Only the far side of the shell is drawn: that works outside the air and inside it alike.
        Part->bReverseCulling = bInsideOut;
        Part->SetTranslucentSortPriority(Order);
        if (Material)
        {
            Look = UMaterialInstanceDynamic::Create(Material, this);
            Look->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(SunWay));
            Part->SetMaterial(0, Look);
        }
        Part->RegisterComponent();
        return Part;
    };
    const double R = Spec.radiusMeters;
    Globe = Make(TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow"), TEXT("/Game/Kestrel/Materials/M_Planet.M_Planet"), R * ShellRadii, GlobeOrder, true, GlobeLook);
    Rings = Make(TEXT("/Game/Kestrel/Meshes/SM_Ring.SM_Ring"), TEXT("/Game/Kestrel/Materials/M_Ring.M_Ring"), R, RingOrder, false, RingLook);
    if (Painter && GlobeLook)
    {
        Painter->PaintPlanet(Seed, GlobeLook);
        if (RingLook)
        {
            // The ring sinks into the same coloured haze where it is seen through the air.
            RingLook->SetVectorParameterValue(TEXT("AirColor"), GlobeLook->K2_GetVectorParameterValue(TEXT("AirColor")));
        }
    }
    Place(Vec3d{});
}

void USwPlanetView::SetWorld(USwSkyPainter* Painter, const StarSystem& System)
{
    Spec = System.site.planet;
    if (System.world == WorldKind::Moon)
    {
        // A moon's picture has its highest peaks at the sphere and its plains half a percent lower. Drawing it that much
        // larger brings the plains to the height where the simulation has its ground.
        Spec.radiusMeters /= 1.0 - 0.0048;
    }
    SunWay = FVector(System.toSun.x, System.toSun.y, System.toSun.z).GetSafeNormal();
    SunHalfAngle = 0.0065 * System.star.discDegrees / 0.53;
    const bool bHome = System.seed == HomeSystemSeed();

    // Each kind of world has a material of its own. Only the one on show is kept in memory.
    static const TCHAR* const Names[] = {TEXT("M_Planet"), TEXT("M_PlanetRedGarden"), TEXT("M_PlanetRust"), TEXT("M_PlanetIce"), TEXT("M_PlanetGasGiant"), TEXT("M_PlanetMoon")};
    const TCHAR* Name = Names[FMath::Clamp(static_cast<int32>(System.world), 0, kWorldKindCount - 1)];
    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Kestrel/Materials/%s.%s"), Name, Name));
    if (!Material || !Globe)
    {
        UE_LOG(LogSpacewar, Error, TEXT("The world needs %s. Run Tools/unreal/import_kestrel.py."), Name);
    }
    else
    {
        GlobeLook = UMaterialInstanceDynamic::Create(Material, this);
        Globe->SetMaterial(0, GlobeLook);
    }

    // The star's light, compared with the home star's: 1 there.
    const StarLight Home;
    const FLinearColor Tint(
        static_cast<float>(System.star.brightness) * (1.0f + TintShown * (static_cast<float>(System.star.color.x / Home.color.x) - 1.0f)),
        static_cast<float>(System.star.brightness) * (1.0f + TintShown * (static_cast<float>(System.star.color.y / Home.color.y) - 1.0f)),
        static_cast<float>(System.star.brightness) * (1.0f + TintShown * (static_cast<float>(System.star.color.z / Home.color.z) - 1.0f)));

    // Rings: bright ice, grey rock or brown dust. Home's are seed 3, as the materials have it.
    const auto Dice = [&System](uint64 Salt) { return static_cast<float>((DeriveSeed(System.worldSeed, EntityKind::Planet, Salt, kCurrentGenerationVersion, StreamCategory::Surface) >> 20) % 100003ull) / 100003.0f; };
    const float RingSeed = bHome ? 3.0f : 4.0f + 90.0f * Dice(71);
    FLinearColor RingTint(0.62f, 0.55f, 0.47f);
    if (!bHome)
    {
        const FLinearColor Ice(0.72f, 0.70f, 0.66f), Rock(0.40f, 0.385f, 0.37f), Brown(0.58f, 0.44f, 0.32f);
        const float Pick = Dice(72);
        RingTint = Pick < 0.5f ? FMath::Lerp(RingTint, Ice, Dice(73)) : Pick < 0.75f ? FMath::Lerp(RingTint, Rock, Dice(73)) : FMath::Lerp(RingTint, Brown, Dice(73));
    }

    if (Painter && GlobeLook)
    {
        Painter->PaintPlanet(System.world, System.worldSeed, GlobeLook);
        const USwSkyPainter::FWorld& World = Painter->LastWorld();
        AirHeight = FMath::Max(static_cast<double>(World.AirHeight), 1.0e-5);
        // All the air along a line that just touches the ground, by the same sum that gives the home world its 4.3.
        AirAtHorizon = 4.3 * (World.Air.G * World.AirDensity) / (0.42 * 88.0) * FMath::Sqrt(AirHeight / 0.0022);
        ShineShare = World.Albedo * System.star.brightness;
        const FLinearColor Back(World.Shine.R * Tint.R, World.Shine.G * Tint.G, World.Shine.B * Tint.B);
        const float Top = FMath::Max(FMath::Max3(Back.R, Back.G, Back.B), 1.0e-4f);
        ShineTint = FLinearColor(Back.R / Top, Back.G / Top, Back.B / Top);
        if (RingLook)
        {
            // The ring sinks into the same coloured haze where it is seen through the air.
            RingLook->SetVectorParameterValue(TEXT("AirColor"), World.Air);
            RingLook->SetScalarParameterValue(TEXT("Air"), World.AirHeight);
            RingLook->SetScalarParameterValue(TEXT("AirDensity"), World.AirDensity);
        }
    }
    for (UMaterialInstanceDynamic* Look : {GlobeLook.Get(), RingLook.Get()})
    {
        if (Look)
        {
            Look->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(SunWay));
            Look->SetVectorParameterValue(TEXT("SunTint"), Tint);
        }
    }
    if (GlobeLook)
    {
        GlobeLook->SetScalarParameterValue(TEXT("RingOn"), System.bRings ? 1.0f : 0.0f);
        GlobeLook->SetScalarParameterValue(TEXT("RingSeed"), RingSeed);
    }
    if (RingLook)
    {
        RingLook->SetScalarParameterValue(TEXT("Seed"), RingSeed);
        RingLook->SetVectorParameterValue(TEXT("Tint"), RingTint);
    }
    if (Rings) { Rings->SetVisibility(System.bRings); }
    Place(System.site.playerStart);
}

void USwPlanetView::Place(const Vec3d& ShipMetres)
{
    const double R = Spec.radiusMeters;
    const Vec3d Away = ShipMetres - Spec.centreMeters;
    const FVector Eye = FVector(Away.x, Away.y, Away.z) / R;
    const double Range = FMath::Max(Eye.Size(), 1.0e-3);
    const double Altitude = Range - 1.0; // worked out in doubles and handed over on its own: a float "1.01" has lost it

    // From very far out it is drawn nearer and smaller by the same factor, which looks identical and
    // keeps it in front of the sky.
    const double Closer = FMath::Min(1.0, 3.0e7 / ((Range + 2.4) * R));
    if (Globe) { Globe->SetRelativeLocation(Eye * (-R * Cm * Closer)); Globe->SetRelativeScale3D(FVector(R * ShellRadii * Closer)); }
    if (Rings) { Rings->SetRelativeLocation(Eye * (-R * Cm * Closer)); Rings->SetRelativeScale3D(FVector(R * Closer)); }
    for (UMaterialInstanceDynamic* Look : {GlobeLook.Get(), RingLook.Get()})
    {
        if (Look)
        {
            Look->SetVectorParameterValue(TEXT("Eye"), FLinearColor(Eye));
            Look->SetScalarParameterValue(TEXT("Alt"), static_cast<float>(Altitude));
        }
    }

    // Sunlight at the ship: the disc is cut into strips, each passing the planet's edge at its own height.
    const FVector Up = Eye / Range;
    const double TowardSun = FMath::Clamp(FVector::DotProduct(Up, SunWay), -1.0, 1.0);
    const double FromCentre = UE_DOUBLE_PI - FMath::Acos(TowardSun); // angle between the sun and the planet's centre
    constexpr int32 Strips = 9;
    double Light = 0.0;
    double Whole = 0.0;
    for (int32 i = 0; i < Strips; ++i)
    {
        const double Across = (i + 0.5) / Strips * 2.0 - 1.0;
        const double Width = FMath::Sqrt(1.0 - Across * Across);
        const double Angle = FromCentre + Across * SunHalfAngle;
        const bool bPassesPlanet = Angle < UE_DOUBLE_HALF_PI;
        Light += Width * (bPassesPlanet ? PastTheEdge(Range * FMath::Sin(Angle) - 1.0) : PastTheEdge(FMath::Max(Altitude, 1.0e-5)));
        Whole += Width;
    }
    Sun01 = static_cast<float>(Light / Whole);

    // Light from the day side: how full the planet looks from here and how much of the sky it takes.
    const double Phase = FMath::Acos(TowardSun);
    const double Full = (FMath::Sin(Phase) + (UE_DOUBLE_PI - Phase) * TowardSun) / UE_DOUBLE_PI;
    const double Size = FMath::Min(1.0, 1.0 / (Range * Range));
    const double Low = FMath::Clamp((Size - 0.8) / 0.2, 0.0, 1.0); // close to the ground only the land below counts
    Shine01 = static_cast<float>(FMath::Clamp(FMath::Lerp(Full, FMath::Max(TowardSun, 0.0), Low) * Size * ShineShare, 0.0, 1.0));
    const FVector BrightSpot = (Up + SunWay).GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, Up) * 0.6;
    ShineWay = (Eye - BrightSpot).GetSafeNormal(UE_DOUBLE_SMALL_NUMBER, Up);
}
