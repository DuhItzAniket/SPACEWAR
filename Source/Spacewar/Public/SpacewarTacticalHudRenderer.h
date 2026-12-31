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
 * Pure C++ Vector Glass Avionics tactical HUD renderer (zero UMG dependencies):
 * 1. 3D-projected Target Lead-Angle Reticle (CombatSimulator::ComputeLeadPoint via
 *    APlayerController::ProjectWorldLocationToScreen), target bracket + off-screen
 *    chevron, 4-quadrant directional shield arcs (Fore/Aft/Port/Starboard), 3-slot
 *    weapon console (1: Railgun / 2: Pulse Laser / 3: Guided Torpedo), and hull
 *    temperature gauge.
 * 2. Exploration Scanner & Act I Narrative Panel: passive sensor contacts list
 *    (name, distance, signal strength), progressive Tab scan bar [0..100%],
 *    discovery notification toast, and Act I branching decision banner
 *    ([Y] Transmit Phase Log to Heliosphere / [N] Encrypt for Black Box).
 * 3. Upgraded 2.5D Inclined Star-System Map: orbital inclination perspective,
 *    habitable zone shaded ring, planetary orbital trails, Beacon pulse,
 *    hostile raider blip, and AU/m distance readouts.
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
     * Draws the upgraded 2.5D inclined Star-System Map overlay (M key) with
     * orbital inclination perspective, habitable zone shaded ring, frost line,
     * planetary orbital trails, pulsing Tidal Lattice Beacon, hostile raider blip,
     * and live distance telemetry.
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
