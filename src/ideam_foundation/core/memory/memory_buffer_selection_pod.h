#pragma once

#include "memory_common.h"
#include <algorithm>
#include <bit>
#include <cstdint>

namespace ideam::core {

/**
 * SelectionMode
 * Defines the mathematical interpretation of the selection data.
 */
enum class SelectionMode : uint8_t {
    SPARSE, // Data is an array of int64_t indices (element_count)
    DENSE,  // Data is a bitmask (capacity / 64 words)
    RANGE   // Data is a contiguous slice [start_index, element_count]
};

/**
 * MemoryBufferSelectionPOD
 * A synthesized DOD handle. Represents a filtered subset of a MemoryBuffer.
 * Designed for SIMD-aligned bitset collision and Reactive Graph propagation.
 * Fixed at exactly 96 bytes to ensure parent Grants align to CPU cache lines.
 */
struct MemoryBufferSelectionPOD {
    // --- 8-Byte Alignment Block (Pointers & 64-bit Ints) ---
    // Total: 88 bytes. Grouped to prevent internal structure fragmentation.
    uint64_t buffer_version = 0;     // Snapshot of BufferPOD.version
    uint64_t manager_version = 0;    // Snapshot of Manager.version (detects rebases)
    uint64_t selection_version = 0;  // Self-version for downstream memoization

    int64_t element_count = 0; // Number of items selected
    int64_t capacity = 0;      // Range of the target buffer (max index)
    int64_t start_index = 0;   // Used primarily for RANGE mode

    // --- Data Pointers (Points to Manager-controlled memory) ---
    // These pointers are volatile; validity is tied to manager_version.
    union {
        void* raw_data;
        int64_t* indices;   // Valid if mode == SPARSE
        uint64_t* bitset;   // Valid if mode == DENSE (SIMD padded)
    } data = {nullptr};

    // --- Metadata SoA (Parallel Streams) ---
    // All pointers are 8 bytes on x64; grouping them maintains cache locality.
    int64_t* partition_ids  = nullptr;
    uint32_t* group_masks   = nullptr;
    //uint32_t* version_tags  = nullptr;
    uint8_t* lod_levels     = nullptr;
    uint64_t* unclaimed_mask = nullptr; // Availability Mask (Anti-Grant Bitset)

    // --- 4-Byte Alignment Block ---
    // Total: 4 bytes.
    uint32_t target_buffer_id = 0;   // The buffer this selection targets

    // --- 1-Byte Alignment Block ---
    // Total: 2 bytes. 
    SelectionMode mode = SelectionMode::SPARSE;
    BufferAlignmentMode alignment = BufferAlignmentMode::STD430;

    // --- Explicit Tail Padding ---
    // Replaces 2 bytes of implicit compiler padding to cap the struct at exactly 96 bytes.
    uint8_t reserved_padding[2] = {0};

    /**
     * is_selected
     * Critical path logic for View-based filtering.
     */
    [[nodiscard]] inline bool is_selected(int64_t p_index) const {
        if (p_index < 0 || p_index >= capacity) return false;

        switch (mode) {
            case SelectionMode::DENSE: {
                return (data.bitset[p_index >> 6] & (1ULL << (p_index & 63))) != 0;
            }
            case SelectionMode::RANGE: {
                return p_index >= start_index && p_index < (start_index + element_count);
            }
            case SelectionMode::SPARSE: {
                // O(N) search: Not recommended for hot-path 'is_selected' checks.
                // Use a SparseSetView for linear iteration instead.
                return false; 
            }
        }
        return false;
    }

    /**
     * for_each_selected
     * Hoists SelectionMode dispatch outside hot loops for predictable SIMD auto-vectorization:
     *   - RANGE:  Invokes p_range_fn(start, count) once over a contiguous slice.
     *   - DENSE:  Iterates 64-bit bitset words; full words (~0ULL) take the contiguous 64-element
     *             SIMD fast path via p_range_fn(base, 64), while partial words skip inactive bits
     *             branchlessly via std::countr_zero(word) and invoke p_scalar_fn(index).
     *   - SPARSE: Iterates indices[] and invokes p_scalar_fn(index) for in-bounds entries.
     */
    template <typename FnRange, typename FnScalar>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline void for_each_selected(int64_t p_max_elements, FnRange&& p_range_fn, FnScalar&& p_scalar_fn) const noexcept {
        if (p_max_elements <= 0) return;

        switch (mode) {
            case SelectionMode::RANGE: {
                const int64_t start = std::max<int64_t>(0, start_index);
                const int64_t end   = std::min<int64_t>(start + element_count, p_max_elements);
                if (end > start) {
                    p_range_fn(start, end - start);
                }
                break;
            }
            case SelectionMode::DENSE: {
                if (!data.bitset) return;
                const uint64_t* IDEAM_RESTRICT bitset = data.bitset;
                const int64_t limit = std::min<int64_t>(capacity, p_max_elements);
                if (limit <= 0) return;

                const int64_t full_words = limit >> 6;
                for (int64_t w = 0; w < full_words; ++w) {
                    uint64_t word = bitset[w];
                    if (word == 0ULL) continue;

                    const int64_t base = w << 6;
                    if (word == ~0ULL) {
                        // All 64 elements active -> contiguous SIMD fast path
                        p_range_fn(base, 64);
                    } else {
                        while (word != 0ULL) {
                            const uint32_t bit = static_cast<uint32_t>(std::countr_zero(word));
                            p_scalar_fn(base + static_cast<int64_t>(bit));
                            word &= (word - 1ULL);
                        }
                    }
                }

                const int64_t rem = limit & 63;
                if (rem > 0) {
                    const int64_t base = full_words << 6;
                    uint64_t word = bitset[full_words] & ((1ULL << rem) - 1ULL);
                    while (word != 0ULL) {
                        const uint32_t bit = static_cast<uint32_t>(std::countr_zero(word));
                        p_scalar_fn(base + static_cast<int64_t>(bit));
                        word &= (word - 1ULL);
                    }
                }
                break;
            }
            case SelectionMode::SPARSE: {
                if (!data.indices) return;
                const int64_t* IDEAM_RESTRICT indices = data.indices;
                for (int64_t i = 0; i < element_count; ++i) {
                    const int64_t idx = indices[i];
                    if (idx >= 0 && idx < p_max_elements) {
                        p_scalar_fn(idx);
                    }
                }
                break;
            }
        }
    }

    /**
     * is_valid
     * Verifies that the selection isn't logically or physically dangling.
     */
    [[nodiscard]] constexpr bool is_valid() const {
        return (mode == SelectionMode::RANGE || data.raw_data != nullptr) && target_buffer_id != 0;
    }
};

// Compile-Time Defenses: Lock the exact memory footprints
static_assert(sizeof(MemoryBufferSelectionPOD) % 8 == 0, "MemoryBufferSelectionPOD alignment violated!");
static_assert(sizeof(MemoryBufferSelectionPOD) == 96, "MemoryBufferSelectionPOD size altered from expected 104 bytes!");

} // namespace ideam::core
