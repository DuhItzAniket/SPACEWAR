// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
#include "Site/SwJumpView.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Spacewar.h"

using namespace SpacewarCore;

// A named space, because several files of this module are compiled as one.
namespace Jump
{
constexpr double Cm = 100.0;
constexpr float TunnelMetres = 600.0f;
constexpr float AmbientMetres = 720.0f;      // just behind the tunnel, only there for the sky light
constexpr float VeilMetres = 500.0f;
constexpr double StarMetres = 5.5e7;         // in front of the painted sky, behind the planet
constexpr double StarHalfAngle = 4.0;        // degrees of sky covered by one star's glow
// See-through things are drawn in this order: stars, then the planet (-20), then the tunnel over both, the
// ship's flames (0) over the tunnel, and last the veil with the flash.
constexpr int32 StarOrder = -30;
constexpr int32 TunnelOrder = -10;
constexpr int32 VeilOrder = 60;
constexpr float SealedAbove = 0.98f;         // the ship pawn hides the sky while Covers() is above this
constexpr float OpensAt = 0.12f;             // share of the last seconds after which the new sky shows through
constexpr float DustSeconds = 3.2f;          // the wave of dust after arriving
constexpr float SweepSeconds = 1.15f;        // one band of light passing along the hull

float Smooth(float Low, float High, float V) { return FMath::SmoothStep(Low, High, V); }

FLinearColor Mixed(const FLinearColor& A, const FLinearColor& B, float T)
{
    return FLinearColor(FMath::Lerp(A.R, B.R, T), FMath::Lerp(A.G, B.G, T), FMath::Lerp(A.B, B.B, T));
}

// A little deeper than the star itself: that is what makes white paint look lit by this star and no other.
FLinearColor Deep(const FLinearColor& C)
{
    return FLinearColor(C.R * (0.55f + 0.45f * C.R), C.G * (0.55f + 0.45f * C.G), C.B * (0.55f + 0.45f * C.B));
}

// Repeatable numbers between 0 and 1.
float Dice(float V)
{
    const float S = FMath::Sin(V * 12.9898f + 4.1f) * 43758.547f;
    return S - FMath::FloorToFloat(S);
}
} // namespace Jump

void USwJumpView::AddPart(EPart Part, const TCHAR* MeshPath, const TCHAR* MaterialPath, USceneComponent* Parent, int32 Order)
{
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
    if (!Mesh || !Material)
    {
        // The game goes on without this part of the jump.
        UE_LOG(LogSpacewar, Warning, TEXT("Jump effects: missing %s."), !Mesh ? MeshPath : MaterialPath);
        return;
    }
    UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Material, this);
    UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(GetOwner());
    Component->SetStaticMesh(Mesh);
    Component->SetMaterial(0, Look);
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetupAttachment(Parent);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetCastShadow(false);
    Component->bAffectDistanceFieldLighting = false;
    Component->bAffectDynamicIndirectLighting = false;
    Component->bReceivesDecals = false;
    Component->SetTranslucentSortPriority(Order);
    Component->SetVisibility(false);
    Component->RegisterComponent();
    Parts[Part] = Component;
    Looks[Part] = Look;
}

void USwJumpView::Build(USceneComponent* ShipRoot, USceneComponent* SkyRoot)
{
    Parts.Init(nullptr, PartCount);
    Looks.Init(nullptr, PartCount);
    const TCHAR* Ball = TEXT("/Game/Kestrel/Meshes/SM_Glow.SM_Glow");
    AddPart(PartAmbient, Ball, TEXT("/Game/Kestrel/Materials/M_JumpAmbient.M_JumpAmbient"), ShipRoot, 0);
    AddPart(PartTunnel, Ball, TEXT("/Game/Kestrel/Materials/M_JumpTunnel.M_JumpTunnel"), ShipRoot, Jump::TunnelOrder);
    AddPart(PartVeil, Ball, TEXT("/Game/Kestrel/Materials/M_JumpVeil.M_JumpVeil"), ShipRoot, Jump::VeilOrder);
    const float Sizes[] = {Jump::AmbientMetres, Jump::TunnelMetres, Jump::VeilMetres};
    for (int32 i = PartAmbient; i <= PartVeil; ++i)
    {
        if (Parts[i])
        {
            Parts[i]->SetRelativeScale3D(FVector(Sizes[i]));   // modelled with a radius of one metre
            Looks[i]->SetScalarParameterValue(TEXT("Reach"), Sizes[i]);
        }
    }
    for (int32 i = 0; i < 3; ++i)
    {
        AddPart(static_cast<EPart>(PartStar + i), TEXT("/Game/Kestrel/Meshes/SM_Puff.SM_Puff"), TEXT("/Game/Kestrel/Materials/M_JumpStar.M_JumpStar"), SkyRoot, Jump::StarOrder);
    }
    for (int32 i = 0; i < 2; ++i)
    {
        UPointLightComponent* Lamp = NewObject<UPointLightComponent>(GetOwner());
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetupAttachment(ShipRoot);
        Lamp->IntensityUnits = ELightUnits::Candelas;
        Lamp->SetIntensity(0.0f);
        Lamp->SetCastShadows(false);
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        Lamps.Add(Lamp);
    }
}

