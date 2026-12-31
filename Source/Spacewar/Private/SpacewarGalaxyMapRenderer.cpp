// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarGalaxyMapRenderer.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "SpacewarTransitController.h"

namespace SpacewarGalaxyMapDraw
{

// Industrial Celestial Cartography / Vector Glass Avionics palette (docs/VISUAL_STYLE_GUIDE.md).
const FLinearColor kBackdropColor(0.010f, 0.018f, 0.030f, 0.91f);
const FLinearColor kPanelFillColor(0.018f, 0.034f, 0.052f, 0.86f);
const FLinearColor kPanelHeaderFill(0.032f, 0.062f, 0.088f, 0.88f);
const FLinearColor kPhosphorTeal(0.28f, 0.90f, 0.84f, 1.0f);
const FLinearColor kTealBorder(0.24f, 0.78f, 0.74f, 0.72f);
const FLinearColor kTealGridDim(0.16f, 0.54f, 0.52f, 0.30f);
const FLinearColor kTealRingDim(0.20f, 0.66f, 0.64f, 0.40f);
const FLinearColor kAmberPrimary(0.95f, 0.67f, 0.25f, 1.0f);
const FLinearColor kAmberDim(0.95f, 0.67f, 0.25f, 0.62f);
const FLinearColor kAmberSelectionFill(0.95f, 0.67f, 0.25f, 0.16f);
const FLinearColor kAlertRed(1.0f, 0.28f, 0.22f, 1.0f);
const FLinearColor kAlertRedFill(0.45f, 0.08f, 0.06f, 0.45f);
const FLinearColor kReadyTealFill(0.06f, 0.28f, 0.26f, 0.55f);
const FLinearColor kChalkText(0.84f, 0.90f, 0.92f, 0.94f);
const FLinearColor kMutedSlate(0.48f, 0.58f, 0.62f, 0.82f);
const FLinearColor kTextShadow(0.0f, 0.0f, 0.0f, 0.75f);

void DrawFilledRect(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
{
    if (!Canvas || Size.X <= 0.0 || Size.Y <= 0.0)
    {
        return;
    }
    FCanvasTileItem TileItem(Pos, Size, Color);
    TileItem.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(TileItem);
}

void DrawBoxOutline(UCanvas* Canvas, const FVector2D& Pos, const FVector2D& Size, float Thickness, const FLinearColor& Color)
{
    if (!Canvas || Size.X <= 0.0 || Size.Y <= 0.0)
    {
        return;
    }
    FCanvasBoxItem BoxItem(Pos, Size);
    BoxItem.SetColor(Color);
    BoxItem.LineThickness = Thickness;
    BoxItem.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(BoxItem);
}

void DrawVectorLine(UCanvas* Canvas, const FVector2D& A, const FVector2D& B, float Thickness, const FLinearColor& Color)
{
    if (!Canvas)
    {
        return;
    }
    FCanvasLineItem LineItem(A, B);
    LineItem.SetColor(Color);
    LineItem.LineThickness = Thickness;
    LineItem.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(LineItem);
}

void DrawVectorText(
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
    FCanvasTextItem TextItem(Pos, FText::FromString(Text), Font, Color);
    TextItem.Scale = FVector2D(Scale, Scale);
    TextItem.bCentreX = bCenterX;
    TextItem.EnableShadow(kTextShadow, FVector2D(1.0, 1.0));
    Canvas->DrawItem(TextItem);
}

FString TruncateTextToWidth(UCanvas* Canvas, UFont* Font, const FString& Text, float MaxWidthPx, float Scale)
{
    if (!Canvas || !Font || Text.IsEmpty() || MaxWidthPx <= 24.0f)
    {
        return Text;
    }

    float TextW = 0.0f;
    float TextH = 0.0f;
    Canvas->StrLen(Font, FStringView(Text), TextW, TextH);
    if (TextW * Scale <= MaxWidthPx)
    {
        return Text;
    }

    FString Candidate = Text;
    while (Candidate.Len() > 4)
    {
        Candidate.LeftChopInline(1, EAllowShrinking::No);
        const FString WithEllipsis = Candidate + TEXT("...");
        Canvas->StrLen(Font, FStringView(WithEllipsis), TextW, TextH);
        if (TextW * Scale <= MaxWidthPx)
        {
            return WithEllipsis;
        }
    }
    return Candidate;
}

void DrawWrappedLines(
    UCanvas* Canvas,
    UFont* Font,
    const FString& Text,
    const FVector2D& Origin,
    float MaxWidthPx,
    float LineHeightPx,
    int32 MaxLines,
    const FLinearColor& Color,
    float Scale)
{
    if (!Canvas || !Font || Text.IsEmpty() || MaxLines <= 0)
    {
        return;
    }

    TArray<FString> Words;
    Text.ParseIntoArrayWS(Words);

    FString CurrentLine;
    int32 DrawnLines = 0;
    float CursorY = static_cast<float>(Origin.Y);

    for (int32 i = 0; i < Words.Num(); ++i)
    {
        const FString TestLine = CurrentLine.IsEmpty() ? Words[i] : (CurrentLine + TEXT(" ") + Words[i]);
        float W = 0.0f;
        float H = 0.0f;
        Canvas->StrLen(Font, FStringView(TestLine), W, H);

        if (W * Scale > MaxWidthPx && !CurrentLine.IsEmpty())
        {
            const bool bLastAllowed = (DrawnLines + 1 >= MaxLines);
            const FString OutLine = bLastAllowed
                ? TruncateTextToWidth(Canvas, Font, CurrentLine + TEXT("..."), MaxWidthPx, Scale)
                : CurrentLine;
            DrawVectorText(Canvas, Font, OutLine, FVector2D(Origin.X, CursorY), Color, Scale);
            CursorY += LineHeightPx;
            ++DrawnLines;
            if (DrawnLines >= MaxLines)
            {
                return;
            }
            CurrentLine = Words[i];
        }
        else
        {
            CurrentLine = TestLine;
        }
    }

    if (!CurrentLine.IsEmpty() && DrawnLines < MaxLines)
    {
        DrawVectorText(
            Canvas,
            Font,
            TruncateTextToWidth(Canvas, Font, CurrentLine, MaxWidthPx, Scale),
            FVector2D(Origin.X, CursorY),
            Color,
            Scale);
    }
}

void DrawCircleSegments(
    UCanvas* Canvas,
    const FVector2D& Center,
    float RadiusPx,
    int32 NumSegments,
    float Thickness,
    const FLinearColor& Color,
    const FBox2D& ClipRect,
    bool bDashed = false)
{
    if (!Canvas || RadiusPx <= 1.0f || NumSegments < 8)
    {
        return;
    }

    for (int32 i = 0; i < NumSegments; ++i)
    {
        if (bDashed && (i % 2 == 1))
        {
            continue;
        }
        const double A0 = (static_cast<double>(i) / static_cast<double>(NumSegments)) * UE_TWO_PI;
        const double A1 = (static_cast<double>(i + 1) / static_cast<double>(NumSegments)) * UE_TWO_PI;
        const FVector2D P0(Center.X + FMath::Cos(A0) * RadiusPx, Center.Y + FMath::Sin(A0) * RadiusPx);
        const FVector2D P1(Center.X + FMath::Cos(A1) * RadiusPx, Center.Y + FMath::Sin(A1) * RadiusPx);

        if (ClipRect.IsInside(P0) && ClipRect.IsInside(P1))
        {
            DrawVectorLine(Canvas, P0, P1, Thickness, Color);
        }
    }
}

void DrawDiamond(UCanvas* Canvas, const FVector2D& Center, float HalfSizePx, float Thickness, const FLinearColor& Color)
{
    const FVector2D Top(Center.X, Center.Y - HalfSizePx);
    const FVector2D Right(Center.X + HalfSizePx, Center.Y);
    const FVector2D Bottom(Center.X, Center.Y + HalfSizePx);
    const FVector2D Left(Center.X - HalfSizePx, Center.Y);
    DrawVectorLine(Canvas, Top, Right, Thickness, Color);
    DrawVectorLine(Canvas, Right, Bottom, Thickness, Color);
    DrawVectorLine(Canvas, Bottom, Left, Thickness, Color);
    DrawVectorLine(Canvas, Left, Top, Thickness, Color);
}

void DrawTargetReticle(UCanvas* Canvas, const FVector2D& Center, float RadiusPx, const FLinearColor& Color)
{
    const float Corner = RadiusPx * 0.45f;
    // Four corner brackets around locked star target
    DrawVectorLine(Canvas, FVector2D(Center.X - RadiusPx, Center.Y - RadiusPx), FVector2D(Center.X - RadiusPx + Corner, Center.Y - RadiusPx), 2.0f, Color);
    DrawVectorLine(Canvas, FVector2D(Center.X - RadiusPx, Center.Y - RadiusPx), FVector2D(Center.X - RadiusPx, Center.Y - RadiusPx + Corner), 2.0f, Color);

    DrawVectorLine(Canvas, FVector2D(Center.X + RadiusPx, Center.Y - RadiusPx), FVector2D(Center.X + RadiusPx - Corner, Center.Y - RadiusPx), 2.0f, Color);
    DrawVectorLine(Canvas, FVector2D(Center.X + RadiusPx, Center.Y - RadiusPx), FVector2D(Center.X + RadiusPx, Center.Y - RadiusPx + Corner), 2.0f, Color);

    DrawVectorLine(Canvas, FVector2D(Center.X - RadiusPx, Center.Y + RadiusPx), FVector2D(Center.X - RadiusPx + Corner, Center.Y + RadiusPx), 2.0f, Color);
    DrawVectorLine(Canvas, FVector2D(Center.X - RadiusPx, Center.Y + RadiusPx), FVector2D(Center.X - RadiusPx, Center.Y + RadiusPx - Corner), 2.0f, Color);

    DrawVectorLine(Canvas, FVector2D(Center.X + RadiusPx, Center.Y + RadiusPx), FVector2D(Center.X + RadiusPx - Corner, Center.Y + RadiusPx), 2.0f, Color);
    DrawVectorLine(Canvas, FVector2D(Center.X + RadiusPx, Center.Y + RadiusPx), FVector2D(Center.X + RadiusPx, Center.Y + RadiusPx - Corner), 2.0f, Color);
}

void DrawPanelFrame(UCanvas* Canvas, const FBox2D& Rect, const FLinearColor& FillColor, const FLinearColor& BorderColor)
{
    const FVector2D Size = Rect.GetSize();
    DrawFilledRect(Canvas, Rect.Min, Size, FillColor);
    DrawBoxOutline(Canvas, Rect.Min, Size, 1.25f, BorderColor);
}

void DrawHeaderBar(UCanvas* Canvas, UFont* Font, const FSpacewarGalaxyMapLayout& Layout, const FSpacewarGalaxyHudSnapshot& Snapshot)
{
    DrawPanelFrame(Canvas, Layout.HeaderRect, kPanelHeaderFill, kTealBorder);

    const float LeftX = static_cast<float>(Layout.HeaderRect.Min.X + 14.0);
    const float TopY = static_cast<float>(Layout.HeaderRect.Min.Y + 6.0);
    const float MidY = static_cast<float>(Layout.HeaderRect.Min.Y + 23.0);
    const float RightEdgeX = static_cast<float>(Layout.HeaderRect.Max.X - 14.0);

    const FString ActiveGalTitle = FString::Printf(
        TEXT("GALACTIC CARTOGRAPHY  //  GALAXY %d/%d: %s [%s] (%.2f MLY)"),
        Snapshot.ActiveGalaxyIndex + 1,
        FMath::Max(1, Snapshot.GalaxyCatalog.Num()),
        *Snapshot.ActiveGalaxyName.ToUpper(),
        *Snapshot.ActiveGalaxyMorphology.ToUpper(),
        Snapshot.ActiveGalaxyDistanceMly);
    DrawVectorText(
        Canvas,
        Font,
        TruncateTextToWidth(Canvas, Font, ActiveGalTitle, static_cast<float>(Layout.HeaderRect.GetSize().X - 315.0), 1.02f),
        FVector2D(LeftX, TopY),
        kAmberPrimary,
        1.02f);

    const FString OriginLine = FString::Printf(
        TEXT("ORIGIN: %s [%s]  |  SECTOR [%d, %d, %d]  |  GALACTIC (%.1f, %.1f, %.1f) LY  |  JUMPS: %d"),
        *Snapshot.ActiveSystemName,
        *Snapshot.ActiveSpectralClassLabel,
        Snapshot.ActiveSectorIndex.X,
        Snapshot.ActiveSectorIndex.Y,
        Snapshot.ActiveSectorIndex.Z,
        Snapshot.ActiveGalaxyCoordinatesLy.X,
        Snapshot.ActiveGalaxyCoordinatesLy.Y,
        Snapshot.ActiveGalaxyCoordinatesLy.Z,
        Snapshot.CompletedJumpCount);
    DrawVectorText(
        Canvas,
        Font,
        TruncateTextToWidth(Canvas, Font, OriginLine, static_cast<float>(Layout.HeaderRect.GetSize().X - 315.0), 0.88f),
        FVector2D(LeftX, MidY),
        kPhosphorTeal,
        0.88f);

    const FString StreamStr = FString::Printf(
        TEXT("50-LY SECTORS  LOADED:%d  CACHE:%d  ASYNC:%d"),
        Snapshot.LoadedSectorCount,
        Snapshot.CachedSectorCount,
        Snapshot.PendingAsyncSectorCount);
    DrawVectorText(Canvas, Font, StreamStr, FVector2D(RightEdgeX - 285.0f, TopY + 2.0f), kChalkText, 0.85f);

    // Multi-Galaxy Selector Bar (1-5 / PgUp / PgDn)
    const int32 GalCount = Snapshot.GalaxyCatalog.Num();
    if (GalCount > 0 && Layout.GalaxyBarRect.GetSize().X > 120.0 && Layout.GalaxyBarRect.GetSize().Y >= 16.0)
    {
        const double BarX0 = Layout.GalaxyBarRect.Min.X;
        const double BarY0 = Layout.GalaxyBarRect.Min.Y;
        const double BarH = Layout.GalaxyBarRect.GetSize().Y;
        const double HintW = 128.0;
        const double TabsW = FMath::Max(100.0, Layout.GalaxyBarRect.GetSize().X - HintW - 8.0);
        const double TabGap = 6.0;
        const double TabW = (TabsW - TabGap * static_cast<double>(GalCount - 1)) / static_cast<double>(GalCount);

        for (int32 i = 0; i < GalCount; ++i)
        {
            const FSpacewarGalaxyCatalogItem& Gal = Snapshot.GalaxyCatalog[i];
            const FVector2D TabPos(BarX0 + static_cast<double>(i) * (TabW + TabGap), BarY0);
            const FVector2D TabSize(TabW, BarH);
            const bool bActive = Gal.bIsActive || (i == Snapshot.ActiveGalaxyIndex);

            DrawFilledRect(Canvas, TabPos, TabSize, bActive ? kAmberSelectionFill : FLinearColor(0.014f, 0.028f, 0.044f, 0.78f));
            DrawBoxOutline(Canvas, TabPos, TabSize, bActive ? 1.4f : 0.9f, bActive ? kAmberPrimary : kTealGridDim);

            const FString TabLabel = FString::Printf(
                TEXT("[%d] %s (%s)"),
                i + 1,
                *Gal.Name,
                *Gal.MorphologyLabel);
            DrawVectorText(
                Canvas,
                Font,
                TruncateTextToWidth(Canvas, Font, TabLabel, static_cast<float>(TabW - 10.0), 0.78f),
                TabPos + FVector2D(5.0, 4.0),
                bActive ? kAmberPrimary : kPhosphorTeal,
                0.78f);
        }

        DrawVectorText(
            Canvas,
            Font,
            TEXT("[PgUp/PgDn] GALAXY"),
            FVector2D(BarX0 + TabsW + 8.0, BarY0 + 4.0),
            kAmberDim,
            0.78f);
    }
}

void DrawStarChart(UCanvas* Canvas, UFont* Font, const FSpacewarGalaxyMapLayout& Layout, const FSpacewarGalaxyHudSnapshot& Snapshot)
{
    DrawPanelFrame(Canvas, Layout.StarChartRect, kPanelFillColor, kTealBorder);

    const FBox2D InnerClip(
        Layout.StarChartRect.Min + FVector2D(8.0, 26.0),
        Layout.StarChartRect.Max - FVector2D(8.0, 26.0));

    DrawVectorText(
        Canvas,
        Font,
        FString::Printf(TEXT("NEIGHBORING %.0f-LY SECTOR PROJECTION  (CATALOG: %d SYSTEMS)"), Snapshot.SectorSizeLy, Snapshot.CatalogEntries.Num()),
        Layout.StarChartRect.Min + FVector2D(12.0, 6.0),
        kAmberPrimary,
        0.95f);

    const double SectorSize = FMath::Max(10.0, Snapshot.SectorSizeLy);
    const double PixelsPerLy = static_cast<double>(Layout.ChartRadiusPx) / FMath::Max(10.0, Layout.MapExtentLy);

    // 1. Draw true 50-ly sector grid lines relative to ActiveGalaxyCoordinatesLy.
    const double MinWorldX = Snapshot.ActiveGalaxyCoordinatesLy.X - Layout.MapExtentLy * 1.4;
    const double MaxWorldX = Snapshot.ActiveGalaxyCoordinatesLy.X + Layout.MapExtentLy * 1.4;
    const double MinWorldY = Snapshot.ActiveGalaxyCoordinatesLy.Y - Layout.MapExtentLy * 1.4;
    const double MaxWorldY = Snapshot.ActiveGalaxyCoordinatesLy.Y + Layout.MapExtentLy * 1.4;

    const int32 FirstSecX = FMath::FloorToInt32(MinWorldX / SectorSize);
    const int32 LastSecX = FMath::CeilToInt32(MaxWorldX / SectorSize);
    for (int32 Sx = FirstSecX; Sx <= LastSecX; ++Sx)
    {
        const double WorldX = static_cast<double>(Sx) * SectorSize;
        const double ScreenX = Layout.ChartCenter.X + (WorldX - Snapshot.ActiveGalaxyCoordinatesLy.X) * PixelsPerLy;
        if (ScreenX >= InnerClip.Min.X && ScreenX <= InnerClip.Max.X)
        {
            DrawVectorLine(
                Canvas,
                FVector2D(ScreenX, InnerClip.Min.Y),
                FVector2D(ScreenX, InnerClip.Max.Y),
                1.0f,
                kTealGridDim);
            DrawVectorText(
                Canvas,
                Font,
                FString::Printf(TEXT("X:%d"), Sx),
                FVector2D(ScreenX + 3.0, InnerClip.Min.Y + 2.0),
                kMutedSlate,
                0.78f);
        }
    }

    const int32 FirstSecY = FMath::FloorToInt32(MinWorldY / SectorSize);
    const int32 LastSecY = FMath::CeilToInt32(MaxWorldY / SectorSize);
    for (int32 Sy = FirstSecY; Sy <= LastSecY; ++Sy)
    {
        const double WorldY = static_cast<double>(Sy) * SectorSize;
        const double ScreenY = Layout.ChartCenter.Y + (WorldY - Snapshot.ActiveGalaxyCoordinatesLy.Y) * PixelsPerLy;
        if (ScreenY >= InnerClip.Min.Y && ScreenY <= InnerClip.Max.Y)
        {
            DrawVectorLine(
                Canvas,
                FVector2D(InnerClip.Min.X, ScreenY),
                FVector2D(InnerClip.Max.X, ScreenY),
                1.0f,
                kTealGridDim);
            DrawVectorText(
                Canvas,
                Font,
                FString::Printf(TEXT("Y:%d"), Sy),
                FVector2D(InnerClip.Min.X + 4.0, ScreenY + 2.0),
                kMutedSlate,
                0.78f);
        }
    }

    // Subtle origin axis crosshairs
    DrawVectorLine(Canvas, FVector2D(InnerClip.Min.X, Layout.ChartCenter.Y), FVector2D(InnerClip.Max.X, Layout.ChartCenter.Y), 1.0f, FLinearColor(0.24f, 0.78f, 0.74f, 0.16f));
    DrawVectorLine(Canvas, FVector2D(Layout.ChartCenter.X, InnerClip.Min.Y), FVector2D(Layout.ChartCenter.X, InnerClip.Max.Y), 1.0f, FLinearColor(0.24f, 0.78f, 0.74f, 0.16f));

    // 2. Concentric 50-ly reference ring and effective Jump Range Ring.
    const float Ref50RadiusPx = static_cast<float>(50.0 * PixelsPerLy);
    DrawCircleSegments(Canvas, Layout.ChartCenter, Ref50RadiusPx, 56, 1.0f, kTealRingDim, InnerClip, true);
    if (Layout.ChartCenter.Y - Ref50RadiusPx > InnerClip.Min.Y + 10.0)
    {
        DrawVectorText(
            Canvas,
            Font,
            TEXT("50 LY"),
            FVector2D(Layout.ChartCenter.X + 6.0, Layout.ChartCenter.Y - Ref50RadiusPx - 12.0),
            kMutedSlate,
            0.78f);
    }

    const bool bDriveCapable = (Snapshot.EffectiveJumpRangeLy > 0.1);
    const float JumpRingRadiusPx = static_cast<float>(
        (bDriveCapable ? Snapshot.EffectiveJumpRangeLy : Snapshot.BaseJumpRangeLy) * PixelsPerLy);
    const FLinearColor JumpRingColor = bDriveCapable ? kAmberDim : FLinearColor(1.0f, 0.28f, 0.22f, 0.55f);
    DrawCircleSegments(Canvas, Layout.ChartCenter, JumpRingRadiusPx, 72, 1.6f, JumpRingColor, InnerClip, !bDriveCapable);

    const FString RangeLabel = bDriveCapable
        ? FString::Printf(TEXT("JUMP RANGE %.0f LY (DRIVE %.0f%%)"), Snapshot.EffectiveJumpRangeLy, Snapshot.MainDriveEfficiency * 100.0)
        : TEXT("MAIN DRIVE OFFLINE / BELOW 35%");
    const double LabelY = FMath::Clamp(Layout.ChartCenter.Y + JumpRingRadiusPx + 3.0, InnerClip.Min.Y + 14.0, InnerClip.Max.Y - 14.0);
    DrawVectorText(Canvas, Font, RangeLabel, FVector2D(Layout.ChartCenter.X, LabelY), bDriveCapable ? kAmberPrimary : kAlertRed, 0.82f, true);

    // 3. Draw faint Meridian links from current system to reachable Lattice Beacon systems.
    for (const FSpacewarGalaxyMapEntry& Entry : Snapshot.CatalogEntries)
    {
        if (!Entry.bHasLatticeBeacon || !Entry.bWithinJumpRange)
        {
            continue;
        }
        const FVector2D ScreenPt = FSpacewarGalaxyMapRenderer::ProjectGalaxyToChart(
            Layout, Snapshot.ActiveGalaxyCoordinatesLy, Entry.GalaxyCoordinatesLy);
        if (InnerClip.IsInside(ScreenPt))
        {
            DrawVectorLine(Canvas, Layout.ChartCenter, ScreenPt, 1.0f, FLinearColor(0.95f, 0.67f, 0.25f, 0.20f));
        }
    }

    // 4. Draw selected Meridian geodesic vector before star nodes so nodes sit crisply on top.
    if (Snapshot.CatalogEntries.IsValidIndex(Snapshot.SelectedTargetIndex))
    {
        const FSpacewarGalaxyMapEntry& Sel = Snapshot.CatalogEntries[Snapshot.SelectedTargetIndex];
        const FVector2D SelPt = FSpacewarGalaxyMapRenderer::ProjectGalaxyToChart(
            Layout, Snapshot.ActiveGalaxyCoordinatesLy, Sel.GalaxyCoordinatesLy);
        const FVector2D ClampedSelPt(
            FMath::Clamp(SelPt.X, InnerClip.Min.X, InnerClip.Max.X),
            FMath::Clamp(SelPt.Y, InnerClip.Min.Y, InnerClip.Max.Y));

        const FLinearColor VectorColor = Snapshot.bCanExecuteJump ? kAmberPrimary : kAlertRed;
        DrawVectorLine(Canvas, Layout.ChartCenter, ClampedSelPt, 2.0f, VectorColor);

        const FVector2D MidPt = (Layout.ChartCenter + ClampedSelPt) * 0.5;
        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("%.1f LY"), Sel.DistanceLy),
            MidPt + FVector2D(6.0, -10.0),
            VectorColor,
            0.86f);
    }

