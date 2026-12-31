// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Math/Box2D.h"

class UCanvas;
class UFont;
class USpacewarTransitController;
struct FSpacewarGalaxyHudSnapshot;

/**
 * Computed panel geometry for the Galaxy Map overlay, shared by rendering and
 * screen-space click hit-testing so star selection stays sub-pixel aligned.
 */
struct SPACEWAR_API FSpacewarGalaxyMapLayout
{
    FBox2D ViewportBounds = FBox2D(ForceInit);
    FBox2D OverlayFrame = FBox2D(ForceInit);
    FBox2D HeaderRect = FBox2D(ForceInit);
    FBox2D GalaxyBarRect = FBox2D(ForceInit);
    FBox2D StarChartRect = FBox2D(ForceInit);
    FBox2D TelemetryRect = FBox2D(ForceInit);
    FBox2D LogPanelRect = FBox2D(ForceInit);
    FVector2D ChartCenter = FVector2D::ZeroVector;
    float ChartRadiusPx = 0.0f;
    double MapExtentLy = 90.0;
};

/**
 * Pure C++ Vector Glass Avionics renderer for the SPACEWAR Galaxy Map overlay.
 * Draws the original amber/phosphor-teal interactive star chart, 50-ly sector grid,
 * effective jump-range ring, Meridian geodesic vector, selected target telemetry,
 * and Discovery/Mission Log panel directly via UCanvas with zero UMG dependencies.
 */
class SPACEWAR_API FSpacewarGalaxyMapRenderer
{
public:
    /**
     * Renders the Galaxy Map overlay when TransitController->IsGalaxyMapVisible() is true.
     */
    static void DrawGalaxyMap(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        USpacewarTransitController* TransitController);

    /**
     * Convenience overload taking viewport dimensions (0..ViewportSize.X, 0..ViewportSize.Y).
     */
    static void DrawGalaxyMap(
        UCanvas* Canvas,
        UFont* Font,
        const FVector2D& ViewportSize,
        USpacewarTransitController* TransitController);

    /**
     * Renders an explicit immutable HUD snapshot regardless of controller toggle state.
     */
    static void DrawGalaxyMapSnapshot(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        const FSpacewarGalaxyHudSnapshot& Snapshot);

    /**
     * Computes responsive panel geometry for the given viewport bounds and jump range.
     */
    static FSpacewarGalaxyMapLayout ComputeLayout(
        const FBox2D& ViewportBounds,
        double BaseOrEffectiveJumpRangeLy);

    /**
     * Projects a galactic coordinate (ly) relative to the active system onto chart pixels.
     */
    static FVector2D ProjectGalaxyToChart(
        const FSpacewarGalaxyMapLayout& Layout,
        const FVector& ActiveGalaxyCoordsLy,
        const FVector& TargetGalaxyCoordsLy,
        FVector2D* OutPlanarFootprint = nullptr);

    /**
     * Returns the CatalogIndex of the star system closest to ScreenPosition within PickRadiusPx,
     * or INDEX_NONE if no catalog entry was hit.
     */
    static int32 HitTestCatalogEntry(
        const FBox2D& ViewportBounds,
        const FSpacewarGalaxyHudSnapshot& Snapshot,
        const FVector2D& ScreenPosition,
        float PickRadiusPx = 18.0f);
};
