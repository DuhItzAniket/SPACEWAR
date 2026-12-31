// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarTacticalHudRenderer.h"

#include "Algo/Sort.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Math/RotationMatrix.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCore/CombatSystem.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/ExplorationNarrative.h"
#include "SpacewarCore/ShipSystems.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarUniverseSubsystem.h"

namespace SpacewarTacticalDraw
{

// Vector Glass Avionics palette (docs/VISUAL_STYLE_GUIDE.md).
const FLinearColor kPanelBg(0.014f, 0.026f, 0.042f, 0.80f);
const FLinearColor kMapBackdrop(0.010f, 0.018f, 0.032f, 0.90f);
const FLinearColor kCardBg(0.014f, 0.028f, 0.046f, 0.88f);
const FLinearColor kTeal(0.28f, 0.90f, 0.84f, 1.0f);
const FLinearColor kTealBorder(0.24f, 0.78f, 0.74f, 0.72f);
const FLinearColor kTealDim(0.20f, 0.62f, 0.60f, 0.36f);
const FLinearColor kAmber(0.95f, 0.67f, 0.25f, 1.0f);
const FLinearColor kAmberDim(0.95f, 0.67f, 0.25f, 0.58f);
const FLinearColor kAmberFill(0.95f, 0.67f, 0.25f, 0.16f);
const FLinearColor kAlertRed(1.0f, 0.28f, 0.22f, 1.0f);
const FLinearColor kAlertRedDim(1.0f, 0.28f, 0.22f, 0.45f);
const FLinearColor kCyanLaser(0.45f, 0.94f, 1.0f, 1.0f);
const FLinearColor kTorpedoOrange(1.0f, 0.50f, 0.16f, 1.0f);
const FLinearColor kChalk(0.84f, 0.90f, 0.92f, 0.94f);
const FLinearColor kMutedSlate(0.48f, 0.58f, 0.62f, 0.82f);
const FLinearColor kHabitableZone(0.18f, 0.76f, 0.64f, 0.16f);
const FLinearColor kHabitableBorder(0.22f, 0.82f, 0.70f, 0.42f);
const FLinearColor kFrostLineCol(0.45f, 0.72f, 0.96f, 0.38f);
const FLinearColor kTextShadow(0.0f, 0.0f, 0.0f, 0.78f);

void DrawRectFilled(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
{
    if (!Canvas || Size.X <= 0.0 || Size.Y <= 0.0)
    {
        return;
    }
    FCanvasTileItem Tile(Pos, Size, Color);
    Tile.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Tile);
}

void DrawBox(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, float Thickness, const FLinearColor& Color)
{
    if (!Canvas || Size.X <= 0.0 || Size.Y <= 0.0)
    {
        return;
    }
    FCanvasBoxItem Box(Pos, Size);
    Box.SetColor(Color);
    Box.LineThickness = Thickness;
    Box.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Box);
}

void DrawLineSeg(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float Thickness, const FLinearColor& Color)
{
    if (!Canvas)
    {
        return;
    }
    FCanvasLineItem Line(A, B);
    Line.SetColor(Color);
    Line.LineThickness = Thickness;
    Line.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Line);
}

void DrawDashedLine(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float DashLenPx, float Thickness, const FLinearColor& Color)
{
    const FVector2D Delta = B - A;
    const double TotalLen = Delta.Size();
    if (TotalLen <= 1.0 || DashLenPx <= 1.0f)
    {
        return;
    }
    const FVector2D Dir = Delta / TotalLen;
    double Cursor = 0.0;
    bool bDraw = true;
    while (Cursor < TotalLen)
    {
        const double Next = FMath::Min(TotalLen, Cursor + static_cast<double>(DashLenPx));
        if (bDraw)
        {
            DrawLineSeg(Canvas, A + Dir * Cursor, A + Dir * Next, Thickness, Color);
        }
        Cursor = Next;
        bDraw = !bDraw;
    }
}

void DrawTextLabel(
    UCanvas* Canvas,
    UFont* Font,
    const FString& Text,
    const FVector2D& Pos,
    const FLinearColor& Color,
    float Scale = 1.0f,
    bool bCenterX = false)
{
    if (!Canvas || !Font || Text.IsEmpty())
    {
        return;
    }
    FCanvasTextItem Item(Pos, FText::FromString(Text), Font, Color);
    Item.Scale = FVector2D(Scale, Scale);
    Item.bCentreX = bCenterX;
    Item.EnableShadow(kTextShadow, FVector2D(1.0, 1.0));
    Canvas->DrawItem(Item);
}

FString TruncateWidth(UCanvas* Canvas, UFont* Font, const FString& Text, float MaxWidthPx, float Scale)
{
    if (!Canvas || !Font || Text.IsEmpty() || MaxWidthPx <= 20.0f)
    {
        return Text;
    }
    float W = 0.0f;
    float H = 0.0f;
    Canvas->StrLen(Font, FStringView(Text), W, H);
    if (W * Scale <= MaxWidthPx)
    {
        return Text;
    }
    FString Out = Text;
    while (Out.Len() > 4)
    {
        Out.LeftChopInline(1, EAllowShrinking::No);
        const FString Cand = Out + TEXT("...");
        Canvas->StrLen(Font, FStringView(Cand), W, H);
        if (W * Scale <= MaxWidthPx)
        {
            return Cand;
        }
    }
    return Out;
}

void DrawDiamond(UCanvas* Canvas, const FVector2D& Center, float HalfPx, float Thickness, const FLinearColor& Color)
{
    const FVector2D T(Center.X, Center.Y - HalfPx);
    const FVector2D R(Center.X + HalfPx, Center.Y);
    const FVector2D B(Center.X, Center.Y + HalfPx);
    const FVector2D L(Center.X - HalfPx, Center.Y);
    DrawLineSeg(Canvas, T, R, Thickness, Color);
    DrawLineSeg(Canvas, R, B, Thickness, Color);
    DrawLineSeg(Canvas, B, L, Thickness, Color);
    DrawLineSeg(Canvas, L, T, Thickness, Color);
}

void DrawCircleRing(UCanvas* Canvas, const FVector2D& Center, float RadiusPx, int32 Segments, float Thickness, const FLinearColor& Color)
{
    if (!Canvas || RadiusPx <= 1.0f || Segments < 6)
    {
        return;
    }
    for (int32 i = 0; i < Segments; ++i)
    {
        const double A0 = (static_cast<double>(i) / Segments) * UE_TWO_PI;
        const double A1 = (static_cast<double>(i + 1) / Segments) * UE_TWO_PI;
        DrawLineSeg(
            Canvas,
            FVector2D(Center.X + FMath::Cos(A0) * RadiusPx, Center.Y + FMath::Sin(A0) * RadiusPx),
            FVector2D(Center.X + FMath::Cos(A1) * RadiusPx, Center.Y + FMath::Sin(A1) * RadiusPx),
            Thickness,
            Color);
    }
}

void DrawCornerBrackets(UCanvas* Canvas, const FVector2D& Center, float HalfPx, float CornerPx, float Thickness, const FLinearColor& Color)
{
    DrawLineSeg(Canvas, FVector2D(Center.X - HalfPx, Center.Y - HalfPx), FVector2D(Center.X - HalfPx + CornerPx, Center.Y - HalfPx), Thickness, Color);
    DrawLineSeg(Canvas, FVector2D(Center.X - HalfPx, Center.Y - HalfPx), FVector2D(Center.X - HalfPx, Center.Y - HalfPx + CornerPx), Thickness, Color);

    DrawLineSeg(Canvas, FVector2D(Center.X + HalfPx, Center.Y - HalfPx), FVector2D(Center.X + HalfPx - CornerPx, Center.Y - HalfPx), Thickness, Color);
    DrawLineSeg(Canvas, FVector2D(Center.X + HalfPx, Center.Y - HalfPx), FVector2D(Center.X + HalfPx, Center.Y - HalfPx + CornerPx), Thickness, Color);

    DrawLineSeg(Canvas, FVector2D(Center.X - HalfPx, Center.Y + HalfPx), FVector2D(Center.X - HalfPx + CornerPx, Center.Y + HalfPx), Thickness, Color);
    DrawLineSeg(Canvas, FVector2D(Center.X - HalfPx, Center.Y + HalfPx), FVector2D(Center.X - HalfPx, Center.Y + HalfPx - CornerPx), Thickness, Color);

    DrawLineSeg(Canvas, FVector2D(Center.X + HalfPx, Center.Y + HalfPx), FVector2D(Center.X + HalfPx - CornerPx, Center.Y + HalfPx), Thickness, Color);
    DrawLineSeg(Canvas, FVector2D(Center.X + HalfPx, Center.Y + HalfPx), FVector2D(Center.X + HalfPx, Center.Y + HalfPx - CornerPx), Thickness, Color);
}

void DrawProgradePip(UCanvas* Canvas, UFont* Font, const FVector2D& Center, double SpeedMps)
{
    const float R = 7.5f;
    DrawCircleRing(Canvas, Center, R, 12, 1.6f, kTeal);
    DrawLineSeg(Canvas, Center + FVector2D(-R - 5.0, 0.0), Center + FVector2D(-R, 0.0), 1.6f, kTeal);
    DrawLineSeg(Canvas, Center + FVector2D(R, 0.0), Center + FVector2D(R + 5.0, 0.0), 1.6f, kTeal);
    DrawLineSeg(Canvas, Center + FVector2D(0.0, -R - 5.0), Center + FVector2D(0.0, -R), 1.6f, kTeal);
    DrawRectFilled(Canvas, Center - FVector2D(1.5, 1.5), FVector2D(3.0, 3.0), kTeal);
    DrawTextLabel(Canvas, Font, FString::Printf(TEXT("+V %.0f"), SpeedMps), Center + FVector2D(13.0, -6.0), kTeal, 0.76f);
}

void DrawRetrogradePip(UCanvas* Canvas, UFont* Font, const FVector2D& Center)
{
    const float R = 7.5f;
    DrawCircleRing(Canvas, Center, R, 12, 1.5f, kAmber);
    DrawLineSeg(Canvas, Center + FVector2D(-R * 0.65, -R * 0.65), Center + FVector2D(R * 0.65, R * 0.65), 1.5f, kAmber);
    DrawLineSeg(Canvas, Center + FVector2D(R * 0.65, -R * 0.65), Center + FVector2D(-R * 0.65, R * 0.65), 1.5f, kAmber);
    DrawLineSeg(Canvas, Center + FVector2D(-R - 4.0, 0.0), Center + FVector2D(-R, 0.0), 1.4f, kAmber);
    DrawLineSeg(Canvas, Center + FVector2D(R, 0.0), Center + FVector2D(R + 4.0, 0.0), 1.4f, kAmber);
    DrawLineSeg(Canvas, Center + FVector2D(0.0, -R - 4.0), Center + FVector2D(0.0, -R), 1.4f, kAmber);
    DrawTextLabel(Canvas, Font, TEXT("-V"), Center + FVector2D(12.0, -6.0), kAmber, 0.74f);
}

FLinearColor ShieldChargeColor(double Charge01)
{
    if (Charge01 <= 0.02)
    {
        return FLinearColor(0.45f, 0.20f, 0.18f, 0.45f);
    }
    if (Charge01 < 0.30)
    {
        return kAlertRed;
    }
    if (Charge01 < 0.65)
    {
        return kAmber;
    }
    return kTeal;
}

