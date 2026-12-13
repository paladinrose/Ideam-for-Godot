#pragma once

/**
 * @file wfc_solver_core.h
 * @brief Pure C++26 Hypergraph, Hierarchy, Cardinality & Spatial Wave Function Collapse Solver.
 */

#include "export.h"
#include "core/procedural_generation/constraint_graph_solver.h"
#include "core/wave_function_collapse/wfc_common.h"

#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Wave Function Collapse solver operating over standalone hypergraphs or a bound `ProceduralEnvironment`.
 */
class IDEAM_WORLDGEN_API WFCSolverCore : public ConstraintGraphSolver {
private:
    std::vector<WFCRuleEntryPOD> rule_tensor_;
    std::vector<WFCDirectedEdgePOD> adjacency_edges_;
    std::vector<float> token_weights_;
    std::vector<uint8_t> slot_entropy_buckets_;
    std::vector<float> slot_entropies_;
    std::vector<WFCContradictionReportPOD> contradiction_reports_;
    std::vector<WFCCollapseStepRecordPOD> collapse_history_;

    WFCEntropyHeuristic entropy_heuristic_       = WFCEntropyHeuristic::HEURISTIC_SHANNON_WEIGHTED;
    uint32_t recommended_horizon_radius_         = 4u;
    bool enable_hierarchy_and_cardinality_rules_ = true;

    [[nodiscard]] uint32_t compute_slot_hierarchy_depth(uint32_t p_slot_id) const noexcept;

public:
    WFCSolverCore() = default;
    ~WFCSolverCore() override = default;

    void set_entropy_heuristic(WFCEntropyHeuristic p_heuristic) noexcept { entropy_heuristic_ = p_heuristic; }
    [[nodiscard]] WFCEntropyHeuristic entropy_heuristic() const noexcept { return entropy_heuristic_; }

    void set_recommended_horizon_radius(uint32_t p_radius) noexcept { recommended_horizon_radius_ = p_radius; }
    [[nodiscard]] uint32_t recommended_horizon_radius() const noexcept { return recommended_horizon_radius_; }

    void set_enable_hierarchy_and_cardinality_rules(bool p_enable) noexcept {
        enable_hierarchy_and_cardinality_rules_ = p_enable;
    }
    [[nodiscard]] bool enable_hierarchy_and_cardinality_rules() const noexcept {
        return enable_hierarchy_and_cardinality_rules_;
    }

    /** @brief Assigns per-token sampling weights (invalid/non-positive entries fall back to `1.0f`). */
    void set_token_weights(std::span<const float> p_weights);
    [[nodiscard]] const std::vector<float> &token_weights() const noexcept { return token_weights_; }

    /** @brief Clears compiled WFC rules, adjacency edges, contradiction reports, and collapse history. */
    void clear_rules_and_edges() noexcept;

    /** @brief Registers or merges a directional WFC rule entry in `rule_tensor_`. */
    void add_rule(
        uint32_t p_port_id,
        uint32_t p_source_state,
        const BitmaskDomain256POD &p_allowed_mask,
        WFCConstraintAxis p_axis = WFCConstraintAxis::AXIS_SPATIAL_PORT,
        float p_weight = 1.0f
    );

    /** @brief Registers a directed (or bidirectional) constraint edge between slots. */
    void add_directed_edge(
        uint32_t p_from_slot,
        uint32_t p_to_slot,
        uint32_t p_port_id,
        WFCConstraintAxis p_axis = WFCConstraintAxis::AXIS_SPATIAL_PORT,
        bool p_bidirectional = false
    );

    /** @brief Compiles observed co-occurrence rules into `rule_tensor_` and `bound_environment_` rules. */
    void compile_rules_from_observed_co_occurrences(std::span<const WFCObservedCoOccurrencePod> p_observed);

    /** @brief Resets solver state with `p_seed` and synchronizes from `bound_environment_`. */
    void initialize_from_bound_environment(uint64_t p_seed = 1337ULL);
    /** @brief Pulls domains, weights, and spatial/hierarchy rules from `bound_environment_`. */
    void sync_from_bound_environment();
    /** @brief Writes `slot_domains_`, entropy buckets, conflicts, and `einselection_score` back to `bound_environment_`. */
    void sync_to_bound_environment();

    [[nodiscard]] const std::vector<WFCRuleEntryPOD> &rule_tensor() const noexcept { return rule_tensor_; }
    [[nodiscard]] const std::vector<WFCDirectedEdgePOD> &adjacency_edges() const noexcept { return adjacency_edges_; }
    [[nodiscard]] const std::vector<uint8_t> &slot_entropy_buckets() const noexcept { return slot_entropy_buckets_; }
    [[nodiscard]] const std::vector<float> &slot_entropies() const noexcept { return slot_entropies_; }
    [[nodiscard]] const std::vector<WFCContradictionReportPOD> &contradiction_reports() const noexcept {
        return contradiction_reports_;
    }
    [[nodiscard]] const std::vector<WFCCollapseStepRecordPOD> &collapse_history() const noexcept {
        return collapse_history_;
    }

    /** @brief Computes Shannon or MRV entropy for `p_slot_id`. */
    [[nodiscard]] float compute_slot_entropy(uint32_t p_slot_id) const noexcept;
    /** @brief Quantizes slot entropies into 16 buckets (`0` settled, `1..14` uncollapsed, `15` conflict). */
    void partition_entropy_buckets() noexcept;
    /** @brief Selects the next uncollapsed slot according to `entropy_heuristic_`. */
    [[nodiscard]] int32_t select_next_slot_to_collapse() noexcept;
    /** @brief Samples a weighted token state from `p_slot_id`'s remaining domain. */
    [[nodiscard]] int32_t sample_state_for_slot(uint32_t p_slot_id) noexcept;

    /** @brief Runs fixed-point AC-3 propagation across port edges and hierarchy/cardinality rules. */
    bool propagate_arc_consistency();
    /** @brief Audits all slots and parent hierarchies for contradictions, populating `contradiction_reports_`. */
    bool audit_contradictions();
    /** @brief Executes a single minimum-entropy collapse step followed by arc-consistency propagation. */
    ProcGenSolverStatus step_collapse();
    /** @brief Collapses all slots up to `p_max_steps` iterations. */
    ProcGenSolverStatus solve_all(uint32_t p_max_steps = 4096u);
};

} // namespace ideam::core
