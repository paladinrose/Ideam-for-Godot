#pragma once

#include "../memory_common.h"
#include "strategies.h"
#include "../memory_grant_pod.h"
#include "view_traits.h"
#include <bit>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <cassert>

namespace ideam::core {

/**
 * AOSOAView<T, LaneWidth, Strategy>
 * Represents an "Array of Structures of Arrays" layout.
 * Optimized for SIMD kernels, balancing spatial locality with hardware alignment.
 * Access is strictly bound to the MemoryBufferSelectionPOD.
 * * [C++26 Enabled]: Utilizes Multidimensional Subscripts, std::assume_aligned<64>, and [[assume]] attributes.
 */
template<typename T, uint32_t LaneWidth = 8, IsMemoryStrategy Strategy = FlatStrategy>
struct AOSOAView {
    // --- 8-Byte Block ---
    T* head_ptr = nullptr;
    const MemoryGrantPOD* grant = nullptr;

    // --- 4-Byte Block ---
    uint32_t grant_part_index = 0;
    uint32_t baked_buffer_version = 0;
    uint32_t baked_manager_version = 0;
    
    // Zero-overhead abstraction. If Strategy is empty, it adds 0 bytes to the struct size.
    #if defined(_MSC_VER)
        [[msvc::no_unique_address]] Strategy strategy;
    #else
        [[no_unique_address]] Strategy strategy;
    #endif

    // --- Explicit Alignment Padding ---
    // Locks the base members to exactly 32 bytes (half a cache line).
    uint8_t reserved_padding[4] = {0};


    // --- Capability Traits ---
    static constexpr ViewCapability capabilities = 
        ViewCapability::LINEAR_ACCESS | 
        ViewCapability::SIMD_ACCESS |
        (Strategy::is_spatial ? ViewCapability::SPATIAL_ACCESS : ViewCapability::NONE);

    
    static constexpr BufferLayoutType supported_layouts = 
        BufferLayoutType::TILED_SOA | BufferLayoutType::SOA;
    
    static constexpr ViewStrategies supported_strategies = 
        ViewStrategies::ANY_LINEAR | ViewStrategies::ANY_SPATIAL;

    static constexpr DataType supported_types = 
        DataType::ANY_NUMERIC | DataType::ANY_VECTOR2 | DataType::ANY_VECTOR3 | DataType::ANY_VECTOR4;

    static constexpr uint32_t lane_width = LaneWidth;

    /**
     * is_valid
     * Standard reactive version check.
     */
    [[nodiscard]] inline bool is_valid() const noexcept {
        if (!grant || !grant->active) return false;
        if (grant_part_index >= grant->part_count) return false;

        const auto& part = grant->parts[grant_part_index];
        if (part.buffer_version_at_issue != baked_buffer_version) return false;
        if (grant->global_manager_version_ptr && *grant->global_manager_version_ptr != baked_manager_version) return false;
        
        return part.selection.is_valid();
    }

    /**
     * get_aligned_head
     * Returns head_ptr annotated with 64-byte cache-line alignment so the compiler
     * can emit aligned vector loads/stores without scalar alignment prologues.
     */
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    [[nodiscard]] inline T* get_aligned_head() const noexcept {
        assert(is_aligned_to<SIMD_ALIGNMENT>(head_ptr) && "AOSOAView head_ptr must be 64-byte aligned!");
        return std::assume_aligned<SIMD_ALIGNMENT>(head_ptr);
    }