void DrawShieldQuadrantArcs(
    UCanvas* Canvas,
    UFont* Font,
    const FVector2D& Center,
    float RadiusPx,
    const double Quadrants[4],
    bool bShowLabels)
{
    static constexpr double kQuadCenterDeg[4] = {-90.0, 90.0, 180.0, 0.0};
    static constexpr const TCHAR* kQuadTag[4] = {TEXT("F"), TEXT("A"), TEXT("P"), TEXT("S")};

    const int32 ArcSegs = 10;
    const double HalfSpanDeg = 34.0;

    for (int32 q = 0; q < 4; ++q)
    {
        const double Charge = FMath::Clamp(Quadrants[q], 0.0, 1.0);
        const FLinearColor ArcColor = ShieldChargeColor(Charge);
        const float Thickness = (Charge > 0.02) ? static_cast<float>(1.8 + 2.2 * Charge) : 1.0f;

        const double StartRad = FMath::DegreesToRadians(kQuadCenterDeg[q] - HalfSpanDeg);
        const double EndRad = FMath::DegreesToRadians(kQuadCenterDeg[q] + HalfSpanDeg);

        for (int32 s = 0; s < ArcSegs; ++s)
        {
            const double A0 = FMath::Lerp(StartRad, EndRad, static_cast<double>(s) / ArcSegs);
            const double A1 = FMath::Lerp(StartRad, EndRad, static_cast<double>(s + 1) / ArcSegs);
            DrawLineSeg(
                Canvas,
                FVector2D(Center.X + FMath::Cos(A0) * RadiusPx, Center.Y + FMath::Sin(A0) * RadiusPx),
                FVector2D(Center.X + FMath::Cos(A1) * RadiusPx, Center.Y + FMath::Sin(A1) * RadiusPx),
                1.0f,
                FLinearColor(0.20f, 0.35f, 0.38f, 0.35f));
        }

        if (Charge > 0.01)
        {
            const double ActiveHalf = HalfSpanDeg * Charge;
            const double ActiveStart = FMath::DegreesToRadians(kQuadCenterDeg[q] - ActiveHalf);
            const double ActiveEnd = FMath::DegreesToRadians(kQuadCenterDeg[q] + ActiveHalf);
            for (int32 s = 0; s < ArcSegs; ++s)
            {
                const double A0 = FMath::Lerp(ActiveStart, ActiveEnd, static_cast<double>(s) / ArcSegs);
                const double A1 = FMath::Lerp(ActiveStart, ActiveEnd, static_cast<double>(s + 1) / ArcSegs);
                DrawLineSeg(
                    Canvas,
                    FVector2D(Center.X + FMath::Cos(A0) * RadiusPx, Center.Y + FMath::Sin(A0) * RadiusPx),
                    FVector2D(Center.X + FMath::Cos(A1) * RadiusPx, Center.Y + FMath::Sin(A1) * RadiusPx),
                    Thickness,
                    ArcColor);
            }
        }

        if (bShowLabels && Font)
        {
            const double MidRad = FMath::DegreesToRadians(kQuadCenterDeg[q]);
            const FVector2D LabelPos(
                Center.X + FMath::Cos(MidRad) * (RadiusPx + 9.0f) - 3.0,
                Center.Y + FMath::Sin(MidRad) * (RadiusPx + 9.0f) - 6.0);
            DrawTextLabel(Canvas, Font, kQuadTag[q], LabelPos, ArcColor, 0.72f);
        }
    }

    const float ShipH = RadiusPx * 0.42f;
    const float ShipW = RadiusPx * 0.30f;
    const FVector2D Nose(Center.X, Center.Y - ShipH);
    const FVector2D LeftWing(Center.X - ShipW, Center.Y + ShipH * 0.7f);
    const FVector2D RightWing(Center.X + ShipW, Center.Y + ShipH * 0.7f);
    const FVector2D Tail(Center.X, Center.Y + ShipH * 0.28f);
    DrawLineSeg(Canvas, Nose, LeftWing, 1.5f, kAmber);
    DrawLineSeg(Canvas, Nose, RightWing, 1.5f, kAmber);
    DrawLineSeg(Canvas, LeftWing, Tail, 1.5f, kAmber);
    DrawLineSeg(Canvas, RightWing, Tail, 1.5f, kAmber);
}

FString FormatMetersOrAU(double DistanceMeters)
{
    const double AbsM = FMath::Abs(DistanceMeters);
    if (AbsM >= SpacewarCore::kMetersPerAU * 0.05)
    {
        return FString::Printf(TEXT("%.2f AU"), SpacewarCore::MetersToAU(AbsM));
    }
    if (AbsM >= 10000.0)
    {
        return FString::Printf(TEXT("%.1f km"), AbsM / 1000.0);
    }
    return FString::Printf(TEXT("%.0f m"), AbsM);
}

FString SignalStrengthBars(double Strength)
{
    const int32 Filled = FMath::Clamp(FMath::RoundToInt32(Strength * 2.5), 1, 5);
    FString Out;
    Out.Reserve(5);
    for (int32 i = 0; i < 5; ++i)
    {
        Out.AppendChar(i < Filled ? TEXT('|') : TEXT('.'));
    }
    return Out;
}

FString PlanetArchetypeToLabel(SpacewarCore::PlanetArchetype Archetype)
{
    switch (Archetype)
    {
    case SpacewarCore::PlanetArchetype::Rocky:     return TEXT("ROCKY");
    case SpacewarCore::PlanetArchetype::GasGiant:  return TEXT("GAS GIANT");
    case SpacewarCore::PlanetArchetype::IceGiant:  return TEXT("ICE GIANT");
    case SpacewarCore::PlanetArchetype::Airless:   return TEXT("AIRLESS");
    case SpacewarCore::PlanetArchetype::Frozen:    return TEXT("FROZEN");
    case SpacewarCore::PlanetArchetype::Volcanic:  return TEXT("VOLCANIC");
    case SpacewarCore::PlanetArchetype::Ocean:     return TEXT("OCEAN");
    case SpacewarCore::PlanetArchetype::Anomalous: return TEXT("ANOMALOUS");
    default:                                       return TEXT("WORLD");
    }
}

FString StarClassToLabel(SpacewarCore::SpectralClass Class)
{
    switch (Class)
    {
    case SpacewarCore::SpectralClass::O:           return TEXT("STAR (O)");
    case SpacewarCore::SpectralClass::B:           return TEXT("STAR (B)");
    case SpacewarCore::SpectralClass::A:           return TEXT("STAR (A)");
    case SpacewarCore::SpectralClass::F:           return TEXT("STAR (F)");
    case SpacewarCore::SpectralClass::G:           return TEXT("STAR (G)");
    case SpacewarCore::SpectralClass::K:           return TEXT("STAR (K)");
    case SpacewarCore::SpectralClass::M:           return TEXT("STAR (M)");
    case SpacewarCore::SpectralClass::NeutronStar: return TEXT("NEUTRON STAR");
    case SpacewarCore::SpectralClass::Pulsar:      return TEXT("PULSAR");
    case SpacewarCore::SpectralClass::BlackHole:   return TEXT("BLACK HOLE");
    default:                                       return TEXT("STAR");
    }
}

FVector ComputeBeaconPosAU(const SpacewarCore::StarSystemData& Sys)
{
    const uint64_t EncSeed = SpacewarCore::DeriveSeed(
        Sys.universeSeed.value,
        SpacewarCore::EntityKind::Station,
        Sys.systemId.value,
        Sys.generationVersion,
        SpacewarCore::StreamCategory::Encounter);
    SpacewarCore::PCG32 Rng(EncSeed);
    const double Angle = Rng.NextRangeDouble(0.0, SpacewarCore::kTwoPi);
    const double DistAU = FMath::Max(0.8, Sys.habitableZoneOuterAU * 1.15);
    return FVector(FMath::Cos(Angle) * DistAU, FMath::Sin(Angle) * DistAU, 0.0);
}

FVector2D ProjectSystemAUTo25D(
    const FVector2D& MapCenter,
    float MapRadiusPx,
    double MaxAU,
    double TiltCos,
    double TiltSin,
    const FVector& PosAU,
    FVector2D* OutEclipticFootprint = nullptr)
{
    const double Scale = static_cast<double>(MapRadiusPx) / FMath::Max(0.25, MaxAU);

    const FVector2D Ecliptic(
        MapCenter.X + PosAU.X * Scale,
        MapCenter.Y + PosAU.Y * Scale * TiltCos);
    if (OutEclipticFootprint)
    {
        *OutEclipticFootprint = Ecliptic;
    }

    return FVector2D(Ecliptic.X, Ecliptic.Y - PosAU.Z * Scale * TiltSin);
}

void DrawInclinedCircleAU(
    UCanvas* Canvas,
    const FBox2D& ClipRect,
    const FVector2D& MapCenter,
    float MapRadiusPx,
    double MaxAU,
    double TiltCos,
    double TiltSin,
    double RadiusAU,
    int32 Segments,
    float Thickness,
    const FLinearColor& Color,
    bool bDashed = false)
{
    if (!Canvas || RadiusAU <= 1.0e-4 || Segments < 8)
    {
        return;
    }

    for (int32 s = 0; s < Segments; ++s)
    {
        if (bDashed && (s % 2 == 1))
        {
            continue;
        }
        const double A0 = (static_cast<double>(s) / static_cast<double>(Segments)) * UE_TWO_PI;
        const double A1 = (static_cast<double>(s + 1) / static_cast<double>(Segments)) * UE_TWO_PI;
        const FVector2D P0 = ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(FMath::Cos(A0) * RadiusAU, FMath::Sin(A0) * RadiusAU, 0.0));
        const FVector2D P1 = ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(FMath::Cos(A1) * RadiusAU, FMath::Sin(A1) * RadiusAU, 0.0));
        if (ClipRect.IsInside(P0) && ClipRect.IsInside(P1))
        {
            DrawLineSeg(Canvas, P0, P1, Thickness, Color);
        }
    }
}

FVector2D ClampDirectionToEdge(const FBox2D& SafeRect, const FVector2D& ViewCenter, const FVector2D& Dir2D)
{
    FVector2D SafeDir = Dir2D;
    if (SafeDir.SizeSquared() < 1.0e-5)
    {
        SafeDir = FVector2D(0.0, -1.0);
    }
    SafeDir.Normalize();
    const FVector2D HalfExtents = SafeRect.GetSize() * 0.5;
    const double ScaleX = (FMath::Abs(SafeDir.X) > 1.0e-4) ? (HalfExtents.X / FMath::Abs(SafeDir.X)) : 1.0e9;
    const double ScaleY = (FMath::Abs(SafeDir.Y) > 1.0e-4) ? (HalfExtents.Y / FMath::Abs(SafeDir.Y)) : 1.0e9;
    return ViewCenter + SafeDir * FMath::Min(ScaleX, ScaleY);
}

double ComputeEtaSeconds(const FVector& ShipPosM, const FVector& ShipVelMps, const FVector& TargetPosM)
{
    const FVector ToTarget = TargetPosM - ShipPosM;
    const double DistM = ToTarget.Size();
    if (DistM <= 1.0)
    {
        return 0.0;
    }
    const double ClosingSpeed = FVector::DotProduct(ShipVelMps, ToTarget / DistM);
    if (ClosingSpeed > 0.5)
    {
        return DistM / ClosingSpeed;
    }
    return -1.0;
}

} // namespace SpacewarTacticalDraw

FString FSpacewarTacticalHudRenderer::FormatEtaSeconds(double EtaSeconds)
{
    if (EtaSeconds < 0.0 || !FMath::IsFinite(EtaSeconds))
    {
        return TEXT("--:--");
    }
    if (EtaSeconds < 60.0)
    {
        return FString::Printf(TEXT("%.0fs"), EtaSeconds);
    }
    if (EtaSeconds < 3600.0)
    {
        const int32 Mins = FMath::FloorToInt32(EtaSeconds / 60.0);
        const int32 Secs = FMath::FloorToInt32(FMath::Fmod(EtaSeconds, 60.0));
        return FString::Printf(TEXT("%dm %02ds"), Mins, Secs);
    }
    if (EtaSeconds < 86400.0)
    {
        return FString::Printf(TEXT("%.1fh"), EtaSeconds / 3600.0);
    }
    return FString::Printf(TEXT("%.1fd"), EtaSeconds / 86400.0);
}

