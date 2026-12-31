// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Math/Box2D.h"
#include "Templates/Function.h"

class UCanvas;
class UFont;
class USpacewarUniverseSubsystem;
class UWorld;

/**
 * Navigable rows in the SPACEWAR Main / Pause & Scalability Settings Overlay (Esc key).
 */
enum class ESpacewarMenuItem : int32
{
    ResumeFlight = 0,
    SaveProgress = 1,
    GraphicsPreset = 2,
    CameraChaseDistance = 3,
    FirstPersonFov = 4,
    FlightAssistDefault = 5,
    Count = 6
};

/**
 * Live frame & world performance telemetry displayed at the bottom of the pause/settings modal.
 */
struct SPACEWAR_API FSpacewarMenuPerfTelemetry
{
    float Fps = 0.0f;
    float FrameTimeMs = 0.0f;
    int32 LoadedSectors = 0;
    int32 CachedSectors = 0;
    int32 ActivePlanets = 0;
    int32 ActiveAsteroids = 0;
    FString ActiveSystemName;
    FString GraphicsPresetLabel;
    FString ScalabilitySummary;
};

/**
 * Self-contained modal menu state owned by ASpacewarShipPawn / ASpacewarHUD.
 * Avoids circular module/header dependencies with USpacewarScalabilityManager via
 * clean preset indices (0=Low, 1=Medium, 2=High, 3=Ultra) and callbacks.
 */
struct SPACEWAR_API FSpacewarMenuState
{
    bool bMenuOpen = false;
    bool bIsInitialStartScreen = false;
    int32 SelectedRowIndex = 0;
    int32 GraphicsPresetIndex = 2;      // 0=Low, 1=Medium, 2=High, 3=Ultra
    int32 ChaseDistancePresetIndex = 1; // 0=800, 1=1400, 2=2200 cm
    int32 FovPresetIndex = 1;           // 0=75, 1=90, 2=105 deg
    bool bFlightAssistDefault = true;
    FString StatusMessage;
    float StatusMessageTimerSec = 0.0f;
    FSpacewarMenuPerfTelemetry Telemetry;
};

/**
 * Decoupled integration callbacks invoked when a menu row is activated or cycled.
 */
struct SPACEWAR_API FSpacewarMenuCallbacks
{
    TFunction<void()> OnResume;
    TFunction<bool(FString& OutStatus)> OnSaveProgress;
    TFunction<void(int32 NewPresetIndex, FString& OutSummary)> OnGraphicsPresetChanged;
    TFunction<void(float NewChaseDistanceCm)> OnChaseDistanceChanged;
    TFunction<void(float NewFirstPersonFovDeg)> OnFirstPersonFovChanged;
    TFunction<void(bool bNewFlightAssistDefault)> OnFlightAssistDefaultChanged;
};

/**
 * Pure C++ Vector Glass Avionics renderer and keyboard navigation helper for the
 * SPACEWAR Main/Pause & Scalability Settings Overlay (Esc toggle, Up/Down or 1-6,
 * Enter/Left/Right activate). Zero UMG dependencies.
 */
class SPACEWAR_API FSpacewarMenuOverlayRenderer
{
public:
    static constexpr int32 kMenuRowCount = static_cast<int32>(ESpacewarMenuItem::Count);

    /** Toggles modal visibility, preserving current selection and clearing stale status on open. */
    static void ToggleMenu(FSpacewarMenuState& State);

    /** Moves keyboard focus up/down across rows [0..Count-1] with clean wrap-around. */
    static void MoveSelection(FSpacewarMenuState& State, int32 Delta);

    /** Selects a row by 1-based shortcut key (1..6) and optionally activates it immediately. */
    static bool SelectRowByNumber(
        FSpacewarMenuState& State,
        int32 RowNumber1To6,
        const FSpacewarMenuCallbacks& Callbacks,
        bool bActivateImmediately = false);

    /**
     * Activates the currently highlighted menu row (Enter) or cycles its preset (Left/Right).
     * Returns true if the menu state or a bound callback acted on the request.
     */
    static bool ActivateSelectedRow(
        FSpacewarMenuState& State,
        const FSpacewarMenuCallbacks& Callbacks,
        int32 CycleDir = 1);

    /** Decays transient status feedback banner timer. */
    static void TickStatusTimer(FSpacewarMenuState& State, float DeltaTime);

    /** Collects live FPS, frame time ms, streamed sector counts, and active system body/asteroid counts. */
    static FSpacewarMenuPerfTelemetry GatherPerfTelemetry(
        UWorld* World,
        USpacewarUniverseSubsystem* UniverseSubsystem,
        float SmoothedDeltaTimeSec);

    static float GetChaseDistanceCmForIndex(int32 Index);
    static float GetFirstPersonFovDegForIndex(int32 Index);
    static FString GetGraphicsPresetName(int32 Index);

    /** Renders the amber/phosphor-teal modal menu overlay when State.bMenuOpen is true. */
    static void DrawMenuOverlay(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        const FSpacewarMenuState& State);

    /** Hit-tests screen coordinates against the 6 menu rows (returns 0..5 or INDEX_NONE). */
    static int32 HitTestMenuRow(const FBox2D& ViewportBounds, const FVector2D& ScreenPosition);
};