void USwJumpView::SetStars(const std::array<StarNeighbour, 3>& Stars)
{
    for (int32 i = 0; i < 3; ++i)
    {
        const StarNeighbour& Star = Stars[i];
        StarTint[i] = FLinearColor(static_cast<float>(Star.color.x), static_cast<float>(Star.color.y), static_cast<float>(Star.color.z));
        StarShown[i] = 0.0f;
        const int32 Part = PartStar + i;
        if (!Parts.IsValidIndex(Part) || !Parts[Part])
        {
            continue;
        }
        const FVector Way = FVector(Star.direction.x, Star.direction.y, Star.direction.z).GetSafeNormal();
        const double Width = 2.0 * Jump::StarMetres * FMath::Tan(FMath::DegreesToRadians(Jump::StarHalfAngle)); // the quad is one metre wide
        Parts[Part]->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromX(-Way).ToQuat(), Way * (Jump::StarMetres * Jump::Cm), FVector(Width)));
        Looks[Part]->SetVectorParameterValue(TEXT("Tint"), StarTint[i]);
    }
    bHaveStars = true;
}

void USwJumpView::ShowPart(int32 Part, bool bShow)
{
    if (Parts[Part] && Parts[Part]->GetVisibleFlag() != bShow)
    {
        Parts[Part]->SetVisibility(bShow);
    }
}

void USwJumpView::UpdateStars(const FState& State, float DeltaTime)
{
    const bool bShow = bHaveStars && (State.Passage < 0.0f || Cover <= Jump::SealedAbove);
    for (int32 i = 0; i < 3; ++i)
    {
        const int32 Part = PartStar + i;
        ShowPart(Part, bShow);
        if (!bShow || !Looks[Part])
        {
            continue;
        }
        StarShown[i] = FMath::FInterpTo(StarShown[i], State.Aimed == i ? 1.0f : 0.0f, DeltaTime, 4.0f);
        const float Breath = 0.5f + 0.5f * FMath::Sin(Clock * UE_TWO_PI / 2.4f);
        float Glow = 1.0f + StarShown[i] * (0.55f + 0.75f * Breath);
        // While the drive winds up, the star ahead swells and the other two sink away with the rest of the sky.
        Glow *= FMath::Lerp(1.0f, FMath::Lerp(0.15f, 2.2f, StarShown[i]), State.Spool01 * State.Spool01);
        Looks[Part]->SetScalarParameterValue(TEXT("Glow"), Glow);
    }
}

