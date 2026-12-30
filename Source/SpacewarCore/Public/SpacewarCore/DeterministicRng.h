// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include "SpacewarCore/CoreTypes.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace SpacewarCore
{

// Stable 64-bit mixer (SplitMix64 by Sebastiano Vigna). Identical across all
// compilers, standard libraries, and platforms.
SPACEWARCORE_API uint64_t SplitMix64(uint64_t x);

// Deterministically derive a child seed without depending on generation order
// or unrelated random streams.
SPACEWARCORE_API uint64_t DeriveSeed(
    uint64_t parentSeed,
    EntityKind kind,
    uint64_t childId,
    uint32_t genVersion,
    StreamCategory stream);

// Explicit FNV-1a 64-bit checksum builder for determinism verification.
class SPACEWARCORE_API Fnv1a64
{
public:
    Fnv1a64() = default;

    void UpdateBytes(const void* data, size_t size);
    void UpdateUInt32(uint32_t v);
    void UpdateUInt64(uint64_t v);
    void UpdateInt32(int32_t v);
    void UpdateBool(bool v);
    void UpdateDouble(double v);
    void UpdateString(std::string_view s);

    uint64_t Digest() const { return hash_; }

private:
    uint64_t hash_ = 14695981039346656037ULL;
};

// Explicit PCG32 (pcg32_random_r) pseudorandom number generator.
// Never delegates to std::uniform_* or std::normal_distribution.
class SPACEWARCORE_API PCG32
{
public:
    PCG32() : state_(0x853c49e6748fea9bULL), inc_(0xda3e39cb94b95bdbULL) {}
    explicit PCG32(uint64_t initState, uint64_t initSeq = 54ULL);

    void Seed(uint64_t initState, uint64_t initSeq = 54ULL);

    uint32_t NextUInt32();
    uint64_t NextUInt64();
    // Uniform double in [0, 1) using 53 bits of entropy.
    double NextDouble01();
    double NextRangeDouble(double minVal, double maxVal);
    int32_t NextRangeInt(int32_t minInclusive, int32_t maxInclusive);
    bool NextBool(double probability);
    // Deterministic Box-Muller evaluated sequentially in local statements.
    double NextGaussian(double mean, double stddev);

    uint64_t GetState() const { return state_; }
    uint64_t GetIncrement() const { return inc_; }

private:
    uint64_t state_;
    uint64_t inc_;
};

} // namespace SpacewarCore