    /**
     * get_lane
     * Returns a 64-byte-alignment-hinted pointer to the start of a SIMD lane.
     * C++26 Optimizer Hinting ensures zero-cost execution and maximizes autovectorization.
     */
    template<typename... Coords>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline T* get_lane(size_t p_lane_index, Coords... p_coords) const noexcept {
        const auto& part = grant->parts[grant_part_index];
        const auto& selection = part.selection;
        T* IDEAM_RESTRICT aligned_head = get_aligned_head();
        T* base_ptr = nullptr;
        int64_t base_flat_idx = 0;

        // Resolve base and logical index via Strategy
        if constexpr (sizeof...(Coords) == 0) {
            base_ptr = aligned_head;
            base_flat_idx = 0;
        } else if constexpr (sizeof...(Coords) == 2 && Strategy::is_spatial) {
            base_ptr = strategy.resolve_2d(aligned_head, p_coords..., part.element_stride);
            base_flat_idx = strategy.get_index_2d(p_coords..., part.element_stride);
        } else if constexpr (sizeof...(Coords) == 3 && Strategy::is_spatial) {
            base_ptr = strategy.resolve_3d(aligned_head, p_coords..., part.element_stride);
            base_flat_idx = strategy.get_index_3d(p_coords..., part.element_stride);
        } else if constexpr (sizeof...(Coords) == 4 && Strategy::is_spatial) {
            base_ptr = strategy.resolve_4d(aligned_head, p_coords..., part.element_stride);
            base_flat_idx = strategy.get_index_4d(p_coords..., part.element_stride);
        } else {
            static_assert(sizeof...(Coords) < 0, "Invalid coordinates provided to get_lane for this Strategy!");
        }

        // The effective flat index for the start of the SIMD lane
        int64_t effective_idx = base_flat_idx + static_cast<int64_t>(p_lane_index * LaneWidth);

        // C++26 Optimizer Hinting: Forces the compiler to trust the memory boundaries
        #ifdef NDEBUG
            [[assume(selection.is_selected(effective_idx))]];
        #else
            assert(selection.is_selected(effective_idx) && "SIMD get_lane accessed unselected or out-of-bounds memory!");
        #endif

        return base_ptr + (p_lane_index * LaneWidth);
    }

    /**
     * get_lane_unchecked
     * Zero-branch SIMD lane pointer for use inside hoisted RANGE or full-word DENSE loops
     * where selection validity has already been established outside the inner loop.
     */
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    [[nodiscard]] inline T* get_lane_unchecked(size_t p_lane_index) const noexcept {
        return get_aligned_head() + (p_lane_index * LaneWidth);
    }

    /**
     * for_each_selected_simd
     * Hoists SelectionMode dispatch outside hot loops so RANGE and full 64-bit DENSE words
     * execute pure contiguous pointer loops over std::assume_aligned<64>(head_ptr), while
     * partial DENSE words (via std::countr_zero) and SPARSE selections route to the scalar path.
     *
     *   p_contiguous_fn(T* IDEAM_RESTRICT p_slice_ptr, int64_t p_start_index, int64_t p_count)
     *   p_scalar_fn(T* IDEAM_RESTRICT p_base_ptr, int64_t p_element_index)
     */
    template <typename FnContiguous, typename FnScalar>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline void for_each_selected_simd(FnContiguous&& p_contiguous_fn, FnScalar&& p_scalar_fn) const noexcept {
        static_assert(!Strategy::is_spatial, "for_each_selected_simd is only valid for linear strategies.");
        if (!grant || !head_ptr) return;

        const auto& part = grant->parts[grant_part_index];
        const int64_t max_elements = static_cast<int64_t>(part.capacity_bytes / sizeof(T));
        T* IDEAM_RESTRICT base = is_aligned_to<SIMD_ALIGNMENT>(head_ptr)
            ? std::assume_aligned<SIMD_ALIGNMENT>(head_ptr)
            : head_ptr;

        part.selection.for_each_selected(
            max_elements,
            [&](int64_t p_start, int64_t p_count) noexcept {
                p_contiguous_fn(base + p_start, p_start, p_count);
            },
            [&](int64_t p_index) noexcept {
                p_scalar_fn(base, p_index);
            }
        );
    }

    /**
     * lane_count
     * Returns the number of complete hardware lanes available within the selection.
     */
    [[nodiscard]] inline size_t lane_count() const noexcept {
        return static_cast<size_t>(grant->parts[grant_part_index].selection.element_count) / LaneWidth;
    }

    /**
     * Binds the raw memory block to the View's typed primary pointer.
     */
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline void bind(const GrantPartPOD* p_part) noexcept {
        head_ptr = reinterpret_cast<T*>(p_part->raw_base_ptr);
    }
    
