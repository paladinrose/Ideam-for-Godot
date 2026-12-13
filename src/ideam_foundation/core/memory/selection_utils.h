#pragma once

#include "memory_buffer_selection_pod.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace ideam::core {

/**
 * SelectionUtils
 * Low-level, stateless bit manipulation and synchronization for MemoryBufferSelectionPOD.
 * Operates via caller-provided or stack scratch to avoid aliasing corruption when converting in-place.
 */
struct SelectionUtils {

    /**
     * get_popcount
     * Returns the number of active bits in a dense bitset array.
     */
    [[nodiscard]] static inline int64_t get_popcount(const uint64_t* p_bitset, int64_t p_capacity) noexcept {
        if (!p_bitset || p_capacity <= 0) return 0;
        int64_t count = 0;
        const int64_t full_words = p_capacity >> 6;
        for (int64_t i = 0; i < full_words; ++i) {
            count += std::popcount(p_bitset[i]);
        }
        const int64_t rem = p_capacity & 63;
        if (rem > 0) {
            count += std::popcount(p_bitset[full_words] & ((1ULL << rem) - 1ULL));
        }
        return count;
    }

    /**
     * convert_to_dense
     * Transitions a selection from Sparse to Dense mode IN-PLACE without aliasing corruption.
     * @param r_selection Selection POD to convert.
     * @param p_scratch Optional caller-provided scratch words (>= (capacity + 63) / 64) to avoid heap fallback.
     */
    static void convert_to_dense(MemoryBufferSelectionPOD& r_selection, std::span<uint64_t> p_scratch = {}) {
        if (r_selection.mode == SelectionMode::DENSE) return;
        if (!r_selection.data.indices || r_selection.capacity <= 0) return;

        const size_t words = static_cast<size_t>((r_selection.capacity + 63) >> 6);
        std::array<uint64_t, 1024> stack_scratch{};
        std::vector<uint64_t> heap_scratch;
        uint64_t* scratch_bits = nullptr;

        if (p_scratch.size() >= words) {
            scratch_bits = p_scratch.data();
        } else if (words <= stack_scratch.size()) {
            scratch_bits = stack_scratch.data();
        } else {
            heap_scratch.resize(words, 0ULL);
            scratch_bits = heap_scratch.data();
        }

        std::memset(scratch_bits, 0, words * sizeof(uint64_t));

        const int64_t* indices = r_selection.data.indices;
        const int64_t count = std::max<int64_t>(0, r_selection.element_count);
        for (int64_t i = 0; i < count; ++i) {
            const int64_t idx = indices[i];
            if (idx >= 0 && idx < r_selection.capacity) {
                scratch_bits[static_cast<size_t>(idx) >> 6u] |= (1ULL << (idx & 63));
            }
        }

        uint64_t* dst_bitset = reinterpret_cast<uint64_t*>(r_selection.data.indices);
        std::memcpy(dst_bitset, scratch_bits, words * sizeof(uint64_t));

        r_selection.data.bitset = dst_bitset;
        r_selection.element_count = get_popcount(dst_bitset, r_selection.capacity);
        r_selection.mode = SelectionMode::DENSE;
    }

    /**
     * convert_to_sparse
     * Transitions a selection from Dense to Sparse mode IN-PLACE without aliasing corruption.
     * @param r_selection Selection POD to convert.
     * @param p_scratch Optional caller-provided scratch words (>= (capacity + 63) / 64) to avoid heap fallback.
     */
    static void convert_to_sparse(MemoryBufferSelectionPOD& r_selection, std::span<uint64_t> p_scratch = {}) {
        if (r_selection.mode == SelectionMode::SPARSE) return;
        if (!r_selection.data.bitset || r_selection.capacity <= 0) return;

        const size_t words = static_cast<size_t>((r_selection.capacity + 63) >> 6);
        std::array<uint64_t, 1024> stack_scratch{};
        std::vector<uint64_t> heap_scratch;
        uint64_t* scratch_bits = nullptr;

        if (p_scratch.size() >= words) {
            scratch_bits = p_scratch.data();
        } else if (words <= stack_scratch.size()) {
            scratch_bits = stack_scratch.data();
        } else {
            heap_scratch.resize(words, 0ULL);
            scratch_bits = heap_scratch.data();
        }

        std::memcpy(scratch_bits, r_selection.data.bitset, words * sizeof(uint64_t));

        int64_t* indices = reinterpret_cast<int64_t*>(r_selection.data.bitset);
        int64_t write_ptr = 0;

        const size_t full_words = static_cast<size_t>(r_selection.capacity >> 6);
        for (size_t w = 0; w < full_words; ++w) {
            uint64_t word = scratch_bits[w];
            const int64_t base = static_cast<int64_t>(w << 6u);
            while (word != 0ULL) {
                const uint32_t bit = static_cast<uint32_t>(std::countr_zero(word));
                indices[write_ptr++] = base + static_cast<int64_t>(bit);
                word &= (word - 1ULL);
            }
        }

        const int64_t rem = r_selection.capacity & 63;
        if (rem > 0) {
            const int64_t base = static_cast<int64_t>(full_words << 6u);
            uint64_t word = scratch_bits[full_words] & ((1ULL << rem) - 1ULL);
            while (word != 0ULL) {
                const uint32_t bit = static_cast<uint32_t>(std::countr_zero(word));
                indices[write_ptr++] = base + static_cast<int64_t>(bit);
                word &= (word - 1ULL);
            }
        }

        r_selection.data.indices = indices;
        r_selection.element_count = write_ptr;
        r_selection.mode = SelectionMode::SPARSE;
    }
};

} // namespace ideam::core