TArray<FSpacewarSystemWaypointInfo> FSpacewarTacticalHudRenderer::BuildSystemWaypointCatalog(
    const USpacewarUniverseSubsystem* UniverseSubsystem,
    const ASpacewarShipPawn* PlayerShip,
    float WorldTimeSec)
{
    TArray<FSpacewarSystemWaypointInfo> Out;
    if (!UniverseSubsystem)
    {
        return Out;
    }

    const SpacewarCore::StarSystemData& Sys = UniverseSubsystem->GetActiveSystem();
    const SpacewarCore::OriginShiftFrame& OriginFrame = UniverseSubsystem->GetOriginFrame();
    const double DistCompression = (PlayerShip && PlayerShip->FlightComponent)
        ? PlayerShip->FlightComponent->OrbitalDistanceCompression
        : 1.0e-5;
    const SpacewarCore::ScaleModel Scale{DistCompression, 1.0e-3};

    FVector ShipPosM = FVector::ZeroVector;
    FVector ShipVelMps = FVector::ZeroVector;
    if (PlayerShip && PlayerShip->FlightComponent)
    {
        const SpacewarCore::FlightState& FS = PlayerShip->FlightComponent->GetFlightState();
        ShipPosM = FVector(FS.position.value.x, FS.position.value.y, FS.position.value.z);
        ShipVelMps = FVector(FS.velocityMps.x, FS.velocityMps.y, FS.velocityMps.z);
    }

    auto FinalizeEntry = [&](FSpacewarSystemWaypointInfo& Info, const SpacewarCore::SystemCoordMeters& SysPos)
    {
        Info.WaypointIndex = Out.Num();
        Info.SystemPosMeters = FVector(SysPos.value.x, SysPos.value.y, SysPos.value.z);
        const SpacewarCore::UnrealRenderCoordCm Cm = OriginFrame.SystemToUnrealCm(SysPos, Scale);
        Info.WorldPosCm = FVector(Cm.value.x, Cm.value.y, Cm.value.z);
        Info.DistanceFromShipMeters = FVector::Dist(ShipPosM, Info.SystemPosMeters);
        Info.EtaSeconds = SpacewarTacticalDraw::ComputeEtaSeconds(ShipPosM, ShipVelMps, Info.SystemPosMeters);
        Out.Add(MoveTemp(Info));
    };

    // 1. Planets (matching ASpacewarStarSystemActor t=0 world positions for exact 3D chevron alignment)
    (void)WorldTimeSec;
    for (const SpacewarCore::PlanetData& P : Sys.planets)
    {
        if (P.destroyed)
        {
            continue;
        }
        const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, 0.0);
        FSpacewarSystemWaypointInfo Info;
        Info.Name = UTF8_TO_TCHAR(P.name.c_str());
        Info.CategoryLabel = SpacewarTacticalDraw::PlanetArchetypeToLabel(P.archetype);
        Info.SemiMajorAxisAU = P.orbit.semiMajorAxisAU;
        Info.MassValue = P.massEarth;
        Info.MassUnit = TEXT("M_E");
        Info.TemperatureK = P.equilibriumTempK;
        Info.bHasAtmosphere = P.atmosphere.hasAtmosphere;
        Info.AtmosphereAtm = P.atmosphere.surfacePressureAtm;
        Info.bHasRings = P.rings.hasRings;
        FinalizeEntry(Info, PosM);
    }

    // 2. Companion stars (e.g. Dorvi-293 B Pulsar)
    for (size_t s = 1; s < Sys.stars.size(); ++s)
    {
        const SpacewarCore::StarData& CS = Sys.stars[s];
        const SpacewarCore::SystemCoordMeters PosM{{CS.localPositionMeters.x, CS.localPositionMeters.y, CS.localPositionMeters.z}};
        FSpacewarSystemWaypointInfo Info;
        Info.Name = UTF8_TO_TCHAR(CS.name.c_str());
        Info.CategoryLabel = SpacewarTacticalDraw::StarClassToLabel(CS.spectralClass);
        Info.SemiMajorAxisAU = SpacewarCore::MetersToAU(CS.localPositionMeters.Length());
        Info.MassValue = CS.massSolar;
        Info.MassUnit = TEXT("M_SOL");
        Info.TemperatureK = CS.temperatureK;
        FinalizeEntry(Info, PosM);
    }

    // 3. Tidal Lattice Beacon
    if (Sys.hasLatticeBeacon)
    {
        const FVector BeaconAU = SpacewarTacticalDraw::ComputeBeaconPosAU(Sys);
        const SpacewarCore::SystemCoordMeters BeaconM{{
            SpacewarCore::AUToMeters(BeaconAU.X),
            SpacewarCore::AUToMeters(BeaconAU.Y),
            0.0
        }};
        FSpacewarSystemWaypointInfo Info;
        Info.Name = FString::Printf(TEXT("%s Tidal Lattice Beacon"), UTF8_TO_TCHAR(Sys.name.c_str()));
        Info.CategoryLabel = TEXT("LATTICE BEACON");
        Info.SemiMajorAxisAU = BeaconAU.Size();
        Info.MassUnit = TEXT("-");
        Info.TemperatureK = 295.0;
        Info.bIsBeacon = true;
        Info.bBeaconActivated = Sys.beaconActivated;
        FinalizeEntry(Info, BeaconM);
    }

    // 4. Primary Star
    if (!Sys.stars.empty())
    {
        const SpacewarCore::StarData& Primary = Sys.stars[0];
        const SpacewarCore::SystemCoordMeters PosM{{Primary.localPositionMeters.x, Primary.localPositionMeters.y, Primary.localPositionMeters.z}};
        FSpacewarSystemWaypointInfo Info;
        Info.Name = UTF8_TO_TCHAR(Primary.name.c_str());
        Info.CategoryLabel = SpacewarTacticalDraw::StarClassToLabel(Primary.spectralClass);
        Info.SemiMajorAxisAU = 0.0;
        Info.MassValue = Primary.massSolar;
        Info.MassUnit = TEXT("M_SOL");
        Info.TemperatureK = Primary.temperatureK;
        FinalizeEntry(Info, PosM);
    }

    return Out;
}

bool FSpacewarTacticalHudRenderer::ResolveSelectedWaypoint(
    const USpacewarUniverseSubsystem* UniverseSubsystem,
    const ASpacewarShipPawn* PlayerShip,
    int32 SelectedWaypointIndex,
    FSpacewarSystemWaypointInfo& OutWaypoint,
    float WorldTimeSec)
{
    if (SelectedWaypointIndex < 0)
    {
        return false;
    }
    const TArray<FSpacewarSystemWaypointInfo> Catalog = BuildSystemWaypointCatalog(UniverseSubsystem, PlayerShip, WorldTimeSec);
    if (!Catalog.IsValidIndex(SelectedWaypointIndex))
    {
        return false;
    }
    OutWaypoint = Catalog[SelectedWaypointIndex];
    return true;
}

int32 FSpacewarTacticalHudRenderer::CycleSystemWaypoint(
    const USpacewarUniverseSubsystem* UniverseSubsystem,
    int32 CurrentIndex,
    int32 Delta)
{
    const TArray<FSpacewarSystemWaypointInfo> Catalog = BuildSystemWaypointCatalog(UniverseSubsystem, nullptr, 0.0f);
    const int32 Count = Catalog.Num();
    if (Count <= 0)
    {
        return INDEX_NONE;
    }
    if (CurrentIndex < 0 || CurrentIndex >= Count)
    {
        return (Delta >= 0) ? 0 : (Count - 1);
    }
    return ((CurrentIndex + Delta) % Count + Count) % Count;
}

FVector FSpacewarTacticalHudRenderer::ComputeLeadWorldPositionCm(
    const ASpacewarShipPawn* PlayerShip,
    const ASpacewarEnemyShipActor* TargetEnemy,
    int32 ActiveWeaponSlot)
{
    if (!PlayerShip || !TargetEnemy)
    {
        return TargetEnemy ? TargetEnemy->GetWorldLocationCm() : FVector::ZeroVector;
    }

    double MuzzleSpeedMps = 2200.0;
    if (PlayerShip->CombatComponent)
    {
        const auto& Weapons = PlayerShip->CombatComponent->GetVessel().weapons;
        if (ActiveWeaponSlot >= 0 && static_cast<size_t>(ActiveWeaponSlot) < Weapons.size())
        {
            MuzzleSpeedMps = FMath::Max(1.0, Weapons[static_cast<size_t>(ActiveWeaponSlot)].spec.muzzleSpeedMps);
        }
    }

    const FVector ShipLocCm = PlayerShip->GetActorLocation();
    const FVector EnemyLocCm = TargetEnemy->GetWorldLocationCm();
    const SpacewarCore::Vec3d ShipVel = PlayerShip->FlightComponent
        ? PlayerShip->FlightComponent->GetFlightState().velocityMps
        : SpacewarCore::Vec3d{0.0, 0.0, 0.0};
    const FVector EnemyVelF = TargetEnemy->GetVelocityMps();

    const SpacewarCore::Vec3d LeadMeters = SpacewarCore::CombatSimulator::ComputeLeadPoint(
        {{ShipLocCm.X / 100.0, ShipLocCm.Y / 100.0, ShipLocCm.Z / 100.0}},
        ShipVel,
        {{EnemyLocCm.X / 100.0, EnemyLocCm.Y / 100.0, EnemyLocCm.Z / 100.0}},
        {EnemyVelF.X, EnemyVelF.Y, EnemyVelF.Z},
        MuzzleSpeedMps);

    return FVector(LeadMeters.x * 100.0, LeadMeters.y * 100.0, LeadMeters.z * 100.0);
}

bool FSpacewarTacticalHudRenderer::ShouldShowActOneDecisionBanner(
    const ASpacewarShipPawn* PlayerShip,
    const USpacewarUniverseSubsystem* UniverseSubsystem,
    FString& OutRecordedDecision)
{
    OutRecordedDecision.Empty();

    if (UniverseSubsystem)
    {
        const auto& Flags = UniverseSubsystem->GetArchive().missionFlags;
        const auto It = Flags.find("act1_beacon_choice");
        if (It != Flags.end() && !It->second.empty())
        {
            OutRecordedDecision = UTF8_TO_TCHAR(It->second.c_str());
            return false;
        }
    }

    if (!PlayerShip || !PlayerShip->ExplorationComponent)
    {
        return false;
    }

    const SpacewarCore::ExplorationManager& Expl =
        const_cast<USpacewarExplorationComponent*>(PlayerShip->ExplorationComponent.Get())->GetMutableExploration();
    const SpacewarCore::SignalSignature* Beacon = Expl.FindSignalByNameContains("Tidal Lattice Beacon");
    if (!Beacon)
    {
        return false;
    }

    return (Beacon->state == SpacewarCore::DiscoveryState::Scanned ||
            Beacon->state == SpacewarCore::DiscoveryState::PlayerModified);
}

