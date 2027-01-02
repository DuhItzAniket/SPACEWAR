cmake_minimum_required(VERSION 3.20)
project(SPACEWAR_Core VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(SpacewarCore STATIC
    Source/SpacewarCore/Private/SpacewarCoreModule.cpp
    Source/SpacewarCore/Private/DeterministicRng.cpp
    Source/SpacewarCore/Private/Coordinates.cpp
    Source/SpacewarCore/Private/UniverseGenerator.cpp
    Source/SpacewarCore/Private/StreamingSystem.cpp
    Source/SpacewarCore/Private/FlightSimulation.cpp
    Source/SpacewarCore/Private/ShipSystems.cpp
    Source/SpacewarCore/Private/InteriorSystem.cpp
    Source/SpacewarCore/Private/CombatSystem.cpp
    Source/SpacewarCore/Private/ExplorationNarrative.cpp
    Source/SpacewarCore/Private/Persistence.cpp
    Source/SpacewarCore/Private/ExpansionSystems.cpp
    Source/SpacewarCore/Private/SiteSimulation.cpp
    Source/SpacewarCore/Private/SiteRaiders.cpp
    Source/SpacewarCore/Private/SiteWeapons.cpp
    Source/SpacewarCore/Private/SiteCollisions.cpp
    Source/SpacewarCore/Private/SiteCruise.cpp
    Source/SpacewarCore/Private/SiteJump.cpp
    Source/SpacewarCore/Private/StarSystem.cpp
)

target_include_directories(SpacewarCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/SpacewarCore/Public
)

if(MSVC)
    target_compile_options(SpacewarCore PRIVATE /W4 /WX /fp:precise)
else()
    target_compile_options(SpacewarCore PRIVATE
        -Wall -Wextra -Wpedantic -Werror
        -ffp-contract=off
    )
endif()

enable_testing()

add_executable(spacewar_core_tests
    Tests/TestMain.cpp
    Tests/TestDeterminism.cpp
    Tests/TestCoordinates.cpp
    Tests/TestUniverseGeneration.cpp
    Tests/TestStreaming.cpp
    Tests/TestFlightAndGravity.cpp
    Tests/TestShipSystems.cpp
    Tests/TestInterior.cpp
    Tests/TestCombat.cpp
    Tests/TestExplorationNarrative.cpp
    Tests/TestPersistence.cpp
    Tests/TestExpansion.cpp
    Tests/TestSiteSimulation.cpp
    Tests/TestSiteWeapons.cpp
    Tests/TestSiteCollisions.cpp
    Tests/TestSiteCruise.cpp
    Tests/TestStarSystem.cpp
)
target_link_libraries(spacewar_core_tests PRIVATE SpacewarCore)
if(MSVC)
    target_compile_options(spacewar_core_tests PRIVATE /W4 /WX /fp:precise)
else()
    target_compile_options(spacewar_core_tests PRIVATE -Wall -Wextra -Wpedantic -Werror -ffp-contract=off)
endif()

add_test(NAME DeterminismSuite COMMAND spacewar_core_tests Determinism)
add_test(NAME CoordinatesSuite COMMAND spacewar_core_tests Coordinates)
add_test(NAME UniverseGenerationSuite COMMAND spacewar_core_tests UniverseGeneration)
add_test(NAME StreamingSuite COMMAND spacewar_core_tests Streaming)
add_test(NAME FlightAndGravitySuite COMMAND spacewar_core_tests FlightAndGravity)
add_test(NAME ShipSystemsSuite COMMAND spacewar_core_tests ShipSystems)
add_test(NAME InteriorSuite COMMAND spacewar_core_tests Interior)
add_test(NAME CombatSuite COMMAND spacewar_core_tests Combat)
add_test(NAME ExplorationNarrativeSuite COMMAND spacewar_core_tests ExplorationNarrative)
add_test(NAME PersistenceSuite COMMAND spacewar_core_tests Persistence)
add_test(NAME ExpansionSuite COMMAND spacewar_core_tests Expansion)
add_test(NAME SiteSimulationSuite COMMAND spacewar_core_tests SiteSimulation)
add_test(NAME SiteWeaponsSuite COMMAND spacewar_core_tests SiteWeapons)
add_test(NAME SiteCollisionsSuite COMMAND spacewar_core_tests SiteCollisions)
add_test(NAME SiteCruiseSuite COMMAND spacewar_core_tests SiteCruise)
add_test(NAME StarSystemSuite COMMAND spacewar_core_tests StarSystem)

add_executable(spacewar_sim_cli
    Tools/spacewar_sim_cli.cpp
)
target_link_libraries(spacewar_sim_cli PRIVATE SpacewarCore)
if(MSVC)
    target_compile_options(spacewar_sim_cli PRIVATE /W4 /WX /fp:precise)
else()
    target_compile_options(spacewar_sim_cli PRIVATE -Wall -Wextra -Wpedantic -Werror -ffp-contract=off)
endif()
