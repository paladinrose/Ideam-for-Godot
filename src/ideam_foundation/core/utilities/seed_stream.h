#pragma once

/**
 * @file seed_stream.h
 * @brief Deterministic SplitMix64 PRNG POD for reproducible DOD sampling across all packs.
 *
 * Extracted from legacy `procgen_common.h` into `ideam_foundation/core/utilities` so
 * `ideam_narrative_ai` (`linguistics`), `ideam_worldgen` (`procedural_generation`, `wfc`,
 * `quantum_darwinism`), and `ideam_spatial` can share one deterministic RNG primitive
 * without circular domain dependencies.
 *
 * @note Alignment & Layout: 8-byte aligned, 8-byte trivially copyable POD suitable for
 *       embedding directly inside per-entity SoA/AoS DOD buffers.
 * @note Thread-safety: Each thread or task lane should hold its own `SeedStreamPOD`
 *       (derivable via `fork(lane_salt)`).
 */

#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Deterministic SplitMix64 pseudorandom number stream (8 bytes, `alignas(8)`).
 */
struct alignas(8) SeedStreamPOD {
    static constexpr uint64_t kDefaultSeed = 0x9E3779B97F4A7C15ULL;

    uint64_t state = kDefaultSeed; ///< Internal 64-bit SplitMix64 state word.

    /**
     * @brief Initializes a deterministic stream from `p_seed` (`0` is remapped to `kDefaultSeed`).
     * @param p_seed Initial 64-bit seed.
     */
    constexpr explicit SeedStreamPOD(uint64_t p_seed = kDefaultSeed) noexcept
        : state(p_seed != 0ULL ? p_seed : kDefaultSeed) {}

    /**
     * @brief Advances the stream and returns the next 64-bit unsigned integer.
     * @return Uniformly distributed 64-bit pseudorandom value.
     */
    [[nodiscard]] constexpr uint64_t next_u64() noexcept {
        uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    /**
     * @brief Advances the stream and returns the upper 32 bits as a `uint32_t`.
     * @return Uniformly distributed 32-bit pseudorandom value.
     */
    [[nodiscard]] constexpr uint32_t next_u32() noexcept {
        return static_cast<uint32_t>(next_u64() >> 32);
    }

    /**
     * @brief Advances the stream and returns a float in `[0.0f, 1.0f)`.
     * @return 24-bit mantissa uniform float in `[0.0f, 1.0f)`.
     */
    [[nodiscard]] constexpr float next_unit_float() noexcept {
        return static_cast<float>((next_u64() >> 40) * (1.0 / 16777216.0));
    }

    /**
     * @brief Advances the stream and returns a double in `[0.0, 1.0)`.
     * @return 53-bit mantissa uniform double in `[0.0, 1.0)`.
     */
    [[nodiscard]] constexpr double next_unit_double() noexcept {
        return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0);
    }

    /**
     * @brief Advances the stream and returns a float uniformly distributed in `[p_min, p_max)`.
     * @param p_min Lower bound (inclusive).
     * @param p_max Upper bound (exclusive).
     * @return Uniform float in `[p_min, p_max)`.
     */
    [[nodiscard]] constexpr float next_float_range(float p_min, float p_max) noexcept {
        return p_min + (p_max - p_min) * next_unit_float();
    }

    /**
     * @brief Advances the stream and returns an integer in `[0, p_bound)`.
     * @param p_bound Exclusive upper bound (returns `0u` when `p_bound <= 1u`).
     * @return Pseudorandom index in `[0, p_bound)`.
     */
    [[nodiscard]] constexpr uint32_t next_range_u32(uint32_t p_bound) noexcept {
        if (p_bound <= 1u) {
            return 0u;
        }
        return static_cast<uint32_t>(next_u64() % static_cast<uint64_t>(p_bound));
    }

    /**
     * @brief Derives an independent child stream for parallel WorkerThreadPool lanes without mutating `*this`.
     * @param p_salt Unique lane, chunk, or entity identifier.
     * @return Independently seeded `SeedStreamPOD`.
     */
    [[nodiscard]] constexpr SeedStreamPOD fork(uint64_t p_salt) const noexcept {
        SeedStreamPOD child(state ^ (p_salt * 0x9E3779B97F4A7C15ULL));
        (void)child.next_u64();
        return child;
    }
};

static_assert(sizeof(SeedStreamPOD) == 8, "SeedStreamPOD must be 8 bytes.");
static_assert(alignof(SeedStreamPOD) == 8, "SeedStreamPOD must be 8-byte aligned.");
static_assert(std::is_trivially_copyable_v<SeedStreamPOD>, "SeedStreamPOD must be trivially copyable.");

/// Legacy compatibility alias for procedural generation domains.
using ProcGenSeedStreamPOD = SeedStreamPOD;

} // namespace ideam::core