void FSpacewarTacticalHudRenderer::DrawCockpitFlightInstruments(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    APlayerController* PlayerController,
    ASpacewarShipPawn* PlayerShip,
    USpacewarUniverseSubsystem* UniverseSubsystem,
    const FSpacewarSystemMapViewState& MapViewState,
    float WorldTimeSec)
{
    if (!Canvas || !PlayerShip)
    {
        return;
    }

    if (PlayerShip->InteriorComponent &&
        PlayerShip->InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior)
    {
        return;
    }

    UFont* EffectiveFont = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
    const FVector2D ViewMin = ViewportBounds.Min;
    const FVector2D ViewSize = ViewportBounds.GetSize();
    const FVector2D ViewCenter = ViewMin + ViewSize * 0.5;
    const FBox2D SafeScreenRect(ViewMin + FVector2D(42.0, 42.0), ViewMin + ViewSize - FVector2D(42.0, 42.0));

    const bool bFirstPerson = (PlayerShip->GetCameraMode() == ESpacewarCameraMode::FirstPersonCockpit);
    const FRotator ShipRot = PlayerShip->GetActorRotation();
    const double PitchDeg = ShipRot.Pitch;
    const double RollDeg = ShipRot.Roll;
    const double HeadingDeg = FRotator::ClampAxis(ShipRot.Yaw);
    const bool bAssistOn = PlayerShip->FlightComponent ? PlayerShip->FlightComponent->IsFlightAssistEnabled() : true;

    // 1. 1P Cockpit Attitude Pitch Ladder & Roll Indicator Arc
    if (bFirstPerson)
    {
        const double RollRad = FMath::DegreesToRadians(-RollDeg);
        const FVector2D RightAxis(FMath::Cos(RollRad), FMath::Sin(RollRad));
        const FVector2D DownAxis(-FMath::Sin(RollRad), FMath::Cos(RollRad));

        const double PixelsPerDeg = 4.4;
        const double LadderClipHalfH = FMath::Min(122.0, ViewSize.Y * 0.18);

        for (int32 Deg = -60; Deg <= 60; Deg += 10)
        {
            const double OffsetPx = (PitchDeg - static_cast<double>(Deg)) * PixelsPerDeg;
            if (FMath::Abs(OffsetPx) > LadderClipHalfH)
            {
                continue;
            }

            const bool bHorizon = (Deg == 0);
            const bool bPositive = (Deg > 0);
            const double InnerGap = bHorizon ? 26.0 : 34.0;
            const double OuterHalf = bHorizon ? 96.0 : 68.0;
            const double TickDir = bPositive ? 1.0 : -1.0;

            const FVector2D RungCenter = ViewCenter + DownAxis * OffsetPx;
            const FVector2D LeftInner = RungCenter - RightAxis * InnerGap;
            const FVector2D LeftOuter = RungCenter - RightAxis * OuterHalf;
            const FVector2D RightInner = RungCenter + RightAxis * InnerGap;
            const FVector2D RightOuter = RungCenter + RightAxis * OuterHalf;

            const FLinearColor RungCol = bHorizon
                ? FLinearColor(0.28f, 0.90f, 0.84f, 0.78f)
                : (bPositive ? FLinearColor(0.28f, 0.90f, 0.84f, 0.56f) : FLinearColor(0.95f, 0.67f, 0.25f, 0.56f));
            const float Thick = bHorizon ? 1.6f : 1.25f;

            if (Deg >= 0)
            {
                SpacewarTacticalDraw::DrawLineSeg(Canvas, LeftOuter, LeftInner, Thick, RungCol);
                SpacewarTacticalDraw::DrawLineSeg(Canvas, RightInner, RightOuter, Thick, RungCol);
            }
            else
            {
                SpacewarTacticalDraw::DrawDashedLine(Canvas, LeftOuter, LeftInner, 6.0f, Thick, RungCol);
                SpacewarTacticalDraw::DrawDashedLine(Canvas, RightInner, RightOuter, 6.0f, Thick, RungCol);
            }

            if (!bHorizon)
            {
                const double TickLen = 6.0;
                SpacewarTacticalDraw::DrawLineSeg(Canvas, LeftOuter, LeftOuter + DownAxis * (TickDir * TickLen), Thick, RungCol);
                SpacewarTacticalDraw::DrawLineSeg(Canvas, RightOuter, RightOuter + DownAxis * (TickDir * TickLen), Thick, RungCol);

                const FString DegTag = FString::Printf(TEXT("%+d"), Deg);
                SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, DegTag, RightOuter + RightAxis * 8.0 + FVector2D(0.0, -5.0), RungCol, 0.72f);
            }
        }

        // Top Roll Indicator Arc (-60..+60 deg around zenith -90 deg)
        const double ArcRadius = FMath::Clamp(ViewSize.Y * 0.22, 130.0, 195.0);
        const int32 ArcSegs = 24;
        for (int32 s = 0; s < ArcSegs; ++s)
        {
            const double D0 = FMath::Lerp(-60.0, 60.0, static_cast<double>(s) / ArcSegs);
            const double D1 = FMath::Lerp(-60.0, 60.0, static_cast<double>(s + 1) / ArcSegs);
            const double R0 = FMath::DegreesToRadians(-90.0 + D0);
            const double R1 = FMath::DegreesToRadians(-90.0 + D1);
            SpacewarTacticalDraw::DrawLineSeg(
                Canvas,
                ViewCenter + FVector2D(FMath::Cos(R0) * ArcRadius, FMath::Sin(R0) * ArcRadius),
                ViewCenter + FVector2D(FMath::Cos(R1) * ArcRadius, FMath::Sin(R1) * ArcRadius),
                1.1f,
                FLinearColor(0.28f, 0.90f, 0.84f, 0.45f));
        }

        static constexpr double kRollTicks[9] = {-60.0, -45.0, -30.0, -15.0, 0.0, 15.0, 30.0, 45.0, 60.0};
        for (double TickDeg : kRollTicks)
        {
            const double Rad = FMath::DegreesToRadians(-90.0 + TickDeg);
            const FVector2D Radial(FMath::Cos(Rad), FMath::Sin(Rad));
            const double Len = (FMath::IsNearlyZero(TickDeg) || FMath::IsNearlyEqual(FMath::Abs(TickDeg), 30.0)) ? 8.0 : 5.0;
            SpacewarTacticalDraw::DrawLineSeg(
                Canvas,
                ViewCenter + Radial * ArcRadius,
                ViewCenter + Radial * (ArcRadius + Len),
                1.2f,
                FMath::IsNearlyZero(TickDeg) ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kTeal);
        }

        // Live roll pointer chevron
        const double ClampedRoll = FMath::Clamp(RollDeg, -60.0, 60.0);
        const double PtrRad = FMath::DegreesToRadians(-90.0 + ClampedRoll);
        const FVector2D PtrRadial(FMath::Cos(PtrRad), FMath::Sin(PtrRad));
        const FVector2D PtrTang(-PtrRadial.Y, PtrRadial.X);
        const FVector2D PtrTip = ViewCenter + PtrRadial * (ArcRadius - 2.0);
        const FVector2D PtrBaseL = ViewCenter + PtrRadial * (ArcRadius - 11.0) - PtrTang * 5.5;
        const FVector2D PtrBaseR = ViewCenter + PtrRadial * (ArcRadius - 11.0) + PtrTang * 5.5;
        SpacewarTacticalDraw::DrawLineSeg(Canvas, PtrTip, PtrBaseL, 1.8f, SpacewarTacticalDraw::kAmber);
        SpacewarTacticalDraw::DrawLineSeg(Canvas, PtrTip, PtrBaseR, 1.8f, SpacewarTacticalDraw::kAmber);
        SpacewarTacticalDraw::DrawLineSeg(Canvas, PtrBaseL, PtrBaseR, 1.4f, SpacewarTacticalDraw::kAmber);

        // Compact Heading / Pitch / Roll / Flight Assist strip above roll arc
        const FString AttStr = FString::Printf(
            TEXT("HDG %03.0f  |  PIT %+03.0f  |  ROL %+03.0f  |  %s"),
            HeadingDeg,
            PitchDeg,
            RollDeg,
            bAssistOn ? TEXT("ASSIST: ON") : TEXT("NEWTONIAN (ASSIST OFF)"));
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            AttStr,
            FVector2D(ViewCenter.X, ViewCenter.Y - ArcRadius - 24.0),
            bAssistOn ? SpacewarTacticalDraw::kTeal : SpacewarTacticalDraw::kAmber,
            0.80f,
            true);
    }

    if (!PlayerController)
    {
        return;
    }

    FVector CamLoc = FVector::ZeroVector;
    FRotator CamRot = FRotator::ZeroRotator;
    PlayerController->GetPlayerViewPoint(CamLoc, CamRot);
    const FVector CamFwd = CamRot.Vector();
    const FVector CamRight = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Y);
    const FVector CamUp = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Z);

    // 2. Screen-Projected Prograde (+V) and Retrograde (-V) Newtonian Velocity Pips
    if (PlayerShip->FlightComponent)
    {
        const SpacewarCore::Vec3d VelCore = PlayerShip->FlightComponent->GetFlightState().velocityMps;
        const FVector VelMps(VelCore.x, VelCore.y, VelCore.z);
        const double SpeedMps = VelMps.Size();

        if (SpeedMps >= 1.5)
        {
            const FVector VelDir = VelMps / SpeedMps;
            const FVector ProgradeWorld = CamLoc + VelDir * 100000.0;
            const FVector RetrogradeWorld = CamLoc - VelDir * 100000.0;

            const bool bProFront = (FVector::DotProduct(CamFwd, VelDir) > 0.02);
            FVector2D ProScreen = FVector2D::ZeroVector;
            if (bProFront &&
                PlayerController->ProjectWorldLocationToScreen(ProgradeWorld, ProScreen, true) &&
                ViewportBounds.IsInside(ProScreen))
            {
                SpacewarTacticalDraw::DrawProgradePip(Canvas, EffectiveFont, ProScreen, SpeedMps);
            }
            else if (!bAssistOn || SpeedMps >= 5.0)
            {
                // Edge-clamped drift indicator so pure Newtonian lateral/aft drift stays legible
                const FVector2D EdgeDir(FVector::DotProduct(VelDir, CamRight), -FVector::DotProduct(VelDir, CamUp));
                const FVector2D EdgePos = SpacewarTacticalDraw::ClampDirectionToEdge(SafeScreenRect, ViewCenter, EdgeDir);
                SpacewarTacticalDraw::DrawCircleRing(Canvas, EdgePos, 5.5f, 10, 1.4f, SpacewarTacticalDraw::kTeal);
                SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("+V"), EdgePos + FVector2D(8.0, -6.0), SpacewarTacticalDraw::kTeal, 0.72f);
            }

            const bool bRetroFront = (FVector::DotProduct(CamFwd, -VelDir) > 0.02);
            FVector2D RetroScreen = FVector2D::ZeroVector;
            if (bRetroFront &&
                PlayerController->ProjectWorldLocationToScreen(RetrogradeWorld, RetroScreen, true) &&
                ViewportBounds.IsInside(RetroScreen))
            {
                SpacewarTacticalDraw::DrawRetrogradePip(Canvas, EffectiveFont, RetroScreen);
            }
        }
    }

    // 3. 3D-Projected Waypoint Chevron pointing to selected Star-System Map destination
    FSpacewarSystemWaypointInfo Waypoint;
    if (MapViewState.SelectedWaypointIndex != INDEX_NONE &&
        ResolveSelectedWaypoint(UniverseSubsystem, PlayerShip, MapViewState.SelectedWaypointIndex, Waypoint, WorldTimeSec))
    {
        const FVector ToWptDir = (Waypoint.WorldPosCm - CamLoc).GetSafeNormal();
        const bool bWptInFront = (FVector::DotProduct(CamFwd, ToWptDir) > 0.02);
        const FString DistStr = SpacewarTacticalDraw::FormatMetersOrAU(Waypoint.DistanceFromShipMeters);
        const FString EtaStr = FormatEtaSeconds(Waypoint.EtaSeconds);

        FVector2D WptScreen = FVector2D::ZeroVector;
        const bool bOnScreen = bWptInFront &&
            PlayerController->ProjectWorldLocationToScreen(Waypoint.WorldPosCm, WptScreen, true) &&
            ViewportBounds.IsInside(WptScreen);

        if (bOnScreen)
        {
            SpacewarTacticalDraw::DrawDiamond(Canvas, WptScreen, 12.0f, 1.7f, SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawDiamond(Canvas, WptScreen, 7.0f, 1.2f, SpacewarTacticalDraw::kTeal);
            // Downward chevron above waypoint diamond
            const FVector2D ChevTip = WptScreen + FVector2D(0.0, -16.0);
            SpacewarTacticalDraw::DrawLineSeg(Canvas, ChevTip, ChevTip + FVector2D(-6.0, -6.0), 1.6f, SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawLineSeg(Canvas, ChevTip, ChevTip + FVector2D(6.0, -6.0), 1.6f, SpacewarTacticalDraw::kAmber);

            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                FString::Printf(TEXT("WPT // %s"), *Waypoint.Name),
                WptScreen + FVector2D(16.0, -14.0),
                SpacewarTacticalDraw::kAmber,
                0.82f);
            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                FString::Printf(TEXT("%s  |  ETA %s"), *DistStr, *EtaStr),
                WptScreen + FVector2D(16.0, 0.0),
                SpacewarTacticalDraw::kTeal,
                0.78f);
        }
        else
        {
            FVector2D EdgeDir(FVector::DotProduct(ToWptDir, CamRight), -FVector::DotProduct(ToWptDir, CamUp));
            if (EdgeDir.SizeSquared() < 1.0e-5)
            {
                EdgeDir = FVector2D(0.0, -1.0);
            }
            EdgeDir.Normalize();
            const FVector2D EdgePos = SpacewarTacticalDraw::ClampDirectionToEdge(SafeScreenRect, ViewCenter, EdgeDir);
            const FVector2D Perp(-EdgeDir.Y, EdgeDir.X);
            const FVector2D Tip = EdgePos + EdgeDir * 11.0;
            SpacewarTacticalDraw::DrawLineSeg(Canvas, Tip, EdgePos - EdgeDir * 4.0 + Perp * 7.0, 1.8f, SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawLineSeg(Canvas, Tip, EdgePos - EdgeDir * 4.0 - Perp * 7.0, 1.8f, SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                FString::Printf(TEXT("WPT %s (%s)"), *Waypoint.Name.Left(14), *DistStr),
                EdgePos - EdgeDir * 24.0,
                SpacewarTacticalDraw::kAmber,
                0.76f,
                true);
        }
    }
}

