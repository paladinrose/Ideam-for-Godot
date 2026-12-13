#pragma once

/**
 * @file constraint_graph_solver.h
 * @brief Base pure C++26 Constraint Graph & Domain Propagation Solver (`src/ideam_worldgen/core/procedural_generation/`).
 */

#include "export.h"
#include "core/procedural_generation/procedural_environment.h"

#include <cstdint>
#include <vector>

namespace ideam::core {

/**
 * @brief Base constraint-graph solver managing 256-state slot domains, pinned landmarks, and `ProceduralEnvironment` sync.
 */
class IDEAM_WORLDGEN_API ConstraintGraphSolver {
protected:
    uint32_t state_count_ = 0;
    ProcGenSeedStreamPOD rng_{};
    std::vector<BitmaskDomain256POD> slot_domains_;
    std::vector<PinnedSlotConstraintPOD> pinned_landmarks_;
    ProcGenSolverStatus status_ = ProcGenSolverStatus::UNSOLVED;
    ProceduralEnvironment *bound_environment_ = nullptr;

public:
    ConstraintGraphSolver() = default;
    virtual ~ConstraintGraphSolver() = default;

    /** @brief Binds a `ProceduralEnvironment` and synchronizes initial slot domains. */
    void bind_environment(ProceduralEnvironment *p_env) noexcept;
    [[nodiscard]] ProceduralEnvironment *bound_environment() const noexcept { return bound_environment_; }

    /** @brief Allocates `p_slot_count` slots with `p_state_count` valid states and resets the PRNG stream. */
    void configure_slots(uint32_t p_slot_count, uint32_t p_state_count, uint64_t p_seed = 1337ULL);
    /** @brief Clears all registered pinned landmark overrides. */
    void clear_pinned_landmarks() noexcept;
    /** @brief Pins `p_slot_id` to `p_state_id` prior to propagation. */
    void add_pinned_landmark(uint32_t p_slot_id, uint32_t p_state_id);

    [[nodiscard]] uint32_t slot_count() const noexcept { return static_cast<uint32_t>(slot_domains_.size()); }
    [[nodiscard]] uint32_t state_count() const noexcept { return state_count_; }
    [[nodiscard]] ProcGenSolverStatus status() const noexcept { return status_; }

    [[nodiscard]] const std::vector<BitmaskDomain256POD> &slot_domains() const noexcept { return slot_domains_; }
    [[nodiscard]] std::vector<BitmaskDomain256POD> &slot_domains_mut() noexcept { return slot_domains_; }
    /** @brief Returns the collapsed state index at `p_slot_id`, or `-1` if uncollapsed/invalid. */
    [[nodiscard]] int32_t collapsed_state_at(uint32_t p_slot_id) const noexcept;

    /** @brief Applies all pinned landmarks to `slot_domains_` and `bound_environment_`. */
    bool apply_pinned_landmarks();

    /** @brief Synchronizes `slot_domains_` with `bound_environment_` and runs hierarchy/cardinality propagation. */
    bool sync_and_propagate_environment_rules();

    /** @brief Selects the uncollapsed slot with lowest remaining state count. */
    [[nodiscard]] int32_t select_lowest_entropy_slot() noexcept;
};

} // namespace ideam::core
