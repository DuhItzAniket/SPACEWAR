// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
//
// A star system made entirely from one seed: its star, its world, its Plumb and the three stars you
// can jump to from there. The same seed always gives the same system, on every machine.

#pragma once

#include "SpacewarCore/SiteSimulation.h"

#include <array>
#include <cstdint>
#include <string>

namespace SpacewarCore
{

enum class WorldKind : uint8_t { Ocean, RedGarden, Rust, Ice, GasGiant, Moon };
constexpr int32_t kWorldKindCount = 6;

struct StarLight
{
    double kelvin = 5600.0;
    Vec3d color{1.0, 0.955, 0.89};   // linear, brightest channel 1
    double brightness = 1.0;         // at the site, 1 = the home star
    double discDegrees = 0.53;       // how wide it looks from the site
};

struct StarSystem
{
    uint64_t seed = 0;
    std::string name;
    StarLight star{};
    Vec3d toSun{-0.6196, -0.5796, 0.5296}; // unit vector in site axes
    WorldKind world = WorldKind::Ocean;
    uint64_t worldSeed = 0;
    bool bRings = true;
    SiteConfig site{};               // everything the simulation needs, including the planet's size and place
};

struct StarNeighbour
{
    uint64_t seed = 0;
    Vec3d direction{1.0, 0.0, 0.0};  // unit vector in site axes: where its star stands in the sky
    double lightYears = 4.0;
    Vec3d color{1.0, 1.0, 1.0};
};

// The system where the game starts.
SPACEWARCORE_API uint64_t HomeSystemSeed();

SPACEWARCORE_API StarSystem MakeStarSystem(uint64_t seed);

// Three stars within reach. The first is always the one you came from, unless cameFrom is 0.
SPACEWARCORE_API std::array<StarNeighbour, 3> NeighboursOf(uint64_t seed, uint64_t cameFrom);

} // namespace SpacewarCore