    // 5. Render nearby star systems with 2.5D Z-elevation stalks, spectral coloring, and beacon halos.
    int32 LabeledCount = 0;
    for (int32 i = 0; i < Snapshot.CatalogEntries.Num(); ++i)
    {
        const FSpacewarGalaxyMapEntry& Entry = Snapshot.CatalogEntries[i];
        FVector2D PlanarFootprint = FVector2D::ZeroVector;
        const FVector2D StarPt = FSpacewarGalaxyMapRenderer::ProjectGalaxyToChart(
            Layout, Snapshot.ActiveGalaxyCoordinatesLy, Entry.GalaxyCoordinatesLy, &PlanarFootprint);

        if (!InnerClip.IsInside(StarPt))
        {
            continue;
        }

        // Subtle Z-offset stalk for 3D galactic elevation clarity.
        if (InnerClip.IsInside(PlanarFootprint) && FVector2D::DistSquared(PlanarFootprint, StarPt) > 4.0)
        {
            DrawVectorLine(Canvas, PlanarFootprint, StarPt, 1.0f, FLinearColor(0.28f, 0.90f, 0.84f, 0.25f));
            DrawFilledRect(Canvas, PlanarFootprint - FVector2D(1.5, 1.5), FVector2D(3.0, 3.0), FLinearColor(0.28f, 0.90f, 0.84f, 0.35f));
        }

        FLinearColor NodeColor = Entry.SpectralColor;
        if (!Entry.bWithinJumpRange && !Entry.bIsSelected)
        {
            NodeColor.A = 0.45f;
        }

        const float CoreSize = Entry.bIsSelected ? 8.0f : (Entry.bHasLatticeBeacon ? 6.5f : 5.0f);
        if (Entry.bDiscovered || Entry.bIsSelected)
        {
            DrawFilledRect(
                Canvas,
                StarPt - FVector2D(CoreSize * 0.5f, CoreSize * 0.5f),
                FVector2D(CoreSize, CoreSize),
                NodeColor);
        }
        else
        {
            DrawBoxOutline(
                Canvas,
                StarPt - FVector2D(CoreSize * 0.5f, CoreSize * 0.5f),
                FVector2D(CoreSize, CoreSize),
                1.5f,
                NodeColor);
        }

        if (Entry.bHasLatticeBeacon)
        {
            DrawDiamond(Canvas, StarPt, CoreSize + 3.0f, 1.25f, Entry.bWithinJumpRange ? kAmberPrimary : kAmberDim);
        }

        if (Entry.bIsSelected)
        {
            DrawTargetReticle(Canvas, StarPt, 13.0f, Snapshot.bCanExecuteJump ? kAmberPrimary : kAlertRed);
        }

        const bool bShouldLabel = Entry.bIsSelected || (LabeledCount < 10 && (i < 6 || Entry.bHasLatticeBeacon));
        if (bShouldLabel && StarPt.X + 90.0 < InnerClip.Max.X && StarPt.Y - 8.0 > InnerClip.Min.Y)
        {
            const FString Tag = Entry.bHasLatticeBeacon
                ? FString::Printf(TEXT("[%d] %s *"), Entry.CatalogIndex, *Entry.SystemName)
                : FString::Printf(TEXT("[%d] %s"), Entry.CatalogIndex, *Entry.SystemName);
            const FLinearColor LabelCol = Entry.bIsSelected
                ? kAmberPrimary
                : (Entry.bWithinJumpRange ? kPhosphorTeal : kMutedSlate);
            DrawVectorText(Canvas, Font, Tag, StarPt + FVector2D(9.0, -7.0), LabelCol, Entry.bIsSelected ? 0.90f : 0.80f);
            ++LabeledCount;
        }
    }

