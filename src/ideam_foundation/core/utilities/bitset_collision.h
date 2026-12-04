#pragma once

/**
 * @file bitset_collision.h
 * @brief SIMD-accelerated raw 64-bit word bitset operations for DOD memory masks.
 *
 * Replaces legacy `src/core/security/collision.h` as part of `ideam_foundation/core/utilities`.
 * All functions are header-only inline so downstream packs inline and auto-vectorize
 * across DLL boundaries with zero call overhead.
 *
 * @note Thread-safety: Stateless pure functions; safe to call concurrently from
 *       Godot WorkerThreadPool threads on disjoint target buffers.
 * @note Alignment: Uses unaligned SIMD loads/stores (`loadu`/`storeu` / `vld1q`) so
 *       arbitrary 8-byte-aligned `uint64_t*` spans work safely, while 64-byte-aligned
 *       DOD arena buffers run at full cache-line throughput.
 */

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

// --- Portable SIMD ISA Detection ---
#if defined(__AVX2__)
    #include <immintrin.h>
    #define IDEAM_BITSET_SIMD_AVX2 1
#elif defined(__SSE4_1__) || defined(__SSE2__) || defined(_M_AMD64) || defined(_M_IX86)
    #include <immintrin.h>
    #define IDEAM_BITSET_SIMD_SSE 1
#elif defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(_M_ARM64)
    #include <arm_neon.h>
    #define IDEAM_BITSET_SIMD_NEON 1
#endif

namespace ideam::core {

/**
 * @brief High-performance raw-word bitset utilities for DOD selection and occupancy masks.
 *
 * Operates directly on contiguous `uint64_t` word arrays without container indirection.
 */
struct CollisionUtils {
    /**
     * @brief Tests whether two bitsets share at least one set bit (`(a & b) != 0`).
     * @param p_a Pointer to first bitset word array (must be valid for `p_count` words when `p_count > 0`).
     * @param p_b Pointer to second bitset word array (must be valid for `p_count` words when `p_count > 0`).
     * @param p_count Number of 64-bit words to compare.
     * @return `true` if any bit is set in both `p_a` and `p_b`; otherwise `false`.
     */
    [[nodiscard]] static inline bool has_intersection(
            const uint64_t *p_a,
            const uint64_t *p_b,
            size_t p_count) noexcept {
        if (p_count == 0 || !p_a || !p_b) {
            return false;
        }

        size_t i = 0;

#if defined(IDEAM_BITSET_SIMD_AVX2)
        for (; i + 3 < p_count; i += 4) {
            const __m256i va = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&p_a[i]));
            const __m256i vb = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&p_b[i]));
            if (!_mm256_testz_si256(va, vb)) {
                return true;
            }
        }
#elif defined(IDEAM_BITSET_SIMD_SSE)
        for (; i + 1 < p_count; i += 2) {
            const __m128i va = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&p_a[i]));
            const __m128i vb = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&p_b[i]));
    #if defined(__SSE4_1__)
            if (!_mm_testz_si128(va, vb)) {
                return true;
            }
    #else
            const __m128i res  = _mm_and_si128(va, vb);
            const __m128i zero = _mm_setzero_si128();
            const __m128i cmp  = _mm_cmpeq_epi8(res, zero);
            if (static_cast<uint16_t>(_mm_movemask_epi8(cmp)) != 0xFFFFu) {
                return true;
            }
    #endif
        }
#elif defined(IDEAM_BITSET_SIMD_NEON)
        for (; i + 1 < p_count; i += 2) {
            const uint64x2_t va  = vld1q_u64(&p_a[i]);
            const uint64x2_t vb  = vld1q_u64(&p_b[i]);
            const uint64x2_t res = vandq_u64(va, vb);
            if ((vgetq_lane_u64(res, 0) | vgetq_lane_u64(res, 1)) != 0ULL) {
                return true;
            }
        }
#endif

        for (; i < p_count; ++i) {
            if ((p_a[i] & p_b[i]) != 0ULL) {
                return true;
            }
        }
        return false;
    }

    /**
     * @brief Computes in-place bitwise union (`r_target[i] |= p_source[i]`).
     * @param r_target Destination word array to mutate in place.
     * @param p_source Source word array to OR into `r_target`.
     * @param p_count Number of 64-bit words to process.
     */
    static inline void apply_union(
            uint64_t *r_target,
            const uint64_t *p_source,
            size_t p_count) noexcept {
        if (p_count == 0 || !r_target || !p_source) {
            return;
        }

        size_t i = 0;

#if defined(IDEAM_BITSET_SIMD_AVX2)
        for (; i + 3 < p_count; i += 4) {
            const __m256i vt = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&r_target[i]));
            const __m256i vs = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&p_source[i]));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(&r_target[i]), _mm256_or_si256(vt, vs));
        }
#elif defined(IDEAM_BITSET_SIMD_SSE)
        for (; i + 1 < p_count; i += 2) {
            const __m128i vt = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&r_target[i]));
            const __m128i vs = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&p_source[i]));
            _mm_storeu_si128(reinterpret_cast<__m128i *>(&r_target[i]), _mm_or_si128(vt, vs));
        }