void USwJumpView::UpdateLamps(const FState& State, float Flash, float Mix)
{
    if (Lamps.Num() < 2)
    {
        return;
    }
    const bool bPassage = State.Passage >= 0.0f;
    const float Dusty = State.Arrived < Jump::DustSeconds ? FMath::Exp(-State.Arrived * 1.6f) : 0.0f;
    const float Wind = bPassage ? 0.0f : State.Spool01 * State.Spool01 * State.Spool01;
    const bool bOn = bPassage || Wind > 0.001f || Flash > 0.002f || Dusty > 0.02f;
    const float Shrink = bPassage ? 1.0f - 0.75f * State.Leaving01 : 0.0f;
    const float Flutter = 0.80f + 0.26f * FMath::PerlinNoise1D(Clock * 3.1f) + 0.12f * FMath::PerlinNoise1D(Clock * 9.7f + 40.0f);

    // The lamp ahead. In the cockpit it sits right outside the windows and reaches no further than the flight
    // deck, because without shadows it would otherwise shine through the walls of every room.
    FVector Ahead = bPassage ? FVector(150.0, 0.0, 42.0) : FVector(FMath::Lerp(74.0, 110.0, Flash), 0.0, 6.0 + 30.0 * Flash);
    float Candela = bPassage ? 110000.0f * Shrink * Flutter : 7000.0f * Wind * Flutter;
    Candela += 420000.0f * Flash + 60000.0f * Dusty;
    float ReachCm = 45000.0f;
    if (State.bInside)
    {
        Ahead = FVector(23.6, 0.0, 5.4);
        Candela = (bPassage ? 120.0f * Shrink * Flutter : 22.0f * Wind * Flutter) + 260.0f * Flash + 30.0f * Dusty;
        ReachCm = 950.0f;
    }
    const FLinearColor Front = bPassage ? Jump::Mixed(State.From, State.To, Mix) : Wind > 0.0f ? StarTint[FMath::Clamp(State.Aimed, 0, 2)] : State.To;
    Lamps[0]->SetRelativeLocation(Ahead * Jump::Cm);
    Lamps[0]->SetAttenuationRadius(ReachCm);
    Lamps[0]->SetLightColor(Jump::Deep(Front));
    Lamps[0]->SetIntensity(Candela);

    // The second one is a sheet of light going by: from the bow to the stern, each time on another side.
    const float Sweeps = Clock / Jump::SweepSeconds;
    const float Turn = FMath::FloorToFloat(Sweeps);
    const float Part = Sweeps - Turn;
    const float Side = (Jump::Dice(Turn) - 0.5f) * 2.3f;                 // mostly from above, where the camera sees it
    const float Rise = FMath::Sin(Part * UE_PI);
    const FVector Round(0.0, FMath::Sin(Side), FMath::Cos(Side));
    FVector Place = FVector(110.0 - 190.0 * Part, 0.0, 0.0) + Round * 72.0;
    float Strength = 125000.0f * Rise * (0.5f + 0.7f * Jump::Dice(Turn + 17.0f)) * Shrink;
    if (State.bInside)
    {
        Place = FVector(25.0 - 10.0 * Part, 3.4 * Round.Y, 3.2 + 3.6 * FMath::Max(Round.Z, 0.2));
        Strength *= 95.0f / 125000.0f;
        ReachCm = 750.0f;
    }
    const FLinearColor Sheet = Jump::Dice(Turn + 31.0f) < Jump::Smooth(0.25f, 0.75f, Mix) ? State.To : State.From;
    Lamps[1]->SetRelativeLocation(Place * Jump::Cm);
    Lamps[1]->SetAttenuationRadius(ReachCm);
    Lamps[1]->SetLightColor(Jump::Deep(Sheet));
    Lamps[1]->SetIntensity(Strength);

    const bool bShow[2] = {bOn, bPassage && Strength > 0.0f};
    for (int32 i = 0; i < 2; ++i)
    {
        if (Lamps[i]->GetVisibleFlag() != bShow[i]) { Lamps[i]->SetVisibility(bShow[i]); }
    }
}