    /**
     * operator[] (C++23/26 Multidimensional Subscript)
     * Unified scalar fallback access for tail-loops or debugging.
     */
    template<typename... Coords>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline T& operator[](Coords... p_coords) const noexcept {
        const auto& part = grant->parts[grant_part_index];
        const auto& selection = part.selection;

        // --- 1D LINEAR ACCESS PATH ---
        if constexpr (sizeof...(Coords) == 1) {
            size_t p_selection_index = static_cast<size_t>((p_coords, ...));
            const size_t bound_limit = (selection.mode == SelectionMode::DENSE)
                ? static_cast<size_t>(selection.capacity)
                : static_cast<size_t>(selection.element_count);
            
            #ifdef NDEBUG
                [[assume(p_selection_index < bound_limit)]];
            #else
                assert(p_selection_index < bound_limit && "AOSOAView out of bounds!");
            #endif

            size_t actual_buffer_index = 0;
            switch (selection.mode) {
                case SelectionMode::SPARSE: {
                    actual_buffer_index = static_cast<size_t>(selection.data.indices[p_selection_index]);
                    break;
                }
                case SelectionMode::DENSE: {
                    #ifdef NDEBUG
                        [[assume(selection.is_selected(static_cast<int64_t>(p_selection_index)))]];
                    #else
                        assert(selection.is_selected(static_cast<int64_t>(p_selection_index)) && "Accessed unselected DENSE index!");
                    #endif
                    actual_buffer_index = p_selection_index;
                    break;
                }
                case SelectionMode::RANGE: {
                    actual_buffer_index = static_cast<size_t>(selection.start_index) + p_selection_index;
                    break;
                }
            }

            if constexpr (std::is_empty_v<Strategy>) {
                return *Strategy::template resolve<T>(head_ptr, actual_buffer_index, part.element_stride, part.capacity_bytes);
            } else {
                return *strategy.template resolve<T>(head_ptr, actual_buffer_index, part.element_stride, part.capacity_bytes);
            }
        } 
        // --- N-DIMENSIONAL SPATIAL ACCESS PATH ---
        else if constexpr (sizeof...(Coords) > 1 && Strategy::is_spatial) {
            int64_t flat_idx = 0;
            
            if constexpr (sizeof...(Coords) == 2) {
                flat_idx = strategy.get_index_2d(p_coords..., part.element_stride);
            } else if constexpr (sizeof...(Coords) == 3) {
                flat_idx = strategy.get_index_3d(p_coords..., part.element_stride);
            } else if constexpr (sizeof...(Coords) == 4) {
                flat_idx = strategy.get_index_4d(p_coords..., part.element_stride);
            }

            #ifdef NDEBUG
                [[assume(selection.is_selected(flat_idx))]];
            #else
                assert(selection.is_selected(flat_idx) && "Spatial access outside selection mask!");
            #endif

            if constexpr (sizeof...(Coords) == 2) {
                return *strategy.resolve_2d(head_ptr, p_coords..., part.element_stride);
            } else if constexpr (sizeof...(Coords) == 3) {
                return *strategy.resolve_3d(head_ptr, p_coords..., part.element_stride);
            } else if constexpr (sizeof...(Coords) == 4) {
                return *strategy.resolve_4d(head_ptr, p_coords..., part.element_stride);
            }
        } 
        else {
            static_assert(sizeof...(Coords) < 0, "Invalid coordinate dimensions provided for the assigned View Strategy!");
        }
    }
};

#ifndef __INTELLISENSE__
static_assert(sizeof(AOSOAView<int, 8, FlatStrategy>) == 32, "AOSOAView base layout alignment failed!");
#endif

template<typename T, uint32_t LaneWidth, IsMemoryStrategy Strategy>
struct ViewTraits<AOSOAView<T, LaneWidth, Strategy>> {
    static constexpr ViewCapability capabilities = AOSOAView<T, LaneWidth, Strategy>::capabilities;
        
    static constexpr BufferLayoutType supported_layouts = AOSOAView<T, LaneWidth, Strategy>::supported_layouts;
        
    static constexpr ViewStrategies supported_strategies = AOSOAView<T, LaneWidth, Strategy>::supported_strategies;
    static constexpr DataType       supported_types      = AOSOAView<T, LaneWidth, Strategy>::supported_types;
    static constexpr uint32_t       lane_width           = AOSOAView<T, LaneWidth, Strategy>::lane_width;

    // Spatial Contracts
    static constexpr bool is_static_stencil = false; 
    static constexpr size_t kernel_size     = 0;
    static constexpr size_t dimensions      = Strategy::dimensions;
};

} // namespace ideam::core