    // 6. Render Active System origin marker at ChartCenter.
    DrawDiamond(Canvas, Layout.ChartCenter, 9.0f, 1.75f, kAmberPrimary);
    DrawFilledRect(Canvas, Layout.ChartCenter - FVector2D(3.5, 3.5), FVector2D(7.0, 7.0), Snapshot.ActiveSpectralColor);
    DrawVectorText(
        Canvas,
        Font,
        FString::Printf(TEXT("%s [YOU]"), *Snapshot.ActiveSystemName),
        Layout.ChartCenter + FVector2D(12.0, -8.0),
        kAmberPrimary,
        0.92f);

    // 7. Bottom legend bar inside StarChartRect.
    const FVector2D LegendPos(Layout.StarChartRect.Min.X + 12.0, Layout.StarChartRect.Max.Y - 19.0);
    DrawVectorText(
        Canvas,
        Font,
        TruncateTextToWidth(
            Canvas,
            Font,
            TEXT("<*> LATTICE BEACON  |  [#] DISCOVERED  |  [G] CLOSE  |  [ / ] TARGET  |  [J] JUMP  |  [PgUp/PgDn] GALAXY"),
            static_cast<float>(Layout.StarChartRect.GetSize().X - 24.0),
            0.82f),
        LegendPos,
        kChalkText,
        0.82f);
}