void USwJumpView::Update(const FState& State, float DeltaTime)
{
    if (Parts.Num() < PartCount)
    {
        return;
    }
    Clock += DeltaTime;
    const bool bPassage = State.Passage >= 0.0f;
    const float Leaving = bPassage ? FMath::Clamp(State.Leaving01, 0.0f, 1.0f) : 0.0f;
    const float Spool = bPassage ? 0.0f : FMath::Clamp(State.Spool01, 0.0f, 1.0f);
    if (bPassage && !bWasInPassage)
    {
        Seed = 50.0f * Jump::Dice(Clock);
        Travel = 0.0f;
    }
    bWasInPassage = bPassage;
    Phase = Spool > 0.0f ? Phase + DeltaTime * (0.5f + 2.6f * Spool * Spool) : 0.0f;
    const float Speed = bPassage ? (900.0f + 1300.0f * Jump::Smooth(0.0f, 2.5f, State.Passage)) * (1.0f - 0.7f * Leaving)
        : State.Arrived < Jump::DustSeconds ? 660.0f * FMath::Exp(-State.Arrived * 1.3f) : 0.0f; // it ends by gliding to a stop
    Travel += DeltaTime * Speed;

    // The new star takes over slowly, however long the passage lasts, and has done so at the end.
    const float Far = bPassage ? 1.0f - FMath::Exp(-State.Passage / 7.0f) : 0.0f;
    const float Mix = FMath::Lerp(Far, 1.0f, Jump::Smooth(0.0f, 0.8f, Leaving));
    const float Grow = bPassage ? FMath::Lerp(0.72f * (1.0f - FMath::Exp(-State.Passage / 10.0f)), 1.0f, Leaving * Leaving) : 0.0f;
    const float Open = Jump::Smooth(Jump::OpensAt, 1.0f, Leaving);

    // The flash: builds in the last instant before leaving, again at the far end, and decays within a second.
    float Flash = 0.22f * Jump::Smooth(0.90f, 1.0f, Spool);
    if (bPassage)
    {
        Flash = FMath::Max(FMath::Exp(-3.4f * FMath::Max(0.0f, State.Passage - 0.10f)), FMath::Pow(Jump::Smooth(0.72f, 1.0f, Leaving), 2.0f));
    }
    else if (State.Arrived < 2.0f)
    {
        Flash = FMath::Max(Flash, FMath::Exp(-5.2f * FMath::Max(0.0f, State.Arrived - 0.05f)));
    }
    const bool bDust = !bPassage && State.Arrived < Jump::DustSeconds;

    Cover = !bPassage ? 0.0f : Leaving < Jump::OpensAt ? 1.0f : 0.998f * (1.0f - Jump::Smooth(Jump::OpensAt, 1.0f, Leaving));
    UpdateStars(State, DeltaTime);
    UpdateLamps(State, Flash, Mix);

    const bool bSealed = Cover > Jump::SealedAbove; // one sky at a time: either the painted one or the stand-in
    const bool bVeil = bPassage || bDust || Spool > 0.001f || Flash > 0.002f;
    ShowPart(PartAmbient, bPassage && bSealed);
    ShowPart(PartTunnel, bPassage);
    ShowPart(PartVeil, bVeil);

    if (bPassage && Looks[PartTunnel])
    {
        // The throat wanders: it straightens out as the far end comes near.
        const float Sway = Jump::Smooth(0.0f, 3.0f, State.Passage) * (1.0f - Leaving) * 0.075f;
        const FVector2D Bend(Sway * (FMath::Sin(Clock * 0.27f + Seed) + 0.45f * FMath::Sin(Clock * 0.61f)), Sway * (0.25f + 0.75f * FMath::Sin(Clock * 0.21f + Seed * 1.7f)));
        UMaterialInstanceDynamic* Look = Looks[PartTunnel];
        Look->SetVectorParameterValue(TEXT("From"), State.From);
        Look->SetVectorParameterValue(TEXT("To"), State.To);
        Look->SetVectorParameterValue(TEXT("Bend"), FLinearColor(static_cast<float>(Bend.X), static_cast<float>(Bend.Y), 0.0f));
        Look->SetScalarParameterValue(TEXT("Travel"), Travel);
        Look->SetScalarParameterValue(TEXT("Age"), State.Passage);
        Look->SetScalarParameterValue(TEXT("Mix"), Mix);
        Look->SetScalarParameterValue(TEXT("Grow"), Grow);
        Look->SetScalarParameterValue(TEXT("Open"), Open);
        Look->SetScalarParameterValue(TEXT("Seed"), Seed);
        Look->SetScalarParameterValue(TEXT("Power"), State.bInside ? 0.8f : 1.0f);
    }
    if (bPassage && bSealed && Looks[PartAmbient])
    {
        UMaterialInstanceDynamic* Look = Looks[PartAmbient];
        Look->SetVectorParameterValue(TEXT("From"), State.From);
        Look->SetVectorParameterValue(TEXT("To"), State.To);
        Look->SetScalarParameterValue(TEXT("Travel"), Travel);
        Look->SetScalarParameterValue(TEXT("Mix"), Mix);
        Look->SetScalarParameterValue(TEXT("Seed"), Seed);
    }
    if (bVeil && Looks[PartVeil])
    {
        UMaterialInstanceDynamic* Look = Looks[PartVeil];
        Look->SetVectorParameterValue(TEXT("From"), State.From);
        Look->SetVectorParameterValue(TEXT("To"), State.To);
        Look->SetVectorParameterValue(TEXT("Aim"), StarTint[FMath::Clamp(State.Aimed, 0, 2)]);
        Look->SetVectorParameterValue(TEXT("FlashTint"), bPassage && Leaving <= 0.0f ? State.From : State.To);
        Look->SetScalarParameterValue(TEXT("Spool"), Spool);
        Look->SetScalarParameterValue(TEXT("Phase"), Phase);
        Look->SetScalarParameterValue(TEXT("Flash"), Flash);
        Look->SetScalarParameterValue(TEXT("Grain"), bPassage ? Jump::Smooth(0.0f, 1.0f, State.Passage) * (1.0f - 0.6f * Leaving) : bDust ? 1.3f * FMath::Exp(-State.Arrived * 1.5f) : 0.0f);
        Look->SetScalarParameterValue(TEXT("Travel"), Travel);
        Look->SetScalarParameterValue(TEXT("Mix"), bPassage ? Mix : 1.0f);
        Look->SetScalarParameterValue(TEXT("Shock"), bDust ? FMath::Max(State.Arrived, 0.001f) : 0.0f);
        Look->SetScalarParameterValue(TEXT("Inside"), State.bInside ? 1.0f : 0.0f);
    }
}
