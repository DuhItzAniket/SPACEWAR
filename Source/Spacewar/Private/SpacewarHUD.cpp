// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCrewCharacter.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/DeterministicRng.h"
#include "SpacewarCore/InteriorSystem.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarGalaxyMapRenderer.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarMenuOverlayRenderer.h"
#include "SpacewarNpcShipActor.h"
#include "SpacewarOrbitalStationActor.h"
#include "SpacewarScalabilityManager.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarTacticalHudRenderer.h"
#include "SpacewarTransitController.h"
#include "SpacewarUniverseSubsystem.h"

void ASpacewarHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine) return;

    UFont* Font = GEngine->GetSmallFont();
    const FLinearColor Teal(0.28f, 0.90f, 0.84f, 1.0f);
    const FLinearColor Amber(0.95f, 0.67f, 0.25f, 1.0f);
    const FLinearColor AlertRed(1.0f, 0.28f, 0.22f, 1.0f);
    const FLinearColor PanelBg(0.02f, 0.04f, 0.06f, 0.68f);

    UGameInstance* GI = GetGameInstance();
    USpacewarUniverseSubsystem* Univ = GI ? GI->GetSubsystem<USpacewarUniverseSubsystem>() : nullptr;
    ASpacewarCrewCharacter* Crew = Cast<ASpacewarCrewCharacter>(GetOwningPawn());
    ASpacewarShipPawn* Ship = Crew ? Crew->GetOwningShip() : Cast<ASpacewarShipPawn>(GetOwningPawn());

    // Top-left panel: Navigation & Flight telemetry
    DrawRect(PanelBg, 18.0f, 18.0f, 390.0f, 150.0f);
    float Y = 28.0f;
    if (Univ)
    {
        DrawText(FString::Printf(TEXT("SPACE WAR  //  SYSTEM: %s"), *Univ->GetActiveSystemName()), Amber, 30.0f, Y, Font, 1.15f);
        Y += 20.0f;
        DrawText(FString::Printf(TEXT("DIGEST: %s  |  PLANETS: %d"), *Univ->GetActiveSystemDigestHex(), Univ->GetActivePlanetCount()), Teal, 30.0f, Y, Font, 1.0f);
        Y += 20.0f;
    }

    if (Ship)
    {
        const FString CamStr = (Ship->GetCameraMode() == ESpacewarCameraMode::FirstPersonCockpit) ? TEXT("1P COCKPIT") : TEXT("3P CHASE");
        const FString CtrlStr = (Ship->InteriorComponent && Ship->InteriorComponent->GetControlMode() == ESpacewarControlMode::OnFootInterior)
            ? FString::Printf(TEXT("ON-FOOT: %s"), UTF8_TO_TCHAR(SpacewarCore::InteriorSimulation::CompartmentName(static_cast<SpacewarCore::CompartmentId>(Ship->InteriorComponent->GetCurrentCompartment()))))
            : TEXT("PILOTING");
        DrawText(FString::Printf(TEXT("CAM: %s  |  MODE: %s"), *CamStr, *CtrlStr), Teal, 30.0f, Y, Font, 1.0f);
        Y += 20.0f;

        if (Ship->FlightComponent)
        {
            DrawText(FString::Printf(TEXT("ASSIST: %s  |  SPEED: %.1f m/s"),
                Ship->FlightComponent->IsFlightAssistEnabled() ? TEXT("ON") : TEXT("OFF"),
                Ship->FlightComponent->GetCurrentSpeedMps()), Teal, 30.0f, Y, Font, 1.0f);
            Y += 20.0f;
            DrawText(FString::Printf(TEXT("PROPELLANT: %.0f kg"), Ship->FlightComponent->GetRemainingPropellantKg()), Teal, 30.0f, Y, Font, 1.0f);
        }

        // Bottom-left panel: Ship Systems & Warnings
        const float By = Canvas->ClipY - 155.0f;
        DrawRect(PanelBg, 18.0f, By, 390.0f, 136.0f);
        float Sy = By + 10.0f;
        if (Ship->ShipSystemsComponent)
        {
            const auto& T = Ship->ShipSystemsComponent->GetMutableManager().GetTelemetry();
            DrawText(FString::Printf(TEXT("%s  //  SHIP SYSTEMS"), *Ship->GetActiveShipClassName().ToUpper()), Amber, 30.0f, Sy, Font, 1.02f); Sy += 20.0f;
            DrawText(FString::Printf(TEXT("HULL: %.0f%%  |  DRIVE EFF: %.0f%%"), T.hullIntegrity * 100.0, Ship->ShipSystemsComponent->GetMainDriveEfficiency() * 100.0), Teal, 30.0f, Sy, Font, 1.0f); Sy += 18.0f;
            DrawText(FString::Printf(TEXT("TEMP: %.0f K  |  O2: %.0f%%"), T.hullTemperatureK, T.oxygenLevel * 100.0), Teal, 30.0f, Sy, Font, 1.0f); Sy += 18.0f;
            const double ShieldPct = Ship->CombatComponent ? (Ship->CombatComponent->GetAverageShieldCharge() * 100.0) : (T.shieldCharge * 100.0);
            DrawText(FString::Printf(TEXT("SHIELDS: %.0f%%  |  PARTS: %d"), ShieldPct, Ship->ShipSystemsComponent->SpareParts), Teal, 30.0f, Sy, Font, 1.0f); Sy += 20.0f;

            FString Warnings;
            if (T.bBrownoutActive) Warnings += TEXT("[BROWNOUT] ");
            if (T.bOverheatWarning) Warnings += TEXT("[OVERHEAT] ");
            if (T.bOxygenWarning) Warnings += TEXT("[OXYGEN LOW] ");
            if (!Warnings.IsEmpty())
            {
                DrawText(Warnings, AlertRed, 30.0f, Sy, Font, 1.05f);
            }
        }

        // Top-right panel: Objective & Keybinds
        const float Rx = Canvas->ClipX - 442.0f;
        DrawRect(PanelBg, Rx, 18.0f, 424.0f, 166.0f);
        float Ry = 28.0f;
        if (Ship->ExplorationComponent)
        {
            DrawText(TEXT("ACT I OBJECTIVE"), Amber, Rx + 12.0f, Ry, Font, 1.05f); Ry += 18.0f;
            DrawText(Ship->ExplorationComponent->GetActiveObjectiveTitle(), Teal, Rx + 12.0f, Ry, Font, 1.0f); Ry += 20.0f;
            DrawText(FString::Printf(TEXT("DISCOVERED: %d  |  SCANNED: %d  |  DATA: %d CR"),
                Ship->ExplorationComponent->GetDiscoveredCount(),
                Ship->ExplorationComponent->GetScannedCount(),
                Ship->ExplorationComponent->GetExplorationDataCredits()), Teal, Rx + 12.0f, Ry, Font, 0.95f); Ry += 24.0f;
        }
        if (Crew && Crew->IsActiveInInterior())
        {
            DrawText(TEXT("WASD: Walk | E: Interact | I: Isolate | R: Repair | T: Door | C: Airlock"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), Rx + 12.0f, Ry, Font, 0.88f); Ry += 16.0f;
            DrawText(TEXT("F: Pilot Seat | 1-4: Compartments | L: Helmet Light"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), Rx + 12.0f, Ry, Font, 0.88f);
        }
        else
        {
            DrawText(TEXT("WASD/Space/Ctrl: Thrust | Q/E/Mouse: Att | 1-3: Wpns | V/Z | H: Ship"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), Rx + 12.0f, Ry, Font, 0.86f); Ry += 16.0f;
            DrawText(TEXT("F: Seat | Tab: Scan | M: Map | G: Galaxy | K: Dock | B: Biome | Esc"), FLinearColor(0.8f, 0.85f, 0.9f, 0.9f), Rx + 12.0f, Ry, Font, 0.86f);
        }

        // On-foot reticle & diegetic station/bulkhead interaction prompt + live status bar
        if (Crew && Crew->IsActiveInInterior())
        {
            const float Cx = Canvas->ClipX * 0.5f;
            const float Cy = Canvas->ClipY * 0.5f;
            DrawLine(Cx - 7.0f, Cy, Cx + 7.0f, Cy, Teal, 1.5f);
            DrawLine(Cx, Cy - 7.0f, Cx, Cy + 7.0f, Teal, 1.5f);

            const FString Prompt = Crew->GetFocusedInteractionPrompt();
            if (!Prompt.IsEmpty())
            {
                const float BoxW = 500.0f;
                const float BoxX = Cx - BoxW * 0.5f;
                const float BoxY = Cy + 34.0f;
                DrawRect(PanelBg, BoxX, BoxY, BoxW, 32.0f);
                DrawText(Prompt, Amber, BoxX + 14.0f, BoxY + 8.0f, Font, 1.02f);
            }

            const FString StationStatus = Crew->GetFocusedStationStatusText();
            if (!StationStatus.IsEmpty())
            {
                const float BoxW = 620.0f;
                const float BoxX = Cx - BoxW * 0.5f;
                const float BoxY = Cy + 72.0f;
                DrawRect(PanelBg, BoxX, BoxY, BoxW, 28.0f);
                DrawText(StationStatus, Teal, BoxX + 14.0f, BoxY + 6.0f, Font, 0.92f);
            }

            const FString StatusMsg = Crew->GetLastInteractionStatus();
            if (!StatusMsg.IsEmpty())
            {
                const float BoxW = 500.0f;
                const float BoxX = Cx - BoxW * 0.5f;
                const float BoxY = Cy + 106.0f;
                DrawRect(PanelBg, BoxX, BoxY, BoxW, 26.0f);
                DrawText(StatusMsg, FLinearColor(0.84f, 0.90f, 0.92f, 0.95f), BoxX + 14.0f, BoxY + 5.0f, Font, 0.9f);
            }
        }

        // Bottom-right panel: Nearest hostile target telemetry
        ASpacewarEnemyShipActor* NearestEnemy = nullptr;
        if (UWorld* World = GetWorld())
        {
            double BestDist = TNumericLimits<double>::Max();
            for (TActorIterator<ASpacewarEnemyShipActor> It(World); It; ++It)
            {
                const double D = FVector::Dist(Ship->GetActorLocation(), It->GetActorLocation());
                if (D < BestDist)
                {
                    BestDist = D;
                    NearestEnemy = *It;
                }
            }
            if (NearestEnemy)
            {
                const float Ex = Canvas->ClipX - 360.0f;
                const float Ey = Canvas->ClipY - 122.0f;
                DrawRect(PanelBg, Ex, Ey, 342.0f, 104.0f);
                DrawText(FString::Printf(TEXT("TARGET // %s [%s]"), *NearestEnemy->GetCallsign(), *NearestEnemy->GetStatusText()), AlertRed, Ex + 12.0f, Ey + 10.0f, Font, 1.0f);
                DrawText(FString::Printf(TEXT("RANGE: %.0f m"), BestDist / 100.0), Teal, Ex + 12.0f, Ey + 34.0f, Font, 1.0f);
                DrawText(FString::Printf(TEXT("SHIELDS: %.0f%%  |  HULL: %.0f%%"), NearestEnemy->GetAverageShieldCharge() * 100.0, NearestEnemy->GetHullIntegrity() * 100.0), Amber, Ex + 12.0f, Ey + 56.0f, Font, 1.0f);
            }
        }

        const FBox2D ViewportBounds(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY));
        const float WorldTimeSec = GetWorld() ? static_cast<float>(GetWorld()->GetTimeSeconds()) : 0.0f;

        if (Ship->TransitController && Ship->TransitController->IsGalaxyMapVisible())
        {
            FSpacewarGalaxyMapRenderer::DrawGalaxyMap(
                Canvas,
                Font,
                ViewportBounds,
                Ship->TransitController);
        }
        else if (Ship->IsStarSystemMapVisible())
        {
            FSpacewarTacticalHudRenderer::DrawStarSystemMap25D(
                Canvas,
                Font,
                ViewportBounds,
                Univ,
                Ship,
                NearestEnemy,
                Ship->GetSystemMapViewState(),
                WorldTimeSec);
        }
        else
        {
            const FSpacewarTacticalHudState TacticalState = Ship->BuildTacticalHudState();
            if (!TacticalState.bOnFootInInterior)
            {
                FSpacewarTacticalHudRenderer::DrawCockpitFlightInstruments(
                    Canvas,
                    Font,
                    ViewportBounds,
                    GetOwningPlayerController(),
                    Ship,
                    Univ,
                    Ship->GetSystemMapViewState(),
                    WorldTimeSec);
            }
            FSpacewarTacticalHudRenderer::DrawCombatTacticalOverlay(
                Canvas,
                Font,
                ViewportBounds,
                GetOwningPlayerController(),
                Ship,
                NearestEnemy,
                TacticalState);
            FSpacewarTacticalHudRenderer::DrawExplorationAndNarrativeOverlay(
                Canvas,
                Font,
                ViewportBounds,
                Ship,
                Univ,
                TacticalState);

            // Phase 8 Expansion Telemetry Strip: Environmental Hazards, Waystation Docking, Friendly NPC Hail & Biome Survey
            if (!TacticalState.bOnFootInInterior)
            {
                TArray<TPair<FString, FLinearColor>> StatusLines;

                if (Ship->FlightComponent)
                {
                    const SpacewarCore::HazardExposure& Haz = Ship->FlightComponent->GetLastHazardExposure();
                    if (Haz.overallSeverity > 0.01)
                    {
                        StatusLines.Emplace(
                            FString::Printf(TEXT("HAZARD // %s (%s)"),
                                UTF8_TO_TCHAR(Haz.primaryHazardName.c_str()),
                                UTF8_TO_TCHAR(Haz.warningSummary.c_str())),
                            AlertRed);
                    }
                }

                if (UWorld* World = GetWorld())
                {
                    ASpacewarOrbitalStationActor* NearestStation = nullptr;
                    double BestStDist = TNumericLimits<double>::Max();
                    for (TActorIterator<ASpacewarOrbitalStationActor> It(World); It; ++It)
                    {
                        const double D = FVector::Dist(Ship->GetActorLocation(), It->GetActorLocation());
                        if (D < BestStDist) { BestStDist = D; NearestStation = *It; }
                    }
                    if (NearestStation)
                    {
                        const bool bInRange = NearestStation->IsLocationInDockingRange(Ship->GetActorLocation());
                        StatusLines.Emplace(
                            bInRange
                                ? FString::Printf(TEXT("WAYSTATION // %s (%.0f m) — [K] DOCK & RESUPPLY READY"),
                                    *NearestStation->GetStationName().ToUpper(), BestStDist / 100.0)
                                : FString::Printf(TEXT("WAYSTATION // %s — RANGE %.0f m"),
                                    *NearestStation->GetStationName().ToUpper(), BestStDist / 100.0),
                            bInRange ? Amber : Teal);
                    }

                    ASpacewarNpcShipActor* NearestNpc = nullptr;
                    double BestNpcDist = TNumericLimits<double>::Max();
                    for (TActorIterator<ASpacewarNpcShipActor> It(World); It; ++It)
                    {
                        const double D = FVector::Dist(Ship->GetActorLocation(), It->GetActorLocation());
                        if (D < BestNpcDist) { BestNpcDist = D; NearestNpc = *It; }
                    }
                    if (NearestNpc && BestNpcDist < 1.5e6)
                    {
                        StatusLines.Emplace(
                            FString::Printf(TEXT("COMM // %s"), *NearestNpc->GetRadioHailText()),
                            Teal);
                    }
                }

                if (Ship->HasBiomeSurvey())
                {
                    const auto& Surv = Ship->GetLastBiomeSurvey();
                    StatusLines.Emplace(
                        FString::Printf(TEXT("BIOME // %s: %d REGIONS | SAFE %.0f KM | %.0f SCI"),
                            UTF8_TO_TCHAR(Surv.planetName.c_str()),
                            static_cast<int32>(Surv.regions.size()),
                            Surv.lowOrbitAltitudeKm,
                            Surv.totalScienceYield),
                        Amber);
                }

                if (StatusLines.Num() > 0)
                {
                    // Dock cleanly on the right side directly below Orbital Telemetry (Y=196..330)
                    // so top-left Navigation, left Passive Contacts, and top-center Toasts stay 100% unobstructed.
                    const float BoxW = 420.0f;
                    const float BoxH = 14.0f + StatusLines.Num() * 18.0f;
                    const float BoxX = Canvas->ClipX - BoxW - 18.0f;
                    const float BoxY = 342.0f;
                    DrawRect(PanelBg, BoxX, BoxY, BoxW, BoxH);
                    float LineY = BoxY + 8.0f;
                    for (const auto& Entry : StatusLines)
                    {
                        const FString Clipped = (Entry.Key.Len() > 54) ? (Entry.Key.Left(51) + TEXT("...")) : Entry.Key;
                        DrawText(Clipped, Entry.Value, BoxX + 12.0f, LineY, Font, 0.86f);
                        LineY += 18.0f;
                    }
                }
            }
        }

        // Topmost modal Pause / Scalability Settings Overlay (Esc key)
        if (Ship->IsPauseMenuOpen())
        {
            FSpacewarMenuState MenuCopy = Ship->GetMenuState();
            MenuCopy.Telemetry = FSpacewarMenuOverlayRenderer::GatherPerfTelemetry(
                GetWorld(), Univ, Ship->GetSmoothedDeltaTimeSec());
            const FSpacewarScalabilitySettings ActiveScale = USpacewarScalabilityManager::GetActiveSettings();
            MenuCopy.Telemetry.GraphicsPresetLabel = ActiveScale.PresetLabel;
            MenuCopy.Telemetry.ScalabilitySummary = FString::Printf(
                TEXT("VOL %d STEPS | SCALE %.0f%% | LUMEN %s"),
                ActiveScale.VolumetricSteps,
                ActiveScale.ResolutionScalePercent,
                ActiveScale.bLumenGlobalIllumination ? TEXT("ON") : TEXT("OFF"));
            FSpacewarMenuOverlayRenderer::DrawMenuOverlay(Canvas, Font, ViewportBounds, MenuCopy);
        }
    }
}

