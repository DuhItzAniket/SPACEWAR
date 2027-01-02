// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.
// Star systems made from seeds: the star, the world, the place around the Plumb, and who is next door.
//
// The layout is found by trying: dice decide where the planet, the sun and the start stand, and the
// first arrangement that is safe to arrive in and looks good is taken. Every part has its own random
// stream, so a change to one never moves the others.
#include "SpacewarCore/StarSystem.h"

#include "SpacewarCore/DeterministicRng.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace SpacewarCore
{

namespace
{
constexpr double kDegree = kPi / 180.0;

// The home star and its Plumb: everything else is scaled from these.
constexpr double kHomeKelvin = 5600.0;
constexpr double kHomeDiscDegrees = 0.53;
constexpr double kHomeMu = 3.6e8;
constexpr double kHomeTideMeters = 1500.0;
constexpr double kHomeLossMeters = 600.0;

// Where PlaceRocks puts its rocks, with room for a ship and a little drift.
constexpr double kRockRoomMeters = 230.0;
const Vec3d kClusterOffset{2300.0, 2100.0, -150.0};
const Vec3d kClusterReach{1300.0 + kRockRoomMeters, 1300.0 + kRockRoomMeters, 450.0 + kRockRoomMeters};
constexpr double kRingInnerMeters = 3300.0 - kRockRoomMeters;
constexpr double kRingOuterMeters = 5400.0 + kRockRoomMeters;
constexpr double kRingHalfHeight = 130.0 + kRockRoomMeters;

// The planet's rings lie across the site's Z axis. Seen from the site they span this, in planet radii.
constexpr double kRingsInnerRadii = 1.1;
constexpr double kRingsOuterRadii = 2.5;

// Where a neighbouring star may stand in the sky.
constexpr double kClearDegrees = 25.0;
constexpr double kApartDegrees = 40.0;

constexpr uint64_t kCandidates = 64;

PCG32 Dice(uint64_t seed, StreamCategory stream, uint64_t child = 0)
{
    return PCG32(DeriveSeed(seed, EntityKind::StarSystem, child, kCurrentGenerationVersion, stream));
}

Vec3d RandomDirection(PCG32& dice)
{
    const double z = dice.NextRangeDouble(-1.0, 1.0);
    const double angle = dice.NextRangeDouble(0.0, kTwoPi);
    const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
    return {r * std::cos(angle), r * std::sin(angle), z};
}

// Nose along "forward", top of the ship toward "up".
Quatd Look(const Vec3d& forward, const Vec3d& up)
{
    const Vec3d side = Vec3d{1.0, 0.0, 0.0}.Cross(forward);
    Quatd q = side.Length() > 1e-9 ? Quatd::FromAxisAngle(side, std::acos(std::clamp(forward.x, -1.0, 1.0)))
                                   : (forward.x > 0.0 ? Quatd::Identity() : Quatd::FromAxisAngle({0.0, 0.0, 1.0}, kPi));
    const double roll = std::atan2(forward.Dot(q.Up().Cross(up)), q.Up().Dot(up));
    return (Quatd::FromAxisAngle(forward, roll) * q).Normalized();
}

// ---------------------------------------------------------------- star

enum class StarClass : uint8_t { RedDwarf, Orange, Yellow, White, BlueWhite };

// Colour of a glowing body: its place on the black-body curve (Kim et al. 2002), then linear sRGB.
Vec3d BlackBodyColor(double kelvin)
{
    const double k = 1000.0 / kelvin;
    const double x = kelvin < 4000.0 ? -0.2661239 * k * k * k - 0.2343589 * k * k + 0.8776956 * k + 0.179910
                                     : -3.0258469 * k * k * k + 2.1070379 * k * k + 0.2226347 * k + 0.240390;
    const double y = kelvin < 4000.0 ? -0.9549476 * x * x * x - 1.37418593 * x * x + 2.09137015 * x - 0.16748867
                                     : 3.0817580 * x * x * x - 5.87338670 * x * x + 3.75112997 * x - 0.37001483;
    const double bigX = x / y;
    const double bigZ = (1.0 - x - y) / y;
    Vec3d c{3.2406 * bigX - 1.5372 - 0.4986 * bigZ, -0.9689 * bigX + 1.8758 + 0.0415 * bigZ, 0.0557 * bigX - 0.2040 + 1.0570 * bigZ};
    c = {std::max(c.x, 0.0), std::max(c.y, 0.0), std::max(c.z, 0.0)};
    return c / std::max({c.x, c.y, c.z});
}

// ---------------------------------------------------------------- what a system is, before anything is placed

struct Traits
{
    StarClass starClass = StarClass::Yellow;
    StarLight star{};
    WorldKind world = WorldKind::Ocean;
    bool bRings = true;
    double radiusMeters = 6.0e6;
};

Traits TraitsOf(uint64_t seed)
{
    Traits t;
    if (seed == HomeSystemSeed())
    {
        return t;
    }

    PCG32 dice = Dice(seed, StreamCategory::Star);
    // In the real galaxy three stars in four are red dwarfs. Here every kind is worth a visit.
    const double pick = dice.NextDouble01();
    const double warmth = dice.NextDouble01();
    double dim = 0.6;
    double bright = 1.5;
    if (pick < 0.25)      { t.starClass = StarClass::RedDwarf;  t.star.kelvin = 2850.0 + 650.0 * warmth;  bright = 1.0; }
    else if (pick < 0.47) { t.starClass = StarClass::Orange;    t.star.kelvin = 3800.0 + 1100.0 * warmth; bright = 1.25; }
    else if (pick < 0.67) { t.starClass = StarClass::Yellow;    t.star.kelvin = 5100.0 + 900.0 * warmth;  dim = 0.8; }
    else if (pick < 0.84) { t.starClass = StarClass::White;     t.star.kelvin = 6300.0 + 1200.0 * warmth; dim = 0.9; }
    else                  { t.starClass = StarClass::BlueWhite; t.star.kelvin = 8000.0 + 1400.0 * warmth; dim = 1.1; }
    t.star.brightness = dice.NextRangeDouble(dim, bright);
    t.star.color = BlackBodyColor(t.star.kelvin);
    // A cool surface shines weakly, so for the same light it has to fill more of the sky. This is why a
    // red dwarf is a great soft disc and a hot star a fierce point.
    const double cooler = kHomeKelvin / t.star.kelvin;
    t.star.discDegrees = std::clamp(kHomeDiscDegrees * std::sqrt(t.star.brightness) * cooler * cooler, 0.25, 2.2);

    dice = Dice(seed, StreamCategory::Planet);
    //                              Ocean RedGarden Rust  Ice   Gas   Moon
    constexpr double kCool[6] =    {0.10, 0.24,     0.17, 0.21, 0.17, 0.11};
    constexpr double kMild[6] =    {0.22, 0.13,     0.17, 0.13, 0.20, 0.15};
    constexpr double kHot[6] =     {0.13, 0.08,     0.26, 0.12, 0.25, 0.16};
    const double* odds = t.starClass <= StarClass::Orange ? kCool : t.starClass == StarClass::Yellow ? kMild : kHot;
    double left = dice.NextDouble01();
    int32_t kind = 0;
    while (kind < kWorldKindCount - 1 && left >= odds[kind])
    {
        left -= odds[kind];
        ++kind;
    }
    t.world = static_cast<WorldKind>(kind);
    const double size = dice.NextDouble01();
    const double ring = dice.NextDouble01();
    switch (t.world)
    {
    case WorldKind::GasGiant:
        t.radiusMeters = 35.0e6 + 35.0e6 * size;
        t.bRings = ring < 0.75;
        break;
    case WorldKind::Moon:
        t.radiusMeters = 1.2e6 + 1.4e6 * size;
        t.bRings = false;
        break;
    default:
        t.radiusMeters = 4.0e6 + 3.5e6 * size;
        t.bRings = ring < 0.45;
        break;
    }
    return t;
}

// Heights where the air begins, burns and kills. The air is drawn in proportion to the planet, so
// these follow its size: at the home planet they come to 120, 75 and 35 km.
void SetHeights(PlanetSpec& planet, WorldKind world)
{
    const double r = planet.radiusMeters;
    planet.bAir = world != WorldKind::Moon;
    auto set = [&planet](double top, double burn, double loss) {
        planet.airTopMeters = top;
        planet.burnMeters = burn;
        planet.lossMeters = loss;
    };
    switch (world)
    {
    case WorldKind::GasGiant: set(r * 0.018, r * 0.012, r * 0.007); break;
    case WorldKind::Rust:     set(r * 0.014, r * 0.0075, r * 0.003); break; // thin air
    case WorldKind::Ice:      set(r * 0.017, r * 0.010, r * 0.0045); break;
    case WorldKind::Moon:     set(1500.0, 800.0, 500.0); break;             // none: only the ground kills
    default:                  set(r * 0.020, r * 0.0125, r * 0.035 / 6.0); break;
    }
}

// ---------------------------------------------------------------- names

std::string NameOf(uint64_t seed)
{
    static constexpr const char* kSoftHeads[] = {"Cal", "Mar", "Ser", "Tal", "Ver", "Lor", "Bel", "Nev", "Hal", "Ther", "Cor", "Dar", "Fen", "Mer", "Ael", "Vesp"};
    static constexpr const char* kSoftTails[] = {"ith", "enne", "ova", "aris", "une", "essa", "adra", "iel", "orin", "ume", "eth", "onde", "avel", "ima"};
    static constexpr const char* kHardHeads[] = {"Bryn", "Hald", "Skarn", "Torv", "Grim", "Eld", "Varn", "Hest", "Kold", "Drav", "Stav", "Runn", "Brand", "Tarn"};
    static constexpr const char* kHardTails[] = {"ar", "is", "enna", "vik", "holt", "und", "ane", "os", "ir", "ey", "ora", "un"};
    static constexpr const char* kOpenHeads[] = {"Ilo", "Oru", "Tenu", "Aya", "Umi", "Rei", "Nalu", "Eyo", "Sira", "Kelu", "Olu", "Vaya", "Mako", "Tiva"};
    static constexpr const char* kOpenTails[] = {"ra", "no", "vea", "tau", "len", "ri", "kea", "dara", "than", "me", "sen", "via"};

    PCG32 dice = Dice(seed, StreamCategory::Name);
    auto pick = [&dice](const auto& list) { return std::string(list[dice.NextRangeInt(0, static_cast<int32_t>(std::size(list)) - 1)]); };
    const double family = dice.NextDouble01();
    std::string name = family < 0.4 ? pick(kSoftHeads) : family < 0.7 ? pick(kHardHeads) : pick(kOpenHeads);
    name += family < 0.4 ? pick(kSoftTails) : family < 0.7 ? pick(kHardTails) : pick(kOpenTails);
    return name + "-" + std::to_string(dice.NextRangeInt(102, 987));
}

// ---------------------------------------------------------------- layout

// Flies the first minutes in big steps: hands off, or nose ahead at full throttle with the assist
// that StepBody gives. True when nobody meets the rocks or comes near the Plumb that way.
bool PathIsSafe(const SiteConfig& site, bool bThrottle)
{
    const Vec3d nose = site.playerStartOrientation.Forward();
    const HandlingSpec ship;
    const double keepOut = site.plumb.tideDamageRadiusMeters * 1.6;
    const Vec3d cluster = site.playerStart + kClusterOffset;
    // PlaceRocks leaves the coasting line free for 45 seconds.
    const double rocksFrom = bThrottle ? 0.0 : 42.0;
    const double until = bThrottle ? 70.0 : 100.0;
    constexpr double dt = 0.1;
    Vec3d p = site.playerStart;
    Vec3d v = site.playerStartVelocity;
    for (double t = 0.0; t < until; t += dt)
    {
        Vec3d push = site.plumb.AccelerationAt(p);
        if (bThrottle)
        {
            const double along = v.Dot(nose);
            Vec3d drift = (v - nose * along) * (-1.0 / 0.8);
            const double wanted = drift.Length();
            if (wanted > ship.sideAccelMps2) { drift *= ship.sideAccelMps2 / wanted; }
            push += drift + nose * (along < ship.assistSpeedLimitMps ? ship.mainAccelMps2 : 0.0);
        }
        v += push * dt;
        p += v * dt;
        const Vec3d out = p - site.plumb.positionMeters;
        if (out.Length() < keepOut)
        {
            return false;
        }
        if (t < rocksFrom)
        {
            continue;
        }
        const double flat = std::hypot(out.x, out.y);
        if (site.ringRocks > 0 && std::abs(out.z) < kRingHalfHeight && flat > kRingInnerMeters && flat < kRingOuterMeters)
        {
            return false;
        }
        const Vec3d in = p - cluster;
        if (site.clusterRocks > 0 && std::abs(in.x) < kClusterReach.x && std::abs(in.y) < kClusterReach.y && std::abs(in.z) < kClusterReach.z)
        {
            return false;
        }
    }
    return true;
}

// One throw of the dice. False when the picture or the way in is not good enough. The wishes that
// only make it prettier are dropped after a while.
bool TryLayout(PCG32& dice, StarSystem& system, bool bPretty)
{
    SiteConfig& site = system.site;
    const Vec3d up{0.0, 0.0, 1.0};

    // The planet. Its rings are seen from 10 to 28 degrees above or below their plane.
    const double fill = dice.NextRangeDouble(system.world == WorldKind::GasGiant ? 54.0 : 48.0, system.world == WorldKind::Moon ? 63.0 : 70.0);
    const double around = dice.NextRangeDouble(0.0, kTwoPi);
    double tilt = 0.0;
    if (system.bRings)
    {
        // Two statements: which of two rolls inside one expression comes first is up to the compiler.
        const double side = dice.NextBool(0.5) ? 1.0 : -1.0;
        tilt = side * dice.NextRangeDouble(0.174, 0.47);
    }
    else
    {
        tilt = dice.NextRangeDouble(-0.5, 0.5);
    }
    const double flat = std::sqrt(1.0 - tilt * tilt);
    const Vec3d planet{flat * std::cos(around), flat * std::sin(around), tilt};
    site.planet.centreMeters = planet * (site.planet.radiusMeters / std::sin(fill * 0.5 * kDegree));

    // The sun: behind or beside the watcher, so more than half of the disc is lit but it keeps a shadow side.
    system.toSun = RandomDirection(dice);
    const double facing = system.toSun.Dot(planet);
    if (facing > -0.06 || facing < -0.88)
    {
        return false;
    }
    if (system.bRings && (system.toSun.z * tilt > 0.0 || std::abs(system.toSun.z) < 0.17))
    {
        return false; // the watcher sees the bright side of the rings, never the unlit one
    }

    // The start: on a circle around the Plumb, far enough that its pull is gentle.
    const double nearest = std::max(8000.0, std::sqrt(site.plumb.muM3PerS2 / 7.5));
    const double radius = dice.NextRangeDouble(nearest, 11000.0);
    const double startAround = dice.NextRangeDouble(0.0, kTwoPi);
    const double startUp = dice.NextRangeDouble(-12.0, 12.0) * kDegree;
    const Vec3d out{std::cos(startAround) * std::cos(startUp), std::sin(startAround) * std::cos(startUp), std::sin(startUp)};
    site.playerStart = site.plumb.positionMeters + out * radius;
    const Vec3d nose = (site.planet.centreMeters - site.playerStart).Normalized();
    const double toPlumb = std::acos(std::clamp(-nose.Dot(out), -1.0, 1.0)) / kDegree;
    if (toPlumb < 34.0 || toPlumb > (bPretty ? 54.0 : 100.0))
    {
        return false; // never at the Plumb, but best with it in view
    }
    if (system.toSun.Dot(-out) > std::cos(22.0 * kDegree))
    {
        return false; // the sun does not hang behind the Plumb
    }

    const Vec3d along = up.Cross(out).Normalized() * (dice.NextBool(0.5) ? 1.0 : -1.0);
    const Vec3d lift = out.Cross(along).Normalized();
    const double slant = dice.NextRangeDouble(-15.0, 15.0) * kDegree;
    const double share = dice.NextRangeDouble(0.8, 1.02); // of the speed for a full circle
    site.playerStartVelocity = (along * std::cos(slant) + lift * std::sin(slant)) * (share * std::sqrt(site.plumb.muM3PerS2 / radius));

    const double roll = dice.NextRangeDouble(-18.0, 18.0) * kDegree;
    site.playerStartOrientation = (Quatd::FromAxisAngle(nose, roll) * Look(nose, up)).Normalized();
    return PathIsSafe(site, false) && PathIsSafe(site, true);
}

// ---------------------------------------------------------------- neighbours

double DegreesBetween(const Vec3d& a, const Vec3d& b) { return std::acos(std::clamp(a.Dot(b), -1.0, 1.0)) / kDegree; }

// How different two stars look, in steps of roughly one class.
double StarContrast(const Traits& a, const Traits& b) { return std::abs(std::log(a.star.kelvin / b.star.kelvin)) / 0.25; }

uint64_t CandidateSeed(uint64_t seed, uint64_t slot, uint64_t k)
{
    return DeriveSeed(seed, EntityKind::StarSystem, slot * 4096 + k, kCurrentGenerationVersion, StreamCategory::GalaxyLayout);
}

// The first journey should impress: a ringed giant, then a dry or frozen world under a very different
// star, then a bare moon or a red garden.
std::array<uint64_t, 3> HomeWays()
{
    const uint64_t home = HomeSystemSeed();
    const Traits homeTraits = TraitsOf(home);
    std::array<uint64_t, 3> ways{};
    std::array<Traits, 3> chosen{};
    for (uint64_t slot = 0; slot < ways.size(); ++slot)
    {
        double best = -1e30;
        for (uint64_t k = 0; k < kCandidates; ++k)
        {
            const uint64_t seed = CandidateSeed(home, slot, k);
            const Traits t = TraitsOf(seed);
            double score = 0.0;
            if (slot == 0)
            {
                if (t.world != WorldKind::GasGiant || !t.bRings) { continue; }
                // Large in the sky, its rings well open, and a low sun that leaves a long shadow on it.
                const StarSystem s = MakeStarSystem(seed);
                const Vec3d centre = s.site.planet.centreMeters;
                const double distance = centre.Length();
                score = 10.0 * t.radiusMeters / distance - 5.0 * std::abs(std::abs(centre.z) / distance - 0.33)
                    - 2.0 * std::abs(s.toSun.Dot(centre / distance) + 0.45) + std::min(2.0, StarContrast(t, homeTraits)) * 0.4
                    + 1.5 * std::min(1.0, t.star.brightness);
            }
            else if (slot == 1)
            {
                if (t.world != WorldKind::Rust && t.world != WorldKind::Ice) { continue; }
                score = std::min(StarContrast(t, homeTraits), StarContrast(t, chosen[0]));
            }
            else
            {
                if (t.world != WorldKind::Moon && t.world != WorldKind::RedGarden) { continue; }
                score = std::min({StarContrast(t, homeTraits), StarContrast(t, chosen[0]), StarContrast(t, chosen[1])});
            }
            if (score > best)
            {
                best = score;
                ways[slot] = seed;
                chosen[slot] = t;
            }
        }
    }
    return ways;
}

// The three that belong to a system, whoever asks: all different worlds, and none like its own.
std::array<uint64_t, 3> OwnWays(uint64_t seed)
{
    if (seed == HomeSystemSeed())
    {
        return HomeWays();
    }
    std::array<uint64_t, 3> ways{};
    std::array<Traits, 4> taken{};
    taken[3] = TraitsOf(seed);
    for (uint64_t slot = 0; slot < ways.size(); ++slot)
    {
        for (uint64_t k = 0; k < 4096; ++k)
        {
            const uint64_t candidate = CandidateSeed(seed, slot, k);
            const Traits t = TraitsOf(candidate);
            bool bFits = candidate != seed && candidate != 0 && candidate != HomeSystemSeed() && t.world != taken[3].world;
            for (uint64_t other = 0; other < slot; ++other)
            {
                // Different worlds always, different stars if that can be had soon.
                bFits = bFits && candidate != ways[other] && t.world != taken[other].world && (k > kCandidates || t.starClass != taken[other].starClass);
            }
            if (bFits)
            {
                ways[slot] = candidate;
                taken[slot] = t;
                break;
            }
        }
    }
    return ways;
}

// How far inside all the rules this direction is, in degrees. Negative: it breaks one.
double DirectionMargin(const StarSystem& system, const Vec3d& direction, const StarNeighbour* placed, size_t count)
{
    const SiteConfig& site = system.site;
    const Vec3d centre = site.planet.centreMeters - site.playerStart;
    const double distance = centre.Length();
    const double disc = std::asin(std::min(1.0, site.planet.radiusMeters / distance)) / kDegree;
    double margin = DegreesBetween(direction, centre / distance) - disc - kClearDegrees;
    margin = std::min(margin, DegreesBetween(direction, system.toSun.Normalized()) - kClearDegrees);
    margin = std::min(margin, DegreesBetween(direction, (site.plumb.positionMeters - site.playerStart).Normalized()) - kClearDegrees);
    for (size_t i = 0; i < count; ++i)
    {
        margin = std::min(margin, DegreesBetween(direction, placed[i].direction) - kApartDegrees);
    }
    if (system.bRings && std::abs(direction.z) > 1e-6)
    {
        const double reach = centre.z / direction.z;
        const double radii = (direction * reach - centre).Length() / site.planet.radiusMeters;
        if (reach > 0.0 && radii > kRingsInnerRadii && radii < kRingsOuterRadii)
        {
            margin = std::min(margin, -5.0); // dimmed behind the rings
        }
    }
    return margin;
}

// Fills in everything about the star "way", clear of the count stars already placed.
StarNeighbour PlaceStar(const StarSystem& system, uint64_t way, const StarNeighbour* placed, size_t count)
{
    StarNeighbour out;
    out.seed = way;
    out.color = TraitsOf(way).star.color;

    const Vec3d nose = system.site.playerStartOrientation.Forward();
    PCG32 dice = Dice(system.seed, StreamCategory::SectorDensity, way);
    double best = -1e30;
    for (int32_t i = 0; i < 6000 && best <= 0.0; ++i)
    {
        const Vec3d direction = RandomDirection(dice);
        if (count == 0 && i < 600 && DegreesBetween(direction, nose) > 80.0)
        {
            continue; // the first one should be easy to find from the seat
        }
        const double margin = DirectionMargin(system, direction, placed, count);
        if (margin > best)
        {
            best = margin;
            out.direction = direction;
        }
    }

    // The way there is as long as the way back.
    dice = Dice(std::min(system.seed, way), StreamCategory::GalaxyLayout, std::max(system.seed, way));
    out.lightYears = 2.0 + 12.0 * std::pow(dice.NextDouble01(), 1.3);
    return out;
}
} // namespace

uint64_t HomeSystemSeed() { return kDebugUniverseSeed; }

StarSystem MakeStarSystem(uint64_t seed)
{
    StarSystem system;
    system.seed = seed;
    if (seed == HomeSystemSeed())
    {
        system.name = "Dorvi-293";
        system.worldSeed = seed ^ 0x51ull;
        system.site.playerStartOrientation = Quatd{0.9270, 0.0614, 0.1743, -0.3265}.Normalized();
        return system;
    }

    const Traits traits = TraitsOf(seed);
    system.name = NameOf(seed);
    system.star = traits.star;
    system.world = traits.world;
    system.bRings = traits.bRings;
    system.worldSeed = DeriveSeed(seed, EntityKind::Planet, 0, kCurrentGenerationVersion, StreamCategory::Surface);

    SiteConfig& site = system.site;
    site.planet.radiusMeters = traits.radiusMeters;
    SetHeights(site.planet, traits.world);

    PCG32 dice = Dice(seed, StreamCategory::Anomaly);
    site.plumb.muM3PerS2 = 2.0e8 * std::pow(6.5e8 / 2.0e8, dice.NextDouble01());
    // The danger begins at the same pull everywhere, so a stronger Plumb reaches further.
    const double reach = std::sqrt(site.plumb.muM3PerS2 / kHomeMu);
    site.plumb.tideDamageRadiusMeters = kHomeTideMeters * reach;
    site.plumb.lossRadiusMeters = kHomeLossMeters * reach;

    dice = Dice(seed, StreamCategory::Asteroid);
    site.seed = dice.NextUInt32() | 1u;
    const double rocky = dice.NextDouble01();
    const double ring = dice.NextDouble01();
    const double cluster = dice.NextDouble01();
    const double least = rocky < 0.22 ? 0.0 : rocky < 0.68 ? 0.3 : 0.75;  // nearly empty, ordinary, dense
    const double most = rocky < 0.22 ? 0.12 : rocky < 0.68 ? 0.75 : 1.0;
    site.ringRocks = static_cast<int32_t>(std::lround(330.0 * (least + (most - least) * ring)));
    site.clusterRocks = static_cast<int32_t>(std::lround(120.0 * (least + (most - least) * cluster)));

    dice = Dice(seed, StreamCategory::OrbitalLayout);
    for (int32_t i = 0; i < 20000; ++i)
    {
        if (TryLayout(dice, system, i < 4000))
        {
            break;
        }
    }
    return system;
}

std::array<StarNeighbour, 3> NeighboursOf(uint64_t seed, uint64_t cameFrom)
{
    // The system's own three stand in the same places on every visit, whoever asks.
    const StarSystem system = MakeStarSystem(seed);
    const std::array<uint64_t, 3> ways = OwnWays(seed);
    std::array<StarNeighbour, 3> own;
    for (size_t i = 0; i < own.size(); ++i)
    {
        own[i] = PlaceStar(system, ways[i], own.data(), i);
    }
    if (cameFrom == 0 || cameFrom == seed)
    {
        return own;
    }

    std::array<StarNeighbour, 3> out;
    const auto known = std::find(ways.begin(), ways.end(), cameFrom);
    const WorldKind cameKind = TraitsOf(cameFrom).world;
    size_t count = 1;
    for (size_t i = 0; i < own.size(); ++i)
    {
        // At most one of its own shares a kind with where you came from, so two always remain.
        const bool bSkip = known != ways.end() ? ways[i] == cameFrom : TraitsOf(ways[i]).world == cameKind;
        if (!bSkip && count < out.size())
        {
            out[count++] = own[i];
        }
    }
    out[0] = known != ways.end() ? own[static_cast<size_t>(known - ways.begin())] : PlaceStar(system, cameFrom, &out[1], 2);
    return out;
}

} // namespace SpacewarCore
