// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Math/Box2D.h"

class APlayerController;
class ASpacewarEnemyShipActor;
class ASpacewarShipPawn;
class UCanvas;
class UFont;
class USpacewarUniverseSubsystem;

namespace SpacewarCore
{
struct OrbitalTelemetry;
struct StarSystemData;
} // namespace SpacewarCore

/**
 * Live Keplerian orbital elements & escape-state snapshot displayed in the
 * Vector Glass Avionics ORBITAL TELEMETRY cockpit/HUD block (Issue #5).
 */
struct SPACEWAR_API FSpacewarOrbitalHudTelemetry
{
    bool bValid = false;
    bool bBoundOrbit = false;
    FString PrimaryBodyName;
    double DistanceAU = 0.0;
    double ApoapsisAU = 0.0;
    double PeriapsisAU = 0.0;
    double SemiMajorAxisAU = 0.0;
    double Eccentricity = 0.0;
    double EscapeVelocityMps = 0.0;
    double OrbitalPeriodDays = 0.0;
};

/**
 * Lightweight frame-state payload passed from ASpacewarHUD / ASpacewarShipPawn
 * into FSpacewarTacticalHudRenderer so rendering stays pure and non-mutating.
 */
struct SPACEWAR_API FSpacewarTacticalHudState
{
    /** Active weapon mount index: 0 = Kinetic Railgun, 1 = Pulse Laser, 2 = Guided Torpedo. */
    int32 ActiveWeaponSlot = 0;

    /** Active progressive Tab lidar scan state. */
    FString ActiveScanTargetName;
    float ActiveScanProgress = 0.0f;
    bool bActiveScanInProgress = false;

    /** Recent discovery notification toast (fades out as DiscoveryToastAlpha -> 0). */
    FString DiscoveryToastText;
    float DiscoveryToastAlpha = 0.0f;

    /** Optional explicit overrides for Act I Beacon decision prompt (auto-detected if false/empty). */
    bool bForceShowActOneDecisionBanner = false;
    FString RecordedActOneDecision;

    /** World time in seconds for subtle Beacon pulse & overheat warning animations. */
    float WorldTimeSec = 0.0f;

    /** True when the player is walking inside the ship interior rather than piloting. */
    bool bOnFootInInterior = false;

    /** Live Keplerian orbital telemetry relative to the active primary star (auto-computed if !bValid). */
    FSpacewarOrbitalHudTelemetry Orbital{};
};

/**
 * Interactive camera & waypoint selection state for the 2.5D Star-System Map
 * and the 1P/3P cockpit 3D Waypoint Chevron.
 */
struct SPACEWAR_API FSpacewarSystemMapViewState
{
    /** Map zoom factor, clamped to [0.5, 3.0]. */
    float Zoom = 1.0f;

    /** 2.5D viewing tilt off the orbital plane in degrees, clamped to [25.0, 75.0]. */
    float TiltDeg = 52.0f;

    /** Index into BuildSystemWaypoints() / BuildSystemWaypointCatalog() (INDEX_NONE = no waypoint locked). */
    int32 SelectedWaypointIndex = INDEX_NONE;
};

/**
 * Pure data-model waypoint entry derived deterministically from SpacewarCore::StarSystemData
 * covering stars, planets, all astronomical phenomena (Asteroid Belt, Comet, Resonance Shear,
 * Nebula Pocket, Derelicts, Radiation Belts), and the Tidal Lattice Beacon.
 */
struct SPACEWAR_API FSpacewarSystemWaypointEntry
{
    int32 WaypointIndex = INDEX_NONE;
    FString Name;
    FString CategoryLabel;
    FVector SystemPositionMeters = FVector::ZeroVector;
    FString TelemetrySummary;
    double InnerRadiusAU = 0.0;
    double OuterRadiusAU = 0.0;
    double HazardRating = 0.0;
    double SensorSignature = 0.0;
    bool bIsStar = false;
    bool bIsPlanet = false;
    bool bIsPhenomenon = false;
    bool bIsBeacon = false;
};

