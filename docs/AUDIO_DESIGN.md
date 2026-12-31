# Audio Design Document

**Status:** Implemented & Verified in UE 5.9.0 (`USpacewarAudioComponent` `USynthComponent` DSP + Native MetaSound Source `/Game/Spacewar/Audio/MS_Kestrel7_HullHum.uasset`, `73,202 B`)

## Hard-Vacuum Audio Rule (Part 15)
Ordinary atmospheric sound does **not** propagate through space outside the ship. All audible cues come from physically motivated sources:
1. **Hull-Conducted Vibration:** Low-frequency rumble from `Helion Main Drive`, RCS valve thumps, micro-meteorite impacts, and weapons fire transmitted into the ship frame.
2. **Interior Ship Soundscape:** Pressurized cabin engine harmonics, 60/120 Hz electrical power bus hum (pitch-dropping & stuttering during brownouts), overheat & low-O₂ cockpit caution chimes, and weapon/shield-impact transients.
3. **Strict External Vacuum Gating:** In 3P External Vacuum camera mode, airborne cabin audio is strictly muted (`AirborneGain = 0.0`) and default output produces exact `0.0 RMS` silence (`bAllowHullConductionInVacuum = false`). Enabling optional hull conduction passes only heavily low-passed (<180 Hz) attenuated sub-bass hull vibration.

## UE 5.9 Implementation Architecture
- **Real-Time Procedural DSP (`USpacewarAudioComponent` / `USynthComponent` + `ISoundGenerator`):** Lock-free atomic telemetry bridge driven by `USpacewarFlightComponent` and `USpacewarShipSystemsComponent` (normalized thrust, `MainDrive` efficiency, brownout flag, overheat/O₂ warnings, weapon discharge slot, shield impact severity). Verified in `Spacewar.Audio.ProceduralSynthAndVacuumGating` (`CabinRms > 0.001`, `VacuumSilentRms == 0.0`, `0 < ConductionRms < CabinRms`).
- **Native UE 5.9 MetaSound Layer (`/Game/Spacewar/Audio/MS_Kestrel7_HullHum.uasset`, `73,202 B`):** Authored programmatically via `MetaSoundBuilderSubsystem` + `MetaSoundEditorSubsystem` in `Tools/ue59_generate_assets.py`, exposing live float graph inputs (`HullHumFrequency`, `HarmonicFrequency`, `HullHumGain`, `HarmonicGain`) driven by `USpacewarAudioComponent::UpdateMetaSoundParameters()` and respecting Part 15 external vacuum muting (`VolumeMultiplier = 0.0` in muted vacuum). Verified safely in `Spacewar.Rendering.BrunetonLUTAndScalability`.
