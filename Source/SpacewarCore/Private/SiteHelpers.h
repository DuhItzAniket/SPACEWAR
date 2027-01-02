// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Small helpers shared by the SiteSimulation source files. Not part of the public interface.

#pragma once

#include "SpacewarCore/SiteSimulation.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace SpacewarCore::Site
{

// How near the ground the frame of a lost ship may come: the camera that watches it stands this far off.
constexpr double kViewClearanceMeters = 300.0;

inline Vec3d ClampLength(const Vec3d& v, double maxLength)
{
    const double length = v.Length();
    return length > maxLength && length > 1e-12 ? v * (maxLength / length) : v;
}

inline double Approach(double current, double target, double maxChange)
{
    return current + std::clamp(target - current, -maxChange, maxChange);
}

inline double ClampUnit(double v) { return std::clamp(v, -1.0, 1.0); }

// Body rates are (roll right, pitch up, yaw right). With +Y right and +Z up, a positive turn
// about +X lifts the right wing and a positive turn about +Y drops the nose, hence the signs.
inline void IntegrateOrientation(RigidState& body, double dt)
{
    const Vec3d omega{-body.bodyRatesRadPs.x, -body.bodyRatesRadPs.y, body.bodyRatesRadPs.z};
    const double rate = omega.Length();
    if (rate > 1e-12)
    {
        body.orientation = (body.orientation * Quatd::FromAxisAngle(omega, rate * dt)).Normalized();
    }
}

// The point on the ship's centre line that is nearest to p.
inline Vec3d NearestOnSpine(const Craft& craft, const Vec3d& p)
{
    const Vec3d forward = craft.body.orientation.Forward();
    const double along = std::clamp((p - craft.body.positionMeters).Dot(forward), -craft.halfLengthMeters, craft.halfLengthMeters);
    return craft.body.positionMeters + forward * along;
}

// Distance from p to the centre line; the hull surface is hitRadiusMeters away from it.
inline double DistanceToSpine(const Craft& craft, const Vec3d& p) { return (p - NearestOnSpine(craft, p)).Length(); }

// Wings and claws: thin bars on top of the main hull, so nothing passes through them. Body axes, metres.
struct Spar
{
    Vec3d from{};
    Vec3d to{};
    double radius = 2.0;
};

// The Kestrel's wing is wide, so each side has a leading edge, a middle and a trailing edge.
inline constexpr std::array<Spar, 6> kKestrelSpars = {{
    {{17.0, 9.0, -0.2}, {-27.0, 40.0, 3.5}, 2.2}, {{-6.0, 12.0, 0.0}, {-29.5, 40.5, 4.0}, 2.4}, {{-27.0, 12.0, 0.4}, {-33.0, 41.0, 5.0}, 2.0},
    {{17.0, -9.0, -0.2}, {-27.0, -40.0, 3.5}, 2.2}, {{-6.0, -12.0, 0.0}, {-29.5, -40.5, 4.0}, 2.4}, {{-27.0, -12.0, 0.4}, {-33.0, -41.0, 5.0}, 2.0}}};
inline constexpr std::array<Spar, 2> kRaiderSpars = {{
    {{-2.0, 8.0, 0.0}, {24.0, 24.0, -4.2}, 2.2}, {{-2.0, -8.0, 0.0}, {24.0, -24.0, -4.2}, 2.2}}};

} // namespace SpacewarCore::Site
