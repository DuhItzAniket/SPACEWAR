# Performance Guidelines & Measured Baselines

**Status:** Pure C++20 CPU Baselines Measured (Linux GCC/Clang + Windows MSVC) | Real UE 5.9.0 DX12 SM6 RTX 4050 Multi-Preset GPU Baseline Measured (`v0.7.0-alpha`)

## 1. Measured `SpacewarCore` CPU Baseline

| Metric | Ubuntu 24.04 GCC 13.3 (`Release`) | Ubuntu 24.04 Clang 18.1 (`Release`) | Windows 11 MSVC 14.44 (`Release`, i7-14650HX) |
| --- | --- | --- | --- |
| 1,000 star systems (5,399 planets) | **10.086 ms** (`10.086 µs/system`) | **10.928 ms** (`10.928 µs/system`) | **18.218 ms** (`18.218 µs/system`) |
| 124 loaded sector summaries (RAM estimate) | **112,144 bytes** (~109.5 KiB) | **112,144 bytes** (~109.5 KiB) | **112,144 bytes** (~109.5 KiB) |
| Full CTest suite (10 suites) | **0.04 s** | **0.04 s** | **0.25 s** |
| Vertical-slice full loop (`--vertical-slice`) | Verified | Verified | **0.288 ms** (`1,209 B` archive) |

## 2. Measured UE 5.9.0 DX12 SM6 GPU Scalability Baseline (RTX 4050 Laptop GPU)

- **Hardware & Engine:** Windows 11 (26H2), Intel Core i7-14650HX, 16 GiB RAM, **NVIDIA GeForce RTX 4050 Laptop GPU** (`LogD3D12RHI` `Chosen D3D12 Adapter Id = 0`), Unreal Engine `5.9.0-61469031` (`D3D12_SM6`).
- **Resolution & Scene:** `1920×1080` (`SCS_FINAL_COLOR_LDR`, `RTF_RGBA8_SRGB`) rendering the full `Dorvi-293` showcase orbital scene: primary star (`M_SpacewarStar`), companion pulsar (`M_SpacewarStar`), ringed ocean planet (`M_SpacewarPlanet` + `M_SpacewarRing`), precomputed 256×64 Bruneton-Neyret Transmittance LUT atmosphere (`M_SpacewarAtmosphere`), **2× layered volumetric nebulae** (`M_SpacewarNebula` with `MaxSteps` scaled per preset), black hole (`M_SpacewarBlackHole`), and 360-star multi-spectral instanced starfield (`M_SpacewarStarfield`).
- **Measurement Methodology (Honest Caveat):** Each preset ran `3` warm-up frames + `12` measured frames via `ASceneCapture2D::CaptureScene` followed immediately by `UKismetRenderingLibrary::ReadRenderTargetPixel(0, 0)` to force a synchronous DX12 render-thread & GPU command-queue completion fence (`rtx4050_profile.json` archived in Google Drive `SPACEWAR/06_Test_Reports_And_Profiles/`). Because this includes synchronous CPU↔GPU readback fence overhead, these numbers represent conservative upper-bound GPU-synchronized capture timings rather than an interactive windowed viewport `stat unit` trace.

| Preset (`USpacewarScalabilityManager`) | Volumetric Steps | Resolution Scale | View Distance Scale | Lumen GI | Avg Frame (ms) | Min (ms) | P95 / Max (ms) | Effective FPS |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| **Low** | `8` | `75%` | `0.55×` | Off (`0`) | **11.004 ms** | `8.842 ms` | `13.118 ms` | **90.87 FPS** |
| **Medium** | `14` | `85%` | `0.80×` | On (`1`) | **13.826 ms** | `12.485 ms` | `15.134 ms` | **72.33 FPS** |
| **High** *(Default)* | `20` | `100%` | `1.00×` | On (`1`) | **16.404 ms** | `15.542 ms` | `18.350 ms` | **60.96 FPS** |
| **Ultra** | `28` | `100%` | `1.35×` | On (`1`) | **19.831 ms** | `18.527 ms` | `21.963 ms` | **50.43 FPS** |

## 3. Runtime Scalability Manager (`USpacewarScalabilityManager`)

Players can cycle **Low / Medium / High / Ultra** live at runtime from the **`Esc` Pause & Scalability Settings Overlay** (`FSpacewarMenuOverlayRenderer`), which applies UE 5.9 scalability CVars cleanly (`sg.ViewDistanceQuality`, `sg.ShadowQuality`, `sg.PostProcessQuality`, `sg.EffectsQuality`, `sg.AntiAliasingQuality`, `r.ViewDistanceScale` at `ECVF_SetByScalability`, `r.ScreenPercentage`, and `r.DynamicGlobalIlluminationMethod` at `ECVF_SetByGameOverride`) with zero console priority warnings, alongside live FPS, frame-time ms, streamed sector counts, and active system body telemetry.

## 4. Engineering Rules
- Never spawn one `AActor` per distant star or asteroid — use `UInstancedStaticMeshComponent` batches (`USpacewarStarfieldComponent`, `AsteroidBeltISM`).
- Keep `ASpacewarStarSystemActor` and `USpacewarStarfieldComponent` non-ticking (`bCanEverTick = false`).
- Keep worker-thread generation pure C++ (`SpacewarCore`); never mutate `UObject` off the game thread.
- Use `AsyncSaveGameToSlot` (`USpacewarSaveGame`) for disk writes to eliminate frame hitches.
- Keep `Content/Spacewar/` Git LFS binary footprint lean (`324,620 B` across 19 assets in `v0.8.0-alpha`); archive large profiles, captures, and compiled shader artifacts to Google Drive.