void DrawTelemetryPanel(UCanvas* Canvas, UFont* Font, const FSpacewarGalaxyMapLayout& Layout, const FSpacewarGalaxyHudSnapshot& Snapshot)
{
    DrawPanelFrame(Canvas, Layout.TelemetryRect, kPanelFillColor, kTealBorder);

    const float X = static_cast<float>(Layout.TelemetryRect.Min.X + 12.0);
    const float W = static_cast<float>(Layout.TelemetryRect.GetSize().X - 24.0);
    float Y = static_cast<float>(Layout.TelemetryRect.Min.Y + 8.0);

    DrawVectorText(Canvas, Font, TEXT("TRANSIT TELEMETRY  //  TARGET LOCK"), FVector2D(X, Y), kAmberPrimary, 0.98f);
    Y += 20.0f;

    // Main Drive efficiency bar
    const bool bDriveOk = (Snapshot.MainDriveEfficiency >= Snapshot.MinDriveEfficiencyRequired);
    DrawVectorText(
        Canvas,
        Font,
        FString::Printf(TEXT("MAIN DRIVE: %.0f%% (MIN %.0f%%)   |   FUEL: %.0f KG"),
            Snapshot.MainDriveEfficiency * 100.0,
            Snapshot.MinDriveEfficiencyRequired * 100.0,
            Snapshot.AvailablePropellantKg),
        FVector2D(X, Y),
        bDriveOk ? kPhosphorTeal : kAlertRed,
        0.88f);
    Y += 16.0f;

    const float BarW = FMath::Max(60.0f, W);
    const float BarH = 7.0f;
    DrawFilledRect(Canvas, FVector2D(X, Y), FVector2D(BarW, BarH), FLinearColor(0.06f, 0.12f, 0.15f, 0.9f));
    DrawFilledRect(
        Canvas,
        FVector2D(X, Y),
        FVector2D(BarW * static_cast<float>(FMath::Clamp(Snapshot.MainDriveEfficiency, 0.0, 1.0)), BarH),
        bDriveOk ? kPhosphorTeal : kAlertRed);
    const float MinTickX = X + BarW * static_cast<float>(FMath::Clamp(Snapshot.MinDriveEfficiencyRequired, 0.0, 1.0));
    DrawVectorLine(Canvas, FVector2D(MinTickX, Y - 2.0f), FVector2D(MinTickX, Y + BarH + 2.0f), 1.5f, kAmberPrimary);
    Y += 16.0f;

    // Selected target detailed block
    if (Snapshot.CatalogEntries.IsValidIndex(Snapshot.SelectedTargetIndex))
    {
        const FSpacewarGalaxyMapEntry& Target = Snapshot.CatalogEntries[Snapshot.SelectedTargetIndex];
        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("TARGET [%d]: %s   [CLASS %s]"), Target.CatalogIndex, *Target.SystemName, *Target.SpectralClassLabel),
            FVector2D(X, Y),
            kAmberPrimary,
            0.94f);
        Y += 17.0f;

        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("SECTOR [%d, %d, %d]   |   DISTANCE: %.2f LY"),
                Target.SectorIndex.X, Target.SectorIndex.Y, Target.SectorIndex.Z, Target.DistanceLy),
            FVector2D(X, Y),
            Target.bWithinJumpRange ? kPhosphorTeal : kAlertRed,
            0.86f);
        Y += 16.0f;

        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("COORDS: (%.1f, %.1f, %.1f) LY"),
                Target.GalaxyCoordinatesLy.X, Target.GalaxyCoordinatesLy.Y, Target.GalaxyCoordinatesLy.Z),
            FVector2D(X, Y),
            kChalkText,
            0.84f);
        Y += 16.0f;

        const bool bAffordable = (Snapshot.AvailablePropellantKg >= Target.EstimatedPropellantCostKg);
        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("BEACON: %s   |   BURN: %.0f KG"),
                Target.bHasLatticeBeacon ? TEXT("MERIDIAN (-20%)") : TEXT("NONE"),
                Target.EstimatedPropellantCostKg),
            FVector2D(X, Y),
            bAffordable ? kPhosphorTeal : kAlertRed,
            0.86f);
        Y += 16.0f;

        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("CHART: %s   |   RANGE: %s"),
                Target.bDiscovered ? TEXT("DISCOVERED") : TEXT("UNCHARTED"),
                Target.bWithinJumpRange ? TEXT("IN ENVELOPE") : TEXT("OUT OF RANGE")),
            FVector2D(X, Y),
            kChalkText,
            0.84f);
        Y += 20.0f;
    }
    else
    {
        DrawVectorText(Canvas, Font, TEXT("NO TARGET LOCKED"), FVector2D(X, Y), kAmberDim, 0.94f);
        Y += 18.0f;
        DrawVectorText(Canvas, Font, TEXT("Press [ / ] or click a star to plot Meridian."), FVector2D(X, Y), kMutedSlate, 0.85f);
        Y += 64.0f;
    }

    // Status Banner Box
    const float BannerH = 22.0f;
    DrawFilledRect(Canvas, FVector2D(X, Y), FVector2D(W, BannerH), Snapshot.bCanExecuteJump ? kReadyTealFill : kAlertRedFill);
    DrawBoxOutline(Canvas, FVector2D(X, Y), FVector2D(W, BannerH), 1.0f, Snapshot.bCanExecuteJump ? kPhosphorTeal : kAlertRed);
    DrawVectorText(
        Canvas,
        Font,
        TruncateTextToWidth(Canvas, Font, Snapshot.JumpStatusMessage, W - 12.0f, 0.85f),
        FVector2D(X + 6.0f, Y + 4.0f),
        Snapshot.bCanExecuteJump ? kAmberPrimary : kAlertRed,
        0.85f);
    Y += BannerH + 10.0f;

    // Compact nearby navigable catalog list
    const float BottomLimit = static_cast<float>(Layout.TelemetryRect.Max.Y - 12.0);
    if (Y + 18.0f < BottomLimit)
    {
        DrawVectorText(Canvas, Font, TEXT("NEARBY NAVIGABLE SYSTEMS"), FVector2D(X, Y), kAmberDim, 0.84f);
        Y += 16.0f;

        const int32 MaxVisibleRows = FMath::Max(0, static_cast<int32>((BottomLimit - Y) / 16.0f));
        const int32 StartIdx = (Snapshot.SelectedTargetIndex >= MaxVisibleRows && MaxVisibleRows > 0)
            ? (Snapshot.SelectedTargetIndex - MaxVisibleRows + 1)
            : 0;

        for (int32 Row = 0; Row < MaxVisibleRows; ++Row)
        {
            const int32 Idx = StartIdx + Row;
            if (!Snapshot.CatalogEntries.IsValidIndex(Idx))
            {
                break;
            }
            const FSpacewarGalaxyMapEntry& Entry = Snapshot.CatalogEntries[Idx];
            if (Entry.bIsSelected)
            {
                DrawFilledRect(Canvas, FVector2D(X - 2.0f, Y - 1.0f), FVector2D(W + 4.0f, 15.0f), kAmberSelectionFill);
            }

            const FString RowText = FString::Printf(
                TEXT("[%d] %-10s %-3s %5.1f ly %s%s"),
                Entry.CatalogIndex,
                *Entry.SystemName,
                *Entry.SpectralClassLabel,
                Entry.DistanceLy,
                Entry.bHasLatticeBeacon ? TEXT("[B]") : TEXT("   "),
                Entry.bDiscovered ? TEXT(" [D]") : TEXT(""));
            const FLinearColor RowColor = Entry.bIsSelected
                ? kAmberPrimary
                : (Entry.bWithinJumpRange ? kPhosphorTeal : kMutedSlate);
            DrawVectorText(
                Canvas,
                Font,
                TruncateTextToWidth(Canvas, Font, RowText, W, 0.82f),
                FVector2D(X, Y),
                RowColor,
                0.82f);
            Y += 16.0f;
        }
    }
}