void FSpacewarTacticalHudRenderer::DrawCombatTacticalOverlay(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    APlayerController* PlayerController,
    ASpacewarShipPawn* PlayerShip,
    ASpacewarEnemyShipActor* TargetEnemy,
    const FSpacewarTacticalHudState& State)
{
    if (!Canvas || !PlayerShip)
    {
        return;
    }

    UFont* EffectiveFont = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
    const FVector2D ViewMin = ViewportBounds.Min;
    const FVector2D ViewSize = ViewportBounds.GetSize();
    const FVector2D ViewCenter = ViewMin + ViewSize * 0.5;
    const FBox2D SafeScreenRect(ViewMin + FVector2D(36.0, 36.0), ViewMin + ViewSize - FVector2D(36.0, 36.0));

    // 1. Center piloting boresight pip (hidden while walking inside interior)
    if (!State.bOnFootInInterior)
    {
        const FLinearColor BoresightCol(0.28f, 0.90f, 0.84f, 0.55f);
        SpacewarTacticalDraw::DrawLineSeg(Canvas, ViewCenter + FVector2D(-14.0, 0.0), ViewCenter + FVector2D(-5.0, 0.0), 1.3f, BoresightCol);
        SpacewarTacticalDraw::DrawLineSeg(Canvas, ViewCenter + FVector2D(5.0, 0.0), ViewCenter + FVector2D(14.0, 0.0), 1.3f, BoresightCol);
        SpacewarTacticalDraw::DrawLineSeg(Canvas, ViewCenter + FVector2D(0.0, -14.0), ViewCenter + FVector2D(0.0, -5.0), 1.3f, BoresightCol);
        SpacewarTacticalDraw::DrawLineSeg(Canvas, ViewCenter + FVector2D(0.0, 5.0), ViewCenter + FVector2D(0.0, 14.0), 1.3f, BoresightCol);
    }

    // 2. 3D-Projected Target Bracket + Analytic Lead-Angle Reticle
    if (TargetEnemy && PlayerController && !State.bOnFootInInterior)
    {
        const FVector EnemyWorldCm = TargetEnemy->GetWorldLocationCm();
        const double RangeMeters = FVector::Dist(PlayerShip->GetActorLocation(), EnemyWorldCm) / 100.0;

        FVector CamLoc = FVector::ZeroVector;
        FRotator CamRot = FRotator::ZeroRotator;
        PlayerController->GetPlayerViewPoint(CamLoc, CamRot);
        const FVector CamFwd = CamRot.Vector();
        const FVector CamRight = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Y);
        const FVector CamUp = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Z);
        const FVector ToEnemyDir = (EnemyWorldCm - CamLoc).GetSafeNormal();
        const bool bInFrontOfCamera = (FVector::DotProduct(CamFwd, ToEnemyDir) > 0.02);

        FVector2D EnemyScreen = FVector2D::ZeroVector;
        const bool bProjected = bInFrontOfCamera && PlayerController->ProjectWorldLocationToScreen(EnemyWorldCm, EnemyScreen, true);
        const bool bOnScreen = bProjected && ViewportBounds.IsInside(EnemyScreen);

        const FLinearColor TargetColor = TargetEnemy->IsDestroyed()
            ? SpacewarTacticalDraw::kMutedSlate
            : (TargetEnemy->IsIncapacitated() ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kAlertRed);

        if (bOnScreen)
        {
            SpacewarTacticalDraw::DrawCornerBrackets(Canvas, EnemyScreen, 22.0f, 8.0f, 1.8f, TargetColor);

            const FString Tag = FString::Printf(TEXT("%s  [%s]"), *TargetEnemy->GetCallsign(), *TargetEnemy->GetStatusText());
            const FString RangeStr = SpacewarTacticalDraw::FormatMetersOrAU(RangeMeters);
            SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, Tag, EnemyScreen + FVector2D(26.0, -22.0), TargetColor, 0.86f);
            SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, RangeStr, EnemyScreen + FVector2D(26.0, -8.0), SpacewarTacticalDraw::kTeal, 0.82f);

            double EnemyShields[4] = {0.0, 0.0, 0.0, 0.0};
            TargetEnemy->GetShieldQuadrantsArray(EnemyShields);
            SpacewarTacticalDraw::DrawShieldQuadrantArcs(Canvas, EffectiveFont, EnemyScreen + FVector2D(-36.0, 0.0), 12.0f, EnemyShields, false);

            if (!TargetEnemy->IsDestroyed())
            {
                const FVector LeadWorldCm = ComputeLeadWorldPositionCm(PlayerShip, TargetEnemy, State.ActiveWeaponSlot);
                const bool bLeadInFront = (FVector::DotProduct(CamFwd, (LeadWorldCm - CamLoc).GetSafeNormal()) > 0.02);
                FVector2D LeadScreen = FVector2D::ZeroVector;
                const bool bLeadProjected = bLeadInFront && PlayerController->ProjectWorldLocationToScreen(LeadWorldCm, LeadScreen, true);
                if (bLeadProjected && ViewportBounds.IsInside(LeadScreen))
                {
                    const double LeadSep = FVector2D::Distance(EnemyScreen, LeadScreen);
                    if (LeadSep > 12.0)
                    {
                        SpacewarTacticalDraw::DrawDashedLine(
                            Canvas,
                            EnemyScreen,
                            LeadScreen,
                            6.0f,
                            1.25f,
                            SpacewarTacticalDraw::kAmberDim);
                    }

                    const FLinearColor LeadColor = (LeadSep < 26.0)
                        ? SpacewarTacticalDraw::kAmber
                        : SpacewarTacticalDraw::kAlertRed;

                    SpacewarTacticalDraw::DrawDiamond(Canvas, LeadScreen, 10.0f, 1.8f, LeadColor);
                    SpacewarTacticalDraw::DrawLineSeg(Canvas, LeadScreen + FVector2D(-4.0, 0.0), LeadScreen + FVector2D(4.0, 0.0), 1.3f, SpacewarTacticalDraw::kAmber);
                    SpacewarTacticalDraw::DrawLineSeg(Canvas, LeadScreen + FVector2D(0.0, -4.0), LeadScreen + FVector2D(0.0, 4.0), 1.3f, SpacewarTacticalDraw::kAmber);
                    SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("LEAD"), LeadScreen + FVector2D(12.0, -6.0), LeadColor, 0.76f);
                }
            }
        }
        else
        {
            FVector2D EdgeDir(FVector::DotProduct(ToEnemyDir, CamRight), -FVector::DotProduct(ToEnemyDir, CamUp));
            if (EdgeDir.SizeSquared() < 1.0e-5)
            {
                EdgeDir = FVector2D(0.0, -1.0);
            }
            EdgeDir.Normalize();
            const FVector2D IndicatorPos = SpacewarTacticalDraw::ClampDirectionToEdge(SafeScreenRect, ViewCenter, EdgeDir);

            SpacewarTacticalDraw::DrawDiamond(Canvas, IndicatorPos, 8.0f, 1.6f, TargetColor);
            const FVector2D Tip = IndicatorPos + EdgeDir * 14.0;
            SpacewarTacticalDraw::DrawLineSeg(Canvas, IndicatorPos, Tip, 2.0f, TargetColor);
            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                FString::Printf(TEXT("%s %s"), *TargetEnemy->GetCallsign(), *SpacewarTacticalDraw::FormatMetersOrAU(RangeMeters)),
                IndicatorPos - EdgeDir * 24.0,
                TargetColor,
                0.78f,
                true);
        }
    }

    // 3. Bottom-Center Combat Console: Player 4-Quadrant Shield Arcs + 3 Weapon Slots + Hull Temperature Gauge
    const double ConsoleW = FMath::Min(500.0, ViewSize.X - 440.0);
    if (ConsoleW >= 320.0)
    {
        const double ConsoleH = 114.0;
        const FVector2D ConsolePos(ViewCenter.X - ConsoleW * 0.5, ViewMin.Y + ViewSize.Y - ConsoleH - 18.0);
        const FVector2D ConsoleSize(ConsoleW, ConsoleH);

        SpacewarTacticalDraw::DrawRectFilled(Canvas, ConsolePos, ConsoleSize, SpacewarTacticalDraw::kPanelBg);
        SpacewarTacticalDraw::DrawBox(Canvas, ConsolePos, ConsoleSize, 1.2f, SpacewarTacticalDraw::kTealBorder);

        double PlayerShields[4] = {1.0, 1.0, 1.0, 1.0};
        if (PlayerShip->CombatComponent)
        {
            const auto& Q = PlayerShip->CombatComponent->GetVessel().shields.quadrantCharge;
            for (int32 i = 0; i < 4; ++i)
            {
                PlayerShields[i] = Q[i];
            }
        }
        const FVector2D ShieldCenter(ConsolePos.X + 54.0, ConsolePos.Y + ConsoleH * 0.5 + 3.0);
        SpacewarTacticalDraw::DrawShieldQuadrantArcs(Canvas, EffectiveFont, ShieldCenter, 30.0f, PlayerShields, true);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            TEXT("SHIELDS"),
            FVector2D(ShieldCenter.X, ConsolePos.Y + 4.0),
            SpacewarTacticalDraw::kAmber,
            0.74f,
            true);

        const double RightX = ConsolePos.X + 112.0;
        const double RightW = ConsoleW - 124.0;

        double HullTempK = 295.0;
        double OverheatK = 680.0;
        double CriticalK = 850.0;
        if (PlayerShip->ShipSystemsComponent)
        {
            const SpacewarCore::ShipTelemetry& Tel = PlayerShip->ShipSystemsComponent->GetMutableManager().GetTelemetry();
            HullTempK = Tel.hullTemperatureK;
            OverheatK = Tel.overheatThresholdK;
            CriticalK = Tel.criticalOverheatK;
        }

        const double TempRatio = FMath::Clamp((HullTempK - 200.0) / FMath::Max(1.0, CriticalK - 200.0), 0.0, 1.0);
        const double WarnTickRatio = FMath::Clamp((OverheatK - 200.0) / FMath::Max(1.0, CriticalK - 200.0), 0.0, 1.0);
        const bool bHot = (HullTempK >= OverheatK);
        const FLinearColor TempCol = bHot
            ? SpacewarTacticalDraw::kAlertRed
            : (TempRatio > 0.55 ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kTeal);

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            FString::Printf(TEXT("HULL THERMAL LOAD: %.0f K / %.0f K%s"), HullTempK, OverheatK, bHot ? TEXT("  [OVERHEAT]") : TEXT("")),
            FVector2D(RightX, ConsolePos.Y + 7.0),
            TempCol,
            0.80f);

        const FVector2D GaugePos(RightX, ConsolePos.Y + 23.0);
        const FVector2D GaugeSize(RightW, 7.0);
        SpacewarTacticalDraw::DrawRectFilled(Canvas, GaugePos, GaugeSize, FLinearColor(0.05f, 0.10f, 0.14f, 0.9f));
        SpacewarTacticalDraw::DrawRectFilled(Canvas, GaugePos, FVector2D(RightW * TempRatio, GaugeSize.Y), TempCol);
        const double TickX = RightX + RightW * WarnTickRatio;
        SpacewarTacticalDraw::DrawLineSeg(Canvas, FVector2D(TickX, GaugePos.Y - 2.0), FVector2D(TickX, GaugePos.Y + GaugeSize.Y + 2.0), 1.5f, SpacewarTacticalDraw::kAmber);

        const double CardTop = ConsolePos.Y + 38.0;
        const double CardH = 66.0;
        const double CardGap = 8.0;
        const double CardW = (RightW - CardGap * 2.0) / 3.0;

        static constexpr const TCHAR* kFallbackNames[3] = {TEXT("RAILGUN"), TEXT("PULSE LASER"), TEXT("TORPEDO")};
        const FLinearColor SlotColors[3] = {
            SpacewarTacticalDraw::kAmber,
            SpacewarTacticalDraw::kCyanLaser,
            SpacewarTacticalDraw::kTorpedoOrange
        };

        for (int32 Slot = 0; Slot < 3; ++Slot)
        {
            const FVector2D CardPos(RightX + Slot * (CardW + CardGap), CardTop);
            const FVector2D CardSize(CardW, CardH);
            const bool bActiveSlot = (State.ActiveWeaponSlot == Slot);

            FString SlotTitle = FString::Printf(TEXT("[%d] %s"), Slot + 1, kFallbackNames[Slot]);
            FString AmmoStr = TEXT("RDY");
            double CooldownRatio = 0.0;
            bool bReady = true;

            if (PlayerShip->CombatComponent)
            {
                const auto& Weapons = PlayerShip->CombatComponent->GetVessel().weapons;
                if (static_cast<size_t>(Slot) < Weapons.size())
                {
                    const SpacewarCore::WeaponMount& Mount = Weapons[static_cast<size_t>(Slot)];
                    AmmoStr = Mount.spec.bUsesAmmo
                        ? FString::Printf(TEXT("AMMO %d"), Mount.ammoRemaining)
                        : TEXT("CAP INF");
                    if (Mount.spec.cooldownSec > 1.0e-4)
                    {
                        CooldownRatio = FMath::Clamp(Mount.cooldownRemainingSec / Mount.spec.cooldownSec, 0.0, 1.0);
                    }
                    bReady = (CooldownRatio <= 0.001) && (!Mount.spec.bUsesAmmo || Mount.ammoRemaining > 0);
                }
            }

            const FLinearColor BorderCol = bActiveSlot ? SlotColors[Slot] : SpacewarTacticalDraw::kTealDim;
            SpacewarTacticalDraw::DrawRectFilled(
                Canvas,
                CardPos,
                CardSize,
                bActiveSlot ? SpacewarTacticalDraw::kAmberFill : FLinearColor(0.02f, 0.04f, 0.06f, 0.72f));
            SpacewarTacticalDraw::DrawBox(Canvas, CardPos, CardSize, bActiveSlot ? 1.8f : 1.0f, BorderCol);

            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, SlotTitle, static_cast<float>(CardW - 10.0), 0.78f),
                CardPos + FVector2D(6.0, 6.0),
                bActiveSlot ? SlotColors[Slot] : SpacewarTacticalDraw::kChalk,
                0.78f);

            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                AmmoStr,
                CardPos + FVector2D(6.0, 24.0),
                bReady ? SpacewarTacticalDraw::kTeal : SpacewarTacticalDraw::kAlertRed,
                0.78f);

            const FVector2D CdPos = CardPos + FVector2D(6.0, CardH - 14.0);
            const FVector2D CdSize(CardW - 12.0, 6.0);
            SpacewarTacticalDraw::DrawRectFilled(Canvas, CdPos, CdSize, FLinearColor(0.05f, 0.09f, 0.12f, 0.9f));
            const double ReadyFrac = 1.0 - CooldownRatio;
            SpacewarTacticalDraw::DrawRectFilled(
                Canvas,
                CdPos,
                FVector2D(CdSize.X * ReadyFrac, CdSize.Y),
                bReady ? SlotColors[Slot] : SpacewarTacticalDraw::kMutedSlate);
        }
    }
}

