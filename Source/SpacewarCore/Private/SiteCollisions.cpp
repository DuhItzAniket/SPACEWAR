// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Solid things: asteroids, crashes and the wreckage of destroyed ships.
#include "SiteHelpers.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace SpacewarCore
{
using namespace Site;

namespace
{
constexpr double kRockTonnesPerM3 = 2.6;
constexpr double kSphere = 4.0 * kPi / 3.0;
constexpr size_t kMaxRocks = 520;
constexpr size_t kMaxWreckage = 60;
constexpr double kSmallestRock = 2.5;       // smaller bits are dust, drawn by the explosion effect
constexpr double kGunProofRadius = 18.0;    // from this size light hits only chip the surface
constexpr double kSwallowMeters = 120.0;    // the Plumb takes whatever gets this close
constexpr double kTopSpeed = 3000.0;        // a fall to the Plumb ends near 2450 m/s
constexpr double kLooseSpeedChange = 2.0;
constexpr double kDriftSpeed = 1.5;
constexpr double kShatterJoulesPerKg = 1500.0;

constexpr double kBounce = 0.35;
constexpr double kFriction = 0.3;
constexpr double kHurtSpeed = 4.0;          // softer contact is a nudge: no damage, no event
constexpr double kDamagePerMps = 0.55;
constexpr double kShipSpinLimit = 1.6;
constexpr double kWreckSpinLimit = 2.5;
constexpr double kTumbleLimit = 1.3;

double SphereTonnes(double radius) { return kRockTonnesPerM3 * kSphere * radius * radius * radius; }

// A 9 m rock dies to one missile or rail slug. Above the gun-proof size it climbs steeply, so a
// 40 m one takes many slugs and a 60 m one is there to stay.
double StrengthFor(double radius)
{
    const double large = std::max(1.0, radius / kGunProofRadius);
    return std::max(4.0, 0.25 * radius * radius * large * large);
}

// A repeatable random number that does not disturb the shared stream, so the asteroid layout for
// a given seed stays the same however the rocks move.
double Scatter(uint32_t id, uint32_t salt)
{
    uint32_t h = id * 2654435761u + salt * 2246822519u + 0x9E3779B9u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return static_cast<double>(h) / 4294967296.0;
}

Vec3d ScatterUnit(uint32_t id, uint32_t salt)
{
    const double z = Scatter(id, salt) * 2.0 - 1.0;
    const double angle = Scatter(id, salt + 1) * kTwoPi;
    const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
    return {r * std::cos(angle), r * std::sin(angle), z};
}

// Body rates are (roll right, pitch up, yaw right); see IntegrateOrientation for the signs.
Vec3d WorldSpin(const RigidState& body)
{
    return body.orientation.Rotate({-body.bodyRatesRadPs.x, -body.bodyRatesRadPs.y, body.bodyRatesRadPs.z});
}

Vec3d RatesFromSpin(const RigidState& body, const Vec3d& spin)
{
    const Vec3d local = body.orientation.Conjugate().Rotate(spin);
    return {-local.x, -local.y, local.z};
}

// What the crash maths needs to know about a ship, a rock or a piece of wreck.
struct Solid
{
    Vec3d position{};
    Vec3d velocity{};
    Vec3d spin{};               // site axes
    Vec3d axis{1.0, 0.0, 0.0};  // of the capsule
    Vec3d centre{};             // of the capsule, from the centre of mass
    Vec3d roll{1.0, 0.0, 0.0};  // the axis it turns about most easily
    Vec3d wide{};               // how much further out than the capsule a push lands, toward the wings
    double halfLength = 0.0;
    double radius = 1.0;
    double perMass = 0.0;       // one over the mass
    double perRoll = 0.0;       // one over the inertia about the axis
    double perTurn = 0.0;       // and across it
    double spinLimit = 3.0;

    Vec3d SpinFrom(const Vec3d& torque) const
    {
        const Vec3d along = roll * torque.Dot(roll);
        return along * perRoll + (torque - along) * perTurn;
    }
};

// Bar 0 is the hull itself.
size_t BarsOf(const Craft& craft) { return 1 + (craft.id == SiteSimulation::kPlayerId ? kKestrelSpars.size() : kRaiderSpars.size()); }

Solid SolidOf(const Craft& craft)
{
    Solid s;
    s.position = craft.body.positionMeters;
    s.velocity = craft.body.velocityMps;
    s.spin = WorldSpin(craft.body);
    s.axis = s.roll = craft.body.orientation.Forward();
    s.halfLength = craft.halfLengthMeters;
    s.radius = craft.hitRadiusMeters;
    // The hulls are wider than they are tall, which is what lets a knock on the side roll them.
    s.wide = craft.body.orientation.Right() * (0.8 * s.radius);
    s.perMass = 1.0 / std::max(craft.massTonnes, 1.0);
    const double length = 2.0 * (s.halfLength + s.radius);
    s.perRoll = s.perMass / (s.radius * s.radius);
    s.perTurn = s.perMass / (length * length / 12.0 + s.radius * s.radius * 0.25);
    s.spinLimit = kShipSpinLimit;
    return s;
}

Solid SolidOf(const Craft& craft, size_t bar)
{
    Solid s = SolidOf(craft);
    if (bar > 0)
    {
        const Spar& spar = craft.id == SiteSimulation::kPlayerId ? kKestrelSpars[bar - 1] : kRaiderSpars[bar - 1];
        const Vec3d span = spar.to - spar.from;
        s.centre = craft.body.orientation.Rotate((spar.from + spar.to) * 0.5);
        s.axis = craft.body.orientation.Rotate(span.Normalized());
        s.halfLength = 0.5 * span.Length();
        s.radius = spar.radius;
        s.wide = {}; // the push already lands out on the wing
    }
    return s;
}

Solid SolidOf(const Rock& rock)
{
    Solid s;
    s.position = rock.positionMeters;
    s.velocity = rock.velocityMps;
    s.spin = rock.spinRadPs;
    s.radius = rock.radiusMeters;
    s.perMass = 1.0 / std::max(rock.massTonnes, 1e-3);
    s.perRoll = s.perTurn = s.perMass / (0.4 * s.radius * s.radius);
    return s;
}

Solid SolidOf(const WreckPiece& piece)
{
    Solid s;
    s.position = piece.body.positionMeters;
    s.velocity = piece.body.velocityMps;
    s.spin = WorldSpin(piece.body);
    s.radius = piece.radiusMeters;
    s.perMass = 1.0 / std::max(piece.massTonnes, 1e-3);
    s.perRoll = s.perTurn = s.perMass / (0.4 * s.radius * s.radius);
    s.spinLimit = kWreckSpinLimit;
    return s;
}

void Store(RigidState& body, const Solid& s)
{
    body.positionMeters = s.position;
    body.velocityMps = s.velocity;
    body.bodyRatesRadPs = RatesFromSpin(body, s.spin);
}

void Store(Craft& craft, const Solid& s) { Store(craft.body, s); }
void Store(WreckPiece& piece, const Solid& s) { Store(piece.body, s); }

void Store(Rock& rock, const Solid& s)
{
    // A real knock ends the old balance. So does a long push that adds up to the same speed.
    if ((s.velocity - rock.velocityMps).Length() > kLooseSpeedChange || s.velocity.Length() > kDriftSpeed + kLooseSpeedChange)
    {
        rock.bLoose = true;
    }
    rock.positionMeters = s.position;
    rock.velocityMps = s.velocity;
    rock.spinRadPs = s.spin;
}

struct Touch
{
    Vec3d normal{};  // from the second solid to the first
    Vec3d point{};
    double gap = 0.0;    // negative while they overlap
};

Touch Nearest(const Solid& a, const Solid& b)
{
    // Nearest points of the two centre lines. A rock's centre line has no length.
    const Vec3d middleA = a.position + a.centre;
    const Vec3d middleB = b.position + b.centre;
    const Vec3d between = middleB - middleA;
    double alongA = between.Dot(a.axis);
    double alongB = 0.0;
    if (b.halfLength > 0.0)
    {
        const double skew = a.axis.Dot(b.axis);
        const double denominator = 1.0 - skew * skew;
        if (denominator > 1e-4)
        {
            alongA = (alongA - between.Dot(b.axis) * skew) / denominator;
        }
        alongA = std::clamp(alongA, -a.halfLength, a.halfLength);
        alongB = std::clamp((a.axis * alongA - between).Dot(b.axis), -b.halfLength, b.halfLength);
        alongA = (between + b.axis * alongB).Dot(a.axis);
    }
    alongA = std::clamp(alongA, -a.halfLength, a.halfLength);
    const Vec3d onA = middleA + a.axis * alongA;
    const Vec3d onB = middleB + b.axis * alongB;
    Touch touch;
    const Vec3d apart = onA - onB;
    const double distance = apart.Length();
    touch.normal = distance > 1e-6 ? apart / distance : Vec3d{0.0, 0.0, 1.0};
    touch.point = onB + touch.normal * b.radius;
    touch.gap = distance - a.radius - b.radius;
    return touch;
}

// When during the step they first touch: 0..1, or 2 if they do not. a and b are at the end of the step.
double FirstTouch(Solid a, const Vec3d& aStart, Solid b, const Vec3d& bStart)
{
    const Vec3d aMove = a.position - aStart;
    const Vec3d bMove = b.position - bStart;
    const double relative = (aMove - bMove).Length();
    double t = 0.0;
    for (int32_t i = 0; i < 40; ++i)
    {
        a.position = aStart + aMove * t;
        b.position = bStart + bMove * t;
        const Touch touch = Nearest(a, b);
        if (touch.gap < 0.02)
        {
            return (aMove - bMove).Dot(touch.normal) < 0.0 ? t : 2.0; // already leaving: they will not meet again
        }
        t += touch.gap / relative; // never further than it takes to close the gap head-on
        if (t >= 1.0)
        {
            return 2.0;
        }
    }
    return 2.0; // skimming past; the check at the end of the step has the last word
}

Vec3d PointVelocity(const Solid& s, const Vec3d& lever) { return s.velocity + s.spin.Cross(lever); }

double PerMassAt(const Solid& s, const Vec3d& lever, const Vec3d& direction)
{
    return s.perMass + s.SpinFrom(lever.Cross(direction)).Cross(lever).Dot(direction);
}

void Push(Solid& s, const Vec3d& lever, const Vec3d& impulse)
{
    s.velocity += impulse * s.perMass;
    const double before = s.spin.Length();
    s.spin = ClampLength(s.spin + s.SpinFrom(lever.Cross(impulse)), std::max(before, s.spinLimit));
}

// Hard crashes crush metal and rock instead of bouncing, and gentle contact must not rattle.
double BounceAt(double closing)
{
    const double gentle = std::clamp((closing - 0.5) / 2.0, 0.0, 1.0);
    const double violent = std::clamp((closing - 60.0) / 240.0, 0.0, 1.0);
    return kBounce * gentle * (1.0 - 0.7 * violent);
}

// Equal and opposite impulses, so momentum is kept exactly. Returns how fast they were closing.
double Knock(Solid& a, Solid& b, const Touch& touch)
{
    const Vec3d& n = touch.normal;
    const Vec3d leverA = touch.point - a.position - a.wide * (n.Dot(a.wide) / std::max(a.wide.Length(), 1e-9));
    const Vec3d leverB = touch.point - b.position + b.wide * (n.Dot(b.wide) / std::max(b.wide.Length(), 1e-9));
    const Vec3d relative = PointVelocity(a, leverA) - PointVelocity(b, leverB);
    const double closing = -relative.Dot(n);
    if (closing <= 0.0)
    {
        return 0.0;
    }
    const double leaving = closing * BounceAt(closing);
    const double normalImpulse = (closing + leaving) / (PerMassAt(a, leverA, n) + PerMassAt(b, leverB, n));
    Vec3d impulse = n * normalImpulse;
    const Vec3d sliding = relative + n * closing;
    const double slideSpeed = sliding.Length();
    if (slideSpeed > 1e-6)
    {
        const Vec3d along = sliding / slideSpeed;
        const double stop = slideSpeed / (PerMassAt(a, leverA, along) + PerMassAt(b, leverB, along));
        impulse -= along * std::min(stop, kFriction * normalImpulse);
    }
    Push(a, leverA, impulse);
    Push(b, leverB, -impulse);

    // The spin limit may have swallowed part of the reaction. Push the rest straight, or they would sink in.
    const double after = (PointVelocity(a, leverA) - PointVelocity(b, leverB)).Dot(n);
    if (after < 0.0)
    {
        const Vec3d rest = n * (-after / (a.perMass + b.perMass));
        a.velocity += rest * a.perMass;
        b.velocity -= rest * b.perMass;
    }
    return closing;
}

// Moves them apart, the light one most. A share below 1 spreads it over a few steps, so that
// pieces born inside each other slide out instead of jumping.
void Separate(Solid& a, Solid& b, const Touch& touch, double share)
{
    if (touch.gap >= 0.0)
    {
        return;
    }
    const Vec3d move = touch.normal * ((0.001 - touch.gap) * share / (a.perMass + b.perMass));
    a.position += move * a.perMass;
    b.position -= move * b.perMass;
}

// Share of the strength a blow takes from a rock, from the energy each kilogram has to absorb.
double ShatterDamage(const Solid& rock, const Solid& other, double closing)
{
    const double together = 1.0 / (rock.perMass + other.perMass);
    return StrengthFor(rock.radius) * 0.5 * together * rock.perMass * closing * closing / kShatterJoulesPerKg;
}
} // namespace

const std::vector<WreckPart>& WreckParts(WreckModel model)
{
    // Measured from the models by Tools/art/wreck.py (wreck_parts.json).
    static const std::vector<WreckPart> kestrel = {
        {"Nose", {29.88, 0.0, 0.14}, 7.8, 0.08},
        {"Fore", {12.57, 0.0, -0.19}, 12.4, 0.18},
        {"Mid", {-7.69, 0.0, 0.0}, 15.0, 0.24},
        {"Engines", {-28.41, 0.0, 0.67}, 14.0, 0.26},
        {"WingLeft", {-17.9, -20.1, 0.0}, 13.7, 0.07},
        {"WingRight", {-17.9, 20.1, 0.0}, 13.7, 0.07},
        {"TipLeft", {-26.6, -31.8, 1.35}, 8.6, 0.03},
        {"TipRight", {-26.6, 31.8, 1.35}, 8.6, 0.03},
        {"FinLeft", {-29.95, -11.8, 8.3}, 6.5, 0.02},
        {"FinRight", {-29.95, 11.8, 8.3}, 6.5, 0.02}};
    static const std::vector<WreckPart> raider = {
        {"Nose", {14.85, 0.0, 0.08}, 6.0, 0.14},
        {"Body", {-1.79, 0.0, 0.38}, 9.2, 0.30},
        {"Drive", {-17.86, 0.0, 0.84}, 8.2, 0.30},
        {"ClawLeft", {-0.75, -13.75, -1.18}, 11.3, 0.10},
        {"ClawRight", {-0.75, 13.75, -1.18}, 11.3, 0.10},
        {"FinLeft", {-20.87, -5.03, 6.23}, 3.6, 0.03},
        {"FinRight", {-20.87, 5.03, 6.23}, 3.6, 0.03}};
    return model == WreckModel::Kestrel ? kestrel : raider;
}

// A rock at rest. PlaceRocks gives the scenery its drift and spin.
Rock& SiteSimulation::AddRock(const Vec3d& position, double radiusMeters, uint32_t look)
{
    Rock rock;
    rock.id = nextThingId_++;
    rock.positionMeters = rock.previousMeters = position;
    rock.radiusMeters = radiusMeters;
    rock.massTonnes = SphereTonnes(radiusMeters);
    rock.strength = StrengthFor(radiusMeters);
    rock.look = look;
    rocks_.push_back(rock);
    return rocks_.back();
}

void SiteSimulation::PlaceRocks()
{
    rocks_.clear();
    const Vec3d centre = config_.plumb.positionMeters;
    // Whoever does nothing at first drifts along this line. No rock may wait on it.
    const std::vector<Vec3d> path = PredictCoast(config_.playerStart, config_.playerStartVelocity, 45.0, 90);
    auto inTheWay = [&path](const Vec3d& at, double radius) {
        return std::any_of(path.begin(), path.end(), [&](const Vec3d& p) { return (at - p).Length() < radius + 130.0; }); // wings and drift
    };
    for (int32_t i = 0; i < config_.ringRocks; ++i)
    {
        const double angle = Random01() * kTwoPi;
        const double distance = 3300.0 + 2100.0 * std::sqrt(Random01());
        const double big = Random01();
        const Vec3d at = centre + Vec3d{std::cos(angle) * distance, std::sin(angle) * distance, (Random01() - 0.5) * 260.0};
        const double radius = 9.0 + 75.0 * big * big * big * big;
        const uint32_t look = static_cast<uint32_t>(Random01() * 65535.0);
        if (!inTheWay(at, radius))
        {
            AddRock(at, radius, look);
        }
    }
    for (int32_t i = 0; i < config_.clusterRocks; ++i)
    {
        const Vec3d spread{(Random01() - 0.5) * 2600.0, (Random01() - 0.5) * 2600.0, (Random01() - 0.5) * 900.0};
        const double big = Random01();
        const Vec3d at = config_.playerStart + Vec3d{2300.0, 2100.0, -150.0} + spread;
        const double radius = 7.0 + 110.0 * big * big * big * big * big;
        const uint32_t look = static_cast<uint32_t>(Random01() * 65535.0);
        if ((at - config_.playerStart).Length() > radius + 500.0 && !inTheWay(at, radius))
        {
            AddRock(at, radius, look);
        }
    }

    // Some were dropped into each other. Part them now, before anyone is looking.
    bool bMoved = true;
    for (int32_t pass = 0; pass < 24 && bMoved; ++pass)
    {
        bMoved = false;
        for (size_t i = 0; i < rocks_.size(); ++i)
        {
            for (size_t j = 0; j < i; ++j)
            {
                const double reach = rocks_[i].radiusMeters + rocks_[j].radiusMeters;
                if ((rocks_[i].positionMeters - rocks_[j].positionMeters).LengthSquared() < reach * reach)
                {
                    Solid a = SolidOf(rocks_[i]);
                    Solid b = SolidOf(rocks_[j]);
                    Separate(a, b, Nearest(a, b), 1.0);
                    rocks_[i].positionMeters = a.position;
                    rocks_[j].positionMeters = b.position;
                    bMoved = true;
                }
            }
        }
    }
    for (Rock& rock : rocks_)
    {
        const uint32_t salt = config_.seed * 16u + 7u;
        const double slow = std::min(1.0, 14.0 / rock.radiusMeters); // the big ones barely move
        rock.previousMeters = rock.positionMeters;
        rock.velocityMps = ScatterUnit(rock.id, salt) * (kDriftSpeed * slow * Scatter(rock.id, salt + 2));
        rock.spinRadPs = ScatterUnit(rock.id, salt + 3) * (0.35 * slow * (0.2 + 0.8 * Scatter(rock.id, salt + 5)));
        rock.orientation = rock.previousOrientation = Quatd::FromAxisAngle(ScatterUnit(rock.id, salt + 6), kTwoPi * Scatter(rock.id, salt + 8));
    }
}

void SiteSimulation::StepRocks()
{
    const double dt = kStepSeconds;
    const Vec3d plumb = config_.plumb.positionMeters;
    for (Rock& rock : rocks_)
    {
        rock.previousMeters = rock.positionMeters;
        rock.previousOrientation = rock.orientation;
        if (rock.bLoose)
        {
            rock.velocityMps = ClampLength(rock.velocityMps + config_.plumb.AccelerationAt(rock.positionMeters) * dt, kTopSpeed);
        }
        rock.positionMeters += rock.velocityMps * dt;
        // First order is plenty at these rates and saves a sine and cosine per rock.
        const Vec3d half = rock.spinRadPs * (0.5 * dt);
        rock.orientation = (Quatd{1.0, half.x, half.y, half.z} * rock.orientation).Normalized();
    }
    // The only place where rocks leave the list, so nobody loses their index in the middle of a loop.
    std::erase_if(rocks_, [&plumb](const Rock& rock) {
        return rock.radiusMeters <= 0.0 || (rock.positionMeters - plumb).LengthSquared() < kSwallowMeters * kSwallowMeters;
    });
}

// Safe while looping over rocks_ by index: no rock ever moves to another index or leaves the
// list here. A broken rock's place is taken by its biggest fragment (or by an empty rock of
// radius 0, cleared on the next step) and the other fragments are added at the end. References
// and iterators into rocks_ are NOT safe afterwards. A loop that goes on after a hit, such as a
// blast, should read rocks_.size() once before it starts, or it will hit the fragments as well.
void SiteSimulation::DamageRock(size_t index, double damage, const Vec3d& at)
{
    if (index >= rocks_.size() || rocks_[index].radiusMeters <= 0.0)
    {
        return;
    }
    Rock& struck = rocks_[index];
    if (struck.radiusMeters >= kGunProofRadius && damage < 0.4 * struck.radiusMeters)
    {
        return; // chips and dust: no amount of gunfire brings down a big one
    }
    struck.strength -= damage;
    if (struck.strength > 0.0)
    {
        return;
    }
    const Rock old = struck;
    Emit(SiteEventKind::RockBroken, 0, old.positionMeters, old.velocityMps, old.radiusMeters);

    struct Fragment
    {
        Vec3d offset{};
        Vec3d push{};
        double radius = 0.0;
        double weight = 0.0;
    };
    std::array<Fragment, 6> fragments;
    const size_t count = 3 + std::min<size_t>(3, static_cast<size_t>(Random01() * 4.0));
    double total = 0.0;
    for (size_t i = 0; i < count; ++i)
    {
        fragments[i].weight = 0.5 + Random01();
        total += fragments[i].weight;
    }
    const Quatd turn = Quatd::FromAxisAngle(RandomUnit(), Random01() * kTwoPi);
    const Vec3d away = (old.positionMeters - at).Normalized();
    Vec3d drift{};
    for (size_t i = 0; i < count; ++i)
    {
        Fragment& f = fragments[i];
        f.weight /= total;
        f.radius = old.radiusMeters * std::cbrt(f.weight * 0.94); // the rest is dust
        // Evenly spread directions, so the pieces do not start on top of each other.
        const double z = 1.0 - 2.0 * (static_cast<double>(i) + 0.5) / static_cast<double>(count);
        const double ring = std::sqrt(1.0 - z * z);
        const double angle = 2.39996 * static_cast<double>(i);
        const Vec3d out = turn.Rotate({ring * std::cos(angle), ring * std::sin(angle), z});
        f.offset = out * (old.radiusMeters - 0.5 * f.radius);
        const double light = 1.0 - f.weight;
        f.push = (out + away * 0.4 + RandomUnit() * 0.25) * (3.0 + 12.0 * light * Random01());
        drift += f.push * f.weight;
    }
    std::sort(fragments.begin(), fragments.begin() + static_cast<std::ptrdiff_t>(count),
              [](const Fragment& a, const Fragment& b) { return a.radius > b.radius; });

    rocks_[index].radiusMeters = 0.0;
    rocks_[index].strength = 0.0;
    for (size_t i = 0; i < count; ++i)
    {
        const Fragment& f = fragments[i];
        if (f.radius < kSmallestRock || (i > 0 && rocks_.size() >= kMaxRocks))
        {
            break;
        }
        Rock piece;
        piece.id = nextThingId_++;
        piece.positionMeters = piece.previousMeters = old.positionMeters + f.offset;
        piece.velocityMps = old.velocityMps + old.spinRadPs.Cross(f.offset) + f.push - drift;
        piece.orientation = piece.previousOrientation = Quatd::FromAxisAngle(RandomUnit(), Random01() * kTwoPi);
        piece.spinRadPs = old.spinRadPs + RandomUnit() * (Random01() * std::min(1.5, 6.0 / f.radius));
        piece.radiusMeters = f.radius;
        piece.massTonnes = SphereTonnes(f.radius);
        piece.strength = StrengthFor(f.radius);
        piece.look = static_cast<uint32_t>(Random01() * 65535.0);
        piece.bLoose = true;
        if (i == 0)
        {
            rocks_[index] = piece;
        }
        else
        {
            rocks_.push_back(piece);
        }
    }
}

bool SiteSimulation::StopAtGround(RigidState& body, double clearance) const
{
    const Vec3d out = body.positionMeters - config_.planet.centreMeters;
    const double floor = config_.planet.radiusMeters + clearance;
    if (out.LengthSquared() >= floor * floor)
    {
        return false;
    }
    body.positionMeters = config_.planet.centreMeters + out.Normalized() * floor;
    body.velocityMps = {};
    return true;
}

void SiteSimulation::StepWreckage()
{
    const double dt = kStepSeconds;
    const Vec3d plumb = config_.plumb.positionMeters;
    for (WreckPiece& piece : wreckage_)
    {
        piece.previous = piece.body;
        piece.body.velocityMps = ClampLength(
            piece.body.velocityMps + config_.plumb.AccelerationAt(piece.body.positionMeters) * dt, kTopSpeed);
        piece.body.positionMeters += piece.body.velocityMps * dt;
        if (StopAtGround(piece.body, 0.0)) { piece.body.bodyRatesRadPs = {}; }
        IntegrateOrientation(piece.body, dt);
        piece.ageSeconds += dt;
        piece.secondsLeft -= dt;
    }
    std::erase_if(wreckage_, [&plumb](const WreckPiece& piece) {
        return piece.secondsLeft <= 0.0 || (piece.body.positionMeters - plumb).LengthSquared() < kSwallowMeters * kSwallowMeters;
    });
}

void SiteSimulation::StepBreaking(Craft& craft, WreckModel model)
{
    const double dt = kStepSeconds;
    RigidState& body = craft.body;
    body.velocityMps += config_.plumb.AccelerationAt(body.positionMeters) * dt;
    body.positionMeters += body.velocityMps * dt;
    if (StopAtGround(body, kViewClearanceMeters))
    {
        BreakApart(craft, model);
        return;
    }

    // Nobody is flying any more: whatever turn it has keeps growing.
    const double rate = body.bodyRatesRadPs.Length();
    if (rate < kTumbleLimit)
    {
        const Vec3d seed{Scatter(craft.id, 1) < 0.5 ? -0.8 : 0.8, Scatter(craft.id, 2) - 0.5, Scatter(craft.id, 3) - 0.5};
        const Vec3d direction = rate > 0.02 ? body.bodyRatesRadPs / rate : seed.Normalized();
        body.bodyRatesRadPs += direction * (0.35 * dt);
    }
    IntegrateOrientation(body, dt);
    craft.lastThrust01 = Approach(craft.lastThrust01, 0.0, 0.8 * dt);
    craft.breakingSeconds -= dt;
    craft.nextBlastSeconds -= dt;
    if (craft.nextBlastSeconds <= 0.0 && craft.breakingSeconds > 0.0)
    {
        const double along = (Random01() * 2.0 - 1.0) * (craft.halfLengthMeters + 0.4 * craft.hitRadiusMeters);
        const Vec3d lever = Vec3d{along, 0.0, 0.0} + RandomUnit() * (0.7 * craft.hitRadiusMeters);
        const Vec3d at = body.positionMeters + body.orientation.Rotate(lever);
        const Vec3d velocity = body.velocityMps + WorldSpin(body).Cross(at - body.positionMeters);
        const double left = craft.breakingSeconds;
        Emit(SiteEventKind::InternalBlast, craft.id, at, velocity, craft.hitRadiusMeters * (0.25 + 0.35 / (1.0 + left) + 0.15 * Random01()));
        // Each gap is about a fifth shorter than the last, and the jitter is smaller than that.
        craft.nextBlastSeconds = (0.04 + 0.22 * left) * (0.92 + 0.16 * Random01());

        Vec3d kick{(Random01() - 0.5) * 0.24, (Random01() - 0.5) * 0.12, (Random01() - 0.5) * 0.12};
        if (kick.Dot(body.bodyRatesRadPs) < 0.0)
        {
            kick = -kick; // a blast never calms the tumble down
        }
        body.bodyRatesRadPs = ClampLength(body.bodyRatesRadPs + kick, std::max(body.bodyRatesRadPs.Length(), kTumbleLimit));
    }
    if ((body.positionMeters - config_.plumb.positionMeters).Length() < config_.plumb.lossRadiusMeters)
    {
        if (craft.id == kPlayerId)
        {
            Emit(SiteEventKind::PlayerLostToPlumb, kPlayerId, body.positionMeters, body.velocityMps);
        }
        BreakApart(craft, model); // it would only fall through the middle in one piece
        return;
    }
    if (craft.breakingSeconds <= 0.0)
    {
        BreakApart(craft, model);
    }
}

void SiteSimulation::BreakApart(Craft& craft, WreckModel model)
{
    if (craft.state == CraftState::Destroyed)
    {
        return;
    }
    const bool bPlayer = craft.id == kPlayerId;
    if (bPlayer && cruise_.phase != CruisePhase::Off)
    {
        EndCruise(true);
    }
    craft.state = CraftState::Destroyed;
    craft.hull = 0.0;
    craft.shield = 0.0;
    craft.bBoosting = false;
    craft.lastThrust01 = 0.0;

    const std::vector<WreckPart>& parts = WreckParts(model);
    double heaviest = 0.0;
    for (const WreckPart& part : parts)
    {
        heaviest = std::max(heaviest, part.massShare);
    }
    const Vec3d toPlumb = config_.plumb.positionMeters - craft.body.positionMeters;
    const double r = std::max(toPlumb.Length(), 50.0);
    const Vec3d pull = toPlumb / r;
    // Close to the Plumb its near side is pulled much harder than its far side: the wreck is drawn
    // out into a string. This is about one second of that difference.
    const double stretch = r < config_.plumb.tideDamageRadiusMeters ? std::min(3.5, 2.0 * config_.plumb.muM3PerS2 / (r * r * r)) : 0.0;

    const Vec3d spin = WorldSpin(craft.body);
    Vec3d drift{};
    const size_t keep = kMaxWreckage > parts.size() ? kMaxWreckage - parts.size() : 0;
    if (wreckage_.size() > keep)
    {
        wreckage_.erase(wreckage_.begin(), wreckage_.begin() + static_cast<std::ptrdiff_t>(wreckage_.size() - keep)); // oldest first
    }
    const size_t first = wreckage_.size();
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const WreckPart& part = parts[i];
        const double light = 1.0 - part.massShare / heaviest;
        const Vec3d arm = craft.body.orientation.Rotate(part.centreMeters);
        Vec3d push = (arm.Normalized() + RandomUnit() * 0.25).Normalized() * ((8.0 + 32.0 * light * light) * (0.85 + 0.3 * Random01()));
        const double alongPull = arm.Dot(pull);
        push += (pull * alongPull - (arm - pull * alongPull) * 0.25) * stretch;
        drift += push * part.massShare;

        WreckPiece piece;
        piece.id = nextThingId_++;
        piece.craftId = craft.id;
        piece.model = model;
        piece.part = static_cast<int32_t>(i);
        piece.body = craft.body;
        piece.body.positionMeters += arm;
        piece.body.velocityMps += spin.Cross(arm) + push;
        piece.body.bodyRatesRadPs = ClampLength(
            craft.body.bodyRatesRadPs * 0.75 + RandomUnit() * ((0.15 + 0.7 * light) * Random01()), 0.6 + 0.5 * light);
        piece.radiusMeters = part.radiusMeters;
        piece.massTonnes = craft.massTonnes * part.massShare;
        piece.secondsLeft = 90.0;
        wreckage_.push_back(piece);
    }
    for (size_t i = first; i < wreckage_.size(); ++i)
    {
        wreckage_[i].body.velocityMps -= drift; // the blast itself cannot move the whole wreck
        wreckage_[i].previous = wreckage_[i].body;
    }

    Emit(SiteEventKind::CraftDestroyed, craft.id, craft.body.positionMeters, craft.body.velocityMps);
    if (bPlayer)
    {
        ++playerLosses_;
        restartTimer_ = config_.restartSeconds;
    }
}