#elif defined(IDEAM_BITSET_SIMD_NEON)
        for (; i + 1 < p_count; i += 2) {
            const uint64x2_t vt = vld1q_u64(&r_target[i]);
            const uint64x2_t vs = vld1q_u64(&p_source[i]);
            vst1q_u64(&r_target[i], vorrq_u64(vt, vs));
        }
#endif

        for (; i < p_count; ++i) {
            r_target[i] |= p_source[i];
        }
    }

    /**
     * @brief Computes in-place bitwise difference (`r_target[i] &= ~p_source[i]`).
     * @param r_target Destination word array to mutate in place.
     * @param p_source Mask of bits to clear from `r_target`.
     * @param p_count Number of 64-bit words to process.
     */
    static inline void apply_difference(
            uint64_t *r_target,
            const uint64_t *p_source,
            size_t p_count) noexcept {
        if (p_count == 0 || !r_target || !p_source) {
            return;
        }

        size_t i = 0;

#if defined(IDEAM_BITSET_SIMD_AVX2)
        for (; i + 3 < p_count; i += 4) {
            const __m256i vt = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&r_target[i]));
            const __m256i vs = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&p_source[i]));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(&r_target[i]), _mm256_andnot_si256(vs, vt));
        }
#elif defined(IDEAM_BITSET_SIMD_SSE)
        for (; i + 1 < p_count; i += 2) {
            const __m128i vt = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&r_target[i]));
            const __m128i vs = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&p_source[i]));
            _mm_storeu_si128(reinterpret_cast<__m128i *>(&r_target[i]), _mm_andnot_si128(vs, vt));
        }
#elif defined(IDEAM_BITSET_SIMD_NEON)
        for (; i + 1 < p_count; i += 2) {
            const uint64x2_t vt = vld1q_u64(&r_target[i]);
            const uint64x2_t vs = vld1q_u64(&p_source[i]);
            vst1q_u64(&r_target[i], vbicq_u64(vt, vs));
        }
#endif

        for (; i < p_count; ++i) {
            r_target[i] &= ~p_source[i];
        }
    }

    /**
     * @brief Writes the bitwise inverse of `p_source` into `r_target` (`r_target[i] = ~p_source[i]`).
     * @param r_target Destination word array.
     * @param p_source Source word array.
     * @param p_count Number of 64-bit words to invert.
     */
    static inline void copy_inverse(
            uint64_t *r_target,
            const uint64_t *p_source,
            size_t p_count) noexcept {
        if (p_count == 0 || !r_target || !p_source) {
            return;
        }

        size_t i = 0;

#if defined(IDEAM_BITSET_SIMD_AVX2)
        const __m256i ones = _mm256_set1_epi32(-1);
        for (; i + 3 < p_count; i += 4) {
            const __m256i vs = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(&p_source[i]));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(&r_target[i]), _mm256_andnot_si256(vs, ones));
        }
#elif defined(IDEAM_BITSET_SIMD_SSE)
        const __m128i ones = _mm_set1_epi32(-1);
        for (; i + 1 < p_count; i += 2) {
            const __m128i vs = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&p_source[i]));
            _mm_storeu_si128(reinterpret_cast<__m128i *>(&r_target[i]), _mm_andnot_si128(vs, ones));
        }
#elif defined(IDEAM_BITSET_SIMD_NEON)
        for (; i + 1 < p_count; i += 2) {
            const uint32x4_t vs = vreinterpretq_u32_u64(vld1q_u64(&p_source[i]));
            vst1q_u64(&r_target[i], vreinterpretq_u64_u32(vmvnq_u32(vs)));
        }
#endif

        for (; i < p_count; ++i) {
            r_target[i] = ~p_source[i];
        }
    }

    /**
     * @brief Sets all bits to 1 (`0xFF`) across `p_count` 64-bit words.
     * @param r_target Destination word array.
     * @param p_count Number of 64-bit words to fill.
     */
    static inline void fill_all(uint64_t *r_target, size_t p_count) noexcept {
        if (p_count == 0 || !r_target) {
            return;
        }
        std::memset(r_target, 0xFF, p_count * sizeof(uint64_t));
    }

    /**
     * @brief Clears all bits to 0 across `p_count` 64-bit words.
     * @param r_target Destination word array.
     * @param p_count Number of 64-bit words to zero.
     */
    static inline void clear_all(uint64_t *r_target, size_t p_count) noexcept {
        if (p_count == 0 || !r_target) {
            return;
        }
        std::memset(r_target, 0x00, p_count * sizeof(uint64_t));
    }

    /**
     * @brief Counts total set bits across `p_count` 64-bit words.
     * @param p_words Pointer to bitset word array.
     * @param p_count Number of 64-bit words to inspect.
     * @return Total number of 1-bits.
     */
    [[nodiscard]] static inline size_t popcount(const uint64_t *p_words, size_t p_count) noexcept {
        if (p_count == 0 || !p_words) {
            return 0;
        }
        size_t total = 0;
        for (size_t i = 0; i < p_count; ++i) {
            total += static_cast<size_t>(std::popcount(p_words[i]));
        }
        return total;
    }
};

} // namespace ideam::core
