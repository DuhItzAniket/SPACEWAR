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

## Verification Summary (`v0.9.1-alpha`)
- `SpacewarCore` C++20 static library, **11 CTest suites** (incl. `ExpansionSuite`), and `spacewar_sim_cli` (`--verify`, `--benchmark 1000`, `--vertical-slice`) verified on Linux GCC 13.3, Linux Clang 18.1, and Windows MSVC 14.44 (`11/11` CTest PASS in `0.21 s`, `Dorvi-293` digest `0xf060e6997f7dc62e`, 1,000-sys `structuralXor` `0x59099a6ca29b7a6b` in `11.161 ms` / `11.161 µs/sys`, `--vertical-slice PASS` in `0.512 ms`).
- All **five** custom HLSL `.usf` shader libraries (including LUT-sampled `AtmosphericScattering.usf` & `VolumetricNebula.usf`) compiled via Windows SDK `dxc.exe` (`ps_6_0`, `-WX`) to valid DXIL (`21,888 B`, 0 warnings/errors).
- **Unreal Engine 5.9.0 (`CL 61469031`):**
  - `SPACEWAREditor Win64 Development` (`17.80 s`) and `SPACEWAR Win64 Development` (`30.11 s`) compiled & linked cleanly with 0 warnings (`UBT_EDITOR_EXIT=0`, `UBT_GAME_EXIT=0`).
  - **19** authored assets under `Content/Spacewar/` remain lean at **`654,687 B`** (~639 KiB << 10 MB limit): **5** Enhanced Input `.uasset` files under `/Game/Spacewar/Input/`, linear 256×64 Bruneton-Neyret Transmittance LUT (`T_SpacewarAtmoTransmittanceLUT.uasset`, `20,835 B`), native UE 5.9 MetaSound Source (`MS_Kestrel7_HullHum.uasset`, `73,202 B`), **11/11** `custom-hlsl-verified` materials (0 fallbacks, incl. two-sided 360° procedural SkyDome + ISM `M_SpacewarStarfield` & ultra-clear optical Fresnel `M_SpacewarInteriorGlass`), and populated `/Game/Spacewar/Maps/L_Dorvi293.umap` (pre-placed `ASpacewarStarSystemActor` + `ASpacewarOrbitalStationActor` + `PlayerStart` + `Dorvi293_PreviewCamera` + tuned `PostProcessVolume`).
  - **21/21 UE 5.9.0 Automation Tests PASSED** on `-d3d12 -PreferNvidia` (`LogD3D12RHI` `Adapter Id 0` = `NVIDIA GeForce RTX 4050 Laptop GPU`, `D3D12 (SM6)`, `0.9400 s`, 0 warnings, 0 errors; UE `index.json` `devices[0].gPU` lists Windows primary display iGPU `Intel(R) UHD Graphics`), adding `#21 Spacewar.Visual.RealCameraStartupNotBlack`.
  - **Real-Camera 1080p DX12 RTX 4050 Verification (`v0.9.1-alpha` black-screen fix):** Verified untouched Editor viewport (`fix_editor_viewport_L_Dorvi293.png`, `mean=[18.97,23.05,31.90]`, `52.77%` px > 16), live `-game` 3P startup viewport via `HighResShot` (`fix_pie_external_3p_cam.png`, `extActive=True, cockpitActive=False`, live C++ `ASpacewarHUD` with 0 overlap, `mean=[18.94,23.03,25.12]`, `30.76%` px > 16), and live `-game` 1P Cockpit viewport after `[V]` toggle (`fix_pie_cockpit_1p_cam.png`, `cockpitActive=True, interiorHidden=False`, ultra-clear canopy glass + 3 live 3D MFDs, `mean=[36.19,50.51,55.37]`, `70.32%` px > 16). Celestial bodies use documented visual presentation scaling (`bUseCelestialPresentationScale=true`, `SpacewarCore` SI physics untouched); ships, Waystation, and interior remain procedural BasicShapes PBR assemblies.