void SiteSimulation::ResolveCollisions()
{
    const double dt = kStepSeconds;

    // What a crash does to a ship. Something light is knocked away and hurts far less than a wall.
    auto hurt = [this](Craft& craft, double closing, double perMassOther, const Vec3d& at) {
        if (closing <= kHurtSpeed)
        {
            return;
        }
        Emit(SiteEventKind::Collision, craft.id, at, craft.body.velocityMps, closing);
        const double perMass = 1.0 / std::max(craft.massTonnes, 1.0);
        const double damage = closing * kDamagePerMps * perMass / (perMass + perMassOther);
        Hit(craft, damage, at);
        if (craft.state == CraftState::Breaking && damage > 150.0)
        {
            craft.breakingSeconds = std::min(craft.breakingSeconds, 0.25); // nothing holds together after that
        }
    };

    // Crash of a ship with anything. t is the moment within the step, 1 = its end.
    auto meet = [&](Craft& craft, const Vec3d& start, auto& other, const Vec3d& otherStart, double t, double share, size_t bar, auto&& after) {
        Solid a = SolidOf(craft, bar);
        Solid b = SolidOf(other);
        if (t < 1.0)
        {
            a.position = start + (a.position - start) * t;
            b.position = otherStart + (b.position - otherStart) * t;
        }
        const Touch touch = Nearest(a, b);
        if (t >= 1.0 && touch.gap >= 0.0)
        {
            return false;
        }
        double closing = 0.0;
        if (craft.id == kPlayerId && cruise_.phase == CruisePhase::On)
        {
            // The cruise drive is not ordinary momentum: the crash happens at full speed, the bounce does not.
            closing = -(a.velocity - b.velocity).Dot(touch.normal);
            EndCruise(true);
            a.velocity = ClampLength(craft.body.velocityMps, craft.handling.assistSpeedLimitMps);
        }
        closing = std::max(closing, Knock(a, b, touch));
        Separate(a, b, touch, share);
        if (t < 1.0)
        {
            a.position += a.velocity * ((1.0 - t) * dt);
            b.position += b.velocity * ((1.0 - t) * dt);
        }
        Store(craft, a);
        Store(other, b);
        hurt(craft, closing, b.perMass, touch.point);
        after(a, b, touch, closing);
        return true;
    };
    auto meetRock = [&](Craft& craft, const Vec3d& start, size_t index, double t, size_t bar) {
        return meet(craft, start, rocks_[index], rocks_[index].previousMeters, t, 1.0, bar,
                    [&](const Solid& a, const Solid& b, const Touch& touch, double closing) {
                        if (closing > kHurtSpeed)
                        {
                            DamageRock(index, ShatterDamage(b, a, closing), touch.point);
                        }
                    });
    };
    auto meetPiece = [&](Craft& craft, const Vec3d& start, size_t index, double t, size_t bar) {
        WreckPiece& piece = wreckage_[index];
        return meet(craft, start, piece, piece.previous.positionMeters, t, 0.35, bar,
                    [&](const Solid&, const Solid& b, const Touch& touch, double closing) {
                        if (closing > kHurtSpeed)
                        {
                            Emit(SiteEventKind::WreckHit, piece.craftId, touch.point, b.velocity, closing);
                        }
                    });
    };
    auto meetCraft = [&](Craft& craft, const Vec3d& start, Craft& other, const Vec3d& otherStart, double t, size_t bar) {
        return meet(craft, start, other, otherStart, t, 1.0, bar,
                    [&](const Solid& a, const Solid&, const Touch& touch, double closing) {
                        hurt(other, closing, a.perMass, touch.point);
                    });
    };

    const size_t flyers = raiders_.size() + 1;
    auto craftAt = [this](size_t i) -> Craft& { return i == 0 ? player_ : raiders_[i - 1].craft; };
    auto startOf = [this, &craftAt](size_t i) -> Vec3d {
        return i == 0 ? playerPrevious_.positionMeters
            : i - 1 < raidersPrevious_.size() ? raidersPrevious_[i - 1].positionMeters
                                              : craftAt(i).body.positionMeters;
    };

    std::vector<size_t> nearRocks;
    std::vector<size_t> nearPieces;
    for (size_t i = 0; i < flyers; ++i)
    {
        Craft& craft = craftAt(i);
        if (craft.state == CraftState::Destroyed)
        {
            continue;
        }
        const Vec3d start = startOf(i);
        const Vec3d here = craft.body.positionMeters;
        // Everything else moves less than 50 m in a step, so this finds all that could possibly touch.
        const double reach = craft.halfLengthMeters + craft.hitRadiusMeters + (here - start).Length() + 60.0;
        nearRocks.clear();
        nearPieces.clear();
        for (size_t k = 0; k < rocks_.size(); ++k)
        {
            const double limit = reach + rocks_[k].radiusMeters;
            if (rocks_[k].radiusMeters > 0.0 && (rocks_[k].positionMeters - here).LengthSquared() < limit * limit)
            {
                nearRocks.push_back(k);
            }
        }
        for (size_t k = 0; k < wreckage_.size(); ++k)
        {
            const double limit = reach + wreckage_[k].radiusMeters;
            if ((wreckage_[k].body.positionMeters - here).LengthSquared() < limit * limit)
            {
                nearPieces.push_back(k);
            }
        }

        // Fast first: whatever is met earliest along the path, so nothing is jumped over.
        enum class What { Nothing, Rock, Piece, Craft };
        What what = What::Nothing;
        size_t which = 0;
        double when = 1.0;
        size_t struck = 0;
        const size_t bars = BarsOf(craft);
        std::array<Solid, 1 + kKestrelSpars.size()> shape;
        for (size_t bar = 0; bar < bars; ++bar) { shape[bar] = SolidOf(craft, bar); }
        auto sweep = [&](What kind, size_t index, const Solid& other, const Vec3d& otherStart) {
            const double moved = ((shape[0].position - start) - (other.position - otherStart)).Length();
            for (size_t bar = 0; bar < bars; ++bar)
            {
                if (moved > 0.25 * (shape[bar].radius + other.radius))
                {
                    const double t = FirstTouch(shape[bar], start, other, otherStart);
                    if (t < when)
                    {
                        when = t;
                        what = kind;
                        which = index;
                        struck = bar;
                    }
                }
            }
        };
        for (const size_t k : nearRocks) { sweep(What::Rock, k, SolidOf(rocks_[k]), rocks_[k].previousMeters); }
        for (const size_t k : nearPieces) { sweep(What::Piece, k, SolidOf(wreckage_[k]), wreckage_[k].previous.positionMeters); }
        for (size_t k = i + 1; k < flyers; ++k)
        {
            if (craftAt(k).state != CraftState::Destroyed)
            {
                sweep(What::Craft, k, SolidOf(craftAt(k)), startOf(k));
            }
        }
        switch (what)
        {
        case What::Rock: meetRock(craft, start, which, when, struck); break;
        case What::Piece: meetPiece(craft, start, which, when, struck); break;
        case What::Craft: meetCraft(craft, start, craftAt(which), startOf(which), when, struck); break;
        case What::Nothing: break;
        }

        // Then whatever still overlaps at the end of the step. Again if something moved, for tight gaps.
        bool bTouched = true;
        for (int32_t pass = 0; pass < 3 && bTouched; ++pass)
        {
            bTouched = false;
            for (const size_t k : nearPieces)
            {
                for (size_t bar = 0; bar < bars && pass == 0; ++bar) { bTouched |= meetPiece(craft, start, k, 1.0, bar); }
            }
            for (size_t k = i + 1; k < flyers; ++k)
            {
                for (size_t bar = 0; bar < bars && craftAt(k).state != CraftState::Destroyed; ++bar)
                {
                    bTouched |= meetCraft(craft, start, craftAt(k), startOf(k), 1.0, bar);
                }
            }
            for (const size_t k : nearRocks)
            {
                for (size_t bar = 0; bar < bars && rocks_[k].radiusMeters > 0.0; ++bar)
                {
                    bTouched |= meetRock(craft, start, k, 1.0, bar);
                }
            }
        }
    }

    // Rocks and wreckage among themselves. Sorted by their left edge along X, so each one only has to
    // look at the few that share its stretch of space. Fragments made below are looked at next time.
    struct Edge
    {
        double left = 0.0;
        size_t index = 0;
    };
    std::vector<Edge> edges;
    edges.reserve(rocks_.size());
    double widest = 0.0;
    for (size_t i = 0; i < rocks_.size(); ++i)
    {
        if (rocks_[i].radiusMeters > 0.0)
        {
            edges.push_back({rocks_[i].positionMeters.x - rocks_[i].radiusMeters, i});
            widest = std::max(widest, 2.0 * rocks_[i].radiusMeters);
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { return a.left < b.left; });

    auto apart = [](const Vec3d& a, double radiusA, const Vec3d& b, double radiusB) {
        const double reach = radiusA + radiusB;
        return radiusA <= 0.0 || radiusB <= 0.0 || (a - b).LengthSquared() >= reach * reach;
    };
    for (WreckPiece& piece : wreckage_)
    {
        const double x = piece.body.positionMeters.x;
        auto edge = std::lower_bound(edges.begin(), edges.end(), x - piece.radiusMeters - widest,
                                     [](const Edge& e, double left) { return e.left < left; });
        for (; edge != edges.end() && edge->left < x + piece.radiusMeters; ++edge)
        {
            Rock& rock = rocks_[edge->index];
            if (apart(piece.body.positionMeters, piece.radiusMeters, rock.positionMeters, rock.radiusMeters))
            {
                continue;
            }
            Solid a = SolidOf(piece);
            Solid b = SolidOf(rock);
            const Touch touch = Nearest(a, b);
            const double closing = Knock(a, b, touch);
            Separate(a, b, touch, 0.35);
            Store(piece, a);
            Store(rock, b);
            if (closing > kHurtSpeed)
            {
                Emit(SiteEventKind::WreckHit, piece.craftId, touch.point, a.velocity, closing);
                DamageRock(edge->index, ShatterDamage(b, a, closing), touch.point);
            }
        }
    }
    for (size_t e = 0; e < edges.size(); ++e)
    {
        const size_t i = edges[e].index;
        const uint32_t id = rocks_[i].id;
        const double right = edges[e].left + 2.0 * rocks_[i].radiusMeters;
        for (size_t f = e + 1; f < edges.size() && edges[f].left < right && rocks_[i].id == id; ++f)
        {
            const size_t k = edges[f].index;
            if (apart(rocks_[i].positionMeters, rocks_[i].radiusMeters, rocks_[k].positionMeters, rocks_[k].radiusMeters))
            {
                continue;
            }
            Solid a = SolidOf(rocks_[i]);
            Solid b = SolidOf(rocks_[k]);
            const Touch touch = Nearest(a, b);
            const double closing = Knock(a, b, touch);
            Separate(a, b, touch, 0.35);
            Store(rocks_[i], a);
            Store(rocks_[k], b);
            if (closing > kHurtSpeed)
            {
                DamageRock(k, ShatterDamage(b, a, closing), touch.point);
                DamageRock(i, ShatterDamage(a, b, closing), touch.point);
            }
        }
    }
}

} // namespace SpacewarCore
