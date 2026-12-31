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

    /** Index into BuildSystemWaypointCatalog() (INDEX_NONE = no waypoint locked). */
    int32 SelectedWaypointIndex = INDEX_NONE;
};

/**
 * Resolved telemetry for a single navigable celestial body or beacon inside the
 * active star system (used by both the 2.5D Star-System Map telemetry card and
 * the 3D-projected Cockpit Waypoint Chevron).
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
    double EtaSeconds = -1.0;
};

/**
 * Pure C++ Vector Glass Avionics tactical HUD renderer (zero UMG dependencies):
 * 1. 3D-projected Target Lead-Angle Reticle (CombatSimulator::ComputeLeadPoint via
 *    APlayerController::ProjectWorldLocationToScreen), target bracket + off-screen
 *    chevron, 4-quadrant directional shield arcs (Fore/Aft/Port/Starboard), 3-slot
 *    weapon console (1: Railgun / 2: Pulse Laser / 3: Guided Torpedo), and hull
 *    temperature gauge.
 * 2. 1P Cockpit Flight Instrument Overlay: horizon-stabilized attitude pitch ladder,
 *    roll indicator arc, screen-projected Prograde (+V) / Retrograde (-V) Newtonian
 *    velocity pips, and 3D-projected Waypoint Chevron with live distance & ETA.
 * 3. Exploration Scanner & Act I Narrative Panel: passive sensor contacts list
 *    (name, distance, signal strength), progressive Tab scan bar [0..100%],
 *    discovery notification toast, and Act I branching decision banner
 *    ([Y] Transmit Phase Log to Heliosphere / [N] Encrypt for Black Box).
 * 4. Upgraded 2.5D Inclined Star-System Map: configurable zoom [0.5..3.0] & tilt
 *    [25..75 deg], orbital distance rings, habitable zone shaded ring, planetary
 *    orbital trails, Beacon pulse, hostile raider blip, waypoint highlight, and
 *    selected body telemetry card (name, archetype, mass, temp K, atmosphere, rings,
 *    distance, ETA).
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
     * Draws the passive sensor contacts list, active progressive Tab scan bar,
     * discovery notification toast, and Act I branching decision banner.
     */
    static void DrawExplorationAndNarrativeOverlay(
        UCanvas* Canvas,
        UFont* Font,
        const FBox2D& ViewportBounds,
        ASpacewarShipPawn* PlayerShip,
        USpacewarUniverseSubsystem* UniverseSubsystem,
        const FSpacewarTacticalHudState& State);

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
     * TiltDeg [25..75], SelectedWaypointIndex highlight, orbital distance rings,
     * habitable zone band, and Selected Body Telemetry Card.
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
     * Builds the deterministic ordered catalog of navigable star-system waypoints:
     * planets -> companion stars -> Tidal Lattice Beacon -> primary star.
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