void ASpacewarHUD::DrawStarSystemMap(float CenterX, float CenterY, float RadiusPx)
{
    UGameInstance* GI = GetGameInstance();
    USpacewarUniverseSubsystem* Univ = GI ? GI->GetSubsystem<USpacewarUniverseSubsystem>() : nullptr;
    if (!Univ) return;

    const auto& Sys = Univ->GetActiveSystem();
    const FLinearColor Bg(0.01f, 0.02f, 0.04f, 0.86f);
    const FLinearColor Teal(0.28f, 0.90f, 0.84f, 0.85f);
    const FLinearColor Amber(0.95f, 0.67f, 0.25f, 1.0f);
    const FLinearColor DimLine(0.22f, 0.55f, 0.58f, 0.35f);
    UFont* Font = GEngine->GetSmallFont();

    DrawRect(Bg, CenterX - RadiusPx - 24.0f, CenterY - RadiusPx - 44.0f, (RadiusPx + 24.0f) * 2.0f, (RadiusPx + 38.0f) * 2.0f);
    DrawText(FString::Printf(TEXT("STAR-SYSTEM MAP  //  %s"), UTF8_TO_TCHAR(Sys.name.c_str())), Amber, CenterX - RadiusPx, CenterY - RadiusPx - 32.0f, Font, 1.1f);

    double MaxAU = 2.0;
    for (const auto& P : Sys.planets)
    {
        MaxAU = FMath::Max(MaxAU, P.orbit.semiMajorAxisAU * 1.1);
    }

    // Primary star center
    DrawRect(FLinearColor(1.0f, 0.92f, 0.65f, 1.0f), CenterX - 5.0f, CenterY - 5.0f, 10.0f, 10.0f);

    // Companion stars (e.g., Dorvi-293 B Pulsar)
    for (size_t s = 1; s < Sys.stars.size(); ++s)
    {
        const auto& CS = Sys.stars[s];
        const float Cx = CenterX + static_cast<float>((SpacewarCore::MetersToAU(CS.localPositionMeters.x) / MaxAU) * RadiusPx);
        const float Cy = CenterY + static_cast<float>((SpacewarCore::MetersToAU(CS.localPositionMeters.y) / MaxAU) * RadiusPx);
        DrawRect(FLinearColor(0.45f, 0.88f, 1.0f, 1.0f), Cx - 4.0f, Cy - 4.0f, 8.0f, 8.0f);
        DrawText(UTF8_TO_TCHAR(CS.name.c_str()), FLinearColor(0.45f, 0.88f, 1.0f, 1.0f), Cx + 6.0f, Cy - 6.0f, Font, 0.85f);
    }

    // Tidal Lattice Beacon marker
    if (Sys.hasLatticeBeacon)
    {
        const uint64_t EncSeed = SpacewarCore::DeriveSeed(Sys.universeSeed.value, SpacewarCore::EntityKind::Station, Sys.systemId.value, Sys.generationVersion, SpacewarCore::StreamCategory::Encounter);
        SpacewarCore::PCG32 Rng(EncSeed);
        const double Angle = Rng.NextRangeDouble(0.0, SpacewarCore::kTwoPi);
        const double DistAU = FMath::Max(0.8, Sys.habitableZoneOuterAU * 1.15);
        const float Bx = CenterX + static_cast<float>((FMath::Cos(Angle) * DistAU / MaxAU) * RadiusPx);
        const float By = CenterY + static_cast<float>((FMath::Sin(Angle) * DistAU / MaxAU) * RadiusPx);
        DrawRect(FLinearColor(1.0f, 0.68f, 0.18f, 1.0f), Bx - 4.0f, By - 4.0f, 8.0f, 8.0f);
        DrawText(TEXT("Lattice Beacon"), Amber, Bx + 6.0f, By - 6.0f, Font, 0.85f);
    }

    // Draw planets & rough polygonal orbital rings
    for (const auto& P : Sys.planets)
    {
        const float OrbitR = static_cast<float>((P.orbit.semiMajorAxisAU / MaxAU) * RadiusPx);
        const int32 Segs = 40;
        for (int32 s = 0; s < Segs; ++s)
        {
            const float A0 = (static_cast<float>(s) / Segs) * PI * 2.0f;
            const float A1 = (static_cast<float>(s + 1) / Segs) * PI * 2.0f;
            DrawLine(CenterX + FMath::Cos(A0) * OrbitR, CenterY + FMath::Sin(A0) * OrbitR,
                     CenterX + FMath::Cos(A1) * OrbitR, CenterY + FMath::Sin(A1) * OrbitR, DimLine, 1.0f);
        }

        const SpacewarCore::SystemCoordMeters PosM = SpacewarCore::StarSystemGenerator::EvaluatePlanetPositionMeters(P, 0.0);
        const float Px = CenterX + static_cast<float>((SpacewarCore::MetersToAU(PosM.value.x) / MaxAU) * RadiusPx);
        const float Py = CenterY + static_cast<float>((SpacewarCore::MetersToAU(PosM.value.y) / MaxAU) * RadiusPx);
        const FLinearColor PlanetCol(
            static_cast<float>(FMath::Clamp(P.surfacePrimaryRgb.r + 0.25, 0.2, 1.0)),
            static_cast<float>(FMath::Clamp(P.surfacePrimaryRgb.g + 0.25, 0.2, 1.0)),
            static_cast<float>(FMath::Clamp(P.surfacePrimaryRgb.b + 0.25, 0.2, 1.0)), 1.0f);
        DrawRect(PlanetCol, Px - 3.5f, Py - 3.5f, 7.0f, 7.0f);
        DrawText(UTF8_TO_TCHAR(P.name.c_str()), Teal, Px + 6.0f, Py - 6.0f, Font, 0.85f);
    }

    // Player marker
    if (ASpacewarShipPawn* Ship = Cast<ASpacewarShipPawn>(GetOwningPawn()))
    {
        if (Ship->FlightComponent)
        {
            const auto& Pos = Ship->FlightComponent->GetFlightState().position.value;
            const float Sx = CenterX + static_cast<float>((SpacewarCore::MetersToAU(Pos.x) / MaxAU) * RadiusPx);
            const float Sy = CenterY + static_cast<float>((SpacewarCore::MetersToAU(Pos.y) / MaxAU) * RadiusPx);
            DrawRect(Amber, Sx - 4.0f, Sy - 4.0f, 8.0f, 8.0f);
            DrawText(TEXT("MV Kestrel-7"), Amber, Sx + 7.0f, Sy - 6.0f, Font, 0.9f);
        }
    }
}