void DrawDiscoveryAndMissionPanel(UCanvas* Canvas, UFont* Font, const FSpacewarGalaxyMapLayout& Layout, const FSpacewarGalaxyHudSnapshot& Snapshot)
{
    DrawPanelFrame(Canvas, Layout.LogPanelRect, kPanelFillColor, kTealBorder);

    const float X = static_cast<float>(Layout.LogPanelRect.Min.X + 12.0);
    const float W = static_cast<float>(Layout.LogPanelRect.GetSize().X - 24.0);
    const float BottomLimit = static_cast<float>(Layout.LogPanelRect.Max.Y - 10.0);
    float Y = static_cast<float>(Layout.LogPanelRect.Min.Y + 8.0);

    // 1. Mission Log section
    const FString CampaignHeader = Snapshot.CampaignTitle.IsEmpty()
        ? TEXT("MISSION LOG  //  ACT I")
        : FString::Printf(TEXT("MISSION LOG  //  %s"), *Snapshot.CampaignTitle);
    DrawVectorText(Canvas, Font, TruncateTextToWidth(Canvas, Font, CampaignHeader, W, 0.94f), FVector2D(X, Y), kAmberPrimary, 0.94f);
    Y += 18.0f;

    if (!Snapshot.ActiveObjectiveText.IsEmpty())
    {
        DrawWrappedLines(Canvas, Font, Snapshot.ActiveObjectiveText, FVector2D(X, Y), W, 14.0f, 2, kChalkText, 0.83f);
        Y += 30.0f;
    }

    for (const FSpacewarMissionStageEntry& Stage : Snapshot.MissionStages)
    {
        if (Y + 15.0f > Layout.LogPanelRect.Min.Y + Layout.LogPanelRect.GetSize().Y * 0.48)
        {
            break;
        }
        const TCHAR* Prefix = Stage.bCompleted ? TEXT("[X]") : (Stage.bActive ? TEXT("[>]") : TEXT("[ ]"));
        const FLinearColor StageCol = Stage.bCompleted ? kPhosphorTeal : (Stage.bActive ? kAmberPrimary : kMutedSlate);
        DrawVectorText(
            Canvas,
            Font,
            TruncateTextToWidth(Canvas, Font, FString::Printf(TEXT("%s %s"), Prefix, *Stage.Title), W, 0.83f),
            FVector2D(X, Y),
            StageCol,
            0.83f);
        Y += 15.0f;
    }

    // Act II: The Meridian Rift & Planetary Biome Survey status rows
    if (Y + 32.0f < BottomLimit - 34.0f)
    {
        Y += 2.0f;
        const FString Act2Line = FString::Printf(
            TEXT("ACT II [%d/%d]: %s"),
            Snapshot.ActTwoCompletedStages,
            FMath::Max(1, Snapshot.ActTwoTotalStages),
            Snapshot.ActTwoStageTitle.IsEmpty() ? TEXT("The Meridian Rift") : *Snapshot.ActTwoStageTitle);
        DrawVectorText(
            Canvas,
            Font,
            TruncateTextToWidth(Canvas, Font, Act2Line, W, 0.82f),
            FVector2D(X, Y),
            Snapshot.bActTwoCompleted ? kPhosphorTeal : kAmberPrimary,
            0.82f);
        Y += 15.0f;

        const FString BiomeLine = Snapshot.LastBiomeSurveySummary.IsEmpty()
            ? TEXT("BIOME SURVEY: Press [B] in low orbit to chart surface biomes")
            : FString::Printf(TEXT("BIOME SURVEY: %s"), *Snapshot.LastBiomeSurveySummary);
        DrawVectorText(
            Canvas,
            Font,
            TruncateTextToWidth(Canvas, Font, BiomeLine, W, 0.80f),
            FVector2D(X, Y),
            Snapshot.LastBiomeSurveySummary.IsEmpty() ? kMutedSlate : kPhosphorTeal,
            0.80f);
        Y += 15.0f;
    }

    // Divider line between Mission Log and Discovery Log
    Y += 4.0f;
    DrawVectorLine(Canvas, FVector2D(X, Y), FVector2D(X + W, Y), 1.0f, kTealBorder);
    Y += 8.0f;

    // 2. Discovery Log section
    DrawVectorText(
        Canvas,
        Font,
        FString::Printf(TEXT("DISCOVERY LOG  //  DISC %d/%d  SCAN %d  DATA %d CR"),
            Snapshot.DiscoveredCount,
            Snapshot.TotalSignalCount,
            Snapshot.ScannedCount,
            Snapshot.ExplorationDataCredits),
        FVector2D(X, Y),
        kAmberPrimary,
        0.90f);
    Y += 18.0f;

    if (Snapshot.DiscoveryLog.Num() == 0)
    {
        DrawVectorText(Canvas, Font, TEXT("No active system signals logged. Press [Tab] to sweep sensors."), FVector2D(X, Y), kMutedSlate, 0.83f);
        return;
    }

    int32 RenderedSignals = 0;
    for (const FSpacewarDiscoveryLogEntry& Entry : Snapshot.DiscoveryLog)
    {
        if (Y + 16.0f > BottomLimit - 14.0f)
        {
            break;
        }

        const bool bUndiscovered = Entry.StateLabel.Equals(TEXT("UNDISCOVERED"));
        const FLinearColor RowColor = Entry.bStoryRelevant
            ? kAmberPrimary
            : (bUndiscovered ? kMutedSlate : kPhosphorTeal);
        const FString NameShown = bUndiscovered ? TEXT("<Unresolved Signal>") : Entry.EntityName;
        const FString Line = FString::Printf(
            TEXT("[%-5s] %-18s %-6s %3.0f%%"),
            *Entry.StateLabel.Left(5),
            *NameShown,
            *Entry.KindLabel,
            Entry.ScanProgress * 100.0f);

        DrawVectorText(
            Canvas,
            Font,
            TruncateTextToWidth(Canvas, Font, Line, W, 0.81f),
            FVector2D(X, Y),
            RowColor,
            0.81f);
        Y += 15.0f;
        ++RenderedSignals;
    }

    const int32 Remaining = Snapshot.DiscoveryLog.Num() - RenderedSignals;
    if (Remaining > 0 && Y + 12.0f <= BottomLimit)
    {
        DrawVectorText(
            Canvas,
            Font,
            FString::Printf(TEXT("(+%d more system signals)"), Remaining),
            FVector2D(X, Y),
            kMutedSlate,
            0.80f);
    }
}

} // namespace SpacewarGalaxyMapDraw

