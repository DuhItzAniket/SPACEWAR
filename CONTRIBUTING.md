# Contributing to SPACEWAR: Meridian Drift

This project follows a **multi-agent modular development methodology** designed to let specialized contributors work in parallel across well-defined module boundaries without destabilizing simulation determinism or Unreal Engine integration.

## Agent Ownership Matrix

| Agent | Role | Primary Ownership |
| --- | --- | --- |
| **Agent 1** | Technical Director / Orchestrator | `SPACEWAR.uproject`, `Config/`, `Source/*.Target.cs`, `CMakeLists.txt`, API contracts, integration, `docs/AGENT_TASKS.md`, `docs/ARCHITECTURE_DECISIONS.md` |
| **Agent 2** | Universe Generation Engineer | `Source/SpacewarCore/*/CoreTypes.h`, `DeterministicRng.*`, `UniverseTypes.h`, `UniverseGenerator.*`, `Tests/TestDeterminism.cpp`, `Tests/TestUniverseGeneration.cpp` |
| **Agent 3** | Rendering Engineer | `Source/SpacewarRendering/`, `Shaders/`, `docs/RENDERING_ARCHITECTURE.md`, `docs/VISUAL_STYLE_GUIDE.md` |
| **Agent 4** | World Streaming Engineer | `Source/SpacewarCore/*/Coordinates.*`, `StreamingSystem.*`, `Tests/TestCoordinates.cpp`, `Tests/TestStreaming.cpp` |
| **Agent 5** | Flight & Physics Engineer | `Source/SpacewarCore/*/FlightSimulation.*`, `Source/Spacewar/*/SpacewarFlightComponent.*`, `Tests/TestFlightAndGravity.cpp` |
| **Agent 6** | Ship Systems Engineer | `Source/SpacewarCore/*/ShipSystems.*`, `Source/Spacewar/*/SpacewarShipSystemsComponent.*`, `Tests/TestShipSystems.cpp` |
| **Agent 7** | Interior & Character Engineer | `MV Kestrel-7` interior compartments, doors, pilot seat transitions, interactive panels (`docs/SHIP_INTERIOR.md`) |
| **Agent 8** | Combat & Gameplay Engineer | Weapons, targeting, projectiles, enemy ships, exploration scanner (`docs/COMBAT_SYSTEM.md`, `docs/EXPLORATION_SYSTEM.md`) |
| **Agent 9** | Narrative & Game Design Engineer | Lore, factions, authored campaign + procedural event constraints (`docs/STORY_BIBLE.md`, `docs/GAME_DESIGN.md`) |
| **Agent 10** | QA & Performance Engineer | `Tests/`, `Tools/spacewar_sim_cli.cpp`, CI workflows, profiling, save migration verification (`docs/TESTING_STRATEGY.md`, `docs/PERFORMANCE_GUIDELINES.md`) |

## Non-Negotiable Engineering Rules

1. **Inspect before editing** — Always read the owning module header and matching `docs/` specification before modifying code.
2. **Respect module boundaries** — Do not overwrite another agent's files without coordinating via the Technical Director or PR review.
3. **Pure C++20 core** — Never include Unreal Engine headers (`CoreMinimal.h`, `UObject`, etc.) inside `Source/SpacewarCore/Public/SpacewarCore/*.h` domain headers. Only `SpacewarCoreModule.h` guards `SPACEWARCORE_API`.
4. **Cross-compiler determinism** — Never use `std::hash`, `std::uniform_real_distribution`, or `std::normal_distribution` in procedural generation. Use `SplitMix64`, `PCG32`, explicit `StreamCategory` separation, and deterministic Box-Muller evaluated sequentially in local variables.
5. **Explicit coordinate layers** — Never mix light-years, astronomical units, double-precision meters, and Unreal centimeters without calling conversion helpers in `Coordinates.h`.
6. **Verify honestly** — Report exact compiler, test, and benchmark output. Never claim Unreal Build Tool (UBT) compilation or Unreal Editor launch succeeded unless actually executed on a UE 5.9 machine.
7. **Binary storage discipline** — Source, configs, shaders, and docs live in GitHub. Large binary concept art, cooked packs, procedural snapshots, and profiling captures belong in the linked Google Drive `SPACEWAR/` storage tree.

## C++20 Standards & PR Checklist

- Strict warning level: `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang) and `/W4` (MSVC).
- Prefer fixed-width integers (`uint64_t`, `uint32_t`, `int32_t`) in serialized and seeded structures.
- Run both GCC and Clang builds + `ctest --output-on-failure` locally before opening a PR:

```bash
cmake -S . -B build-gcc -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-gcc && ctest --test-dir build-gcc --output-on-failure

cmake -S . -B build-clang -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
cmake --build build-clang && ctest --test-dir build-clang --output-on-failure
```

- Confirm `spacewar_sim_cli --verify` produces identical 64-bit determinism digests across compilers.
- Update relevant files in `docs/` when changing public interfaces or architectural invariants.
