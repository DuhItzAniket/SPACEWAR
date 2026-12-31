// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/UniverseTypes.h"

namespace SpacewarCore
{

// Evaluates black-body Kelvin temperature to linear RGB [0, 1].
SPACEWARCORE_API ColorRGB KelvinToLinearRGB(double temperatureK);

// O(1) galactic spatial density evaluation supporting all 5 morphologies.
SPACEWARCORE_API double EvaluateStellarDensity(const GalaxyConfig& config, const GalaxyCoordLy& pos);

// Deterministic sector generator that never enumerates the full galaxy.
class SPACEWARCORE_API SectorGenerator
{
public:
    static SectorSummary GenerateSector(const GalaxyConfig& config, const SectorGridIndex& index);
    static StarSystemID MakeStarSystemID(GalaxyID galaxyId, SectorID sectorId, uint32_t slotIndex);
};

// Deterministic astrophysically informed star-system generator.
// Every planet, moon, and phenomenon uses an isolated random stream derived from
// its own entity ID, guaranteeing order independence and stream isolation.
class SPACEWARCORE_API StarSystemGenerator
{
public:
    static StarSystemData GenerateSystem(const GalaxyConfig& config, const StarSystemStub& stub);

    // Independent single-planet generator used to prove order independence and
    // enable targeted lazy/streaming generation.
    static PlanetData GeneratePlanetBySlot(
        const GalaxyConfig& config,
        const StarSystemStub& stub,
        const StarData& primaryStar,
        double habitableInnerAU,
        double habitableOuterAU,
        double frostLineAU,
        double semiMajorAxisAU,
        uint32_t slotIndex);

    // Canonical debug star system anchored to kDebugUniverseSeed.
    static StarSystemData GenerateDebugStarSystem();

    // Canonical FNV-1a 64-bit checksum covering all deterministic system fields (raw IEEE-754 bits).
    static uint64_t ComputeSystemDigest(const StarSystemData& system);

    // Cross-OS canonical digest over IDs, names, counts, flags, and safely quantized physical values.
    // Eliminates 1-ULP glibc vs UCRT libm transcendental noise while catching any structural/numerical drift.
    static uint64_t ComputeCanonicalStructuralDigest(const StarSystemData& system);

    // Deterministic system-relative position of a planet along its Keplerian ellipse at timeSec.
    static SystemCoordMeters EvaluatePlanetPositionMeters(const PlanetData& planet, double timeSec);
};

} // namespace SpacewarCore
