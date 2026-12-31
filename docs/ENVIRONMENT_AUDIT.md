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
| **Unreal Engine 5.9.0** | **Installed** (`$env:USERPROFILE\Epic Games\UE_5.9`, `++UE5+Release-5.9`, CL `61469031`) | `SPACEWAR.exe` built & linked (`UBT_EXIT=0`) |
| **.NET Framework SDK (`NetFxSDK`)** | **Not Installed** (required by UE 5.9 `SwarmInterface` for `SPACEWAREditor`) | Run `Tools/build_ue59_editor.ps1` as Admin |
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

## Honesty Statement
- **What HAS been built & verified on hardware:**
  - `SpacewarCore` C++20 static library, 10 CTest suites, and `spacewar_sim_cli` (`--verify`, `--benchmark 1000`, `--vertical-slice`) on Linux GCC 13.3, Linux Clang 18.1, and Windows MSVC 14.44.
  - All four custom HLSL `.usf` shader libraries compiled via Windows SDK `dxc.exe` (`ps_6_0`, `-WX`) to valid DXIL (`8,532 B`).
  - **Unreal Engine 5.9.0 Game target (`SPACEWAR Win64 Development`)** compiled & linked cleanly via UBT (`Binaries/Win64/SPACEWAR.exe`, `367,565,824 B`), and runtime startup confirmed `LogSpacewarRendering: Mapped virtual shader path /Project/SPACEWAR`.
- **What is still pending:**
  - `SPACEWAREditor Win64 Development` requires a one-time Administrator install of `.NET Framework 4.8.1 Developer Pack` (`NetFxSDK >= 4.6.0`) for UE 5.9's `SwarmInterface` module. Because the non-elevated shell cannot approve UAC unattended, run [`Tools/build_ue59_editor.ps1`](../Tools/build_ue59_editor.ps1) in an elevated PowerShell to build `SPACEWAREditor` and run all 6 UE 5.9 Automation Tests on DX12 RTX 4050.
  - Uncooked standalone `SPACEWAR.exe` stops at `FlushAsyncLoading(8)` missing cooked `AssetRegistry.bin` (expected UE5 behavior until cooked from Editor).
