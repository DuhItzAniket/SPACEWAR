// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "ShaderCore.h"
#include "SpacewarAudioComponent.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/ExpansionSystems.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarCrewCharacter.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarGalaxyMapRenderer.h"
#include "SpacewarGameMode.h"
#include "SpacewarHullAssembler.h"
#include "SpacewarInteriorActor.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarMaterialLibrary.h"
#include "SpacewarMenuOverlayRenderer.h"
#include "SpacewarNpcShipActor.h"
#include "SpacewarOrbitalStationActor.h"
#include "SpacewarProjectileActor.h"
#include "SpacewarScalabilityManager.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarStarfieldComponent.h"
#include "SpacewarStarSystemActor.h"
#include "SpacewarTacticalHudRenderer.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarLiveProjectilesAndEnemyAITest,
    "Spacewar.Combat.LiveProjectilesAndEnemyAI",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarLiveProjectilesAndEnemyAITest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Proj"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;
    TempWorld->InitializeActorsForPlay(FURL());

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>(FVector::ZeroVector, FRotator::ZeroRotator);
    ASpacewarEnemyShipActor* Raider = TempWorld->SpawnActor<ASpacewarEnemyShipActor>(FVector(90000.0, 0.0, 0.0), FRotator(0.0, 180.0, 0.0));
    TestNotNull(TEXT("Spawned player ASpacewarShipPawn"), Pawn);
    TestNotNull(TEXT("Spawned hostile ASpacewarEnemyShipActor"), Raider);
    if (!Pawn || !Raider)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // 1. Lead-angle targeting calculation from CombatSimulator::ComputeLeadPoint
    const FVector LeadPt = FSpacewarTacticalHudRenderer::ComputeLeadWorldPositionCm(Pawn, Raider, 0);
    TestTrue(TEXT("Lead-angle world point is finite and near target"), FVector::Dist(LeadPt, Raider->GetActorLocation()) < 50000.0);

    // 2. Player fires live 3D railgun slug (slot 0) and steps swept hit detection into Raider
    Pawn->SelectWeaponSlot(0);
    const double EnemyShieldBefore = Raider->GetAverageShieldCharge();
    const bool bFired = Pawn->FirePrimaryWeapon();
    TestTrue(TEXT("Player fired live 3D railgun projectile"), bFired);
    ASpacewarProjectileActor* PlayerProj = Pawn->GetLastFiredProjectile();
    TestNotNull(TEXT("Last fired projectile actor valid"), PlayerProj);
    if (Pawn->AudioComponent)
    {
        TestEqual(TEXT("AudioComponent recorded weapon fire transient"),
            Pawn->AudioComponent->GetAudioTelemetrySnapshot().WeaponFireTriggerCount, 1);
    }

    if (PlayerProj)
    {
        PlayerProj->bAutoDestroyOnFinish = false;
        for (int32 Step = 0; Step < 40 && PlayerProj->IsProjectileActive(); ++Step)
        {
            PlayerProj->StepSimulation(0.05f);
        }
        TestTrue(TEXT("Player railgun projectile hit hostile Raider"), PlayerProj->GetLastHitReport().bHit);
        TestTrue(TEXT("Raider directional shields absorbed damage"), Raider->GetAverageShieldCharge() < EnemyShieldBefore);
        TestTrue(TEXT("Raider shield-hit emissive pulse triggered"), Raider->GetShieldPulseAlpha() > 0.0f);
    }

    // 3. Also verify Pulse Laser (slot 1) & Guided Torpedo (slot 2) live spawns
    Pawn->SelectWeaponSlot(1);
    TestTrue(TEXT("Player fired live 3D Pulse Laser"), Pawn->FirePrimaryWeapon());
    Pawn->SelectWeaponSlot(2);
    TestTrue(TEXT("Player fired live 3D Guided Torpedo"), Pawn->FirePrimaryWeapon());

    // 4. Hostile Vespera Raider-4 fires live 3D salvo back at player ship
    Raider->SetExplicitTargetShip(Pawn);
    Raider->AIFireCooldownBiasSec = 0.0;
    for (int32 Step = 0; Step < 12 && Raider->GetTotalShotsFired() == 0; ++Step)
    {
        Raider->StepCombatAI(0.10f, Pawn);
    }
    TestTrue(TEXT("Raider AI spawned and fired >= 1 live 3D projectile"), Raider->GetTotalShotsFired() >= 1);
    ASpacewarProjectileActor* EnemyProj = Raider->GetLastSpawnedProjectile();
    TestNotNull(TEXT("Raider last spawned projectile valid"), EnemyProj);

    if (EnemyProj)
    {
        EnemyProj->bAutoDestroyOnFinish = false;
        const double PlayerShieldBefore = Pawn->CombatComponent->GetAverageShieldCharge();
        for (int32 Step = 0; Step < 50 && EnemyProj->IsProjectileActive(); ++Step)
        {
            EnemyProj->StepSimulation(0.05f);
        }
        TestTrue(TEXT("Enemy projectile struck player MV Kestrel-7"), EnemyProj->GetLastHitReport().bHit);
        TestTrue(TEXT("Player directional shields dropped on hit"),
            Pawn->CombatComponent->GetAverageShieldCharge() < PlayerShieldBefore);
        if (Pawn->AudioComponent)
        {
            TestTrue(TEXT("AudioComponent triggered shield impact transient"),
                Pawn->AudioComponent->GetAudioTelemetrySnapshot().ShieldImpactTriggerCount >= 1);
        }
    }

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarAudioSynthAndVacuumGatingTest,
    "Spacewar.Audio.ProceduralSynthAndVacuumGating",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarAudioSynthAndVacuumGatingTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Audio"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    TestNotNull(TEXT("ShipPawn owns USpacewarAudioComponent"), Pawn ? Pawn->AudioComponent.Get() : nullptr);
    if (!Pawn || !Pawn->AudioComponent)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    USpacewarAudioComponent* Audio = Pawn->AudioComponent;

    // 1. Pressurized cabin (1P cockpit) produces live synthesized DSP signal
    Pawn->SetCameraMode(ESpacewarCameraMode::FirstPersonCockpit);
    TestFalse(TEXT("1P Cockpit switches audio out of vacuum"), Audio->IsInExternalVacuum());
    Audio->SetEngineTelemetry(0.75f, 0.85f);
    Audio->SetPowerBusTelemetry(false, 1.0f);
    Audio->SetWarningStates(true, false);
    Audio->TriggerWeaponFire(0);
    Audio->TriggerShieldImpact(0.7f, true);

    const float CabinRms = Audio->SynthesizeTestBlockRms(1024, 48000.0f);
    TestTrue(TEXT("Pressurized cabin DSP block produces audible RMS > 0.001"), CabinRms > 0.001f);
    const FSpacewarAudioTelemetrySnapshot CabinSnap = Audio->GetAudioTelemetrySnapshot();
    TestEqual(TEXT("Cabin airborne gain is 1.0"), CabinSnap.AirborneGain, 1.0f);
    TestTrue(TEXT("Overheat warning flag reflected"), CabinSnap.bOverheatWarning);
    TestEqual(TEXT("Weapon fire counter incremented"), CabinSnap.WeaponFireTriggerCount, 1);
    TestEqual(TEXT("Shield impact counter incremented"), CabinSnap.ShieldImpactTriggerCount, 1);

    // 2. External vacuum (3P external camera) strictly mutes all audio by default (Part 15)
    Pawn->SetCameraMode(ESpacewarCameraMode::ThirdPersonExternal);
    TestTrue(TEXT("3P External camera engages ExternalVacuum mode"), Audio->IsInExternalVacuum());
    TestTrue(TEXT("External vacuum muted when hull conduction disabled"), Audio->IsExternalVacuumMuted());
    TestEqual(TEXT("Effective output gain is 0.0 in vacuum"), Audio->GetEffectiveOutputGain(), 0.0f);
    const float VacuumSilentRms = Audio->SynthesizeTestBlockRms(1024, 48000.0f);
    TestEqual(TEXT("External vacuum DSP output is exact silence (0.0 RMS)"), VacuumSilentRms, 0.0f);

    // 3. Optional hull conduction passes only attenuated low-passed vibration (< cabin RMS)
    Audio->SetAllowHullConductionInVacuum(true);
    Audio->TriggerWeaponFire(0);
    const FSpacewarAudioTelemetrySnapshot CondSnap = Audio->GetAudioTelemetrySnapshot();
    TestEqual(TEXT("Airborne gain stays 0.0 in vacuum even with hull conduction"), CondSnap.AirborneGain, 0.0f);
    TestTrue(TEXT("Hull conduction marked active"), CondSnap.bHullConductionActive);
    const float ConductionRms = Audio->SynthesizeTestBlockRms(1024, 48000.0f);
    TestTrue(TEXT("Hull conduction produces muted vibration > 0 and < cabin RMS"),
        ConductionRms > 0.0f && ConductionRms < CabinRms);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarVolumetricNebulaAndPBRInteriorTest,
    "Spacewar.Rendering.VolumetricNebulaAndPBRInterior",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarVolumetricNebulaAndPBRInteriorTest::RunTest(const FString& Parameters)
{
    // 1. Verify all 5 Sprint 2 authored materials exist and load with zero fallback
    const ESpacewarMaterialSlot Sprint2Slots[] = {
        ESpacewarMaterialSlot::Nebula,
        ESpacewarMaterialSlot::InteriorHull,
        ESpacewarMaterialSlot::InteriorDeck,
        ESpacewarMaterialSlot::InteriorEmissive,
        ESpacewarMaterialSlot::InteriorGlass
    };

    for (ESpacewarMaterialSlot Slot : Sprint2Slots)
    {
        const FString Path = USpacewarMaterialLibrary::GetMaterialAssetPath(Slot);
        TestTrue(FString::Printf(TEXT("Sprint 2 material exists: %s"), *Path),
            USpacewarMaterialLibrary::DoesSpacewarMaterialExist(Slot));

        bool bFallback = true;
        UMaterialInterface* Mat = USpacewarMaterialLibrary::LoadSpacewarMaterialWithStatus(Slot, false, bFallback);
        TestNotNull(FString::Printf(TEXT("Sprint 2 material loaded: %s"), *Path), Mat);
        TestFalse(FString::Printf(TEXT("Sprint 2 material did not fall back: %s"), *Path), bFallback);
    }

    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_NebPBR"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    // 2. Verify ASpacewarInteriorActor binds all 4 PBR interior materials + 12 diegetic 3D panels + airlock alarm
    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (Pawn)
    {
        Pawn->TogglePilotSeat();
        ASpacewarInteriorActor* Interior = Pawn->InteriorActor;
        ASpacewarCrewCharacter* Crew = Pawn->CrewCharacter;
        TestNotNull(TEXT("InteriorActor spawned"), Interior);
        TestNotNull(TEXT("CrewCharacter spawned"), Crew);
        if (Interior && Crew)
        {
            TestTrue(TEXT("Interior uses authored PBR materials"), Interior->IsUsingAuthoredInteriorMaterials());
            TestEqual(TEXT("Interior bound all 4 authored PBR material slots"), Interior->GetAuthoredInteriorMaterialCount(), 4);
            TestTrue(TEXT("Interior enabled authored canopy glass panes"), Interior->HasAuthoredCanopyGlass());
            TestEqual(TEXT("Interior built 12 live 3D diegetic maintenance displays"), Interior->GetDiegeticDisplayCount(), 12);
            TestTrue(TEXT("Reactor 3D display text populated"), !Interior->GetStationDisplayText(4).IsEmpty());
            TestTrue(TEXT("Crew focused station status text populated"), !Crew->GetFocusedStationStatusText().IsEmpty());

            // Verify [T] nearest bulkhead door toggle
            const bool bDoor1Before = Interior->IsDoorOpen(1);
            TestTrue(TEXT("Crew toggled nearest bulkhead door"), Crew->ToggleNearestBulkheadDoor());
            Interior->SyncDoorsFromSimulation(1.0f, true);
            TestTrue(TEXT("Door 1 state changed after crew [T] toggle"), Interior->IsDoorOpen(1) != bDoor1Before);

            // Verify Airlock depressurization triggers pressure-warning alarm light
            Pawn->InteriorComponent->GetMutableSimulation().SetCompartmentPressurized(SpacewarCore::CompartmentId::Airlock, false);
            Interior->UpdateLightingFromShipSystems(0.25f);
            TestTrue(TEXT("Airlock depressurization activates pressure warning beacon"), Interior->IsAirlockPressureWarningActive());
        }
    }

    // 3. Verify ASpacewarStarSystemActor spawns volumetric M_SpacewarNebula for NebulaPocket phenomena
    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);
    if (SysActor)
    {
        SpacewarCore::StarSystemData Sys = SpacewarCore::StarSystemGenerator::GenerateDebugStarSystem();
        SpacewarCore::PhenomenonData Neb;
        Neb.id = SpacewarCore::CelestialFeatureID{99001ULL};
        Neb.type = SpacewarCore::PhenomenonType::NebulaPocket;
        Neb.name = "Dorvi-293 Ionized Filament";
        Neb.innerRadiusAU = 1.4;
        Neb.outerRadiusAU = 2.6;
        Neb.thicknessMeters = 2.0e10;
        Neb.density = 0.75;
        Sys.phenomena.push_back(Neb);

        SpacewarCore::OriginShiftFrame OriginFrame(SpacewarCore::kDefaultOriginShiftThresholdMeters);
        SpacewarCore::ScaleModel Scale{1.0e-5, 1.0e-3};
        SysActor->BuildFromData(Sys, OriginFrame, Scale);
        TestEqual(TEXT("StarSystemActor built 1 volumetric M_SpacewarNebula pocket"), SysActor->GetBuiltNebulaCount(), 1);
    }

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarBrunetonLutAndScalabilityTest,
    "Spacewar.Rendering.BrunetonLUTAndScalability",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarBrunetonLutAndScalabilityTest::RunTest(const FString& Parameters)
{
    // 1. Verify precomputed 256x64 Bruneton-Neyret atmospheric transmittance LUT asset
    TestTrue(TEXT("Bruneton-Neyret Transmittance LUT asset exists"),
        USpacewarMaterialLibrary::DoesAtmoTransmittanceLutExist());
    UTexture2D* LutTex = USpacewarMaterialLibrary::LoadAtmoTransmittanceLut();
    TestNotNull(TEXT("Loaded T_SpacewarAtmoTransmittanceLUT UTexture2D"), LutTex);
    if (LutTex)
    {
        TestEqual(TEXT("Transmittance LUT width is 256"), LutTex->GetSizeX(), 256);
        TestEqual(TEXT("Transmittance LUT height is 64"), LutTex->GetSizeY(), 64);
    }

    // 2. Verify Part 17 Scalability Manager applies Low/Medium/High/Ultra presets & CVars cleanly
    const ESpacewarQualityPreset InitialPreset = USpacewarScalabilityManager::GetActiveQualityPreset();
    const ESpacewarQualityPreset Presets[] = {
        ESpacewarQualityPreset::Low,
        ESpacewarQualityPreset::Medium,
        ESpacewarQualityPreset::High,
        ESpacewarQualityPreset::Ultra
    };
    int32 PrevVolSteps = 0;
    for (ESpacewarQualityPreset Preset : Presets)
    {
        const FSpacewarScalabilitySettings Applied = USpacewarScalabilityManager::ApplyQualityPreset(Preset, true);
        TestEqual(TEXT("Active preset matches requested"), USpacewarScalabilityManager::GetActiveQualityPreset(), Preset);
        TestTrue(TEXT("Volumetric steps increase monotonically with preset"), Applied.VolumetricSteps > PrevVolSteps);
        TestTrue(TEXT("Applied >= 4 UE 5.9 console variables"), USpacewarScalabilityManager::GetAppliedConsoleVariableCount() >= 4);
        PrevVolSteps = Applied.VolumetricSteps;
    }
    USpacewarScalabilityManager::ApplyQualityPreset(InitialPreset, true);

    // 3. Verify optional MetaSound asset probe runs safely & never breaks Part 15 vacuum silence
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_LutScale"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (TempWorld)
    {
        ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
        TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
        if (Pawn && Pawn->AudioComponent)
        {
            const bool bLoaded = Pawn->AudioComponent->EnsureMetaSoundAssetLoaded();
            const FSpacewarAudioTelemetrySnapshot Snap = Pawn->AudioComponent->GetAudioTelemetrySnapshot();
            TestEqual(TEXT("Telemetry reports consistent MetaSound load state"), Snap.bMetaSoundAssetLoaded, bLoaded);
            Pawn->SetCameraMode(ESpacewarCameraMode::ThirdPersonExternal);
            TestEqual(TEXT("External vacuum remains exact 0.0 RMS silence"),
                Pawn->AudioComponent->SynthesizeTestBlockRms(512, 48000.0f), 0.0f);
        }
        TempWorld->DestroyWorld(false);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarSculptedHullsAndAirlockCycleTest,
    "Spacewar.Gameplay.SculptedHullsAndAirlockCycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarSculptedHullsAndAirlockCycleTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_HullsAirlock"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    ASpacewarEnemyShipActor* Raider = TempWorld->SpawnActor<ASpacewarEnemyShipActor>(FVector(15000.0, 0.0, 0.0), FRotator::ZeroRotator);
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    TestNotNull(TEXT("Spawned ASpacewarEnemyShipActor"), Raider);
    if (!Pawn || !Raider)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // 1. Verify procedural multi-part MV Kestrel-7 & Vespera Raider-4 hulls assembled automatically
    TestTrue(TEXT("MV Kestrel-7 exterior hull valid"), Pawn->ExteriorHullRefs.IsValidAssembly());
    TestTrue(TEXT("MV Kestrel-7 built >= 30 sculpted mesh parts"), Pawn->ExteriorHullRefs.TotalMeshCount >= 30);
    TestFalse(TEXT("MV Kestrel-7 placeholder HullMesh cone hidden"), Pawn->HullMesh->IsVisible());
    TestTrue(TEXT("Vespera Raider-4 exterior hull valid"), Raider->RaiderHullRefs.IsValidAssembly());
    TestTrue(TEXT("Vespera Raider-4 built >= 20 sculpted mesh parts"), Raider->RaiderHullRefs.TotalMeshCount >= 20);
    TestTrue(TEXT("Vespera Raider-4 adopted custom hull visuals"), Raider->IsUsingCustomHullVisuals());

    // 2. Verify dynamic thruster plume scaling & shutdown on zero drive efficiency
    USpacewarHullAssembler::UpdateKestrel7Thrusters(Pawn->ExteriorHullRefs, 1.0f, 1.0f, false);
    TestTrue(TEXT("Left plume visible under full thrust"), Pawn->ExteriorHullRefs.LeftPlumeMesh && Pawn->ExteriorHullRefs.LeftPlumeMesh->IsVisible());
    const float FullThrustScaleZ = Pawn->ExteriorHullRefs.LeftPlumeMesh ? static_cast<float>(Pawn->ExteriorHullRefs.LeftPlumeMesh->GetRelativeScale3D().Z) : 0.0f;
    USpacewarHullAssembler::UpdateKestrel7Thrusters(Pawn->ExteriorHullRefs, 0.0f, 0.0f, false);
    TestFalse(TEXT("Left plume hidden when drive efficiency is 0"), Pawn->ExteriorHullRefs.LeftPlumeMesh && Pawn->ExteriorHullRefs.LeftPlumeMesh->IsVisible());
    TestTrue(TEXT("Full thrust plume Z scale was positive"), FullThrustScaleZ > 0.5f);

    // 3. Verify 1P Cockpit hides exterior, shows interior with 9 ribbed arches + 3 live 3D MFDs
    Pawn->SetCameraMode(ESpacewarCameraMode::FirstPersonCockpit);
    TestNotNull(TEXT("1P Cockpit ensured InteriorActor spawned"), Pawn->InteriorActor.Get());
    if (Pawn->InteriorActor)
    {
        TestEqual(TEXT("Interior built 9 ribbed structural bulkhead arches"), Pawn->InteriorActor->GetRibbedArchCount(), 9);
        TestEqual(TEXT("Interior built 3 live 3D Cockpit MFD displays"), Pawn->InteriorActor->GetCockpitMfdCount(), 3);
        Pawn->InteriorActor->RefreshCockpitMFDsFromAttachedShip();
        TestFalse(TEXT("Cockpit MFD 0 (Flight) text populated"), Pawn->InteriorActor->GetCockpitMfdText(0).IsEmpty());
        TestFalse(TEXT("Cockpit MFD 1 (Systems) text populated"), Pawn->InteriorActor->GetCockpitMfdText(1).IsEmpty());
        TestFalse(TEXT("Cockpit MFD 2 (Tactical) text populated"), Pawn->InteriorActor->GetCockpitMfdText(2).IsEmpty());
    }

    // 4. Enter interior, walk to Cargo Bay, and execute [C] Airlock depressurization + re-pressurization cycle
    Pawn->TogglePilotSeat();
    ASpacewarInteriorActor* Interior = Pawn->InteriorActor;
    ASpacewarCrewCharacter* Crew = Pawn->CrewCharacter;
    TestNotNull(TEXT("Crew character spawned"), Crew);
    if (Interior && Crew)
    {
        TestTrue(TEXT("Move crew to Cargo Bay"), Crew->TeleportToCompartment(ESpacewarCompartment::CargoBay));
        TestTrue(TEXT("Airlock starts pressurized"), Interior->IsAirlockPressurized());

        // Cycle 1: seal Door 3, depressurize Airlock, activate pressure warning & enforce interlock
        TestTrue(TEXT("Airlock cycle #1 depressurizes airlock"), Crew->TriggerAirlockCycle());
        Interior->SyncDoorsFromSimulation(1.0f, true);
        Interior->UpdateLightingFromShipSystems(0.25f);
        TestFalse(TEXT("Airlock is now depressurized"), Interior->IsAirlockPressurized());
        TestFalse(TEXT("Inner airlock bulkhead Door 3 sealed"), Interior->IsDoorOpen(3));
        TestTrue(TEXT("Airlock pressure warning beacon active"), Interior->IsAirlockPressureWarningActive());
        TestFalse(TEXT("Pressure interlock blocks un-overridden Door 3 open"), Interior->ToggleDoor(3, false));
        TestEqual(TEXT("Airlock cycle count incremented to 1"), Interior->GetAirlockCycleCount(), 1);

        // Cycle 2: re-pressurize Airlock and restore safe Door 3 opening
        TestTrue(TEXT("Airlock cycle #2 re-pressurizes airlock"), Crew->TriggerAirlockCycle());
        Interior->SyncDoorsFromSimulation(1.0f, true);
        Interior->UpdateLightingFromShipSystems(0.25f);
        TestTrue(TEXT("Airlock re-pressurized"), Interior->IsAirlockPressurized());
        TestFalse(TEXT("Airlock pressure warning cleared"), Interior->IsAirlockPressureWarningActive());
        TestTrue(TEXT("Door 3 opens cleanly after re-pressurization"), Interior->ToggleDoor(3, false));
        TestEqual(TEXT("Airlock cycle count incremented to 2"), Interior->GetAirlockCycleCount(), 2);
    }

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarMenuWaypointsAndCockpitHudTest,
    "Spacewar.UI.MenuWaypointsAndCockpitHUD",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarMenuWaypointsAndCockpitHudTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_MenuUI"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (!Pawn)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // 1. Verify Esc Pause / Scalability Settings Overlay navigation & live callback execution
    const ESpacewarQualityPreset InitialPreset = USpacewarScalabilityManager::GetActiveQualityPreset();
    Pawn->TogglePauseMenu();
    TestTrue(TEXT("Pause menu opened via TogglePauseMenu"), Pawn->IsPauseMenuOpen());

    FSpacewarMenuCallbacks Callbacks = Pawn->BuildMenuCallbacks();
    bool bSaveCallbackInvoked = false;
    Callbacks.OnSaveProgress = [&bSaveCallbackInvoked](FString& OutStatus) -> bool
    {
        bSaveCallbackInvoked = true;
        OutStatus = TEXT("SAVED DORVI-293 (TEST)");
        return true;
    };

    // Row 2 = Save Progress
    TestTrue(TEXT("Shortcut 2 triggers Save Progress"),
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(Pawn->GetMutableMenuState(), 2, Callbacks, true));
    TestTrue(TEXT("Save Progress callback invoked"), bSaveCallbackInvoked);

    // Row 3 = Graphics Preset (cycles High -> Ultra and updates USpacewarScalabilityManager)
    const int32 PresetBefore = Pawn->GetMenuState().GraphicsPresetIndex;
    TestTrue(TEXT("Shortcut 3 cycles Graphics Preset"),
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(Pawn->GetMutableMenuState(), 3, Callbacks, true));
    TestTrue(TEXT("Graphics preset index changed"), Pawn->GetMenuState().GraphicsPresetIndex != PresetBefore);
    TestEqual(TEXT("ScalabilityManager active preset synced"),
        static_cast<int32>(USpacewarScalabilityManager::GetActiveQualityPreset()),
        Pawn->GetMenuState().GraphicsPresetIndex);

    // Row 4 = Chase Distance (1400 -> 2200 cm)
    TestTrue(TEXT("Shortcut 4 cycles Chase Distance"),
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(Pawn->GetMutableMenuState(), 4, Callbacks, true));
    TestEqual(TEXT("Chase camera arm updated to 2200 cm"), Pawn->GetChaseCameraDistanceCm(), 2200.0f);

    // Row 5 = 1P FOV (90 -> 105 deg)
    TestTrue(TEXT("Shortcut 5 cycles 1P FOV"),
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(Pawn->GetMutableMenuState(), 5, Callbacks, true));
    TestEqual(TEXT("1P cockpit FOV updated to 105 deg"), Pawn->GetFirstPersonFovDeg(), 105.0f);

    // Row 6 = Flight Assist toggle
    const bool bAssistBefore = Pawn->FlightComponent->IsFlightAssistEnabled();
    TestTrue(TEXT("Shortcut 6 toggles Flight Assist"),
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(Pawn->GetMutableMenuState(), 6, Callbacks, true));
    TestTrue(TEXT("Flight Assist toggled on FlightComponent"),
        Pawn->FlightComponent->IsFlightAssistEnabled() != bAssistBefore);

    // Live perf telemetry & menu hit-test
    const FSpacewarMenuPerfTelemetry Telemetry = FSpacewarMenuOverlayRenderer::GatherPerfTelemetry(TempWorld, Univ, 1.0f / 60.0f);
    TestTrue(TEXT("Perf telemetry reports ~60 FPS"), Telemetry.Fps > 55.0f && Telemetry.Fps < 65.0f);
    TestEqual(TEXT("Perf telemetry reports 8 planets in Dorvi-293"), Telemetry.ActivePlanets, 8);
    const FBox2D Viewport(FVector2D::ZeroVector, FVector2D(1920.0, 1080.0));
    TestEqual(TEXT("HitTest outside modal returns INDEX_NONE"),
        FSpacewarMenuOverlayRenderer::HitTestMenuRow(Viewport, FVector2D(10.0, 10.0)), INDEX_NONE);

    // Row 1 = Resume Flight closes modal
    TestTrue(TEXT("Shortcut 1 resumes flight"),
        FSpacewarMenuOverlayRenderer::SelectRowByNumber(Pawn->GetMutableMenuState(), 1, Callbacks, true));
    TestFalse(TEXT("Pause menu closed on Resume"), Pawn->IsPauseMenuOpen());

    USpacewarScalabilityManager::ApplyQualityPreset(InitialPreset, true);

    // 2. Verify Star-System 2.5D Map waypoint catalog, cycling, ETA formatting & zoom/tilt clamping
    const TArray<FSpacewarSystemWaypointInfo> Waypoints =
        FSpacewarTacticalHudRenderer::BuildSystemWaypointCatalog(Univ, Pawn, 0.0f);
    // Dorvi-293 has 8 planets + 1 companion pulsar + 3 phenomena (Belt, Comet, Resonance Shear) + 1 Lattice Beacon + 1 primary star = 14 waypoints
    TestEqual(TEXT("Dorvi-293 waypoint catalog contains 14 navigable targets"), Waypoints.Num(), 14);

    const int32 FirstWp = FSpacewarTacticalHudRenderer::CycleSystemWaypoint(Univ, INDEX_NONE, 1);
    TestEqual(TEXT("First cycled waypoint index is 0"), FirstWp, 0);
    FSpacewarSystemWaypointInfo Resolved;
    TestTrue(TEXT("Resolved waypoint 0"),
        FSpacewarTacticalHudRenderer::ResolveSelectedWaypoint(Univ, Pawn, FirstWp, Resolved, 0.0f));
    TestFalse(TEXT("Resolved waypoint name non-empty"), Resolved.Name.IsEmpty());
    TestEqual(TEXT("FormatEtaSeconds formats 42s cleanly"),
        FSpacewarTacticalHudRenderer::FormatEtaSeconds(42.0), FString(TEXT("42s")));
    TestEqual(TEXT("FormatEtaSeconds handles negative ETA"),
        FSpacewarTacticalHudRenderer::FormatEtaSeconds(-1.0), FString(TEXT("--:--")));

    Pawn->AdjustStarSystemMapZoom(10.0f);
    TestEqual(TEXT("Star-System Map zoom clamps at 3.0"), Pawn->GetSystemMapViewState().Zoom, 3.0f);
    Pawn->AdjustStarSystemMapZoom(-10.0f);
    TestEqual(TEXT("Star-System Map zoom clamps at 0.5"), Pawn->GetSystemMapViewState().Zoom, 0.5f);
    Pawn->AdjustStarSystemMapTilt(100.0f);
    TestEqual(TEXT("Star-System Map tilt clamps at 75 deg"), Pawn->GetSystemMapViewState().TiltDeg, 75.0f);
    Pawn->AdjustStarSystemMapTilt(-100.0f);
    TestEqual(TEXT("Star-System Map tilt clamps at 25 deg"), Pawn->GetSystemMapViewState().TiltDeg, 25.0f);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarSixDofInputAssetsAndOriginShiftTest,
    "Spacewar.Flight.SixDofInputAssetsAndOriginShift",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarSixDofInputAssetsAndOriginShiftTest::RunTest(const FString& Parameters)
{
    // 1. Verify all 5 authored UE 5.9 Enhanced Input assets under /Game/Spacewar/Input/ exist and load cleanly
    const TCHAR* InputPackages[] = {
        TEXT("/Game/Spacewar/Input/IMC_Flight"),
        TEXT("/Game/Spacewar/Input/IA_MoveThrottle"),
        TEXT("/Game/Spacewar/Input/IA_LookTorque"),
        TEXT("/Game/Spacewar/Input/IA_ToggleCamera"),
        TEXT("/Game/Spacewar/Input/IA_ToggleAssist")
    };
    for (const TCHAR* Pkg : InputPackages)
    {
        TestTrue(FString::Printf(TEXT("Authored Enhanced Input asset exists: %s"), Pkg),
            FPackageName::DoesPackageExist(Pkg));
    }

    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_Origin6Dof"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    ASpacewarEnemyShipActor* Raider = TempWorld->SpawnActor<ASpacewarEnemyShipActor>(FVector(12000.0, 4000.0, 0.0), FRotator::ZeroRotator);
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    TestNotNull(TEXT("Spawned ASpacewarEnemyShipActor"), Raider);
    if (!SysActor || !Pawn || !Raider)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    TestTrue(TEXT("ShipPawn loaded authored /Game/Spacewar/Input/* assets"), Pawn->LoadAuthoredFlightInputAssets());
    TestTrue(TEXT("ShipPawn reports authored flight input assets active"), Pawn->IsUsingAuthoredFlightInputAssets());
    TestNotNull(TEXT("FlightMappingContext loaded"), Pawn->FlightMappingContext.Get());
    if (Pawn->FlightMappingContext)
    {
        TestTrue(TEXT("IMC_Flight contains >= 14 mappings (6-DOF + Mouse/Arrows + V/Z)"),
            Pawn->FlightMappingContext->GetMappings().Num() >= 14);
    }
    TestEqual(TEXT("IA_MoveThrottle is Axis3D"), Pawn->MoveThrottleAction->ValueType, EInputActionValueType::Axis3D);
    TestEqual(TEXT("IA_LookTorque is Axis3D"), Pawn->LookTorqueAction->ValueType, EInputActionValueType::Axis3D);
    TestEqual(TEXT("IA_ToggleCamera is Boolean"), Pawn->ToggleCameraAction->ValueType, EInputActionValueType::Boolean);
    TestEqual(TEXT("IA_ToggleAssist is Boolean"), Pawn->ToggleFlightAssistAction->ValueType, EInputActionValueType::Boolean);

    // 2. Verify 6-DOF translation (+X/+Y/+Z), 3-axis rotational torque (Roll/Pitch/Yaw), and Flight Assist damping toggle
    const SpacewarCore::ScaleModel Scale{SysActor->OrbitalDistanceCompression, SysActor->BodyRadiusCompression};
    Univ->GetOriginFrame().ForceOrigin({{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}});
    SysActor->BuildFromData(Univ->GetActiveSystem(), Univ->GetOriginFrame(), Scale);

    Pawn->FlightComponent->GetMutableFlightState().position = {{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}};
    Pawn->FlightComponent->GetMutableFlightState().velocityMps = {0.0, 0.0, 0.0};
    Pawn->FlightComponent->GetMutableFlightState().angularVelocityRadPs = {0.0, 0.0, 0.0};

    // Disable Flight Assist -> verify pure inertial translation + 3-axis torque response
    if (Pawn->FlightComponent->IsFlightAssistEnabled())
    {
        Pawn->FlightComponent->ToggleFlightAssist();
    }
    TestFalse(TEXT("Flight Assist disabled"), Pawn->FlightComponent->IsFlightAssistEnabled());
    Pawn->FlightComponent->SetLinearThrottle(FVector(1.0, 0.6, 0.4));
    Pawn->FlightComponent->SetAngularInput(FVector(0.5, 0.7, -0.6));
    Pawn->FlightComponent->StepFlight(0.25f, Univ);
    const SpacewarCore::FlightState& PostThrust = Pawn->FlightComponent->GetFlightState();
    TestTrue(TEXT("6-DOF forward/lateral/vertical velocity accumulated"),
        PostThrust.velocityMps.x > 1.0 && PostThrust.velocityMps.y > 0.2 && PostThrust.velocityMps.z > 0.2);
    TestTrue(TEXT("3-axis roll/pitch/yaw angular velocity accumulated"),
        FMath::Abs(PostThrust.angularVelocityRadPs.x) > 0.01 &&
        FMath::Abs(PostThrust.angularVelocityRadPs.y) > 0.01 &&
        FMath::Abs(PostThrust.angularVelocityRadPs.z) > 0.01);

    // Re-enable Flight Assist with zero stick -> verify damping decelerates velocity & rotation
    Pawn->FlightComponent->ToggleFlightAssist();
    TestTrue(TEXT("Flight Assist re-enabled"), Pawn->FlightComponent->IsFlightAssistEnabled());
    const double SpeedBeforeDamp = Pawn->FlightComponent->GetCurrentSpeedMps();
    const double AngBeforeDamp = Pawn->FlightComponent->GetFlightState().angularVelocityRadPs.Length();
    Pawn->FlightComponent->SetLinearThrottle(FVector::ZeroVector);
    Pawn->FlightComponent->SetAngularInput(FVector::ZeroVector);
    for (int32 i = 0; i < 6; ++i)
    {
        Pawn->FlightComponent->StepFlight(0.10f, Univ);
    }
    TestTrue(TEXT("Flight Assist damped linear speed"), Pawn->FlightComponent->GetCurrentSpeedMps() < SpeedBeforeDamp);
    TestTrue(TEXT("Flight Assist damped angular rate"),
        Pawn->FlightComponent->GetFlightState().angularVelocityRadPs.Length() < AngBeforeDamp);

    // 3. Cross kDefaultOriginShiftThresholdMeters (50,000 m) and verify ZERO visible teleport pop
    Pawn->SetCameraMode(ESpacewarCameraMode::ThirdPersonExternal);
    Pawn->FlightComponent->ToggleFlightAssist(); // pure inertia for exact single-step prediction
    Pawn->FlightComponent->GetMutableFlightState().orientation = SpacewarCore::Quatd::Identity();
    Pawn->FlightComponent->GetMutableFlightState().angularVelocityRadPs = {0.0, 0.0, 0.0};
    const SpacewarCore::Vec3d BaseOrigin = Univ->GetOriginFrame().GetOrigin().value;
    Pawn->FlightComponent->GetMutableFlightState().position = {{BaseOrigin.x + 49500.0, BaseOrigin.y, BaseOrigin.z}};
    Pawn->FlightComponent->GetMutableFlightState().velocityMps = {12000.0, 0.0, 0.0};

    // Sync pawn & settle chase camera at PrePawnCm BEFORE crossing the 50,000 m threshold,
    // then re-enable bEnableCameraLag so the rebase step genuinely exercises lagged spring-arm shift.
    const SpacewarCore::UnrealRenderCoordCm PrePawnCm = Univ->GetOriginFrame().SystemToUnrealCm(
        Pawn->FlightComponent->GetFlightState().position, Scale);
    Pawn->SetActorLocationAndRotation(
        FVector(PrePawnCm.value.x, PrePawnCm.value.y, PrePawnCm.value.z),
        FQuat::Identity,
        false,
        nullptr,
        ETeleportType::TeleportPhysics);
    Pawn->ExternalSpringArm->bEnableCameraLag = false;
    Pawn->ExternalSpringArm->TickComponent(0.016f, LEVELTICK_All, nullptr);
    Pawn->ExternalSpringArm->bEnableCameraLag = true;
    Pawn->ExternalSpringArm->TickComponent(0.016f, LEVELTICK_All, nullptr);

    UStaticMeshComponent* Planet0 = SysActor->GetPlanetMeshComponent(0);
    TestNotNull(TEXT("Planet 0 mesh valid"), Planet0);
    const FVector PreRelPlanet = Planet0 ? (Planet0->GetComponentLocation() - Pawn->GetActiveCameraWorldLocation()) : FVector::ZeroVector;
    const FVector PreRelRaider = Raider->GetActorLocation() - Pawn->GetActorLocation();
    const SpacewarCore::Vec3d PreShipPosM = Pawn->FlightComponent->GetFlightState().position.value;
    const int32 ShiftsBefore = Pawn->FlightComponent->GetOriginShiftCount();

    // Single 0.1s step moves +1,200 m -> +50,700 m from origin -> triggers floating-origin rebase!
    Pawn->FlightComponent->StepFlight(0.10f, Univ);
    Pawn->ExternalSpringArm->TickComponent(0.10f, LEVELTICK_All, nullptr);

    const SpacewarCore::Vec3d PostShipPosM = Pawn->FlightComponent->GetFlightState().position.value;
    const SpacewarCore::Vec3d SingleStepMeters = PostShipPosM - PreShipPosM;
    const double CmPerMeter = Pawn->FlightComponent->OrbitalDistanceCompression * SpacewarCore::kUnrealCmPerMeter;
    const FVector ExpectedShipStepCm(SingleStepMeters.x * CmPerMeter, SingleStepMeters.y * CmPerMeter, SingleStepMeters.z * CmPerMeter);

    const FVector PostRelPlanet = Planet0 ? (Planet0->GetComponentLocation() - Pawn->GetActiveCameraWorldLocation()) : FVector::ZeroVector;
    const FVector PostRelRaider = Raider->GetActorLocation() - Pawn->GetActorLocation();

    TestTrue(TEXT("OriginShiftCount incremented on threshold crossing"),
        Pawn->FlightComponent->GetOriginShiftCount() >= ShiftsBefore + 1);
    TestTrue(TEXT("StarSystemActor refreshed transforms without tearing down meshes"),
        SysActor->GetOriginRefreshCount() >= 1 && SysActor->GetBuiltPlanetCount() == 8);
    // Relative celestial offset changes ONLY by -ExpectedShipStepCm (zero ~50 cm rebase jump!)
    const double PlanetPopErrorCm = ((PostRelPlanet - PreRelPlanet) + ExpectedShipStepCm).Size();
    const double RaiderPopErrorCm = ((PostRelRaider - PreRelRaider) + ExpectedShipStepCm).Size();
    TestTrue(FString::Printf(TEXT("Zero camera teleport pop vs Planet0 across >50 km rebase (err=%.3f cm < 2.0 cm)"), PlanetPopErrorCm),
        PlanetPopErrorCm < 2.0);
    TestTrue(FString::Printf(TEXT("Zero relative pop vs hostile Raider across >50 km rebase (err=%.3f cm < 2.0 cm)"), RaiderPopErrorCm),
        RaiderPopErrorCm < 2.0);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarOrbitalTelemetryAndPhenomenaMapTest,
    "Spacewar.UI.OrbitalTelemetryAndPhenomenaMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarOrbitalTelemetryAndPhenomenaMapTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_OrbitalPhenom"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (!Pawn)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // 1. Bound elliptical orbit at 1.0 AU around Dorvi-293 A (~29,000 m/s tangential -> e ~ 0.13)
    Pawn->FlightComponent->GetMutableFlightState().position = {{SpacewarCore::AUToMeters(1.0), 0.0, 0.0}};
    Pawn->FlightComponent->GetMutableFlightState().velocityMps = {0.0, 29000.0, 0.0};

    const SpacewarCore::OrbitalTelemetry CoreOrb = Pawn->FlightComponent->ComputeCurrentOrbitalTelemetry(Univ);
    TestTrue(TEXT("Core orbital telemetry valid"), CoreOrb.valid);
    TestTrue(TEXT("Core orbital telemetry bound"), CoreOrb.boundOrbit);

    const FSpacewarTacticalHudState HudState = Pawn->BuildTacticalHudState(Univ);
    TestTrue(TEXT("HUD OrbitalTelemetry valid"), HudState.Orbital.bValid);
    TestTrue(TEXT("HUD OrbitalTelemetry reports bound elliptical orbit"), HudState.Orbital.bBoundOrbit);
    TestTrue(TEXT("HUD PrimaryBodyName references Dorvi-293"), HudState.Orbital.PrimaryBodyName.Contains(TEXT("Dorvi-293")));
    TestTrue(TEXT("HUD ApoapsisAU >= PeriapsisAU > 0.5"),
        HudState.Orbital.ApoapsisAU >= HudState.Orbital.PeriapsisAU && HudState.Orbital.PeriapsisAU > 0.5);
    TestTrue(TEXT("HUD Eccentricity in [0, 1)"),
        HudState.Orbital.Eccentricity >= 0.0 && HudState.Orbital.Eccentricity < 1.0);
    TestTrue(TEXT("HUD EscapeVelocityMps > 30 km/s"), HudState.Orbital.EscapeVelocityMps > 30000.0);
    TestTrue(TEXT("HUD OrbitalPeriodDays > 100 days"), HudState.Orbital.OrbitalPeriodDays > 100.0);

    // Verify Cockpit MFD 3 reflects orbital APO/PER/e telemetry
    ASpacewarInteriorActor* Interior = Pawn->EnsureInteriorSpawned();
    TestNotNull(TEXT("Interior spawned for MFD orbital telemetry check"), Interior);
    if (Interior)
    {
        Interior->RefreshCockpitMFDsFromAttachedShip();
        const FString NavMfd = Interior->GetCockpitMfdText(2);
        TestTrue(TEXT("Cockpit MFD 3 displays live APO/PER orbital elements"),
            NavMfd.Contains(TEXT("APO")) && NavMfd.Contains(TEXT("PER")));
    }

    // Verify hyperbolic escape velocity toggles bBoundOrbit == false and e > 1
    Pawn->FlightComponent->GetMutableFlightState().velocityMps = {0.0, 60000.0, 0.0};
    const FSpacewarTacticalHudState EscapeState = Pawn->BuildTacticalHudState(Univ);
    TestTrue(TEXT("Hyperbolic escape telemetry valid"), EscapeState.Orbital.bValid);
    TestFalse(TEXT("Hyperbolic trajectory reports unbound"), EscapeState.Orbital.bBoundOrbit);
    TestTrue(TEXT("Hyperbolic eccentricity > 1.0"), EscapeState.Orbital.Eccentricity > 1.0);

    // 2. Verify canonical BuildSystemWaypoints for Dorvi-293 contains all 8 planets + Belt + Comet + Resonance Shear + Beacon + 2 stars
    TArray<FSpacewarSystemWaypointEntry> Entries;
    FSpacewarTacticalHudRenderer::BuildSystemWaypoints(Univ->GetActiveSystem(), Entries);
    TestEqual(TEXT("Dorvi-293 unified waypoint list contains 14 targets"), Entries.Num(), 14);

    int32 PlanetCount = 0;
    bool bHasBelt = false;
    bool bHasComet = false;
    bool bHasShear = false;
    bool bHasBeacon = false;
    for (const FSpacewarSystemWaypointEntry& E : Entries)
    {
        if (E.bIsPlanet) ++PlanetCount;
        if (E.bIsPhenomenon && E.Name == TEXT("Dorvi-293 Belt")) bHasBelt = true;
        if (E.bIsPhenomenon && E.Name == TEXT("Dorvi-293 Comet")) bHasComet = true;
        if (E.bIsPhenomenon && E.Name == TEXT("Resonance Shear Dorvi-293")) bHasShear = true;
        if (E.bIsBeacon && E.Name == TEXT("Dorvi-293 Tidal Lattice Beacon")) bHasBeacon = true;
    }

    TestEqual(TEXT("All 8 Dorvi-293 planets present in waypoint catalog"), PlanetCount, 8);
    TestTrue(TEXT("Dorvi-293 Belt phenomenon present in 2.5D map waypoints"), bHasBelt);
    TestTrue(TEXT("Dorvi-293 Comet phenomenon present in 2.5D map waypoints"), bHasComet);
    TestTrue(TEXT("Resonance Shear Dorvi-293 anomaly present in 2.5D map waypoints"), bHasShear);
    TestTrue(TEXT("Dorvi-293 Tidal Lattice Beacon present in 2.5D map waypoints"), bHasBeacon);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarMultiGalaxyAndIntergalacticJumpTest,
    "Spacewar.Expansion.MultiGalaxyAndIntergalacticJump",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarMultiGalaxyAndIntergalacticJumpTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_MultiGal"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>();
    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (!SysActor || !Pawn || !Pawn->TransitController)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // 1. Verify deterministic 5-galaxy catalog covering all 5 morphologies
    const std::vector<SpacewarCore::GalaxyCatalogEntry> CoreCatalog = SpacewarCore::MultiGalaxyCatalog::BuildCatalog();
    TestEqual(TEXT("MultiGalaxyCatalog builds 5 galaxies"), static_cast<int32>(CoreCatalog.size()), 5);
    TestTrue(TEXT("Catalog digest non-zero"), SpacewarCore::MultiGalaxyCatalog::ComputeCatalogDigest(CoreCatalog) != 0ULL);

    Pawn->TransitController->RefreshGalaxyCatalogSync(Univ);
    const TArray<FSpacewarGalaxyCatalogItem>& UiGalaxies = Pawn->TransitController->GetGalaxyCatalog();
    TestEqual(TEXT("TransitController exposes 5 galaxies"), UiGalaxies.Num(), 5);
    TestEqual(TEXT("Starts in Galaxy index 0 (Heliospheric Arm)"), Pawn->TransitController->GetActiveGalaxyIndex(), 0);

    // 1b. Selecting the already-active Galaxy 1 must NOT falsely trigger Act II intergalactic stage or arrival toast
    Pawn->SwitchActiveGalaxyByIndex(0, Univ, SysActor);
    TestFalse(TEXT("Re-selecting active Galaxy 1 does not complete Act II intergalactic stage"),
        Pawn->GetActTwoCampaign().IsStageCompleted(SpacewarCore::ActTwoCampaignEngine::kStageIntergalacticRelay));

    // 2. Execute intergalactic relay jump from Galaxy 1 -> Galaxy 2 (Meridian Bar, BarredSpiral)
    const double PropBefore = Pawn->FlightComponent->GetRemainingPropellantKg();
    Pawn->TransitController->TransitSaveSlotName = TEXT("SpacewarExpansionTestSlot");
    const bool bSwitched = Pawn->CycleActiveGalaxy(1, Univ, SysActor);
    TestTrue(TEXT("Intergalactic relay jump to Galaxy 2 succeeded"), bSwitched);
    TestEqual(TEXT("ActiveGalaxyIndex advanced to 1"), Pawn->TransitController->GetActiveGalaxyIndex(), 1);
    TestEqual(TEXT("UniverseSubsystem active system galaxyId is 2"),
        static_cast<uint64>(Univ->GetActiveSystem().galaxyId.value), static_cast<uint64>(2ULL));
    TestTrue(TEXT("Intergalactic relay jump consumed propellant"),
        Pawn->FlightComponent->GetRemainingPropellantKg() < PropBefore);
    TestTrue(TEXT("Rebuilt StarSystemActor for Galaxy 2 entry system"), SysActor->GetBuiltStarCount() >= 1);
    TestTrue(TEXT("Act II intergalactic relay stage marked completed"),
        Pawn->GetActTwoCampaign().IsStageCompleted(SpacewarCore::ActTwoCampaignEngine::kStageIntergalacticRelay));

    const FSpacewarGalaxyHudSnapshot Snap = Pawn->TransitController->BuildHudSnapshot(
        Univ, Pawn->ShipSystemsComponent, Pawn->FlightComponent, Pawn->ExplorationComponent);
    TestEqual(TEXT("HUD snapshot exposes 5 galaxies"), Snap.GalaxyCatalog.Num(), 5);
    TestEqual(TEXT("HUD snapshot active galaxy index is 1"), Snap.ActiveGalaxyIndex, 1);
    TestTrue(TEXT("HUD snapshot reports Meridian Bar"), Snap.ActiveGalaxyName.Contains(TEXT("Meridian")));

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarShipClassesWaystationAndNpcConvoyTest,
    "Spacewar.Expansion.ShipClassesWaystationAndNpcConvoy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarShipClassesWaystationAndNpcConvoyTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_FleetStation"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>(FVector::ZeroVector, FRotator::ZeroRotator);
    ASpacewarOrbitalStationActor* Station = TempWorld->SpawnActor<ASpacewarOrbitalStationActor>(FVector(12000.0, 0.0, 0.0), FRotator::ZeroRotator);
    ASpacewarNpcShipActor* Convoy = TempWorld->SpawnActor<ASpacewarNpcShipActor>(FVector(42000.0, 0.0, 0.0), FRotator::ZeroRotator);
    ASpacewarNpcShipActor* Patrol = TempWorld->SpawnActor<ASpacewarNpcShipActor>(FVector(-28000.0, 0.0, 0.0), FRotator::ZeroRotator);
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    TestNotNull(TEXT("Spawned ASpacewarOrbitalStationActor"), Station);
    TestNotNull(TEXT("Spawned Survey Convoy NPC"), Convoy);
    TestNotNull(TEXT("Spawned Relay Patrol NPC"), Patrol);
    if (!Pawn || !Station || !Convoy || !Patrol)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    // 1. Cycle all 3 spacecraft classes (Kestrel-7 -> Bulwark -> Dart -> Kestrel-7)
    const FString ClassBulwark = Pawn->CycleSpacecraftClass(1);
    TestTrue(TEXT("Cycled to Class-VI Bulwark"), ClassBulwark.Contains(TEXT("Bulwark")));
    TestTrue(TEXT("Bulwark hull assembled >= 32 PBR meshes"), Pawn->ExteriorHullRefs.TotalMeshCount >= 32);
    TestTrue(TEXT("Bulwark jump range multiplier > 1.0"),
        SpacewarCore::ShipClassRegistry::GetSpec(Pawn->GetActiveShipClassId()).jumpRangeMultiplier > 1.0);

    const FString ClassDart = Pawn->CycleSpacecraftClass(1);
    TestTrue(TEXT("Cycled to Class-II Dart"), ClassDart.Contains(TEXT("Dart")));
    TestTrue(TEXT("Dart hull assembled >= 20 PBR meshes"), Pawn->ExteriorHullRefs.TotalMeshCount >= 20);

    const FString ClassKestrel = Pawn->CycleSpacecraftClass(1);
    TestTrue(TEXT("Cycled back to Class-IV Kestrel-7"), ClassKestrel.Contains(TEXT("Kestrel")));
    TestTrue(TEXT("Kestrel-7 hull assembled >= 35 PBR meshes"), Pawn->ExteriorHullRefs.TotalMeshCount >= 35);

    // 2. Verify Heliosphere Relay Waystation geometry, counter-rotating rings, docking overhaul & origin shift
    Station->BuildStationGeometry();
    TestTrue(TEXT("Waystation built >= 50 PBR meshes"), Station->GetBuiltMeshCount() >= 50);
    TestTrue(TEXT("Waystation uses authored PBR materials"), Station->IsUsingAuthoredMaterials());
    const float OuterBefore = Station->GetOuterRingYawDeg();
    const float InnerBefore = Station->GetCounterRingYawDeg();
    Station->StepStationAnimation(1.0f);
    TestTrue(TEXT("Outer habitation ring spun positive"), Station->GetOuterRingYawDeg() > OuterBefore);
    TestTrue(TEXT("Inner centrifuge ring counter-rotated negative"), Station->GetCounterRingYawDeg() < InnerBefore);

    // Damage MainDrive, overheat hull, drain fuel & spend parts -> dock & resupply at Waystation
    const SpacewarCore::ShipComponent* DriveComp = Pawn->ShipSystemsComponent->GetMutableManager().FindByType(SpacewarCore::ShipComponentType::MainDrive);
    if (DriveComp)
    {
        Pawn->ShipSystemsComponent->GetMutableManager().ApplyDamage(DriveComp->id, 0.55);
    }
    Pawn->ShipSystemsComponent->GetMutableManager().SetHullTemperatureK(760.0);
    Pawn->FlightComponent->GetMutableFlightState().propellantKg = 1200.0;
    Pawn->ShipSystemsComponent->SpareParts = 10;

    TestTrue(TEXT("Ship within Waystation docking envelope"), Station->IsLocationInDockingRange(Pawn->GetActorLocation()));
    TestTrue(TEXT("Waystation docking & resupply succeeded"), Pawn->TriggerWaystationDockAndResupply(Univ));
    TestEqual(TEXT("MainDrive repaired to 100%"), Pawn->ShipSystemsComponent->GetMainDriveEfficiency(), 1.0);
    TestEqual(TEXT("Hull cooled to 295 K"), Pawn->ShipSystemsComponent->GetHullTemperatureK(), 295.0);
    TestTrue(TEXT("Propellant refueled > 6000 kg"), Pawn->FlightComponent->GetRemainingPropellantKg() >= 6000.0);
    TestEqual(TEXT("Spare parts restored to 48"), Pawn->ShipSystemsComponent->SpareParts, 48);
    TestTrue(TEXT("Act II Waystation docking stage completed"),
        Pawn->GetActTwoCampaign().IsStageCompleted(SpacewarCore::ActTwoCampaignEngine::kStageDockWaystation));

    // 3. Configure & step friendly NPC Convoy and Patrol vessels + verify zero-pop origin shift
    Convoy->ConfigureNpcVessel(ENpcShipRole::SurveyConvoy, TEXT("Survey Convoy-1"), Station->GetActorLocation(), 52000.0, 0.0);
    Patrol->ConfigureNpcVessel(ENpcShipRole::RelayPatrol, TEXT("Relay Patrol-2"), Station->GetActorLocation(), 38000.0, UE_DOUBLE_PI);
    TestTrue(TEXT("Survey Convoy-1 built >= 32 PBR meshes"), Convoy->GetBuiltMeshCount() >= 32);
    TestTrue(TEXT("Relay Patrol-2 built >= 20 PBR meshes"), Patrol->GetBuiltMeshCount() >= 20);
    TestFalse(TEXT("Survey Convoy-1 radio hail non-empty"), Convoy->GetRadioHailText().IsEmpty());

    const FVector ConvoyPosBefore = Convoy->GetActorLocation();
    Convoy->StepPatrol(1.0f);
    Patrol->StepPatrol(1.0f);
    TestTrue(TEXT("Friendly NPC advanced along orbital patrol circuit"),
        FVector::Dist(Convoy->GetActorLocation(), ConvoyPosBefore) > 50.0);

    const FVector ShiftDelta(-5000.0, 2500.0, -1000.0);
    const FVector StBeforeShift = Station->GetActorLocation();
    const FVector NpcBeforeShift = Convoy->GetActorLocation();
    Station->ApplyOriginShiftCm(ShiftDelta);
    Convoy->ApplyOriginShiftCm(ShiftDelta);
    TestTrue(TEXT("Waystation shifted cleanly by exact ShiftDelta"),
        FVector::Dist(Station->GetActorLocation(), StBeforeShift + ShiftDelta) < 0.01);
    TestTrue(TEXT("Friendly NPC shifted cleanly by exact ShiftDelta"),
        FVector::Dist(Convoy->GetActorLocation(), NpcBeforeShift + ShiftDelta) < 0.01);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarHazardsBiomesAndActTwoTest,
    "Spacewar.Expansion.HazardsBiomesAndActTwo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarHazardsBiomesAndActTwoTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_HazBioAct2"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>();
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (!Pawn)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    const SpacewarCore::StarSystemData& Sys = Univ->GetActiveSystem();
    TestTrue(TEXT("Dorvi-293 has companion pulsar"), Sys.stars.size() >= 2);

    // 1. Evaluate & step Pulsar radiation cone hazard on FlightComponent
    if (Sys.stars.size() >= 2)
    {
        const SpacewarCore::Vec3d PulsarPos = Sys.stars[1].localPositionMeters;
        // Position along the pulsar jet cone axis at simTimeSec=0 -> (0.25 AU along +Z/cone axis)
        Pawn->FlightComponent->GetMutableFlightState().position = {{PulsarPos.x, PulsarPos.y, PulsarPos.z + SpacewarCore::AUToMeters(0.08)}};
        Pawn->FlightComponent->GetMutableFlightState().velocityMps = {0.0, 0.0, 0.0};
        const double ShieldBefore = Pawn->CombatComponent->GetAverageShieldCharge();
        const double TempBefore = Pawn->ShipSystemsComponent->GetHullTemperatureK();

        Pawn->FlightComponent->StepFlight(0.50f, Univ);
        const SpacewarCore::HazardExposure& Haz = Pawn->FlightComponent->GetLastHazardExposure();
        TestTrue(TEXT("Detected Pulsar radiation cone exposure"), Haz.bInPulsarRadiationCone);
        TestTrue(TEXT("Pulsar thermal load > 0 W"), Haz.thermalLoadWatts > 0.0);
        TestTrue(TEXT("Pulsar shield drain > 0 /s"), Haz.shieldDrainPerSec > 0.0);
        TestTrue(TEXT("Live shields drained by pulsar exposure"), Pawn->CombatComponent->GetAverageShieldCharge() < ShieldBefore);
        TestTrue(TEXT("Live hull heated by pulsar exposure"), Pawn->ShipSystemsComponent->GetHullTemperatureK() > TempBefore);
    }

    // 2. Verify Resonance Shear sensor interference & Asteroid Belt high-speed hazard
    for (const SpacewarCore::PhenomenonData& Ph : Sys.phenomena)
    {
        if (Ph.type == SpacewarCore::PhenomenonType::GravitationalAnomaly)
        {
            const SpacewarCore::Vec3d Anchor = SpacewarCore::EnvironmentalHazardSimulator::ComputePhenomenonAnchorMeters(Ph);
            const SpacewarCore::HazardExposure ShearHaz = SpacewarCore::EnvironmentalHazardSimulator::Evaluate(
                Sys, {Anchor}, {100.0, 0.0, 0.0}, 0.0);
            TestTrue(TEXT("Detected Resonance Shear hazard"), ShearHaz.bInResonanceShear);
            TestTrue(TEXT("Resonance Shear causes sensor interference"), ShearHaz.sensorInterferenceFactor > 0.05);
            TestTrue(TEXT("Effective sensor multiplier reduced by shear"),
                SpacewarCore::EnvironmentalHazardSimulator::ComputeEffectiveSensorMultiplier(1.0, ShearHaz) < 0.95);
        }
        else if (Ph.type == SpacewarCore::PhenomenonType::AsteroidBelt)
        {
            const double MidM = SpacewarCore::AUToMeters(0.5 * (Ph.innerRadiusAU + Ph.outerRadiusAU));
            const SpacewarCore::HazardExposure BeltHaz = SpacewarCore::EnvironmentalHazardSimulator::Evaluate(
                Sys, {{MidM, 0.0, 0.0}}, {12000.0, 0.0, 0.0}, 0.0);
            TestTrue(TEXT("Detected high-speed Asteroid Belt hazard"), BeltHaz.bInAsteroidBelt);
            TestTrue(TEXT("High-speed belt traversal carries debris risk > 0"), BeltHaz.debrisImpactRisk > 0.0);
        }
    }

    // 3. Low-Orbit Planetary Biome Survey ([B] action) + Act II stage progression + procedural encounters
    TestTrue(TEXT("Low-orbit planetary biome survey succeeded"), Pawn->TriggerLowOrbitBiomeSurvey(Univ));
    TestTrue(TEXT("ShipPawn stores valid biome survey"), Pawn->HasBiomeSurvey());
    const SpacewarCore::PlanetaryBiomeSurvey& Surv = Pawn->GetLastBiomeSurvey();
    TestTrue(TEXT("Biome survey generated 4-6 surface regions"),
        Surv.regions.size() >= 4 && Surv.regions.size() <= 6);
    TestTrue(TEXT("Safe low-orbit altitude exceeds entry hazard boundary"),
        Surv.lowOrbitAltitudeKm > Surv.entryHazardAltitudeKm && Surv.entryHazardAltitudeKm > 0.0);
    TestTrue(TEXT("Total science yield positive"), Surv.totalScienceYield > 0.0);
    TestFalse(TEXT("TransitController updated with biome survey summary"),
        Pawn->TransitController->GetLastBiomeSurveySummary().IsEmpty());
    TestTrue(TEXT("Act II biome survey stage completed"),
        Pawn->GetActTwoCampaign().IsStageCompleted(SpacewarCore::ActTwoCampaignEngine::kStageSurveyBiomes));

    // Complete all 4 Act II stages and verify deterministic procedural encounters
    Pawn->GetMutableActTwoCampaign().RecordWaystationDocked(Univ->GetMutableArchive());
    Pawn->GetMutableActTwoCampaign().RecordConvoyEscorted(Univ->GetMutableArchive());
    Pawn->GetMutableActTwoCampaign().RecordIntergalacticRelayJump(SpacewarCore::GalaxyID(2), Univ->GetMutableArchive());
    TestEqual(TEXT("All 4 Act II stages completed"), Pawn->GetActTwoCampaign().GetCompletedStageCount(), 4);

    const std::vector<SpacewarCore::ProceduralEncounterRecord> Encounters =
        SpacewarCore::ActTwoCampaignEngine::GenerateSystemEncounters(Sys, SpacewarCore::kDebugUniverseSeed);
    TestTrue(TEXT("Generated >= 2 deterministic procedural encounters in Dorvi-293"), Encounters.size() >= 2);

    TempWorld->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpacewarRealCameraStartupNotBlackTest,
    "Spacewar.Visual.RealCameraStartupNotBlack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FSpacewarRealCameraStartupNotBlackTest::RunTest(const FString& Parameters)
{
    UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_RealCamStartup"));
    TestNotNull(TEXT("Created transient test UWorld"), TempWorld);
    if (!TempWorld) return false;

    UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
    USpacewarUniverseSubsystem* Univ = NewObject<USpacewarUniverseSubsystem>(TempGI);
    Univ->GenerateDebugStarSystem();

    // 1. Verify OriginFrame starts pre-anchored at (1.0 AU, 0, 0) so Tick 1 never triggers a -1,496 km world shift.
    const double ExpectedOneAuM = SpacewarCore::AUToMeters(1.0);
    const SpacewarCore::Vec3d InitialOriginM = Univ->GetOriginFrame().GetOrigin().value;
    TestTrue(TEXT("OriginFrame starts anchored at 1.0 AU along +X"),
        FMath::Abs(InitialOriginM.x - ExpectedOneAuM) < 1.0 &&
        FMath::Abs(InitialOriginM.y) < 1.0 &&
        FMath::Abs(InitialOriginM.z) < 1.0);

    // 2. Spawn ASpacewarShipPawn and exercise InitializeComponents + DispatchBeginPlay to catch bAutoActivate hijacks.
    ASpacewarShipPawn* Pawn = TempWorld->SpawnActor<ASpacewarShipPawn>(FVector::ZeroVector, FRotator::ZeroRotator);
    TestNotNull(TEXT("Spawned ASpacewarShipPawn"), Pawn);
    if (!Pawn || !Pawn->ExternalCamera || !Pawn->CockpitCamera || !Pawn->ExternalSpringArm || !Pawn->FlightComponent)
    {
        TempWorld->DestroyWorld(false);
        return false;
    }

    Pawn->InitializeComponents();
    Pawn->DispatchBeginPlay();

    TestFalse(TEXT("CockpitCamera bAutoActivate is false (no hijack)"), Pawn->CockpitCamera->bAutoActivate);
    TestTrue(TEXT("ExternalCamera bAutoActivate is true"), Pawn->ExternalCamera->bAutoActivate);
    TestTrue(TEXT("Startup activates ExternalCamera (3P)"), Pawn->ExternalCamera->IsActive());
    TestFalse(TEXT("Startup keeps CockpitCamera (1P) inactive"), Pawn->CockpitCamera->IsActive());
    TestEqual(TEXT("Startup CameraMode is ThirdPersonExternal"), Pawn->GetCameraMode(), ESpacewarCameraMode::ThirdPersonExternal);
    TestFalse(TEXT("ExternalSpringArm bDoCollisionTest is false (no hull collapse)"), Pawn->ExternalSpringArm->bDoCollisionTest);

    // Step several ticks on 1.0 AU pre-anchored OriginFrame: zero Tick-1 shift and zero chase-cam lag pop.
    for (int32 i = 0; i < 5; ++i)
    {
        Pawn->FlightComponent->StepFlight(0.016f, Univ);
    }
    TestEqual(TEXT("Zero Tick-1 multi-km origin shifts at startup"), Pawn->FlightComponent->GetOriginShiftCount(), 0);
    TestTrue(TEXT("Ship remains near render origin (0,0,0) across startup ticks"), Pawn->GetActorLocation().Size() < 500.0);
    TestTrue(TEXT("ExternalCamera stays framed near ship (no lag teleport)"),
        FVector::Dist(Pawn->ExternalCamera->GetComponentLocation(), Pawn->GetActorLocation()) < 3000.0);

    // Toggle [V] into 1P Cockpit and confirm CockpitCamera activates & InteriorActor becomes visible.
    Pawn->ToggleCameraMode();
    TestTrue(TEXT("V toggle activates CockpitCamera (1P)"), Pawn->CockpitCamera->IsActive());
    TestFalse(TEXT("V toggle deactivates ExternalCamera (3P)"), Pawn->ExternalCamera->IsActive());
    TestNotNull(TEXT("1P Cockpit spawns/retains InteriorActor"), Pawn->InteriorActor.Get());
    if (Pawn->InteriorActor)
    {
        TestFalse(TEXT("1P Cockpit reveals InteriorActor"), Pawn->InteriorActor->IsHidden());
    }
    // Toggle [V] back to 3P External.
    Pawn->ToggleCameraMode();
    TestTrue(TEXT("Second V toggle re-activates ExternalCamera"), Pawn->ExternalCamera->IsActive());
    TestFalse(TEXT("Second V toggle deactivates CockpitCamera"), Pawn->CockpitCamera->IsActive());

    // 3. Verify ASpacewarStarSystemActor sky-dome, real-time star lighting, and origin-pinned >=600-star catalog.
    ASpacewarStarSystemActor* SysActor = TempWorld->SpawnActor<ASpacewarStarSystemActor>(FVector::ZeroVector, FRotator::ZeroRotator);
    TestNotNull(TEXT("Spawned ASpacewarStarSystemActor"), SysActor);
    if (SysActor)
    {
        SysActor->BuildFromData(Univ->GetActiveSystem(), Univ->GetOriginFrame(), {1.0e-5, 1.0e-3});
        if (SysActor->StarfieldComponent)
        {
            SysActor->StarfieldComponent->PopulateDeterministicBackdrop();
        }
        TestNotNull(TEXT("StarSystemActor has SkyBackdropMesh"), SysActor->SkyBackdropMesh.Get());
        if (SysActor->SkyBackdropMesh)
        {
            TestNotNull(TEXT("SkyBackdropMesh has static mesh assigned"), SysActor->SkyBackdropMesh->GetStaticMesh().Get());
        }
        TestNotNull(TEXT("StarSystemActor has PrimaryStarDirectionalLight"), SysActor->PrimaryStarDirectionalLight.Get());
        if (SysActor->PrimaryStarDirectionalLight)
        {
            TestTrue(TEXT("PrimaryStarDirectionalLight intensity >= 2.0"), SysActor->PrimaryStarDirectionalLight->Intensity >= 2.0f);
        }
        TestNotNull(TEXT("StarSystemActor has SpaceAmbientSkyLight"), SysActor->SpaceAmbientSkyLight.Get());
        if (SysActor->SpaceAmbientSkyLight)
        {
            TestTrue(TEXT("SpaceAmbientSkyLight intensity > 0"), SysActor->SpaceAmbientSkyLight->Intensity > 0.0f);
        }
        TestNotNull(TEXT("StarSystemActor has StarfieldComponent"), SysActor->StarfieldComponent.Get());
        if (SysActor->StarfieldComponent)
        {
            TestTrue(TEXT("StarfieldComponent populated >= 600 catalog stars"),
                SysActor->StarfieldComponent->GetInstanceCount() >= 600);
        }

        // Shift OriginFrame by 500 km and confirm SkyBackdropMesh & StarfieldComponent stay pinned at (0,0,0).
        Univ->GetOriginFrame().ForceOrigin({{ExpectedOneAuM + 500000.0, 250000.0, -100000.0}});
        SysActor->RefreshTransformsFromOrigin(Univ->GetOriginFrame());
        if (SysActor->SkyBackdropMesh)
        {
            TestTrue(TEXT("SkyBackdropMesh stays pinned at render origin after shift"),
                SysActor->SkyBackdropMesh->GetComponentLocation().Size() < 1.0);
        }
        if (SysActor->StarfieldComponent)
        {
            TestTrue(TEXT("StarfieldComponent stays pinned at render origin after shift"),
                SysActor->StarfieldComponent->GetComponentLocation().Size() < 1.0);
        }
    }

    // 4. Verify saved /Game/Spacewar/Maps/L_Dorvi293 contains persistent StarSystemActor & OrbitalStationActor,
    //    and ASpacewarGameMode reuses pre-placed actors without spawning duplicates.
    UWorld* SavedDorviMap = Cast<UWorld>(StaticLoadObject(UWorld::StaticClass(), nullptr, TEXT("/Game/Spacewar/Maps/L_Dorvi293.L_Dorvi293")));
    TestNotNull(TEXT("Loaded /Game/Spacewar/Maps/L_Dorvi293 package"), SavedDorviMap);
    if (SavedDorviMap && SavedDorviMap->PersistentLevel)
    {
        int32 MapStarSystems = 0;
        int32 MapStations = 0;
        for (AActor* MapActor : SavedDorviMap->PersistentLevel->Actors)
        {
            if (Cast<ASpacewarStarSystemActor>(MapActor)) ++MapStarSystems;
            if (Cast<ASpacewarOrbitalStationActor>(MapActor)) ++MapStations;
        }
        TestEqual(TEXT("L_Dorvi293 has 1 persistent ASpacewarStarSystemActor"), MapStarSystems, 1);
        TestEqual(TEXT("L_Dorvi293 has 1 persistent ASpacewarOrbitalStationActor"), MapStations, 1);
    }

    UWorld* DedupWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SpacewarTestWorld_GameModeDedup"));
    TestNotNull(TEXT("Created deduplication test UWorld"), DedupWorld);
    if (DedupWorld)
    {
        DedupWorld->SpawnActor<ASpacewarStarSystemActor>(FVector::ZeroVector, FRotator::ZeroRotator);
        DedupWorld->SpawnActor<ASpacewarOrbitalStationActor>(FVector(-32000.0, 30000.0, 4200.0), FRotator::ZeroRotator);
        ASpacewarGameMode* GM = DedupWorld->SpawnActor<ASpacewarGameMode>();
        TestNotNull(TEXT("Spawned ASpacewarGameMode"), GM);
        if (GM)
        {
            GM->DispatchBeginPlay();
        }
        int32 PostSysCount = 0;
        for (TActorIterator<ASpacewarStarSystemActor> It(DedupWorld); It; ++It) { ++PostSysCount; }
        int32 PostStationCount = 0;
        for (TActorIterator<ASpacewarOrbitalStationActor> It(DedupWorld); It; ++It) { ++PostStationCount; }
        TestEqual(TEXT("GameMode reuses persistent ASpacewarStarSystemActor (no duplicate)"), PostSysCount, 1);
        TestEqual(TEXT("GameMode reuses persistent ASpacewarOrbitalStationActor (no duplicate)"), PostStationCount, 1);
        DedupWorld->DestroyWorld(false);
    }

    TempWorld->DestroyWorld(false);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