void FSpacewarGalaxyMapRenderer::DrawGalaxyMap(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    USpacewarTransitController* TransitController)
{
    if (!Canvas || !TransitController || !TransitController->IsGalaxyMapVisible())
    {
        return;
    }

    TransitController->PollStreamingUpdates(nullptr);
    const FSpacewarGalaxyHudSnapshot Snapshot = TransitController->BuildHudSnapshot();
    DrawGalaxyMapSnapshot(Canvas, Font, ViewportBounds, Snapshot);
}

void FSpacewarGalaxyMapRenderer::DrawGalaxyMap(
    UCanvas* Canvas,
    UFont* Font,
    const FVector2D& ViewportSize,
    USpacewarTransitController* TransitController)
{
    DrawGalaxyMap(Canvas, Font, FBox2D(FVector2D::ZeroVector, ViewportSize), TransitController);
}

void FSpacewarGalaxyMapRenderer::DrawGalaxyMapSnapshot(
    UCanvas* Canvas,
    UFont* Font,
    const FBox2D& ViewportBounds,
    const FSpacewarGalaxyHudSnapshot& Snapshot)
{
    if (!Canvas)
    {
        return;
    }

    UFont* EffectiveFont = Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr);
    const double ReferenceRangeLy = (Snapshot.EffectiveJumpRangeLy > 1.0)
        ? Snapshot.EffectiveJumpRangeLy
        : Snapshot.BaseJumpRangeLy;
    const FSpacewarGalaxyMapLayout Layout = ComputeLayout(ViewportBounds, ReferenceRangeLy);

    // Outer deep-space glass backdrop & border
    SpacewarGalaxyMapDraw::DrawPanelFrame(
        Canvas,
        Layout.OverlayFrame,
        SpacewarGalaxyMapDraw::kBackdropColor,
        SpacewarGalaxyMapDraw::kAmberDim);

    SpacewarGalaxyMapDraw::DrawHeaderBar(Canvas, EffectiveFont, Layout, Snapshot);
    SpacewarGalaxyMapDraw::DrawStarChart(Canvas, EffectiveFont, Layout, Snapshot);
    SpacewarGalaxyMapDraw::DrawTelemetryPanel(Canvas, EffectiveFont, Layout, Snapshot);
    SpacewarGalaxyMapDraw::DrawDiscoveryAndMissionPanel(Canvas, EffectiveFont, Layout, Snapshot);
}