/**
 * Resolved live HUD waypoint telemetry (extends static system waypoint data with
 * origin-shifted UE world cm position, live ship distance, and closing ETA).
 */
struct SPACEWAR_API FSpacewarSystemWaypointInfo
{
    int32 WaypointIndex = INDEX_NONE;
    FString Name;
    FString CategoryLabel;
    FVector SystemPosMeters = FVector::ZeroVector;
    FVector WorldPosCm = FVector::ZeroVector;
    double DistanceFromShipMeters = 0.0;
    double SemiMajorAxisAU = 0.0;
    double MassValue = 0.0;
    FString MassUnit;
    double TemperatureK = 0.0;
    bool bHasAtmosphere = false;
    double AtmosphereAtm = 0.0;
    bool bHasRings = false;
    bool bIsBeacon = false;
    bool bBeaconActivated = false;
    bool bIsPhenomenon = false;
    double InnerRadiusAU = 0.0;
    double OuterRadiusAU = 0.0;
    double HazardRating = 0.0;
    double SensorSignature = 0.0;
    FString TelemetrySummary;
    double EtaSeconds = -1.0;
};

/**
 * Pure C++ Vector Glass Avionics tactical HUD renderer (zero UMG dependencies):
 * 1. 3D-projected Target Lead-Angle Reticle, 4-quadrant shield arcs, weapon & thermal console.
 * 2. 1P Cockpit Flight Instruments: pitch ladder, roll arc, Prograde/Retrograde pips, 3D Waypoint Chevron.
 * 3. Live ORBITAL TELEMETRY Panel: Apoapsis, Periapsis, Eccentricity (e), Escape Velocity (V_esc),
 *    Semi-Major Axis, Orbital Period, and Bound / Hyperbolic Escape state.
 * 4. Exploration Scanner & Act I Narrative Panel.
 * 5. Upgraded 2.5D Inclined Star-System Map rendering stars, planets, Tidal Lattice Beacon, AND all
 *    astronomical phenomena (Asteroid Belt stippled zone, inclined eccentric Comet orbit + tail glyph,
 *    Resonance Shear concentric distortion rings, Nebula Pockets, Derelicts) with unified waypoint lock.
 */
class SPACEWAR_API FSpacewarTacticalHudRenderer
{
public:
    /**
     * Draws the 3D lead-angle targeting reticle, directional 4-quadrant shield arcs,
     * active weapon slot console, and hull thermal gauge.
     */
    static void DrawCombatTacticalOverlay(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        APlayerController* PlayerController,
        ASpacewarShipPawn* PlayerShip,
        ASpacewarEnemyShipActor* TargetEnemy,
        const FSpacewarTacticalHudState& State);

    /**
     * Draws the 1P Cockpit Attitude Pitch Ladder, Roll Indicator Arc, screen-projected
     * Prograde (+V) & Retrograde (-V) velocity pips, and 3D-projected Waypoint Chevron
     * with live distance (km / AU) and ETA.
     */
    static void DrawCockpitFlightInstruments(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        APlayerController* PlayerController,
        ASpacewarShipPawn* PlayerShip,
        USpacewarUniverseSubsystem* UniverseSubsystem,
        const FSpacewarSystemMapViewState& MapViewState,
        float WorldTimeSec = 0.0f);

    /**
     * Draws the passive sensor contacts list, live ORBITAL TELEMETRY panel,
     * active progressive Tab scan bar, discovery notification toast, and Act I
     * branching decision banner.
     */
    static void DrawExplorationAndNarrativeOverlay(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        ASpacewarShipPawn* PlayerShip,
        USpacewarUniverseSubsystem* UniverseSubsystem,
        const FSpacewarTacticalHudState& State);

    /**
     * Standalone Vector Glass Avionics ORBITAL TELEMETRY block renderer (also invoked
     * automatically during piloting by DrawExplorationAndNarrativeOverlay).
     */
    static void DrawOrbitalTelemetryPanel(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        const FSpacewarOrbitalHudTelemetry& Orbital);

