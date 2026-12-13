#pragma once

/**
 * @file games_common.h
 * @brief Pure C++26 DOD enums, condition status, slot allocators, grant helpers, and task domain IDs
 *        for `ideam_runtime_sim/core/games/`.
 *
 * Strictly isolated from `godot_cpp` so `core/games/` compiles cleanly under `pure_core_env`.
 */

#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

// ============================================================================
// Task Domain Constants & Logic IDs
// ============================================================================

inline constexpr const char *GAMES_TASK_DOMAIN_NAME   = "IdeamGames";
inline constexpr const char *GAMES_TASK_MANIFEST_PATH = "res://addons/ideam_runtime_sim/games/games_task_manifest.tres";
inline constexpr int GAMES_TASK_MANIFEST_VERSION      = 2;

/**
 * @brief Stable logic IDs for `IdeamGames` Transform tasks (12 legacy domain logics + GaugeBatchTelemetry).
 */
enum class GamesTransformLogicId : uint32_t {
    AGENT_ACTION_SEQUENCE_STEP      = 0,
    AGENT_POSSESSION_TRANSFORM_BLEND = 1,
    CONSEQUENCE_RING_DRAIN          = 2,
    CONTROL_MAP_INPUT_FILTER        = 3,
    ENTITY_TIME_SCALE_CASCADE       = 4,
    GAME_ENTITY_SNAPSHOT_SYNC       = 5,
    GAMEPLAY_RULE_APPLY             = 6,
    INTERACTION_TUG_OF_WAR_RESOLVE  = 7,
    PIECE_ACTION_SCORE_REFRESH      = 8,
    PROPERTY_MODIFIER_AGGREGATE     = 9,
    PROPERTY_MODIFIER_TICK          = 10,
    PROPERTY_RANGE_CLAMP_AND_EXHAUST = 11,
    GAUGE_BATCH_TELEMETRY           = 12,
    COUNT                           = 13
};

/**
 * @brief Stable logic IDs for `IdeamGames` Query tasks.
 */
enum class GamesQueryLogicId : uint32_t {
    ACTION_COMPETITION_CONFLICT = 0,
    AGENT_EXCLUSIVITY_FILTER    = 1,
    GAMEPLAY_RULE_SELECTOR      = 2,
    PROPERTY_EXHAUSTED_OR_LOCKED = 3,
    COUNT                       = 4
};

/**
 * @brief Stable logic IDs for `IdeamGames` Metadata tasks.
 */
enum class GamesMetadataLogicId : uint32_t {
    BOARD_PRESENCE_PARTITION  = 0,
    GAMEPLAY_RULE_SPECIFICITY = 1,
    COUNT                     = 2
};

// ============================================================================
// Shared Gameplay Condition Status (Breaks games <-> narratives cycle)
// ============================================================================

/**
 * @brief Five-valued condition evaluation status shared by `GameplayRule` and Tier 3 narratives.
 */
enum GameplayConditionStatus : int8_t {
    CANNOT_MEET = -2,
    NOT_MET     = -1,
    UNKNOWN     = 0,
    MET         = 1,
    PERMANENT   = 2
};

// ============================================================================
// Pure C++26 DOD Slot Allocator & Grant Requirement Helper
// ============================================================================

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

} // namespace ideam::core
