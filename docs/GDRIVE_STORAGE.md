# Google Drive Storage Architecture

GitHub holds source code, HLSL shaders, UE configs, documentation, CI workflows, and the lightweight README banner (`assets/banner.png`). Large binary assets, snapshots, cooked builds, audio packs, and profiling captures live in private Google Drive under `SPACEWAR/`.

## Drive Folder Hierarchy & IDs
| Folder Path | Google Drive ID | Purpose |
| --- | --- | --- |
| `SPACEWAR/` | `1Mu_vk0iyF2paivIYmAa9qy3vQ3lc28GH` | Root project folder & `SPACEWAR_STORAGE_MANIFEST.json` |
| `SPACEWAR/01_Branding_And_Concept_Art/` | `12repl45_mBsa_AIc9z8wCgcNJtY0cXps` | Hero banner backup & `kestrel7_cockpit_concept.png` |
| `SPACEWAR/02_Architecture_And_Docs/` | `1ayG5Kq_avVPMeb6GeNYWX1RReRpXGXvl` | Archived design/architecture snapshots |
| `SPACEWAR/03_Procedural_Data_Snapshots/` | `17EpK7i2caLJqXMTZnwIVZpLMoZmFATcC` | Exported JSON star-system snapshots (`spacewar_debug_system.json`) |
| `SPACEWAR/04_Engine_Assets_And_Builds/` | `1GOYPE0YMN9p5N-RbLNizQeTwxi3blKYr` | Future UE 5.9 `.uasset` packs, cooked Win64 builds |
| `SPACEWAR/05_Audio_And_Shaders/` | `1-5TPT9YV3stnCgybOZ1yvt7RKWpvv7Kf` | Compiled DXIL shader harness (`ShaderCompileHarness.dxil`), future MetaSounds stems, raw WAVs, LUT textures |
| `SPACEWAR/06_Test_Reports_And_Profiles/` | `1OuV9cmLgwbsnNekvyshGSi5ZqrUxequb` | Vertical-slice reports (`vertical_slice_report.json`), CPU/GPU profile traces, determinism logs |

## Sync Tool (`Tools/drive_sync.py`)
```bash
python3 Tools/drive_sync.py tree
python3 Tools/drive_sync.py upload snapshots /path/to/system.json
python3 Tools/drive_sync.py upload builds /path/to/SPACEWAR-Win64.zip
```
Folders remain private to the owner account unless explicitly shared by the user.