FSpacewarGalaxyMapLayout FSpacewarGalaxyMapRenderer::ComputeLayout(
    const FBox2D& ViewportBounds,
    double BaseOrEffectiveJumpRangeLy)
{
    FSpacewarGalaxyMapLayout Layout;
    const FVector2D ViewSize = ViewportBounds.GetSize();
    const double SafeW = FMath::Max(640.0, ViewSize.X);
    const double SafeH = FMath::Max(420.0, ViewSize.Y);
    Layout.ViewportBounds = FBox2D(ViewportBounds.Min, ViewportBounds.Min + FVector2D(SafeW, SafeH));

    const double MarginX = FMath::Clamp(SafeW * 0.04, 18.0, 64.0);
    const double MarginY = FMath::Clamp(SafeH * 0.05, 18.0, 56.0);
    Layout.OverlayFrame = FBox2D(
        Layout.ViewportBounds.Min + FVector2D(MarginX, MarginY),
        Layout.ViewportBounds.Max - FVector2D(MarginX, MarginY));

    const double Pad = 12.0;
    const double HeaderH = 74.0;
    Layout.HeaderRect = FBox2D(
        Layout.OverlayFrame.Min + FVector2D(Pad, Pad),
        FVector2D(Layout.OverlayFrame.Max.X - Pad, Layout.OverlayFrame.Min.Y + Pad + HeaderH));
    Layout.GalaxyBarRect = FBox2D(
        Layout.HeaderRect.Min + FVector2D(12.0, 44.0),
        FVector2D(Layout.HeaderRect.Max.X - 12.0, Layout.HeaderRect.Max.Y - 6.0));

    const double BodyTop = Layout.HeaderRect.Max.Y + Pad;
    const double BodyBottom = Layout.OverlayFrame.Max.Y - Pad;
    const double BodyWidth = (Layout.OverlayFrame.Max.X - Pad) - (Layout.OverlayFrame.Min.X + Pad);
    const double BodyHeight = FMath::Max(200.0, BodyBottom - BodyTop);

    const double LeftW = BodyWidth * 0.59;
    const double LeftX0 = Layout.OverlayFrame.Min.X + Pad;
    const double LeftX1 = LeftX0 + LeftW;
    const double RightX0 = LeftX1 + Pad;
    const double RightX1 = Layout.OverlayFrame.Max.X - Pad;

    Layout.StarChartRect = FBox2D(FVector2D(LeftX0, BodyTop), FVector2D(LeftX1, BodyBottom));

    const double TelemetryH = BodyHeight * 0.48;
    Layout.TelemetryRect = FBox2D(FVector2D(RightX0, BodyTop), FVector2D(RightX1, BodyTop + TelemetryH));
    Layout.LogPanelRect = FBox2D(FVector2D(RightX0, Layout.TelemetryRect.Max.Y + Pad), FVector2D(RightX1, BodyBottom));

    Layout.ChartCenter = Layout.StarChartRect.GetCenter();
    const FVector2D ChartSize = Layout.StarChartRect.GetSize();
    Layout.ChartRadiusPx = static_cast<float>(FMath::Max(60.0, FMath::Min(ChartSize.X - 48.0, ChartSize.Y - 76.0) * 0.46));
    Layout.MapExtentLy = FMath::Max(80.0, BaseOrEffectiveJumpRangeLy * 1.22);

    return Layout;
}

