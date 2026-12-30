// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "SpacewarCore/DeterministicRng.h"

#include <cmath>
#include <cstring>
#include <sstream>

namespace SpacewarCore
{

uint64_t SplitMix64(uint64_t x)
{
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27U)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31U);
}

uint64_t DeriveSeed(
    uint64_t parentSeed,
    EntityKind kind,
    uint64_t childId,
    uint32_t genVersion,
    StreamCategory stream)
{
    uint64_t h = SplitMix64(parentSeed ^ 0x6a09e667f3bcc908ULL);
    h = SplitMix64(h ^ (static_cast<uint64_t>(kind) * 0x9e3779b97f4a7c15ULL));
    h = SplitMix64(h ^ childId);
    h = SplitMix64(h ^ (static_cast<uint64_t>(genVersion) * 0x517cc1b727220a95ULL));
    h = SplitMix64(h ^ (static_cast<uint64_t>(stream) * 0x94d049bb133111ebULL));
    return h;
}

uint64_t EntityUID::StableHash64() const
{
    uint64_t h = SplitMix64(universeSeed);
    h = SplitMix64(h ^ static_cast<uint64_t>(generationVersion));
    h = SplitMix64(h ^ (static_cast<uint64_t>(kind) << 32U));
    h = SplitMix64(h ^ galaxyId);
    h = SplitMix64(h ^ sectorId);
    h = SplitMix64(h ^ systemId);
    h = SplitMix64(h ^ localEntityId);
    return h;
}

std::string EntityUID::ToKeyString() const
{
    std::ostringstream oss;
    oss << std::hex
        << universeSeed << ':'
        << std::dec << generationVersion << ':'
        << static_cast<uint32_t>(kind) << ':'
        << std::hex << galaxyId << ':'
        << sectorId << ':'
        << systemId << ':'
        << localEntityId;
    return oss.str();
}

void Fnv1a64::UpdateBytes(const void* data, size_t size)
{
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i)
    {
        hash_ ^= static_cast<uint64_t>(bytes[i]);
        hash_ *= 1099511628211ULL;
    }
}

void Fnv1a64::UpdateUInt32(uint32_t v)
{
    uint8_t buf[4];
    buf[0] = static_cast<uint8_t>(v & 0xFFU);
    buf[1] = static_cast<uint8_t>((v >> 8U) & 0xFFU);
    buf[2] = static_cast<uint8_t>((v >> 16U) & 0xFFU);
    buf[3] = static_cast<uint8_t>((v >> 24U) & 0xFFU);
    UpdateBytes(buf, sizeof(buf));
}

void Fnv1a64::UpdateUInt64(uint64_t v)
{
    uint8_t buf[8];
    for (uint32_t i = 0; i < 8; ++i)
    {
        buf[i] = static_cast<uint8_t>((v >> (i * 8U)) & 0xFFU);
    }
    UpdateBytes(buf, sizeof(buf));
}

void Fnv1a64::UpdateInt32(int32_t v)
{
    UpdateUInt32(static_cast<uint32_t>(v));
}

void Fnv1a64::UpdateBool(bool v)
{
    const uint8_t byte = v ? 1U : 0U;
    UpdateBytes(&byte, 1);
}

void Fnv1a64::UpdateDouble(double v)
{
    // Normalize -0.0 to +0.0 so bitwise digest stays canonical.
    if (v == 0.0)
    {
        v = 0.0;
    }
    uint64_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    UpdateUInt64(bits);
}

void Fnv1a64::UpdateString(std::string_view s)
{
    UpdateUInt64(static_cast<uint64_t>(s.size()));
    if (!s.empty())
    {
        UpdateBytes(s.data(), s.size());
    }
}

PCG32::PCG32(uint64_t initState, uint64_t initSeq)
{
    Seed(initState, initSeq);
}

void PCG32::Seed(uint64_t initState, uint64_t initSeq)
{
    state_ = 0U;
    inc_ = (initSeq << 1U) | 1U;
    (void)NextUInt32();
    state_ += initState;
    (void)NextUInt32();
}

uint32_t PCG32::NextUInt32()
{
    const uint64_t oldstate = state_;
    state_ = oldstate * 6364136223846793005ULL + inc_;
    const uint32_t xorshifted = static_cast<uint32_t>(((oldstate >> 18U) ^ oldstate) >> 27U);
    const uint32_t rot = static_cast<uint32_t>(oldstate >> 59U);
    return (xorshifted >> rot) | (xorshifted << ((~rot + 1U) & 31U));
}

uint64_t PCG32::NextUInt64()
{
    const uint64_t hi = static_cast<uint64_t>(NextUInt32());
    const uint64_t lo = static_cast<uint64_t>(NextUInt32());
    return (hi << 32U) | lo;
}

double PCG32::NextDouble01()
{
    // Shift top 53 bits for exact IEEE-754 double mantissa spacing.
    const uint64_t r = NextUInt64() >> 11U;
    return static_cast<double>(r) * (1.0 / 9007199254740992.0);
}

double PCG32::NextRangeDouble(double minVal, double maxVal)
{
    return minVal + (maxVal - minVal) * NextDouble01();
}

int32_t PCG32::NextRangeInt(int32_t minInclusive, int32_t maxInclusive)
{
    if (maxInclusive <= minInclusive)
    {
        return minInclusive;
    }
    const uint64_t span = static_cast<uint64_t>(static_cast<int64_t>(maxInclusive) - static_cast<int64_t>(minInclusive)) + 1ULL;
    const uint64_t threshold = (0ULL - span) % span;
    while (true)
    {
        const uint64_t r = NextUInt64();
        if (r >= threshold)
        {
            return static_cast<int32_t>(static_cast<int64_t>(minInclusive) + static_cast<int64_t>(r % span));
        }
    }
}

bool PCG32::NextBool(double probability)
{
    if (probability <= 0.0)
    {
        return false;
    }
    if (probability >= 1.0)
    {
        return true;
    }
    return NextDouble01() < probability;
}

double PCG32::NextGaussian(double mean, double stddev)
{
    // Evaluate uniforms sequentially to guarantee identical draw order on every compiler.
    double u1 = NextDouble01();
    const double u2 = NextDouble01();
    if (u1 < 1e-12)
    {
        u1 = 1e-12;
    }
    const double mag = std::sqrt(-2.0 * std::log(u1));
    const double z0 = mag * std::cos(kTwoPi * u2);
    return mean + z0 * stddev;
}

} // namespace SpacewarCore
