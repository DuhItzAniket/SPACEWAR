// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ShaderCore.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarCrewCharacter.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarGalaxyMapRenderer.h"
#include "SpacewarInteriorActor.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarStarfieldComponent.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarTransitController.h"
#include "SpacewarUniverseSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarCoreDeterminismTest,
    "Spacewar.Core.DebugSystemDeterminism",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarCoreDeterminismTest::RunTest(const FString& Parameters)
{
    const SpacewarCore::StarSystemData Sys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    const uint64_t Digest = SpacewarCore::StarSystemGenerator::ComputeSystemDigest(Sys);
    const uint64_t Structural = SpacewarCore::StarSystemGenerator::ComputeCanonicalStructuralDigest(Sys);

    TestEqual(TEXT("Debug system name"), FString(UTF8_TO_TCHAR(Sys.name.c_str())), FString(TEXT("Dorvi-293")));
    TestEqual(TEXT("Star count"), static_cast<int32>(Sys.stars.size()), 2);
    TestEqual(TEXT("Planet count"), static_cast<int32>(Sys.planets.size()), 8);
    TestEqual(TEXT("Canonical Dorvi-293 digest"), Digest, static_cast<uint64_t>(0xf060e6997f7dc62eULL));
    TestEqual(TEXT("Canonical Dorvi-293 structural digest"), Structural, static_cast<uint64_t>(0x8a7c6fd455acc984ULL));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarShaderMappingTest,
    "Spacewar.Rendering.VirtualShaderMapping",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarShaderMappingTest::RunTest(const FString& Parameters)
{
    const TMap<FString, FString>& Mappings = AllShaderSourceDirectoryMappings();
    const FString* MappedDir = Mappings.Find(TEXT("/Project/SPACEWAR"));
    TestNotNull(TEXT("/Project/SPACEWAR mapping exists"), MappedDir);
    if (MappedDir)
    {
        TestTrue(TEXT("Mapped directory contains Shaders"), MappedDir->Contains(TEXT("Shaders")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarStarSystemActorAssemblyTest,
    "Spacewar.Gameplay.StarSystemActorAssembly",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarStarSystemActorAssemblyTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Sys"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarStarSystemActor* Actor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), Actor);

    const SpacewarCore::StarSystemData Sys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    SpacewarCore::OriginShiftFrame OriginFrame(SpacewarCore::kDefaultOriginShiftThresholdMeters);
    SpacewarCore::ScaleModel Scale{1.0e-5, 1.0e-3};
    Actor->BuildFromData(Sys, OriginFrame, Scale);

    SpacewarCore::GalaxyConfig GCfg;
    SpacewarCore::StreamingConfig SCfg;
    SpacewarCore::SpatialStreamingManager Stream(GCfg, SCfg);
    const SpacewarCore::SectorSummary& Sec = Stream.GetOrLoadSectorSync(Sys.sectorIndex);
    Actor->StarfieldComponent->PopulateFromSector(Sec, Sys.galaxyPosition);

    TestEqual(TEXT("Built 8 planet meshes"), Actor->GetBuiltPlanetCount(), 8);
    TestTrue(TEXT("Populated >= 100 asteroid instances"), Actor->GetAsteroidInstanceCount() >= 100);
    TestTrue(TEXT("Populated GPU starfield instances"), Actor->StarfieldComponent->RenderedStarCount > 0);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarShipPawnFlightCameraInteriorTest,
    "Spacewar.Gameplay.ShipPawnFlightCameraAndInterior",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarShipPawnFlightCameraInteriorTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Pawn"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);

    Pawn->FlightComponent->GetMutableFlightState().velocityMps = {120.0, -45.0, 10.0};
    Pawn->SetCameraMode(ESpacewarCameraMode::FirstPersonCockpit);
    TestEqual(TEXT("Camera switched to 1P"), Pawn->GetCameraMode(), ESpacewarCameraMode::FirstPersonCockpit);
    Pawn->SetCameraMode(ESpacewarCameraMode::ThirdPersonExternal);
    TestEqual(TEXT("Camera switched to 3P"), Pawn->GetCameraMode(), ESpacewarCameraMode::ThirdPersonExternal);
    TestEqual(TEXT("Flight velocity preserved across camera swap"),
        Pawn->FlightComponent->GetFlightState().velocityMps.x, 120.0);

    TestTrue(TEXT("Exit pilot seat"), Pawn->InteriorComponent->ExitPilotSeat(Pawn->FlightComponent, false));
    TestEqual(TEXT("Control mode is OnFootInterior"), Pawn->InteriorComponent->GetControlMode(), ESpacewarControlMode::OnFootInterior);
    TestTrue(TEXT("Move to Engineering"), Pawn->InteriorComponent->MoveToCompartment(ESpacewarCompartment::Engineering));
    TestTrue(TEXT("Return to Cockpit"), Pawn->InteriorComponent->MoveToCompartment(ESpacewarCompartment::Cockpit));
    TestTrue(TEXT("Re-enter pilot seat"), Pawn->InteriorComponent->EnterPilotSeat(Pawn->FlightComponent));
    TestEqual(TEXT("Flight velocity preserved across seat handoff"),
        Pawn->FlightComponent->GetFlightState().velocityMps.x, 120.0);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarCombatExplorationTest,
    "Spacewar.Gameplay.CombatAndExploration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarCombatExplorationTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Cbt"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);

    // Directional shields + subsystem consequence
    const double BeforeShields = Pawn->CombatComponent->GetAverageShieldCharge();
    Pawn->CombatComponent->ApplyIncomingDamage(FVector(-1.0, 0.0, 0.0), 80.0, 0.45);
    TestTrue(TEXT("Shields absorbed part of hit"), Pawn->CombatComponent->GetAverageShieldCharge() < BeforeShields);
    TestTrue(TEXT("Aft hit damaged MainDrive"), Pawn->CombatComponent->GetVessel().systems.GetMainDriveEfficiency() < 1.0);

    // Exploration passive sweep + Act I objective title
    const SpacewarCore::StarSystemData Sys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    Pawn->ExplorationComponent->GetMutableExploration().PopulateFromStarSystem(Sys, SpacewarCore::kDebugUniverseSeed);
    Pawn->FlightComponent->GetMutableFlightState().position = {{0.0, 0.0, 0.0}};
    const int32 Found = Pawn->TriggerSensorScan();
    TestTrue(TEXT("Passive scan discovered >= 1 entity"), Found >= 1);
    TestTrue(TEXT("Act I objective title non-empty"), !Pawn->ExplorationComponent->GetActiveObjectiveTitle().IsEmpty());

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarEnemyShipAndBinarySystemTest,
    "Spacewar.Gameplay.EnemyShipAndBinarySystem",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarEnemyShipAndBinarySystemTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Bin"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);

    const SpacewarCore::StarSystemData Sys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
    SpacewarCore::OriginShiftFrame OriginFrame(SpacewarCore::kDefaultOriginShiftThresholdMeters);
    SpacewarCore::ScaleModel Scale{1.0e-5, 1.0e-3};
    SysActor->BuildFromData(Sys, OriginFrame, Scale);

    TestEqual(TEXT("Built binary stars (primary + pulsar)"), SysActor->GetBuiltStarCount(), 2);
    TestTrue(TEXT("Built >= 1 planetary ring disc"), SysActor->GetBuiltRingCount() >= 1);
    TestTrue(TEXT("Built Tidal Lattice Beacon marker"), SysActor->HasBuiltBeaconMarker());

    ASpacewarEnemyShipActor* Raider = TempWorld->SpawnActor<ASpacewarEnemyShipActor>();
    TestNotNull(TEXT("Spawned ASpacewarEnemyShipActor"), Raider);
    TestTrue(TEXT("Raider starts active"), Raider->IsActive());

    for (int32 i = 0; i < 12 && Raider->IsActive(); ++i)
    {
        Raider->ApplyDamageFromPlayer(FVector(-1.0, 0.0, 0.0), 65.0, 0.5);
    }
    TestFalse(TEXT("Raider incapacitated or destroyed after sustained fire"), Raider->IsActive());

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarInteriorWalkAndCrewMaintenanceTest,
    "Spacewar.Gameplay.InteriorWalkAndCrewMaintenance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarInteriorWalkAndCrewMaintenanceTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Int"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (!Pawn)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // Establish active 6-DOF velocity and damage MainDrive prior to leaving the pilot seat.
    Pawn->FlightComponent->GetMutableFlightState().velocityMps = {180.0, -65.0, 22.0};
    const SpacewarCore::ShipComponent* DriveComp =
        Pawn->ShipSystemsComponent->GetMutableManager().FindByType(SpacewarCore::ShipComponentType::MainDrive);
    TestNotNull(TEXT("Found MainDrive component"), DriveComp);
    if (DriveComp)
    {
        Pawn->ShipSystemsComponent->GetMutableManager().ApplyDamage(DriveComp->id, 0.45);
    }
    const double DamagedEff = Pawn->ShipSystemsComponent->GetMainDriveEfficiency();
    TestTrue(TEXT("MainDrive degraded after damage"), DamagedEff < 0.75);

    // Physical seat exit spawns/attaches ASpacewarInteriorActor and activates ASpacewarCrewCharacter.
    Pawn->TogglePilotSeat();
    TestNotNull(TEXT("Spawned ASpacewarInteriorActor"), Pawn->InteriorActor.Get());
    TestNotNull(TEXT("Spawned ASpacewarCrewCharacter"), Pawn->CrewCharacter.Get());
    TestEqual(TEXT("Interior has 4 compartments"), Pawn->InteriorActor->GetCompartmentCount(), 4);
    TestEqual(TEXT("Interior has 3 sliding bulkhead doors"), Pawn->InteriorActor->GetDoorCount(), 3);
    TestEqual(TEXT("Interior has 12 interactable stations"), Pawn->InteriorActor->GetStationCount(), 12);
    TestTrue(TEXT("Crew character active in interior"), Pawn->CrewCharacter->IsActiveInInterior());
    TestEqual(TEXT("Flight velocity X preserved after physical seat exit"),
        Pawn->FlightComponent->GetFlightState().velocityMps.x, 180.0);
    TestEqual(TEXT("Flight velocity Y preserved after physical seat exit"),
        Pawn->FlightComponent->GetFlightState().velocityMps.y, -65.0);

    // Close bulkhead door 1 (Cockpit <-> Engineering), verify walkability blocks crossing, then reopen.
    TestTrue(TEXT("Toggle door 1 closed"), Pawn->InteriorActor->ToggleDoor(1));
    Pawn->InteriorActor->SyncDoorsFromSimulation(1.0f, true);
    TestFalse(TEXT("Door 1 closed"), Pawn->InteriorActor->IsDoorOpen(1));
    const FVector CockpitPos = Pawn->InteriorActor->GetCompartmentSpawnLocalPosition(ESpacewarCompartment::Cockpit);
    const FVector EngPos = Pawn->InteriorActor->GetCompartmentSpawnLocalPosition(ESpacewarCompartment::Engineering);
    const FVector BlockedPos = Pawn->InteriorActor->ResolveWalkableLocalPosition(CockpitPos, EngPos);
    TestTrue(TEXT("Closed door 1 prevents crossing into Engineering"), BlockedPos.X > 260.0);

    TestTrue(TEXT("Toggle door 1 open"), Pawn->InteriorActor->ToggleDoor(1));
    Pawn->InteriorActor->SyncDoorsFromSimulation(1.0f, true);
    TestTrue(TEXT("Door 1 open"), Pawn->InteriorActor->IsDoorOpen(1));

    // Walk/transition to Engineering and execute physical diagnose -> isolate -> repair -> re-enable.
    TestTrue(TEXT("Move crew to Engineering"), Pawn->CrewCharacter->TeleportToCompartment(ESpacewarCompartment::Engineering));
    const SpacewarCore::InteractableStation* DriveStation =
        Pawn->InteriorComponent->GetSimulation().FindStationByComponent(SpacewarCore::ShipComponentType::MainDrive);
    TestNotNull(TEXT("Found MainDrive station"), DriveStation);
    if (DriveStation)
    {
        const int32 StationId = static_cast<int32>(DriveStation->id);
        TestTrue(TEXT("Step 1: Diagnose MainDrive"), Pawn->CrewCharacter->InteractWithStation(StationId));
        TestTrue(TEXT("Step 2: Isolate MainDrive"), Pawn->CrewCharacter->InteractWithStation(StationId));
        TestTrue(TEXT("Step 3: Repair MainDrive"), Pawn->CrewCharacter->InteractWithStation(StationId));
        TestTrue(TEXT("Step 4: Re-enable MainDrive"), Pawn->CrewCharacter->InteractWithStation(StationId));
    }
    TestTrue(TEXT("MainDrive efficiency improved after physical repair"),
        Pawn->ShipSystemsComponent->GetMainDriveEfficiency() > DamagedEff + 0.15);

    // Verify overheat emergency lighting shifts interior lighting state cleanly.
    Pawn->ShipSystemsComponent->GetMutableManager().SetHullTemperatureK(740.0);
    Pawn->ShipSystemsComponent->GetMutableManager().Update(0.016, 0.0);
    Pawn->InteriorActor->UpdateLightingFromShipSystems(0.25f);
    TestTrue(TEXT("Emergency lighting activated on overheat"), Pawn->InteriorActor->IsEmergencyLightingActive());

    // Return to pilot seat and confirm 6-DOF flight state remained intact throughout.
    TestTrue(TEXT("Return crew to pilot seat"), Pawn->CrewCharacter->RequestReturnToPilotSeat(true));
    TestFalse(TEXT("Crew character inactive after returning to seat"), Pawn->CrewCharacter->IsActiveInInterior());
    TestEqual(TEXT("Control mode restored to Piloting"),
        Pawn->InteriorComponent->GetControlMode(), ESpacewarControlMode::Piloting);
    TestEqual(TEXT("Flight velocity preserved across full interior repair loop"),
        Pawn->FlightComponent->GetFlightState().velocityMps.x, 180.0);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarGalaxyMapAndLatticeTransitJumpTest,
    "Spacewar.Gameplay.GalaxyMapAndLatticeTransitJump",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarGalaxyMapAndLatticeTransitJumpTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Transit"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    TestNotNull(TEXT("Created transient test UGameInstance"), TempGI);
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    TestNotNull(TEXT("Created standalone USpacewarUniverseSubsystem"), Univ);
    Univ->GenerateDebugStarSystem();
    TestEqual(TEXT("Starts in Dorvi-293"), Univ->GetActiveSystemName(), FString(TEXT("Dorvi-293")));

    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    TestNotNull(TEXT("ShipPawn owns USpacewarTransitController"), Pawn->TransitController.Get());
    if (!SysActor || !Pawn || !Pawn->TransitController)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    const SpacewarCore::ScaleModel Scale{SysActor->OrbitalDistanceCompression, SysActor->BodyRadiusCompression};
    SysActor->BuildFromData(Univ->GetActiveSystem(), Univ->GetOriginFrame(), Scale);

    // Populate Galaxy Map catalog synchronously across neighboring 50-ly sectors.
    const int32 CatalogCount = Pawn->TransitController->RefreshGalaxyCatalogSync(Univ);
    TestTrue(TEXT("Galaxy Map catalog populated with neighboring systems"), CatalogCount > 0);

    // Select first jump-capable destination system.
    int32 JumpableIdx = INDEX_NONE;
    const TArray<FSpacewarGalaxyMapEntry>& Catalog = Pawn->TransitController->GetGalaxyMapCatalog();
    for (int32 i = 0; i < Catalog.Num(); ++i)
    {
        if (Catalog[i].bWithinJumpRange)
        {
            JumpableIdx = i;
            break;
        }
    }
    TestTrue(TEXT("Found at least one neighboring star system within jump range"), JumpableIdx != INDEX_NONE);
    if (JumpableIdx == INDEX_NONE)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    const FString ExpectedDestName = Catalog[JumpableIdx].SystemName;
    TestTrue(TEXT("Selected jump target"), Pawn->TransitController->SelectJumpTarget(JumpableIdx));

    // Verify Galaxy Map HUD snapshot & renderer layout before jump.
    Pawn->ToggleGalaxyMap();
    TestTrue(TEXT("Galaxy Map overlay toggled visible"), Pawn->IsGalaxyMapVisible());
    const FSpacewarGalaxyHudSnapshot PreSnapshot = Pawn->TransitController->BuildHudSnapshot(
        Univ, Pawn->ShipSystemsComponent, Pawn->FlightComponent, Pawn->ExplorationComponent);
    TestEqual(TEXT("Snapshot active system is Dorvi-293"), PreSnapshot.ActiveSystemName, FString(TEXT("Dorvi-293")));
    TestTrue(TEXT("Snapshot reports jump ready"), PreSnapshot.bCanExecuteJump);
    const FSpacewarGalaxyMapLayout Layout = FSpacewarGalaxyMapRenderer::ComputeLayout(
        FBox2D(FVector2D::ZeroVector, FVector2D(1920.0, 1080.0)), PreSnapshot.EffectiveJumpRangeLy);
    TestTrue(TEXT("Galaxy map chart radius positive"), Layout.ChartRadiusPx > 100.0f);

    // Execute deterministic Lattice Transit jump to 2nd star system.
    const double PropellantBefore = Pawn->FlightComponent->GetRemainingPropellantKg();
    Pawn->TransitController->TransitSaveSlotName = TEXT("SpacewarAutomationTestSlot");
    const bool bJumped = Pawn->TransitController->ExecuteLatticeTransitJump(
        Univ, SysActor, Pawn->ShipSystemsComponent, Pawn->FlightComponent);
    const FSpacewarTransitJumpResult& JumpRes = Pawn->TransitController->GetLastJumpResult();

    TestTrue(TEXT("Lattice Transit jump succeeded"), bJumped);
    TestTrue(TEXT("UniverseSubsystem active system swapped"), JumpRes.bSubsystemSwapped);
    TestTrue(TEXT("StarSystemActor rebuilt for destination"), JumpRes.bStarSystemRebuilt);
    TestTrue(TEXT("ExplorationManager updated for destination"), JumpRes.bExplorationUpdated);
    TestEqual(TEXT("Destination name matches deterministic Galaxy Map stub"),
        Univ->GetActiveSystemName(), ExpectedDestName);
    TestTrue(TEXT("Active system is no longer Dorvi-293"), Univ->GetActiveSystemName() != TEXT("Dorvi-293"));
    TestTrue(TEXT("Propellant consumed by jump"), Pawn->FlightComponent->GetRemainingPropellantKg() < PropellantBefore);
    TestTrue(TEXT("Rebuilt StarSystemActor has >= 1 star"), SysActor->GetBuiltStarCount() >= 1);
    TestEqual(TEXT("Rebuilt StarSystemActor planet count matches destination"),
        SysActor->GetBuiltPlanetCount(), Univ->GetActivePlanetCount());
    TestTrue(TEXT("Primary star mesh offset from shifted arrival origin"),
        SysActor->PrimaryStarMesh->GetRelativeLocation().Size() > 100.0);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarAuthoredMaterialsAndDorvi293MapTest,
    "Spacewar.Rendering.AuthoredMaterialsAndDorvi293Map",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarAuthoredMaterialsAndDorvi293MapTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Playable deep-space map /Game/Spacewar/Maps/L_Dorvi293 exists"),
        FPackageName::DoesPackageExist(TEXT("/Game/Spacewar/Maps/L_Dorvi293")));

    const ESpacewarMaterialSlot AllSlots[] = {
        ESpacewarMaterialSlot::Star,
        ESpacewarMaterialSlot::Planet,
        ESpacewarMaterialSlot::Atmosphere,
        ESpacewarMaterialSlot::BlackHole,
        ESpacewarMaterialSlot::Starfield,
        ESpacewarMaterialSlot::Ring
    };

    for (ESpacewarMaterialSlot Slot : AllSlots)
    {
        const FString AssetPath = USpacewarMaterialLibrary::GetMaterialAssetPath(Slot);
        TestTrue(FString::Printf(TEXT("Material package exists: %s"), *AssetPath),
            USpacewarMaterialLibrary::DoesSpacewarMaterialExist(Slot));

        bool bUsedFallback = true;
        UMaterialInterface* Mat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(Slot, false, bUsedFallback);
        TestNotNull(FString::Printf(TEXT("Material loaded: %s"), *AssetPath), Mat);
        TestFalse(FString::Printf(TEXT("Material did not fall back: %s"), *AssetPath), bUsedFallback);
    }

    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Mat"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);
    if (SysActor)
    {
        const SpacewarCore::StarSystemData Sys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
        SpacewarCore::OriginShiftFrame OriginFrame(SpacewarCore::kDefaultOriginShiftThresholdMeters);
        SpacewarCore::ScaleModel Scale{1.0e-5, 1.0e-3};
        SysActor->BuildFromData(Sys, OriginFrame, Scale);

        TestTrue(TEXT("ASpacewarStarSystemActor bound authored /Game/Spacewar/Materials/*"),
            SysActor->IsUsingAuthoredMaterials());
        TestFalse(TEXT("USpacewarStarfieldComponent bound M_SpacewarStarfield without fallback"),
            SysActor->StarfieldComponent->IsUsingFallbackMaterial());
    }

    TempWorld->DestroyWorld(false);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
