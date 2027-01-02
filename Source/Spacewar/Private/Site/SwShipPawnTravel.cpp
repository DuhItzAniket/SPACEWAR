// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Between the stars: entering a system, leaving it, and the passage while the next one is painted.
#include "Site/SwShipPawn.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Site/SwJumpView.h"
#include "Site/SwPlanetView.h"
#include "Site/SwSkyPainter.h"
#include "Site/SwWeaponView.h"
#include "Site/SwWreckView.h"
#include "Spacewar.h"

using namespace SpacewarCore;

namespace
{
constexpr float ShortestPassage = 12.0f;  // seconds, long enough to be a journey
constexpr float OpeningSeconds = 2.0f;    // the passage opening onto the new system
constexpr double HomeSunScale = 260000.0; // the sun disc's size for a star half a degree wide

FLinearColor ToColor(const Vec3d& C) { return FLinearColor(static_cast<float>(C.x), static_cast<float>(C.y), static_cast<float>(C.z)); }
} // namespace

void ASwShipPawn::EnterSystem(uint64 Seed, uint64 From)
{
    TUniquePtr<SiteSimulation> Old = MoveTemp(Sim);
    CameFrom = From;
    System = MakeStarSystem(Seed);
    Stars = NeighboursOf(Seed, CameFrom);
    for (const StarNeighbour& Star : Stars) { System.site.jumpWays.push_back(Star.direction); }
    System.site.difficulty = static_cast<Difficulty>(FMath::Clamp(USwPilotSettings::Get()->Difficulty, 0, 2));
    Sim = MakeUnique<SiteSimulation>(System.site);
    if (Old) { Sim->CarryOver(*Old); }
    SunTurn = FRotationMatrix::MakeFromX(-FVector(System.toSun.x, System.toSun.y, System.toSun.z)).ToQuat();
    bCruiseWanted = bJumpWanted = false;
    ClosestPassM = 0.0f;
    UE_LOG(LogSpacewar, Log, TEXT("Entering %hs (%016llx), world kind %d."), System.name.c_str(), Seed, static_cast<int32>(System.world));
}

void ASwShipPawn::DressSystem()
{
    const FVector ToSun = -SunTurn.GetForwardVector();
    Sun->SetRelativeRotation(SunTurn);
    Sun->SetLightColor(FMath::Lerp(ToColor(System.star.color), FLinearColor::White, System.seed == HomeSystemSeed() ? 0.0f : 0.3f)); // the eye gets used to most of a star's colour
    Sun->SetLightSourceAngle(FMath::Clamp(static_cast<float>(System.star.discDegrees), 0.3f, 3.0f));
    const double Wide = System.star.discDegrees / 0.53;
    SunDisc->SetRelativeLocation(ToSun * 4.0e9);
    SunDisc->SetRelativeScale3D(FVector(HomeSunScale * Wide));
    if (SunLook)
    {
        SunLook->SetVectorParameterValue(TEXT("Tint"), ToColor(System.star.color));
        SunLook->SetScalarParameterValue(TEXT("Glare"), static_cast<float>(FMath::Clamp(900.0 * System.star.brightness / (Wide * Wide), 60.0, 2500.0)));
    }
    WreckView->SetSun(ToSun);
    WeaponView->SetSun(ToSun);
    WreckView->Reset();
    WeaponView->Reset();
    // The Plumb: a heavier one tears from farther out, and looks it.
    const PlumbField& Plumb = System.site.plumb;
    const double Size = Plumb.lossRadiusMeters / 600.0;
    for (int32 i = 0; i < PlumbShells.Num(); ++i)
    {
        PlumbShells[i]->SetRelativeLocation(FVector(Plumb.positionMeters.x, Plumb.positionMeters.y, Plumb.positionMeters.z) * 100.0);
        PlumbShells[i]->SetRelativeScale3D(FVector((i == 0 ? 60.0 : 620.0) * Size));
    }
    JumpView->SetStars(Stars);
}

