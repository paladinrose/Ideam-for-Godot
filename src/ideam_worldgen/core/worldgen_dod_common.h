#pragma once

/**
 * @file worldgen_dod_common.h
 * @brief Shared pure C++26 DOD slot allocators, pipeline topology structs, and memory grant helpers
 *        for `ideam_worldgen` task domains.
 */

#include "core/graphs/ideam_graph_dod.h"
#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief O(1) free-list + dense bitset slot allocator for managing rows inside domain DOD buffer tables.
 */
class SlotIndexAllocator {
private:
    uint32_t capacity_        = 0;
    uint32_t high_water_mark_ = 0;
    uint32_t active_count_    = 0;
    std::vector<uint32_t> free_list_;
    std::vector<uint64_t> active_bitset_;
    std::vector<uint32_t> generations_;

public:
    SlotIndexAllocator() = default;
    explicit SlotIndexAllocator(uint32_t p_capacity) {
        initialize(p_capacity);
    }

    /** @brief Initializes slot allocator capacity and resets generation tracking. */
    void initialize(uint32_t p_capacity) {
        capacity_        = p_capacity;
        high_water_mark_ = 0;
        active_count_    = 0;
        free_list_.clear();
        free_list_.reserve(std::min<uint32_t>(p_capacity, 1024u));
        active_bitset_.assign((p_capacity + 63u) / 64u, 0ULL);
        generations_.assign(p_capacity, 1u);
    }

    /** @brief Clears all active slots without shrinking backing storage. */
    void clear() noexcept {
        high_water_mark_ = 0;
        active_count_    = 0;
        free_list_.clear();
        std::fill(active_bitset_.begin(), active_bitset_.end(), 0ULL);
    }

    /** @brief Allocates a free slot index, returning `INVALID_ID` when full. */
    [[nodiscard]] uint32_t allocate() noexcept {
        uint32_t idx = INVALID_ID;
        if (!free_list_.empty()) {
            idx = free_list_.back();
            free_list_.pop_back();
        } else if (high_water_mark_ < capacity_) {
            idx = high_water_mark_++;
        } else {
            return INVALID_ID;
        }

        active_bitset_[idx >> 6u] |= (1ULL << (idx & 63u));
        ++active_count_;
        return idx;
    }

    /** @brief Releases an active slot index back to the free-list and bumps its generation. */
    bool release(uint32_t p_index) noexcept {
        if (!is_valid(p_index)) {
            return false;
        }
        active_bitset_[p_index >> 6u] &= ~(1ULL << (p_index & 63u));
        ++generations_[p_index];
        free_list_.push_back(p_index);
        --active_count_;
        return true;
    }

    /** @brief Returns `true` if `p_index` is currently active. */
    [[nodiscard]] inline bool is_valid(uint32_t p_index) const noexcept {
        if (p_index >= high_water_mark_) {
            return false;
        }
        return (active_bitset_[p_index >> 6u] & (1ULL << (p_index & 63u))) != 0ULL;
    }

    /** @brief Returns the generation counter associated with `p_index`. */
    [[nodiscard]] inline uint32_t get_generation(uint32_t p_index) const noexcept {
        return (p_index < generations_.size()) ? generations_[p_index] : 0u;
    }

    [[nodiscard]] constexpr uint32_t get_capacity() const noexcept { return capacity_; }
    [[nodiscard]] constexpr uint32_t get_high_water_mark() const noexcept { return high_water_mark_; }
    [[nodiscard]] constexpr uint32_t get_active_count() const noexcept { return active_count_; }
    [[nodiscard]] std::span<const uint64_t> get_active_bitset() const noexcept { return active_bitset_; }
};

/**
 * @brief Constructs a 128-byte `GrantPartPOD` requirement for `TaskGraphDOD::set_node_requirements()`.
 */
[[nodiscard]] constexpr GrantPartPOD make_grant_requirement(
    uint32_t p_buffer_id,
    BufferAccessMode p_access,
    uint32_t p_element_stride,
    int64_t p_element_count = 0,
    SelectionMode p_mode = SelectionMode::RANGE
) noexcept {
    GrantPartPOD part{};
    part.buffer_id                  = p_buffer_id;
    part.access_mode                = p_access;
    part.element_stride             = p_element_stride;
    part.column_id                  = 0;
    part.is_contiguous              = (p_mode == SelectionMode::RANGE);
    part.selection.target_buffer_id = p_buffer_id;
    part.selection.mode             = p_mode;
    part.selection.start_index      = 0;
    part.selection.element_count    = p_element_count;
    part.selection.capacity         = p_element_count;
    return part;
}

class TaskGraphDOD;
using SelectionGrantPOD = MemoryBufferSelectionPOD;

/**
 * @brief Stage execution configuration for a domain DOD pipeline.
 */
template <uint32_t T_DefaultMask>
struct DomainNodeExecutionConfig {
    uint32_t stage_mask        = T_DefaultMask;
    int32_t execution_priority = 0;
    bool use_registry_factory  = false;
};

/**
 * @brief Entry/exit `TaskGraphDOD` node anchor for a single pipeline wave/stage.
 */
struct DomainStageAnchor {
    uint32_t stage    = 0u;
    NodeID entry_node = INVALID_ID;
    NodeID exit_node  = INVALID_ID;
    std::vector<NodeID> nodes;

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return entry_node != INVALID_ID && exit_node != INVALID_ID;
    }
};

/**
 * @brief Fixed-stage topology record tracking entry/exit nodes across domain stages.
 */
template <size_t T_StageCount>
struct DomainPipelineTopology {
    NodeID first_node = INVALID_ID;
    NodeID last_node  = INVALID_ID;
    std::array<DomainStageAnchor, T_StageCount> stages{};
};

/**
 * @brief Contiguous buffer-ID manifest indexed by a domain's `COUNT`-terminated slot enum.
 */
template <typename T_SlotEnum>
struct DomainBufferManifest {
    std::array<uint32_t, static_cast<size_t>(T_SlotEnum::COUNT)> buffer_ids{};

    constexpr DomainBufferManifest() noexcept {
        reset();
    }

    constexpr void reset() noexcept {
        buffer_ids.fill(INVALID_ID);
    }

    [[nodiscard]] constexpr uint32_t get(T_SlotEnum p_slot) const noexcept {
        return buffer_ids[static_cast<size_t>(p_slot)];
    }

    constexpr void set(T_SlotEnum p_slot, uint32_t p_id) noexcept {
        buffer_ids[static_cast<size_t>(p_slot)] = p_id;
    }

    [[nodiscard]] constexpr bool has(T_SlotEnum p_slot) const noexcept {
        return get(p_slot) != INVALID_ID;
    }
};

} // namespace ideam::core
