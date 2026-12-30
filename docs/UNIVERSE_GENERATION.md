# Universe Generation Specification

**Status:** Implemented & Verified (`SpacewarCore/UniverseGenerator.h/.cpp`, `Tests/TestDeterminism.cpp`, `Tests/TestUniverseGeneration.cpp`)

## Hierarchical Seeding & Stream Isolation
Child seeds are computed via:
```cpp
uint64_t DeriveSeed(parentSeed, EntityKind, childId, generationVersion, StreamCategory);
```
Every category (`Star`, `OrbitalLayout`, `Planet`, `Moon`, `Asteroid`, `Anomaly`, `Encounter`, `Atmosphere`, `Name`) receives its own `SplitMix64`-mixed seed lane. Consequently:
- Drawing extra random numbers from `Anomaly` never modifies `Planet` or `Star` output.
- Calling `StarSystemGenerator::GeneratePlanetBySlot(...)` out of order produces the **exact same bit-for-bit `PlanetData`** as generating the whole system sequentially.
- Official debug seed `0x5350414345574152` (Gen v1) generates `Dorvi-293` with canonical digest **`0xf060e6997f7dc62e`** identically on GCC 13.3 and Clang 18.1.

## Galaxy Morphologies (O(1) Spatial Density)
`EvaluateStellarDensity(GalaxyConfig, GalaxyCoordLy)` supports:
- **Spiral:** Logarithmic spiral arm ridges + Gaussian bulge + exponential radial/vertical disk decay.
- **BarredSpiral:** Spiral arms plus central elongated bar density enhancement.
- **Elliptical:** Triaxial Hernquist-inspired profile (`qY=0.72, qZ=0.56`).
- **Irregular:** Multi-lump asymmetric star-forming pockets inside a soft radial envelope.
- **DenseCluster:** King-like radial concentration curve.

## Astrophysical Constraints
- **Stars:** IMF-weighted O/B/A/F/G/K/M main sequence plus rare `NeutronStar`, `Pulsar`, and `BlackHole` (single 68%, binary 24%, trinary 8%). Luminosity follows Stefan-Boltzmann scaling `L = R²(T/5778)⁴`.
- **Orbits:** Habitable zone (`0.95–1.37 × √L` AU) and frost line (`2.7 × √L` AU) drive archetype weighting; Titius-Bode-inspired spacing (`1.48×–1.92×`); Kepler's 3rd law period; 4-iteration Newton-Raphson Kepler solver.
- **Planets:** `Rocky`, `GasGiant`, `IceGiant`, `Airless`, `Frozen`, `Volcanic`, `Ocean`, `Anomalous`, with isolated `Atmosphere` and `Moon` streams (0–4 moons).
- **Phenomena:** `AsteroidBelt`, `Comet`, `NebulaPocket`, `GravitationalAnomaly`, `AbandonedInfrastructure`, `SpaceDebris`.