void ASwShipPawn::StepPassage(float DeltaTime)
{
    Arrived += DeltaTime;
    if (Passage < 0.0f)
    {
        if (Sim->Jump().bGone)
        {
            // Gone: everything outside disappears behind the light of the passage.
            const int32 Chosen = FMath::Clamp(Sim->Jump().destination, 0, 2);
            Destination = Stars[Chosen].seed;
            TintFrom = ToColor(System.star.color);
            TintTo = ToColor(Stars[Chosen].color);
            Passage = 0.0f;
            bRepainting = false;
        }
        return;
    }
    Passage += DeltaTime;
    if (!bRepainting && JumpView->Covers() > 0.98f)
    {
        bRepainting = true;
        EnterSystem(Destination, System.seed);
        DressSystem();
        SkyPainter->SetPace(8);
        SkyPainter->Begin(System.seed, SkyLook);
        PlanetView->SetWorld(SkyPainter, System);
    }
    // It opens once the new sky and world are finished, however long that takes.
    if (bRepainting && Opening < 0.0f && Passage > ShortestPassage && !SkyPainter->IsPainting())
    {
        Opening = 0.0f;
    }
    if (Opening >= 0.0f)
    {
        Opening += DeltaTime;
        if (Opening >= OpeningSeconds)
        {
            Opening = Passage = -1.0f;
            Arrived = 0.0f;
            Trauma = 0.8f;
            Rumble.Pulse(1.0f, 0.7f, 0.9f);
            Play(TEXT("S_JumpArrive"), 0.8f);
            if (!FApp::IsUnattended())
            {
                USwPilotSettings* Settings = USwPilotSettings::Get();
                Settings->LastSystem = FString::Printf(TEXT("%016llx %016llx"), System.seed, CameFrom);
                Settings->SaveConfig();
            }
        }
    }
}

void ASwShipPawn::UpdateJumpView(float DeltaTime)
{
    const JumpStatus& Jump = Sim->Jump();
    USwJumpView::FState State;
    State.Aimed = Passage < 0.0f ? Jump.aimed : -1;
    State.Spool01 = Jump.bSpooling || (Jump.bGone && Passage < 0.0f) ? static_cast<float>(Jump.spool01) : 0.0f;
    State.Passage = Passage;
    State.Leaving01 = FMath::Clamp(Opening / OpeningSeconds, 0.0f, 1.0f);
    State.Arrived = Arrived;
    State.From = Passage < 0.0f ? ToColor(System.star.color) : TintFrom;
    State.To = Passage < 0.0f && Jump.aimed >= 0 ? ToColor(Stars[FMath::Clamp(Jump.aimed, 0, 2)].color) : TintTo;
    State.bInside = View != ESwView::Chase;
    JumpView->Update(State, DeltaTime);
    // Near things stay away until the arrival flash covers their return. The sky shows as soon as the passage opens.
    const bool bHideNear = Passage >= 0.0f;
    const bool bHideSky = bHideNear && JumpView->Covers() > 0.98f;
    if (bHideNear != bNearHidden)
    {
        bNearHidden = bHideNear;
        for (USceneComponent* Root : {SiteRoot.Get(), NearRoot.Get()}) { Root->SetHiddenInGame(bHideNear, true); }
    }
    if (bHideSky != bSkyHidden)
    {
        bSkyHidden = bHideSky;
        SkyRoot->SetHiddenInGame(bHideSky, true);
    }
}

void ASwShipPawn::ApplySettings()
{
    if (Sim) { Sim->SetDifficulty(static_cast<Difficulty>(FMath::Clamp(USwPilotSettings::Get()->Difficulty, 0, 2))); }
}

FString ASwShipPawn::AimedStarName() const
{
    const int32 Aimed = Sim ? Sim->Jump().aimed : -1;
    return Aimed >= 0 && Aimed < 3 ? FString(UTF8_TO_TCHAR(MakeStarSystem(Stars[Aimed].seed).name.c_str())) : FString();
}

FVector ASwShipPawn::StarPoint(int32 Index) const
{
    const Vec3d& D = Stars[FMath::Clamp(Index, 0, 2)].direction;
    return ShipInSite.GetRotation().UnrotateVector(FVector(D.x, D.y, D.z)) * 1.0e6;
}

void ASwShipPawn::GoToSystemForTest(FString SeedHex)
{
    EnterSystem(FCString::Strtoui64(*SeedHex, nullptr, 16), System.seed);
    DressSystem();
    SkyPainter->SetHurry(true);
    SkyPainter->Begin(System.seed, SkyLook);
    PlanetView->SetWorld(SkyPainter, System);
}

FString ASwShipPawn::NeighbourSeed(int32 Index) const { return FString::Printf(TEXT("%016llx"), Stars[FMath::Clamp(Index, 0, 2)].seed); }

void ASwShipPawn::FaceStarForTest(int32 Index)
{
    const Vec3d& D = Stars[FMath::Clamp(Index, 0, 2)].direction;
    const FQuat Turn = FRotationMatrix::MakeFromXZ(FVector(D.x, D.y, D.z), FVector::UpVector).ToQuat();
    Sim->MutablePlayer().body.orientation = {Turn.W, Turn.X, Turn.Y, Turn.Z};
}