void FSpacewarTacticalHudRenderer::DrawExplorationAndNarrativeOverlay(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    ASpacewarShipPawn* PlayerShip,
    USpacewarUniverseSubsystem* UniverseSubsystem,
    const FSpacewarTacticalHudState& State)
{
    if (!Canvas || !PlayerShip)
    {
        return;
    }

    UFont* EffectiveFont = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
    const FVector2D ViewMin = ViewportBounds.Min;
    const FVector2D ViewSize = ViewportBounds.GetSize();
    const double CenterX = ViewMin.X + ViewSize.X * 0.5;

    if (PlayerShip->ExplorationComponent)
    {
        const double PanelTop = ViewMin.Y + 182.0;
        const double PanelBottom = ViewMin.Y + ViewSize.Y - 170.0;
        const double PanelH = PanelBottom - PanelTop;

        if (PanelH >= 96.0)
        {
            const double PanelW = 350.0;
            const FVector2D PanelPos(ViewMin.X + 18.0, PanelTop);
            const FVector2D PanelSize(PanelW, FMath::Min(PanelH, 236.0));

            SpacewarTacticalDraw::DrawRectFilled(Canvas, PanelPos, PanelSize, SpacewarTacticalDraw::kPanelBg);
            SpacewarTacticalDraw::DrawBox(Canvas, PanelPos, PanelSize, 1.1f, SpacewarTacticalDraw::kTealBorder);

            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                TEXT("LIDAR CONTACTS  //  PASSIVE SWEEP [TAB]"),
                PanelPos + FVector2D(10.0, 7.0),
                SpacewarTacticalDraw::kAmber,
                0.86f);

            const SpacewarCore::ExplorationManager& Expl = PlayerShip->ExplorationComponent->GetMutableExploration();
            const SpacewarCore::SystemCoordMeters ShipPos = PlayerShip->FlightComponent
                ? PlayerShip->FlightComponent->GetFlightState().position
                : SpacewarCore::SystemCoordMeters{};

            struct FContactRow
            {
                const SpacewarCore::SignalSignature* Sig = nullptr;
                double DistMeters = 0.0;
                int32 SortPriority = 3;
            };

            TArray<FContactRow> Rows;
            const auto& Signals = Expl.GetSignals();
            Rows.Reserve(static_cast<int32>(Signals.size()));
            for (const SpacewarCore::SignalSignature& Sig : Signals)
            {
                FContactRow R;
                R.Sig = &Sig;
                R.DistMeters = (Sig.position.value - ShipPos.value).Length();
                R.SortPriority = Sig.bStoryRelevant ? 0
                    : (Sig.state == SpacewarCore::DiscoveryState::Scanned || Sig.state == SpacewarCore::DiscoveryState::PlayerModified) ? 1
                    : (Sig.state == SpacewarCore::DiscoveryState::Discovered) ? 2 : 3;
                Rows.Add(R);
            }

            Algo::Sort(Rows, [](const FContactRow& A, const FContactRow& B)
            {
                if (A.SortPriority != B.SortPriority)
                {
                    return A.SortPriority < B.SortPriority;
                }
                if (!FMath::IsNearlyEqual(A.DistMeters, B.DistMeters, 1.0))
                {
                    return A.DistMeters < B.DistMeters;
                }
                return A.Sig->uid.localEntityId < B.Sig->uid.localEntityId;
            });

            double CursorY = PanelPos.Y + 26.0;
            const double MaxY = PanelPos.Y + PanelSize.Y - 16.0;
            int32 Shown = 0;

            for (const FContactRow& Row : Rows)
            {
                if (CursorY + 15.0 > MaxY)
                {
                    break;
                }
                const SpacewarCore::SignalSignature& Sig = *Row.Sig;
                const bool bUndiscovered = (Sig.state == SpacewarCore::DiscoveryState::Undiscovered);
                const TCHAR* StateTag = (Sig.state == SpacewarCore::DiscoveryState::Scanned) ? TEXT("SCAN")
                    : (Sig.state == SpacewarCore::DiscoveryState::PlayerModified) ? TEXT("ACTV")
                    : (Sig.state == SpacewarCore::DiscoveryState::StoryRelevant) ? TEXT("STRY")
                    : (Sig.state == SpacewarCore::DiscoveryState::Discovered) ? TEXT("DISC")
                    : TEXT("----");
                const FLinearColor RowCol = Sig.bStoryRelevant
                    ? SpacewarTacticalDraw::kAmber
                    : (bUndiscovered ? SpacewarTacticalDraw::kMutedSlate : SpacewarTacticalDraw::kTeal);
                const FString DisplayName = bUndiscovered
                    ? TEXT("<Unresolved Contact>")
                    : FString(UTF8_TO_TCHAR(Sig.name.c_str()));

                const FString Line = FString::Printf(
                    TEXT("[%s] %-16s %7s %s"),
                    StateTag,
                    *DisplayName.Left(16),
                    *SpacewarTacticalDraw::FormatMetersOrAU(Row.DistMeters),
                    *SpacewarTacticalDraw::SignalStrengthBars(Sig.signalStrength));

                SpacewarTacticalDraw::DrawTextLabel(
                    Canvas,
                    EffectiveFont,
                    SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, Line, static_cast<float>(PanelW - 18.0), 0.79f),
                    FVector2D(PanelPos.X + 9.0, CursorY),
                    RowCol,
                    0.79f);
                CursorY += 16.0;
                ++Shown;
            }

            if (Rows.Num() > Shown && CursorY <= MaxY)
            {
                SpacewarTacticalDraw::DrawTextLabel(
                    Canvas,
                    EffectiveFont,
                    FString::Printf(TEXT("(+%d more system contacts)"), Rows.Num() - Shown),
                    FVector2D(PanelPos.X + 9.0, CursorY),
                    SpacewarTacticalDraw::kMutedSlate,
                    0.76f);
            }
        }
    }

    bool bShowScanBar = State.bActiveScanInProgress;
    FString ScanName = State.ActiveScanTargetName;
    float ScanPct = FMath::Clamp(State.ActiveScanProgress, 0.0f, 1.0f);

    if (!bShowScanBar && PlayerShip->ExplorationComponent)
    {
        for (const SpacewarCore::SignalSignature& Sig : PlayerShip->ExplorationComponent->GetMutableExploration().GetSignals())
        {
            if (Sig.scanProgress > 0.001 && Sig.scanProgress < 0.999)
            {
                bShowScanBar = true;
                ScanName = UTF8_TO_TCHAR(Sig.name.c_str());
                ScanPct = static_cast<float>(FMath::Clamp(Sig.scanProgress, 0.0, 1.0));
                break;
            }
        }
    }

    if (bShowScanBar)
    {
        const double BarW = 360.0;
        const double BarH = 40.0;
        const FVector2D BarPos(CenterX - BarW * 0.5, ViewMin.Y + ViewSize.Y - 184.0);
        SpacewarTacticalDraw::DrawRectFilled(Canvas, BarPos, FVector2D(BarW, BarH), SpacewarTacticalDraw::kPanelBg);
        SpacewarTacticalDraw::DrawBox(Canvas, BarPos, FVector2D(BarW, BarH), 1.3f, SpacewarTacticalDraw::kAmber);

        const FString Header = FString::Printf(
            TEXT("ACTIVE LIDAR SCAN // %s  [%3.0f%%]"),
            ScanName.IsEmpty() ? TEXT("SIGNAL") : *ScanName,
            ScanPct * 100.0f);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, Header, static_cast<float>(BarW - 18.0), 0.84f),
            BarPos + FVector2D(9.0, 6.0),
            SpacewarTacticalDraw::kAmber,
            0.84f);

        const FVector2D FillPos = BarPos + FVector2D(9.0, 24.0);
        const FVector2D FillSize(BarW - 18.0, 9.0);
        SpacewarTacticalDraw::DrawRectFilled(Canvas, FillPos, FillSize, FLinearColor(0.05f, 0.12f, 0.15f, 0.9f));
        SpacewarTacticalDraw::DrawRectFilled(Canvas, FillPos, FVector2D(FillSize.X * ScanPct, FillSize.Y), SpacewarTacticalDraw::kTeal);
    }

    if (!State.DiscoveryToastText.IsEmpty() && State.DiscoveryToastAlpha > 0.01f)
    {
        const float Alpha = FMath::Clamp(State.DiscoveryToastAlpha, 0.0f, 1.0f);
        const double ToastW = 420.0;
        const double ToastH = 30.0;
        const FVector2D ToastPos(CenterX - ToastW * 0.5, ViewMin.Y + 18.0);
        FLinearColor Bg = SpacewarTacticalDraw::kPanelBg;
        Bg.A *= Alpha;
        FLinearColor Border = SpacewarTacticalDraw::kAmber;
        Border.A *= Alpha;
        FLinearColor TextCol = SpacewarTacticalDraw::kTeal;
        TextCol.A *= Alpha;

        SpacewarTacticalDraw::DrawRectFilled(Canvas, ToastPos, FVector2D(ToastW, ToastH), Bg);
        SpacewarTacticalDraw::DrawBox(Canvas, ToastPos, FVector2D(ToastW, ToastH), 1.3f, Border);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, State.DiscoveryToastText, static_cast<float>(ToastW - 20.0), 0.88f),
            FVector2D(CenterX, ToastPos.Y + 7.0),
            TextCol,
            0.88f,
            true);
    }

    FString RecordedDecision = State.RecordedActOneDecision;
    FString ArchiveDecision;
    const bool bAutoDecision = ShouldShowActOneDecisionBanner(PlayerShip, UniverseSubsystem, ArchiveDecision);
    if (RecordedDecision.IsEmpty())
    {
        RecordedDecision = ArchiveDecision;
    }

    const bool bShowDecisionBanner = State.bForceShowActOneDecisionBanner || (bAutoDecision && RecordedDecision.IsEmpty());
    if (bShowDecisionBanner)
    {
        const double BannerW = 540.0;
        const double BannerH = 74.0;
        const FVector2D BannerPos(CenterX - BannerW * 0.5, ViewMin.Y + 56.0);

        const float Pulse = 0.78f + 0.22f * FMath::Sin(State.WorldTimeSec * 4.0f);
        FLinearColor PulseAmber = SpacewarTacticalDraw::kAmber;
        PulseAmber.A = Pulse;

        SpacewarTacticalDraw::DrawRectFilled(Canvas, BannerPos, FVector2D(BannerW, BannerH), SpacewarTacticalDraw::kMapBackdrop);
        SpacewarTacticalDraw::DrawBox(Canvas, BannerPos, FVector2D(BannerW, BannerH), 1.8f, PulseAmber);

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            TEXT("ACT I PHASE LOG RECOVERED  //  TIDAL LATTICE BEACON DECISION"),
            FVector2D(CenterX, BannerPos.Y + 8.0),
            SpacewarTacticalDraw::kAmber,
            0.94f,
            true);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            TEXT("[Y] Transmit Phase Log to Heliosphere Compact"),
            BannerPos + FVector2D(20.0, 30.0),
            SpacewarTacticalDraw::kTeal,
            0.88f);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            TEXT("[N] Encrypt Phase Log for MV Kestrel-7 Black Box"),
            BannerPos + FVector2D(20.0, 49.0),
            SpacewarTacticalDraw::kAmber,
            0.88f);
    }
    else if (!RecordedDecision.IsEmpty())
    {
        const double BadgeW = 420.0;
        const double BadgeH = 24.0;
        const FVector2D BadgePos(CenterX - BadgeW * 0.5, ViewMin.Y + 56.0);
        SpacewarTacticalDraw::DrawRectFilled(Canvas, BadgePos, FVector2D(BadgeW, BadgeH), SpacewarTacticalDraw::kPanelBg);
        SpacewarTacticalDraw::DrawBox(Canvas, BadgePos, FVector2D(BadgeW, BadgeH), 1.0f, SpacewarTacticalDraw::kTealBorder);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            FString::Printf(TEXT("ACT I TELEMETRY LOGGED: %s"), *RecordedDecision.ToUpper()),
            FVector2D(CenterX, BadgePos.Y + 5.0),
            SpacewarTacticalDraw::kTeal,
            0.80f,
            true);
    }
}

void FSpacewarTacticalHudRenderer::DrawStarSystemMap25D(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    USpacewarUniverseSubsystem* UniverseSubsystem,
    ASpacewarShipPawn* PlayerShip,
    ASpacewarEnemyShipActor* TargetEnemy,
    float WorldTimeSec)
{
    FSpacewarSystemMapViewState DefaultViewState;
    DrawStarSystemMap25D(Canvas, Font, ViewportBounds, UniverseSubsystem, PlayerShip, TargetEnemy, DefaultViewState, WorldTimeSec);
}

