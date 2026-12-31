// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ShaderCore.h"
#include "SpacewarCombatComponent.h"
#include "SpacewarCore/Coordinates.h"
#include "SpacewarCore/StreamingSystem.h"
#include "SpacewarCore/UniverseGenerator.h"
#include "SpacewarEnemyShipActor.h"
#include "SpacewarExplorationComponent.h"
#include "SpacewarFlightComponent.h"
#include "SpacewarInteriorComponent.h"
#include "SpacewarShipPawn.h"
#include "SpacewarShipSystemsComponent.h"
#include "SpacewarStarfieldComponent.h"
#include "SpacewarStarSystemActor.h"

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

#endif // WITH_DEV_AUTOMATION_TESTS
