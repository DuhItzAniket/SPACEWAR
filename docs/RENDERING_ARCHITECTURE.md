# Rendering Architecture

**Status:** UE 5.9 Module & HLSL Shaders Authored — Awaiting DX12/SM6 Workstation Verification

## Distance-Dependent Rendering Strategy
No single Unreal feature solves galactic-scale rendering. We split rendering by distance:
- **Distant Universe / Galaxy:** `USpacewarStarfieldComponent` batches neighboring sector stars into a single `UInstancedStaticMeshComponent` sky-shell draw call with per-instance custom floats `[R, G, B, RelMag]`. Zero per-star point lights.
- **Star Systems:** `ASpacewarStarSystemActor` instantiates only the local star's `UPointLightComponent`, compressed planetary spheres, and a single instanced asteroid belt batch (`AsteroidBeltISM`).
- **Local Hardware & Ship Interiors (Phases 2 & 7):** Nanite for dense static hull/interior modules; Lumen scoped strictly to close-range interiors and nearby orbital stations (`r.Lumen.DiffuseIndirect.Allow=True`, `r.Lumen.HardwareRayTracing=False` initially).

## Custom HLSL Shader Libraries (`Shaders/Private/`)
Mounted at virtual path `/Project/SPACEWAR` by `FSpacewarRenderingModule::StartupModule()`:
1. `ProceduralStarfield.usf` — Kelvin black-body color ramp matching `SpacewarCore::KelvinToLinearRGB`, point-splat radiance, optional scintillation toggle (OFF in vacuum by default).
2. `ProceduralPlanetSurface.usf` — 3D value noise / FBM, multi-scale procedural craters, latitude polar caps, ocean roughness masking, and volcanic night-side fissure emission.
3. `AtmosphericScattering.usf` — Rayleigh + Henyey-Greenstein Mie phase functions for Phase 1 horizon rims; upgrade target for Bruneton-Neyret precomputed transmittance LUTs in Phase 7.
4. `BlackHoleLensing.usf` — Practical event-horizon shadow, photon ring glow, weak-field UV deflection, and Doppler-beamed accretion disk approximation without expensive per-pixel general-relativistic ray tracing.
