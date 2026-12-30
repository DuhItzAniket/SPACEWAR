// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/SpacewarCoreModule.h"

#include <cmath>
#include <cstdint>
#include <string>

namespace SpacewarCore
{

constexpr uint32_t kCurrentGenerationVersion = 1;
// ASCII "SPACEWAR" encoded as a fixed 64-bit debugging seed.
constexpr uint64_t kDebugUniverseSeed = 0x5350414345574152ULL;
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;

enum class EntityKind : uint32_t
{
    Universe = 0,
    Galaxy = 1,
    Sector = 2,
    StarSystem = 3,
    Star = 4,
    Planet = 5,
    Moon = 6,
    AsteroidBelt = 7,
    Comet = 8,
    Anomaly = 9,
    Station = 10,
    Debris = 11,
    Ship = 12,
    Component = 13
};

// Independent deterministic random stream categories.
// Adding draws inside one category never perturbs any other category.
enum class StreamCategory : uint32_t
{
    GalaxyLayout = 0,
    SectorDensity = 1,
    Star = 2,
    OrbitalLayout = 3,
    Planet = 4,
    Moon = 5,
    Asteroid = 6,
    Anomaly = 7,
    Encounter = 8,
    Atmosphere = 9,
    Surface = 10,
    Name = 11
};

template <typename Tag>
struct StrongID
{
    uint64_t value = 0;

    constexpr StrongID() = default;
    constexpr explicit StrongID(uint64_t v) : value(v) {}

    constexpr bool IsValid() const { return value != 0; }
    constexpr bool operator==(const StrongID& other) const = default;
    constexpr auto operator<=>(const StrongID& other) const = default;
};

struct UniverseSeedTag {};
struct GalaxyIDTag {};
struct SectorIDTag {};
struct StarSystemIDTag {};
struct StarIDTag {};
struct PlanetIDTag {};
struct MoonIDTag {};
struct CelestialFeatureIDTag {};
struct SpatialCellIDTag {};
struct ComponentIDTag {};

using UniverseSeed = StrongID<UniverseSeedTag>;
using GalaxyID = StrongID<GalaxyIDTag>;
using SectorID = StrongID<SectorIDTag>;
using StarSystemID = StrongID<StarSystemIDTag>;
using StarID = StrongID<StarIDTag>;
using PlanetID = StrongID<PlanetIDTag>;
using MoonID = StrongID<MoonIDTag>;
using CelestialFeatureID = StrongID<CelestialFeatureIDTag>;
using SpatialCellID = StrongID<SpatialCellIDTag>;
using ComponentID = StrongID<ComponentIDTag>;

// Globally unique, generation-order-independent identity for persistence deltas
// and discovery tracking.
struct EntityUID
{
    uint64_t universeSeed = 0;
    uint32_t generationVersion = kCurrentGenerationVersion;
    EntityKind kind = EntityKind::Universe;
    uint64_t galaxyId = 0;
    uint64_t sectorId = 0;
    uint64_t systemId = 0;
    uint64_t localEntityId = 0;

    constexpr bool operator==(const EntityUID& other) const = default;
    constexpr auto operator<=>(const EntityUID& other) const = default;

    // Defined in DeterministicRng.cpp using explicit SplitMix64 mixing.
    SPACEWARCORE_API uint64_t StableHash64() const;
    SPACEWARCORE_API std::string ToKeyString() const;
};

struct Vec3d
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr Vec3d() = default;
    constexpr Vec3d(double inX, double inY, double inZ) : x(inX), y(inY), z(inZ) {}

    constexpr Vec3d operator+(const Vec3d& rhs) const { return {x + rhs.x, y + rhs.y, z + rhs.z}; }
    constexpr Vec3d operator-(const Vec3d& rhs) const { return {x - rhs.x, y - rhs.y, z - rhs.z}; }
    constexpr Vec3d operator-() const { return {-x, -y, -z}; }
    constexpr Vec3d operator*(double s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3d operator/(double s) const { return {x / s, y / s, z / s}; }

    constexpr Vec3d& operator+=(const Vec3d& rhs)
    {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }

    constexpr Vec3d& operator-=(const Vec3d& rhs)
    {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }

    constexpr Vec3d& operator*=(double s)
    {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    constexpr bool operator==(const Vec3d& rhs) const = default;

    constexpr double Dot(const Vec3d& rhs) const { return x * rhs.x + y * rhs.y + z * rhs.z; }

    constexpr Vec3d Cross(const Vec3d& rhs) const
    {
        return {
            y * rhs.z - z * rhs.y,
            z * rhs.x - x * rhs.z,
            x * rhs.y - y * rhs.x
        };
    }

    constexpr double LengthSquared() const { return Dot(*this); }

    double Length() const { return std::sqrt(LengthSquared()); }

    Vec3d Normalized() const
    {
        const double len = Length();
        if (len <= 1e-15)
        {
            return {0.0, 0.0, 0.0};
        }
        return *this / len;
    }
};

constexpr Vec3d operator*(double s, const Vec3d& v) { return v * s; }

struct ColorRGB
{
    double r = 1.0;
    double g = 1.0;
    double b = 1.0;
};

struct Quatd
{
    double w = 1.0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr Quatd() = default;
    constexpr Quatd(double inW, double inX, double inY, double inZ) : w(inW), x(inX), y(inY), z(inZ) {}

    static Quatd Identity() { return {1.0, 0.0, 0.0, 0.0}; }

    static Quatd FromAxisAngle(const Vec3d& axis, double angleRad)
    {
        const Vec3d n = axis.Normalized();
        const double half = angleRad * 0.5;
        const double s = std::sin(half);
        const double c = std::cos(half);
        return Quatd{c, n.x * s, n.y * s, n.z * s}.Normalized();
    }

    Quatd Normalized() const
    {
        const double lenSq = w * w + x * x + y * y + z * z;
        if (lenSq <= 1e-24)
        {
            return Identity();
        }
        const double inv = 1.0 / std::sqrt(lenSq);
        return {w * inv, x * inv, y * inv, z * inv};
    }

    Quatd Conjugate() const { return {w, -x, -y, -z}; }

    Quatd operator*(const Quatd& r) const
    {
        return {
            w * r.w - x * r.x - y * r.y - z * r.z,
            w * r.x + x * r.w + y * r.z - z * r.y,
            w * r.y - x * r.z + y * r.w + z * r.x,
            w * r.z + x * r.y - y * r.x + z * r.w
        };
    }

    Vec3d Rotate(const Vec3d& v) const
    {
        const Vec3d qv{x, y, z};
        const Vec3d t = 2.0 * qv.Cross(v);
        return v + w * t + qv.Cross(t);
    }

    // Right-handed simulation basis: +X Forward, +Y Right, +Z Up (matches Unreal axes).
    Vec3d Forward() const { return Rotate({1.0, 0.0, 0.0}); }
    Vec3d Right() const { return Rotate({0.0, 1.0, 0.0}); }
    Vec3d Up() const { return Rotate({0.0, 0.0, 1.0}); }
};

} // namespace SpacewarCore
