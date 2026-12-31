# Environment & Toolchain Audit

## 1. Windows PC Workstation (Updated 2026-12-31)

| Component | Detected Value | Status |
| --- | --- | --- |
| Operating System | Windows 11 (x64) | Ready |
| CPU | Intel(R) Core(TM) i7-14650HX | Ready |
| Memory | 15.7 GiB RAM | Ready |
| Disk Free (`C:`) | ~172.3 GiB free | Ready |
| GPU | NVIDIA GeForce RTX 4050 Laptop GPU + Intel UHD Graphics | Ready for DX12 / SM6 |
| Compiler / Build | VS 2022 Build Tools `17.14.41` (`MSVC 14.44.35229`), Windows SDK `10.0.26100.0` | Ready & Verified |
| Shader Compiler | `dxc.exe` (Windows SDK `10.0.26100.0\x64`) | Verified (`ps_6_0`, `-WX`, 0 errors) |
| Tools | `cmake 4.4.3`, `ninja`, `dotnet 10.0.401`, `python 3.11.9` | Ready |
| **Unreal Engine 5.9.0** | **Installed** (`$env:USERPROFILE\Epic Games\UE_5.9`, `++UE5+Release-5.9`, CL `61469031`) | `SPACEWAREditor` & `SPACEWAR` built & verified |
| **.NET Framework SDK (`NetFxSDK`)** | **Installed (`4.8.1`)** (`C:\Program Files (x86)\Windows Kits\NETFXSDK\4.8.1\`) | Ready & Verified |
| GitHub CLI (`gh`) | Logged in as `DuhItzAniket` | Connected |
| Google Drive (`gdrive`) | Logged in (`private account`), ~19.2 TB free | Connected |

## 2. Headless Remote Linux DevBox (Initial Audit 2026-12-30)

| Component | Detected Value | Status |
| --- | --- | --- |
| Operating System | Ubuntu 24.04 (`Linux 6.18.65 x86_64`) | Ready |
| CPU | Intel(R) Xeon(R) CPU @ 2.30 GHz (4 cores) | Ready |
| Memory / Swap | 15 GiB RAM / 8 GiB swap | Ready |
| Disk Free | ~85 GiB available | Ready |
| GPU | None (headless VM, no `nvidia-smi`) | No hardware rendering |
| Compilers | `g++ 13.3.0`, `clang++ 18.1.3` | Ready & Verified |
| Build Tools | `cmake 3.28.3`, `ninja 1.11.1`, `make`, `dotnet`, `python3 3.12.16` | Ready |
| **Unreal Engine 5.9** | **Not Installed** | Requires UE 5.9 installation |

## Verification Summary (`v0.7.0-alpha`)
- `SpacewarCore` C++20 static library, 10 CTest suites, and `spacewar_sim_cli` (`--verify`, `--benchmark 1000`, `--vertical-slice`) verified on Linux GCC 13.3, Linux Clang 18.1, and Windows MSVC 14.44 (`10/10` CTest PASS in `0.26 s`, `1,000` systems in `23.987 ms` / `23.987 µs/sys`, `--vertical-slice PASS` in `0.332 ms`).
- All **five** custom HLSL `.usf` shader libraries (including LUT-sampled `AtmosphericScattering.usf` & `VolumetricNebula.usf`) compiled via Windows SDK `dxc.exe` (`ps_6_0`, `-WX`) to valid DXIL (`21,888 B`, 0 warnings/errors).
- **Unreal Engine 5.9.0 (`CL 61469031`):**
  - `SPACEWAR Win64 Development` and `SPACEWAREditor Win64 Development` compiled & linked cleanly (`UBT_EDITOR_EXIT=0`, `UBT_GAME_EXIT=0`, with `AudioMixer`, `USpacewarHullAssembler`, `USpacewarScalabilityManager`, `FSpacewarMenuOverlayRenderer`, plus editor-only `PythonScriptPlugin` & `EditorScriptingUtilities`).
  - `Tools/ue59_generate_assets.py` (`-AllowCommandletRendering -d3d12 -PreferNvidia`, `ASSET_GEN_EXIT=0`): authored **14** assets under `Content/Spacewar/` totaling **`308,299 B`** — linear 256×64 Bruneton-Neyret Transmittance LUT (`T_SpacewarAtmoTransmittanceLUT.uasset`, `20,835 B`), native UE 5.9 MetaSound Source (`MS_Kestrel7_HullHum.uasset`, `73,202 B`), **11/11** `custom-hlsl-verified` materials (0 fallbacks, incl. LUT-wired `M_SpacewarAtmosphere`), and `/Game/Spacewar/Maps/L_Dorvi293.umap` (`21,782 B`). Captured 4 transient 1920×1080 RTX 4050 showcase renders (leaving `L_Dorvi293.umap` clean) and exported GPU-synchronized RTX 4050 multi-preset profile `rtx4050_profile.json` (**Low** `11.00 ms / 90.9 FPS`, **Medium** `13.83 ms / 72.3 FPS`, **High** `16.40 ms / 61.0 FPS`, **Ultra** `19.83 ms / 50.4 FPS`; includes synchronous `ReadRenderTargetPixel` fence overhead).
  - **15/15 UE 5.9.0 Automation Tests PASSED** on `-d3d12 -PreferNvidia` (`LogD3D12RHI` `Adapter Id 0` = `NVIDIA GeForce RTX 4050 Laptop GPU`, `D3D12 (SM6)`, `0.695 s`, 0 warnings, 0 errors; UE `index.json` `devices[0].gPU` lists Windows primary display iGPU `Intel(R) UHD Graphics`).
  - Live `-game -d3d12 -PreferNvidia` launch on `/Game/Spacewar/Maps/L_Dorvi293` exited `0`, built `Dorvi-293` (`authoredMats=yes`), assembled 44-mesh *MV Kestrel-7* (`authoredPbr=yes, authoredGlass=yes`), 22-mesh *Vespera Raider-4* (`authoredPbr=yes`), and 201-mesh `ASpacewarInteriorActor` (`9` ribbed arches, `12` 3D panels, `3` live 3D Cockpit MFDs, `authoredPbr=4/4` using procedural BasicShapes clad in authored PBR materials).