void FSpacewarTacticalHudRenderer::DrawStarSystemMap25D(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    USpacewarUniverseSubsystem* UniverseSubsystem,
    ASpacewarShipPawn* PlayerShip,
    ASpacewarEnemyShipActor* TargetEnemy,
    const FSpacewarSystemMapViewState& ViewState,
    float WorldTimeSec)
{
    if (!Canvas || !UniverseSubsystem)
    {
        return;
    }

    UFont* EffectiveFont = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
    const SpacewarCore::StarSystemData& Sys = UniverseSubsystem->GetActiveSystem();

    const float ClampedZoom = FMath::Clamp(ViewState.Zoom, 0.5f, 3.0f);
    const float ClampedTiltDeg = FMath::Clamp(ViewState.TiltDeg, 25.0f, 75.0f);
    const double TiltRad = FMath::DegreesToRadians(static_cast<double>(ClampedTiltDeg));
    const double TiltCos = FMath::Cos(TiltRad);
    const double TiltSin = FMath::Sin(TiltRad);

    const FVector2D ViewMin = ViewportBounds.Min;
    const FVector2D ViewSize = ViewportBounds.GetSize();
    const double MarginX = FMath::Clamp(ViewSize.X * 0.08, 24.0, 108.0);
    const double MarginY = FMath::Clamp(ViewSize.Y * 0.07, 24.0, 82.0);
    const FBox2D FrameRect(ViewMin + FVector2D(MarginX, MarginY), ViewMin + ViewSize - FVector2D(MarginX, MarginY));
    const FVector2D FrameSize = FrameRect.GetSize();
    const FBox2D MapClipRect(FrameRect.Min + FVector2D(10.0, 36.0), FrameRect.Max - FVector2D(10.0, 32.0));

    // Backdrop & outer Vector Glass border
    SpacewarTacticalDraw::DrawRectFilled(Canvas, FrameRect.Min, FrameSize, SpacewarTacticalDraw::kMapBackdrop);
    SpacewarTacticalDraw::DrawBox(Canvas, FrameRect.Min, FrameSize, 1.5f, SpacewarTacticalDraw::kAmberDim);

    // Header bar
    const FString HeaderStr = FString::Printf(
        TEXT("2.5D ORBITAL CARTOGRAPHY  //  %s   |   STARS: %d   PLANETS: %d   HZ: %.2f-%.2f AU   |   ZOOM %.1fx  TILT %.0f DEG"),
        UTF8_TO_TCHAR(Sys.name.c_str()),
        static_cast<int32>(Sys.stars.size()),
        static_cast<int32>(Sys.planets.size()),
        Sys.habitableZoneInnerAU,
        Sys.habitableZoneOuterAU,
        ClampedZoom,
        ClampedTiltDeg);
    SpacewarTacticalDraw::DrawTextLabel(
        Canvas,
        EffectiveFont,
        SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, HeaderStr, static_cast<float>(FrameSize.X - 32.0), 0.98f),
        FrameRect.Min + FVector2D(16.0, 11.0),
        SpacewarTacticalDraw::kAmber,
        0.98f);

    const FVector2D MapCenter(FrameRect.Min.X + FrameSize.X * 0.44, FrameRect.GetCenter().Y + 8.0);
    const float MapRadiusPx = static_cast<float>(FMath::Max(80.0, FMath::Min(FrameSize.X * 0.68, FrameSize.Y - 110.0) * 0.48));

    double BaseMaxAU = FMath::Max(2.2, Sys.frostLineAU * 1.15);
    for (const SpacewarCore::PlanetData& P : Sys.planets)
    {
        BaseMaxAU = FMath::Max(BaseMaxAU, P.orbit.semiMajorAxisAU * 1.12);
    }
    if (Sys.hasLatticeBeacon)
    {
        BaseMaxAU = FMath::Max(BaseMaxAU, FMath::Max(0.8, Sys.habitableZoneOuterAU * 1.15) * 1.12);
    }
    const double MaxAU = FMath::Max(0.4, BaseMaxAU / static_cast<double>(ClampedZoom));

    // Resolve deterministic waypoint catalog for highlight + telemetry card
    const TArray<FSpacewarSystemWaypointInfo> Waypoints = BuildSystemWaypointCatalog(UniverseSubsystem, PlayerShip, WorldTimeSec);
    const bool bHasSelectedWaypoint = Waypoints.IsValidIndex(ViewState.SelectedWaypointIndex);

    // 1. Ecliptic crosshairs & orbital distance calibration rings
    const FVector2D AxisX0 = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(-MaxAU, 0.0, 0.0));
    const FVector2D AxisX1 = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(MaxAU, 0.0, 0.0));
    const FVector2D AxisY0 = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(0.0, -MaxAU, 0.0));
    const FVector2D AxisY1 = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(0.0, MaxAU, 0.0));
    if (MapClipRect.IsInside(AxisX0) && MapClipRect.IsInside(AxisX1))
    {
        SpacewarTacticalDraw::DrawLineSeg(Canvas, AxisX0, AxisX1, 1.0f, FLinearColor(0.20f, 0.58f, 0.56f, 0.20f));
    }
    if (MapClipRect.IsInside(AxisY0) && MapClipRect.IsInside(AxisY1))
    {
        SpacewarTacticalDraw::DrawLineSeg(Canvas, AxisY0, AxisY1, 1.0f, FLinearColor(0.20f, 0.58f, 0.56f, 0.20f));
    }

    static constexpr double kCalibRingsAU[6] = {0.5, 1.0, 2.0, 5.0, 10.0, 20.0};
    for (double RingAU : kCalibRingsAU)
    {
        if (RingAU < MaxAU * 0.12 || RingAU > MaxAU * 0.98)
        {
            continue;
        }
        SpacewarTacticalDraw::DrawInclinedCircleAU(
            Canvas, MapClipRect, MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin,
            RingAU, 56, 1.0f, FLinearColor(0.20f, 0.58f, 0.58f, 0.22f), true);
        const FVector2D TickPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(0.0, RingAU, 0.0));
        if (MapClipRect.IsInside(TickPt))
        {
            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                FString::Printf(TEXT("%.1f AU"), RingAU),
                TickPt + FVector2D(4.0, -8.0),
                SpacewarTacticalDraw::kMutedSlate,
                0.72f);
        }
    }

    // 2. Shaded Habitable Zone annular ring
    if (Sys.habitableZoneOuterAU > Sys.habitableZoneInnerAU)
    {
        const int32 ShadeBands = 8;
        for (int32 b = 0; b <= ShadeBands; ++b)
        {
            const double BandAU = FMath::Lerp(Sys.habitableZoneInnerAU, Sys.habitableZoneOuterAU, static_cast<double>(b) / ShadeBands);
            const bool bEdge = (b == 0 || b == ShadeBands);
            SpacewarTacticalDraw::DrawInclinedCircleAU(
                Canvas,
                MapClipRect,
                MapCenter,
                MapRadiusPx,
                MaxAU,
                TiltCos,
                TiltSin,
                BandAU,
                56,
                bEdge ? 1.4f : 3.2f,
                bEdge ? SpacewarTacticalDraw::kHabitableBorder : SpacewarTacticalDraw::kHabitableZone,
                false);
        }

        const FVector2D HzLabelPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(
            MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(0.0, -Sys.habitableZoneOuterAU, 0.0));
        if (MapClipRect.IsInside(HzLabelPt))
        {
            SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("HABITABLE ZONE"), HzLabelPt + FVector2D(6.0, -10.0), SpacewarTacticalDraw::kHabitableBorder, 0.76f);
        }
    }

    // 3. Dashed Frost Line ellipse
    if (Sys.frostLineAU > 0.2 && Sys.frostLineAU <= MaxAU)
    {
        SpacewarTacticalDraw::DrawInclinedCircleAU(
            Canvas, MapClipRect, MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin,
            Sys.frostLineAU, 56, 1.0f, SpacewarTacticalDraw::kFrostLineCol, true);
        const FVector2D FlPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(
            MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, FVector(Sys.frostLineAU, 0.0, 0.0));
        if (MapClipRect.IsInside(FlPt))
        {
            SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("FROST LINE"), FlPt + FVector2D(6.0, -6.0), SpacewarTacticalDraw::kFrostLineCol, 0.74f);
        }
    }

    // 4. Asteroid belt indicator band
    for (const SpacewarCore::PhenomenonData& Ph : Sys.phenomena)
    {
        if (Ph.type != SpacewarCore::PhenomenonType::AsteroidBelt || Ph.clearedOrDepleted)
        {
            continue;
        }
        const double MidBeltAU = 0.5 * (Ph.innerRadiusAU + Ph.outerRadiusAU);
        SpacewarTacticalDraw::DrawInclinedCircleAU(
            Canvas, MapClipRect, MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin,
            MidBeltAU, 64, 1.6f, FLinearColor(0.68f, 0.58f, 0.42f, 0.35f), true);
        break;
    }

    // 5. Planets: inclined Keplerian orbital path, tapered wake trail, drop-line, waypoint highlight
    const double SimTimeSec = static_cast<double>(WorldTimeSec) * 60000.0;
    int32 WaypointCursor = 0;
    FVector2D SelectedWaypointScreen = FVector2D::ZeroVector;
    bool bHaveSelectedWaypointScreen = false;

    for (const SpacewarCore::PlanetData& P : Sys.planets)
    {
        if (P.destroyed)
        {
            continue;
        }
        const bool bIsSelected = (bHasSelectedWaypoint && WaypointCursor == ViewState.SelectedWaypointIndex);
        ++WaypointCursor;

        const double PeriodSec = FMath::Max(1.0, P.orbit.orbitalPeriodDays * 86400.0);
        const int32 OrbitSegs = 48;

        FVector2D PrevPt = FVector2D::ZeroVector;
        for (int32 s = 0; s <= OrbitSegs; ++s)
        {
            const double T = (static_cast<double>(s) / OrbitSegs) * PeriodSec;
            const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, T);
            const FVector PosAU(
                SpacewarCore::MetersToAU(PosM.value.x),
                SpacewarCore::MetersToAU(PosM.value.y),
                SpacewarCore::MetersToAU(PosM.value.z));
            const FVector2D CurPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, PosAU);
            if (s > 0 && MapClipRect.IsInside(PrevPt) && MapClipRect.IsInside(CurPt))
            {
                SpacewarTacticalDraw::DrawLineSeg(
                    Canvas,
                    PrevPt,
                    CurPt,
                    bIsSelected ? 1.5f : 1.0f,
                    bIsSelected ? SpacewarTacticalDraw::kAmberDim : SpacewarTacticalDraw::kTealDim);
            }
            PrevPt = CurPt;
        }

        const int32 TrailSteps = 12;
        const double TrailSpanSec = PeriodSec * 0.16;
        FVector2D PrevTrail = FVector2D::ZeroVector;
        for (int32 k = 0; k <= TrailSteps; ++k)
        {
            const double Frac = static_cast<double>(k) / TrailSteps;
            const double T = SimTimeSec + PeriodSec - (1.0 - Frac) * TrailSpanSec;
            const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, T);
            const FVector PosAU(
                SpacewarCore::MetersToAU(PosM.value.x),
                SpacewarCore::MetersToAU(PosM.value.y),
                SpacewarCore::MetersToAU(PosM.value.z));
            const FVector2D CurPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, PosAU);
            if (k > 0 && MapClipRect.IsInside(PrevTrail) && MapClipRect.IsInside(CurPt))
            {
                FLinearColor TrailCol = bIsSelected ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kTeal;
                TrailCol.A = static_cast<float>(0.10 + 0.65 * Frac);
                SpacewarTacticalDraw::DrawLineSeg(Canvas, PrevTrail, CurPt, static_cast<float>(1.0 + 1.2 * Frac), TrailCol);
            }
            PrevTrail = CurPt;
        }

        const SpacewarCore::SystemCoordMeters CurM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, SimTimeSec);
        const FVector CurAU(
            SpacewarCore::MetersToAU(CurM.value.x),
            SpacewarCore::MetersToAU(CurM.value.y),
            SpacewarCore::MetersToAU(CurM.value.z));
        FVector2D Footprint = FVector2D::ZeroVector;
        const FVector2D PlanetPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, CurAU, &Footprint);

        if (bIsSelected)
        {
            SelectedWaypointScreen = PlanetPt;
            bHaveSelectedWaypointScreen = MapClipRect.IsInside(PlanetPt);
        }

        if (!MapClipRect.IsInside(PlanetPt))
        {
            continue;
        }

        if (MapClipRect.IsInside(Footprint) && FVector2D::DistSquared(Footprint, PlanetPt) > 4.0)
        {
            SpacewarTacticalDraw::DrawLineSeg(Canvas, Footprint, PlanetPt, 1.0f, FLinearColor(0.28f, 0.90f, 0.84f, 0.35f));
        }

        const FLinearColor PlanetCol(
            static_cast<float>(FMath::Clamp(P.surfacePrimaryRgb.r + 0.28, 0.22, 1.0)),
            static_cast<float>(FMath::Clamp(P.surfacePrimaryRgb.g + 0.28, 0.22, 1.0)),
            static_cast<float>(FMath::Clamp(P.surfacePrimaryRgb.b + 0.28, 0.22, 1.0)),
            1.0f);

        const float SizePx = (P.archetype == SpacewarCore::PlanetArchetype::GasGiant) ? 8.5f : 6.5f;
        SpacewarTacticalDraw::DrawRectFilled(Canvas, PlanetPt - FVector2D(SizePx * 0.5f, SizePx * 0.5f), FVector2D(SizePx, SizePx), PlanetCol);
        if (P.rings.hasRings)
        {
            SpacewarTacticalDraw::DrawLineSeg(Canvas, PlanetPt + FVector2D(-9.0, 2.0), PlanetPt + FVector2D(9.0, -2.0), 1.4f, SpacewarTacticalDraw::kAmberDim);
        }
        if (bIsSelected)
        {
            SpacewarTacticalDraw::DrawCornerBrackets(Canvas, PlanetPt, 13.0f, 5.0f, 1.8f, SpacewarTacticalDraw::kAmber);
        }

        const FString PlanetTag = FString::Printf(TEXT("%s (%.2f AU)"), UTF8_TO_TCHAR(P.name.c_str()), P.orbit.semiMajorAxisAU);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas,
            EffectiveFont,
            PlanetTag,
            PlanetPt + FVector2D(9.0, -7.0),
            bIsSelected ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kTeal,
            bIsSelected ? 0.84f : 0.78f);
    }

    // 6. Companion stars (waypoint indices immediately following planets)
    for (size_t s = 1; s < Sys.stars.size(); ++s)
    {
        const bool bIsSelected = (bHasSelectedWaypoint && WaypointCursor == ViewState.SelectedWaypointIndex);
        ++WaypointCursor;

        const SpacewarCore::StarData& CS = Sys.stars[s];
        const FVector CsAU(
            SpacewarCore::MetersToAU(CS.localPositionMeters.x),
            SpacewarCore::MetersToAU(CS.localPositionMeters.y),
            SpacewarCore::MetersToAU(CS.localPositionMeters.z));
        const FVector2D CsPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, CsAU);
        if (bIsSelected)
        {
            SelectedWaypointScreen = CsPt;
            bHaveSelectedWaypointScreen = MapClipRect.IsInside(CsPt);
        }
        if (MapClipRect.IsInside(CsPt))
        {
            SpacewarTacticalDraw::DrawDiamond(Canvas, CsPt, 7.0f, 1.4f, SpacewarTacticalDraw::kCyanLaser);
            SpacewarTacticalDraw::DrawRectFilled(Canvas, CsPt - FVector2D(3.0, 3.0), FVector2D(6.0, 6.0), SpacewarTacticalDraw::kCyanLaser);
            if (bIsSelected)
            {
                SpacewarTacticalDraw::DrawCornerBrackets(Canvas, CsPt, 14.0f, 5.0f, 1.8f, SpacewarTacticalDraw::kAmber);
            }
            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                UTF8_TO_TCHAR(CS.name.c_str()),
                CsPt + FVector2D(10.0, -7.0),
                bIsSelected ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kCyanLaser,
                0.82f);
        }
    }

    // 7. Pulsing Tidal Lattice Beacon
    double DistShipToBeaconMeters = -1.0;
    FVector BeaconPosAU = FVector::ZeroVector;
    if (Sys.hasLatticeBeacon)
    {
        const bool bIsSelected = (bHasSelectedWaypoint && WaypointCursor == ViewState.SelectedWaypointIndex);
        ++WaypointCursor;

        BeaconPosAU = SpacewarTacticalDraw::ComputeBeaconPosAU(Sys);
        const FVector2D BeaconPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, BeaconPosAU);
        if (bIsSelected)
        {
            SelectedWaypointScreen = BeaconPt;
            bHaveSelectedWaypointScreen = MapClipRect.IsInside(BeaconPt);
        }
        if (MapClipRect.IsInside(BeaconPt))
        {
            const float PulsePhase = FMath::Fmod(FMath::Max(0.0f, WorldTimeSec), 2.0f) * 0.5f;
            const float OuterPulseR = 8.0f + PulsePhase * 16.0f;
            FLinearColor PulseCol = SpacewarTacticalDraw::kAmber;
            PulseCol.A = (1.0f - PulsePhase) * 0.85f;

            SpacewarTacticalDraw::DrawDiamond(Canvas, BeaconPt, OuterPulseR, 1.4f, PulseCol);
            SpacewarTacticalDraw::DrawDiamond(Canvas, BeaconPt, 7.0f, 1.7f, SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawRectFilled(Canvas, BeaconPt - FVector2D(3.0, 3.0), FVector2D(6.0, 6.0), SpacewarTacticalDraw::kAmber);
            if (bIsSelected)
            {
                SpacewarTacticalDraw::DrawCornerBrackets(Canvas, BeaconPt, 15.0f, 5.5f, 1.8f, SpacewarTacticalDraw::kTeal);
            }
            SpacewarTacticalDraw::DrawTextLabel(
                Canvas,
                EffectiveFont,
                Sys.beaconActivated ? TEXT("TIDAL LATTICE BEACON [ACTIVE]") : TEXT("TIDAL LATTICE BEACON"),
                BeaconPt + FVector2D(10.0, -7.0),
                SpacewarTacticalDraw::kAmber,
                0.84f);
        }
    }

    // Primary star at center (last waypoint entry)
    {
        const bool bPrimarySelected = (bHasSelectedWaypoint && WaypointCursor == ViewState.SelectedWaypointIndex);
        if (bPrimarySelected)
        {
            SelectedWaypointScreen = MapCenter;
            bHaveSelectedWaypointScreen = MapClipRect.IsInside(MapCenter);
        }
        SpacewarTacticalDraw::DrawDiamond(Canvas, MapCenter, 10.0f, 1.6f, SpacewarTacticalDraw::kAmber);
        SpacewarTacticalDraw::DrawRectFilled(Canvas, MapCenter - FVector2D(4.5, 4.5), FVector2D(9.0, 9.0), FLinearColor(1.0f, 0.94f, 0.72f, 1.0f));
        if (bPrimarySelected)
        {
            SpacewarTacticalDraw::DrawCornerBrackets(Canvas, MapCenter, 15.0f, 5.5f, 1.8f, SpacewarTacticalDraw::kTeal);
        }
    }

    // 8. MV Kestrel-7 Player Marker, Waypoint Route Vector & Hostile Raider Blip
    double ShipHelioAU = 0.0;
    double RaiderRangeMeters = -1.0;
    if (PlayerShip && PlayerShip->FlightComponent)
    {
        const SpacewarCore::Vec3d ShipPosM = PlayerShip->FlightComponent->GetFlightState().position.value;
        const FVector ShipAU(
            SpacewarCore::MetersToAU(ShipPosM.x),
            SpacewarCore::MetersToAU(ShipPosM.y),
            SpacewarCore::MetersToAU(ShipPosM.z));
        ShipHelioAU = ShipAU.Size();

        if (Sys.hasLatticeBeacon)
        {
            const FVector BeaconMeters(
                SpacewarCore::AUToMeters(BeaconPosAU.X),
                SpacewarCore::AUToMeters(BeaconPosAU.Y),
                0.0);
            DistShipToBeaconMeters = FVector::Dist(FVector(ShipPosM.x, ShipPosM.y, ShipPosM.z), BeaconMeters);
        }

        const FVector2D ShipPt = SpacewarTacticalDraw::ProjectSystemAUTo25D(MapCenter, MapRadiusPx, MaxAU, TiltCos, TiltSin, ShipAU);
        if (bHaveSelectedWaypointScreen && MapClipRect.IsInside(ShipPt))
        {
            SpacewarTacticalDraw::DrawDashedLine(Canvas, ShipPt, SelectedWaypointScreen, 6.0f, 1.4f, SpacewarTacticalDraw::kAmber);
        }

        if (MapClipRect.IsInside(ShipPt))
        {
            SpacewarTacticalDraw::DrawCornerBrackets(Canvas, ShipPt, 9.0f, 4.0f, 1.5f, SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawRectFilled(Canvas, ShipPt - FVector2D(3.5, 3.5), FVector2D(7.0, 7.0), SpacewarTacticalDraw::kAmber);
            SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("MV KESTREL-7"), ShipPt + FVector2D(12.0, -8.0), SpacewarTacticalDraw::kAmber, 0.86f);
        }

        if (TargetEnemy)
        {
            const FVector TacticalDeltaCm = TargetEnemy->GetWorldLocationCm() - PlayerShip->GetActorLocation();
            RaiderRangeMeters = TacticalDeltaCm.Size() / 100.0;

            FVector2D TacticalDir2D(TacticalDeltaCm.X, TacticalDeltaCm.Y);
            if (TacticalDir2D.SizeSquared() < 1.0)
            {
                TacticalDir2D = FVector2D(1.0, -0.5);
            }
            TacticalDir2D.Normalize();
            const FVector2D RaiderPt = ShipPt + TacticalDir2D * 22.0;

            if (MapClipRect.IsInside(RaiderPt))
            {
                const FLinearColor RaiderCol = TargetEnemy->IsDestroyed()
                    ? SpacewarTacticalDraw::kMutedSlate
                    : SpacewarTacticalDraw::kAlertRed;
                const float RaiderPulse = 0.65f + 0.35f * FMath::Sin(WorldTimeSec * 7.0f);
                FLinearColor RingCol = RaiderCol;
                RingCol.A = RaiderPulse;

                SpacewarTacticalDraw::DrawDiamond(Canvas, RaiderPt, 8.0f, 1.6f, RingCol);
                SpacewarTacticalDraw::DrawRectFilled(Canvas, RaiderPt - FVector2D(3.0, 3.0), FVector2D(6.0, 6.0), RaiderCol);
                SpacewarTacticalDraw::DrawTextLabel(
                    Canvas,
                    EffectiveFont,
                    FString::Printf(TEXT("HOSTILE: %s (%s)"), *TargetEnemy->GetCallsign(), *SpacewarTacticalDraw::FormatMetersOrAU(RaiderRangeMeters)),
                    RaiderPt + FVector2D(11.0, -7.0),
                    RaiderCol,
                    0.82f);
            }
        }
    }

    // 9. Selected Body Telemetry Card (docked inside top-right of the 2.5D Star-System Map)
    const double CardW = FMath::Clamp(FrameSize.X * 0.28, 250.0, 330.0);
    const double CardH = 196.0;
    const FVector2D CardPos(FrameRect.Max.X - CardW - 14.0, FrameRect.Min.Y + 42.0);
    SpacewarTacticalDraw::DrawRectFilled(Canvas, CardPos, FVector2D(CardW, CardH), SpacewarTacticalDraw::kCardBg);
    SpacewarTacticalDraw::DrawBox(Canvas, CardPos, FVector2D(CardW, CardH), 1.3f, bHasSelectedWaypoint ? SpacewarTacticalDraw::kAmber : SpacewarTacticalDraw::kTealBorder);

    double Cy = CardPos.Y + 8.0;
    const double Cx = CardPos.X + 10.0;
    const float CardTextW = static_cast<float>(CardW - 20.0);

    if (bHasSelectedWaypoint)
    {
        const FSpacewarSystemWaypointInfo& Wpt = Waypoints[ViewState.SelectedWaypointIndex];
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, FString::Printf(TEXT("WAYPOINT [%d/%d] // %s"), Wpt.WaypointIndex + 1, Waypoints.Num(), *Wpt.Name), CardTextW, 0.88f),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kAmber, 0.88f);
        Cy += 19.0;

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            FString::Printf(TEXT("ARCHETYPE: %s"), *Wpt.CategoryLabel),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kTeal, 0.82f);
        Cy += 17.0;

        const FString MassStr = Wpt.MassUnit.Equals(TEXT("-"))
            ? TEXT("MASS: N/A (STATION)")
            : FString::Printf(TEXT("MASS: %.2f %s   |   ORBIT: %.2f AU"), Wpt.MassValue, *Wpt.MassUnit, Wpt.SemiMajorAxisAU);
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, MassStr, CardTextW, 0.80f),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kChalk, 0.80f);
        Cy += 17.0;

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            FString::Printf(TEXT("TEMP: %.0f K"), Wpt.TemperatureK),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kChalk, 0.80f);
        Cy += 17.0;

        const FString AtmoStr = Wpt.bHasAtmosphere
            ? FString::Printf(TEXT("ATMOSPHERE: %.2f atm"), Wpt.AtmosphereAtm)
            : TEXT("ATMOSPHERE: NONE");
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            FString::Printf(TEXT("%s   |   RINGS: %s"), *AtmoStr, Wpt.bHasRings ? TEXT("YES") : TEXT("NO")),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kTeal, 0.80f);
        Cy += 19.0;

        SpacewarTacticalDraw::DrawLineSeg(Canvas, FVector2D(Cx, Cy), FVector2D(Cx + CardTextW, Cy), 1.0f, SpacewarTacticalDraw::kTealDim);
        Cy += 8.0;

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            FString::Printf(TEXT("DISTANCE: %s"), *SpacewarTacticalDraw::FormatMetersOrAU(Wpt.DistanceFromShipMeters)),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kAmber, 0.84f);
        Cy += 17.0;

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            FString::Printf(TEXT("CLOSING ETA: %s"), *FormatEtaSeconds(Wpt.EtaSeconds)),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kTeal, 0.82f);
        Cy += 19.0;

        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            TEXT("3D COCKPIT CHEVRON LOCKED"),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kAmberDim, 0.76f);
    }
    else
    {
        SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("WAYPOINT TELEMETRY"), FVector2D(Cx, Cy), SpacewarTacticalDraw::kAmber, 0.90f);
        Cy += 22.0;
        SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("No celestial waypoint locked."), FVector2D(Cx, Cy), SpacewarTacticalDraw::kMutedSlate, 0.82f);
        Cy += 18.0;
        SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("Press [ or ] to cycle bodies"), FVector2D(Cx, Cy), SpacewarTacticalDraw::kTeal, 0.82f);
        Cy += 18.0;
        SpacewarTacticalDraw::DrawTextLabel(Canvas, EffectiveFont, TEXT("and project a 3D HUD chevron."), FVector2D(Cx, Cy), SpacewarTacticalDraw::kTeal, 0.82f);
        Cy += 24.0;
        SpacewarTacticalDraw::DrawTextLabel(
            Canvas, EffectiveFont,
            FString::Printf(TEXT("CATALOGED BODIES: %d"), Waypoints.Num()),
            FVector2D(Cx, Cy), SpacewarTacticalDraw::kChalk, 0.80f);
    }

    // 10. Bottom Telemetry & Controls Strip
    FString DistStrip = FString::Printf(TEXT("HELIO: %.2f AU"), ShipHelioAU);
    if (DistShipToBeaconMeters >= 0.0)
    {
        DistStrip += FString::Printf(TEXT("  |  BEACON: %s"), *SpacewarTacticalDraw::FormatMetersOrAU(DistShipToBeaconMeters));
    }
    if (RaiderRangeMeters >= 0.0 && TargetEnemy)
    {
        DistStrip += FString::Printf(TEXT("  |  %s: %s [%s]"),
            *TargetEnemy->GetCallsign(),
            *SpacewarTacticalDraw::FormatMetersOrAU(RaiderRangeMeters),
            *TargetEnemy->GetStatusText());
    }
    DistStrip += TEXT("  |  [ / ] WAYPOINT  |  [+/-] ZOOM  |  [M] CLOSE  |  [G] GALAXY");

    SpacewarTacticalDraw::DrawTextLabel(
        Canvas,
        EffectiveFont,
        SpacewarTacticalDraw::TruncateWidth(Canvas, EffectiveFont, DistStrip, static_cast<float>(FrameSize.X - 32.0), 0.82f),
        FVector2D(FrameRect.Min.X + 16.0, FrameRect.Max.Y - 22.0),
        SpacewarTacticalDraw::kChalk,
        0.82f);
}