    /**
     * Converts a SpacewarCore::OrbitalTelemetry snapshot into AU/days HUD display units.
     */
    static FSpacewarOrbitalHudTelemetry BuildOrbitalHudTelemetry(
        const SpacewarCore::OrbitalTelemetry& CoreTelemetry,
        const FString& PrimaryBodyName = FString());

    /**
     * Backward-compatible 2.5D Star-System Map draw entrypoint using default view state.
     */
    static void DrawStarSystemMap25D(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        USpacewarUniverseSubsystem* UniverseSubsystem,
        ASpacewarShipPawn* PlayerShip,
        ASpacewarEnemyShipActor* TargetEnemy,
        float WorldTimeSec = 0.0f);

    /**
     * Upgraded interactive 2.5D inclined Star-System Map supporting Zoom [0.5..3.0],
     * TiltDeg [25..75], SelectedWaypointIndex highlight across stars, planets, all
     * phenomena (Asteroid Belt, Comet, Resonance Shear, Nebula, Derelicts), and Beacon,
     * orbital distance rings, habitable zone band, and Selected Body Telemetry Card.
     */
    static void DrawStarSystemMap25D(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        USpacewarUniverseSubsystem* UniverseSubsystem,
        ASpacewarShipPawn* PlayerShip,
        ASpacewarEnemyShipActor* TargetEnemy,
        const FSpacewarSystemMapViewState& ViewState,
        float WorldTimeSec = 0.0f);

    /**
     * Canonical deterministic waypoint builder directly from SpacewarCore::StarSystemData:
     * planets -> companion stars -> phenomena (Belt, Comet, Resonance Shear, etc.) ->
     * Tidal Lattice Beacon -> primary star. Shared single source of truth for ShipPawn,
     * 2.5D Map, 3D Waypoint Chevron, and Automation Tests.
     */
    static void BuildSystemWaypoints(
        const SpacewarCore::StarSystemData& SystemData,
        TArray<FSpacewarSystemWaypointEntry>& OutEntries);

    /**
     * Builds live HUD waypoint telemetry (1:1 index-aligned with BuildSystemWaypoints)
     * enriched with origin-shifted WorldPosCm, live ship distance, and closing ETA.
     */
    static TArray<FSpacewarSystemWaypointInfo> BuildSystemWaypointCatalog(
        const USpacewarUniverseSubsystem* UniverseSubsystem,
        const ASpacewarShipPawn* PlayerShip,
        float WorldTimeSec = 0.0f);

    /**
     * Resolves a single waypoint by index into OutWaypoint (returns false if invalid).
     */
    static bool ResolveSelectedWaypoint(
        const USpacewarUniverseSubsystem* UniverseSubsystem,
        const ASpacewarShipPawn* PlayerShip,
        int32 SelectedWaypointIndex,
        FSpacewarSystemWaypointInfo& OutWaypoint,
        float WorldTimeSec = 0.0f);

    /**
     * Cycles the selected Star-System Map waypoint index by Delta (+/-1) with wrap-around.
     */
    static int32 CycleSystemWaypoint(
        const USpacewarUniverseSubsystem* UniverseSubsystem,
        int32 CurrentIndex,
        int32 Delta = 1);

    /** Formats an ETA duration in seconds into a crisp avionics string (e.g. "42s", "12m 08s", "3.4h", "--:--"). */
    static FString FormatEtaSeconds(double EtaSeconds);

    /**
     * Convenience helper computing the analytic 3D world-space intercept lead point (cm)
     * using SpacewarCore::CombatSimulator::ComputeLeadPoint for the active weapon slot.
     */
    static FVector ComputeLeadWorldPositionCm(
        const ASpacewarShipPawn* PlayerShip,
        const ASpacewarEnemyShipActor* TargetEnemy,
        int32 ActiveWeaponSlot = 0);

    /**
     * Evaluates whether the Act I Tidal Lattice Beacon branching decision banner should
     * be displayed (Beacon scanned AND no decision yet recorded in SaveArchive::missionFlags).
     */
    static bool ShouldShowActOneDecisionBanner(
        const ASpacewarShipPawn* PlayerShip,
        const USpacewarUniverseSubsystem* UniverseSubsystem,
        FString& OutRecordedDecision);
};