FVector2D FSpacewarGalaxyMapRenderer::ProjectGalaxyToChart(
    const FSpacewarGalaxyMapLayout& Layout,
    const FVector& ActiveGalaxyCoordsLy,
    const FVector& TargetGalaxyCoordsLy,
    FVector2D* OutPlanarFootprint)
{
    const double PixelsPerLy = static_cast<double>(Layout.ChartRadiusPx) / FMath::Max(10.0, Layout.MapExtentLy);
    const FVector RelLy = TargetGalaxyCoordsLy - ActiveGalaxyCoordsLy;

    const FVector2D Planar(
        Layout.ChartCenter.X + RelLy.X * PixelsPerLy,
        Layout.ChartCenter.Y + RelLy.Y * PixelsPerLy);
    if (OutPlanarFootprint)
    {
        *OutPlanarFootprint = Planar;
    }

    // Subtle 2.5D vertical parallax for galactic Z elevation (clamped so stars stay intuitive).
    const double ZOffsetPx = FMath::Clamp(-RelLy.Z * PixelsPerLy * 0.30, -28.0, 28.0);
    return FVector2D(Planar.X, Planar.Y + ZOffsetPx);
}

int32 FSpacewarGalaxyMapRenderer::HitTestCatalogEntry(
    const FBox2D& ViewportBounds,
    const FSpacewarGalaxyHudSnapshot& Snapshot,
    const FVector2D& ScreenPosition,
    float PickRadiusPx)
{
    const double ReferenceRangeLy = (Snapshot.EffectiveJumpRangeLy > 1.0)
        ? Snapshot.EffectiveJumpRangeLy
        : Snapshot.BaseJumpRangeLy;
    const FSpacewarGalaxyMapLayout Layout = ComputeLayout(ViewportBounds, ReferenceRangeLy);

    if (!Layout.StarChartRect.IsInside(ScreenPosition))
    {
        return INDEX_NONE;
    }

    const double MaxDistSq = static_cast<double>(PickRadiusPx) * static_cast<double>(PickRadiusPx);
    double BestDistSq = MaxDistSq;
    int32 BestIndex = INDEX_NONE;

    for (const FSpacewarGalaxyMapEntry& Entry : Snapshot.CatalogEntries)
    {
        const FVector2D StarPt = ProjectGalaxyToChart(Layout, Snapshot.ActiveGalaxyCoordinatesLy, Entry.GalaxyCoordinatesLy);
        const double DistSq = FVector2D::DistSquared(StarPt, ScreenPosition);
        if (DistSq <= BestDistSq)
        {
            BestDistSq = DistSq;
            BestIndex = Entry.CatalogIndex;
        }
    }

    return BestIndex;
}
