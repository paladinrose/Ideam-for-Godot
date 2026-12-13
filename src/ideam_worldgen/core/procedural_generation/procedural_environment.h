#pragma once

/**
 * @file procedural_environment.h
 * @brief Unified Godot-reflection-bounded `ProceduralEnvironment` substrate (`src/ideam_worldgen/core/procedural_generation/`).
 */

#include "export.h"
#include "core/procedural_generation/cascade_rules.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ideam::core {

/** @brief Per-slot Quantum Darwinism and WFC state bitflags written into `POINTER_OR_CONFLICT_MASK`. */
enum PointerOrConflictSlotFlags : uint32_t {
    SLOT_STATUS_CLEAN         = 0,
    SLOT_STATUS_POINTER_STATE = 1u << 0,
    SLOT_STATUS_HAS_CONFLICT  = 1u << 1,
    SLOT_STATUS_COLLAPSED     = 1u << 2,
    SLOT_STATUS_PINNED        = 1u << 3
};

/**
 * @brief 64-byte candidate archetype descriptor bounded by Godot reflection and optional seme tags.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned, trivially copyable POD.
 */
struct alignas(64) TokenDescriptorPOD {
    ReflectionSignaturePOD signature{};          ///< 32B: Class, name, prefix/suffix, groups, props, methods, signals.
    uint32_t token_id                  = 0;      ///< 4B: Index `[0..255]` in `ProceduralEnvironment::tokens()`.
    float    base_frequency_weight     = 1.0f;   ///< 4B: Prior corpus frequency weight.
    uint32_t source_scene_or_res       = 0;      ///< 4B: Source `PackedScene` / `Resource` handle.
    uint32_t coherence_trait_mask      = 0;      ///< 4B: Structural coherence mask for Quantum Darwinism Pointer States.
    uint32_t nuclear_seme_mask_lo32    = 0;      ///< 4B: Locked linguistic nuclear seme bits (invariant in QD).
    uint32_t peripheral_seme_mask_lo32 = 0;      ///< 4B: Relaxable linguistic peripheral seme bits.
    uint16_t default_min_children      = 0;      ///< 2B
    uint16_t default_max_children      = 16;     ///< 2B
    uint8_t  reserved[4]               = {0};    ///< 4B -> 64B total.
};
static_assert(sizeof(TokenDescriptorPOD) == 64, "TokenDescriptorPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<TokenDescriptorPOD>, "TokenDescriptorPOD must be trivially copyable.");

/**
 * @brief 16-byte directed spatial or socket adjacency link stored in `ProceduralEnvironment::spatial_neighbor_csr()`.
 *
 * @note Alignment & Layout: 16-byte aligned, trivially copyable POD.
 */
struct alignas(16) SpatialNeighborEdgePOD {
    uint32_t neighbor_slot_id     = 0xFFFFFFFFu;
    uint32_t port_or_direction_id = 0;
    float    distance_weight      = 1.0f;
    uint32_t edge_flags           = 0;
};
static_assert(sizeof(SpatialNeighborEdgePOD) == 16, "SpatialNeighborEdgePOD must be 16 bytes.");
static_assert(std::is_trivially_copyable_v<SpatialNeighborEdgePOD>, "SpatialNeighborEdgePOD must be trivially copyable.");

/**
 * @brief 64-byte environment slot storing a 256-state domain, hierarchy/spatial CSR slices, and QD state.
 *
 * @note Alignment & Layout: 64-byte cache-line aligned, trivially copyable POD.
 */
struct alignas(64) EnvironmentSlotPOD {
    BitmaskDomain256POD domain{};                                           ///< 32B: Active superposition of up to 256 tokens.
    uint32_t slot_id                   = 0;                                 ///< 4B
    uint32_t parent_slot_id            = 0xFFFFFFFFu;                       ///< 4B: Hierarchy parent slot.
    uint32_t children_csr_offset       = 0;                                 ///< 4B: Offset into child slot CSR array.
    uint32_t children_count            = 0;                                 ///< 4B: Number of child slots.
    int32_t  collapsed_token_id        = -1;                                ///< 4B: -1 if uncollapsed.
    float    einselection_score        = 0.0f;                              ///< 4B: Quantum Darwinism R_delta score `[0..1]`.
    PatternCascadeLayer locked_layer   = PatternCascadeLayer::LAYER_DOMAIN; ///< 1B
    uint8_t  is_pointer_state          = 0;                                 ///< 1B: 1 if selected as a QD Pointer State.
    uint8_t  has_conflict              = 0;                                 ///< 1B: 1 if domain is empty or cardinality violated.
    uint8_t  entropy_bucket            = 0;                                 ///< 1B: Quantized Shannon/popcount entropy bucket `[0..15]`.
    uint16_t spatial_csr_offset        = 0;                                 ///< 2B: Offset into `spatial_neighbor_csr_`.
    uint16_t spatial_neighbor_count    = 0;                                 ///< 2B -> 64B total.
};
static_assert(sizeof(EnvironmentSlotPOD) == 64, "EnvironmentSlotPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<EnvironmentSlotPOD>, "EnvironmentSlotPOD must be trivially copyable.");

/**
 * @brief Intermediate reflection record harvested from a Godot `PackedScene` or live `Object` hierarchy.
 */
struct HarvestedSceneNodeDescriptor {
    std::string class_name;
    std::string node_name;
    int32_t     parent_index          = -1;
    uint32_t    group_or_tag_mask     = 0u;
    uint32_t    property_trait_mask   = 0u;
    uint32_t    method_trait_mask     = 0u;
    uint32_t    signal_trait_mask     = 0u;
    uint32_t    nuclear_seme_mask     = 0u;
    uint32_t    peripheral_seme_mask  = 0u;
};

/**
 * @brief Shared procedural environment substrate holding tokens, slots, CSR topology, and cascading rules.
 */
class IDEAM_WORLDGEN_API ProceduralEnvironment {
private:
    std::vector<TokenDescriptorPOD> tokens_;
    std::vector<std::string> token_names_;
    std::vector<EnvironmentSlotPOD> slots_;
    std::vector<uint32_t> child_slot_csr_;
    std::vector<SpatialNeighborEdgePOD> spatial_neighbor_csr_;
    std::vector<GenerationRulePOD> active_rules_;
    std::vector<BitmaskDomain256POD> rule_token_masks_;

public:
    ProceduralEnvironment() = default;
    ~ProceduralEnvironment() = default;

    /** @brief Resets all tokens, slots, topology CSRs, and compiled rules. */
    void clear() noexcept;

    /** @brief Allocates `p_slot_count` slots initialized with the first `p_token_count` tokens. */
    void configure_slots(uint32_t p_slot_count, uint32_t p_token_count);

    [[nodiscard]] std::vector<TokenDescriptorPOD> &tokens() noexcept { return tokens_; }
    [[nodiscard]] const std::vector<TokenDescriptorPOD> &tokens() const noexcept { return tokens_; }
    [[nodiscard]] const std::vector<std::string> &token_names() const noexcept { return token_names_; }

    [[nodiscard]] std::vector<EnvironmentSlotPOD> &slots() noexcept { return slots_; }
    [[nodiscard]] const std::vector<EnvironmentSlotPOD> &slots() const noexcept { return slots_; }

    [[nodiscard]] std::vector<uint32_t> &child_slot_csr() noexcept { return child_slot_csr_; }
    [[nodiscard]] const std::vector<uint32_t> &child_slot_csr() const noexcept { return child_slot_csr_; }

    [[nodiscard]] std::vector<SpatialNeighborEdgePOD> &spatial_neighbor_csr() noexcept { return spatial_neighbor_csr_; }
    [[nodiscard]] const std::vector<SpatialNeighborEdgePOD> &spatial_neighbor_csr() const noexcept { return spatial_neighbor_csr_; }

    [[nodiscard]] std::vector<GenerationRulePOD> &active_rules() noexcept { return active_rules_; }
    [[nodiscard]] const std::vector<GenerationRulePOD> &active_rules() const noexcept { return active_rules_; }

    [[nodiscard]] std::vector<BitmaskDomain256POD> &rule_token_masks() noexcept { return rule_token_masks_; }
    [[nodiscard]] const std::vector<BitmaskDomain256POD> &rule_token_masks() const noexcept { return rule_token_masks_; }

    /** @brief Registers or updates a token archetype up to 256 states and returns its token index. */
    uint32_t register_token(std::string_view p_token_name, const TokenDescriptorPOD &p_descriptor);
    /** @brief Returns the token index matching `p_token_name`, or `-1` if absent. */
    [[nodiscard]] int32_t find_token_by_name(std::string_view p_token_name) const noexcept;
    /** @brief Returns the token name for `p_token_id`, or an empty view if out of range. */
    [[nodiscard]] std::string_view get_token_name(uint32_t p_token_id) const noexcept;

    /** @brief Assigns direct hierarchy children for `p_parent_slot_id` inside `child_slot_csr_`. */
    void set_slot_children(uint32_t p_parent_slot_id, std::span<const uint32_t> p_child_slot_ids);
    /** @brief Assigns spatial/port neighbor edges for `p_slot_id` inside `spatial_neighbor_csr_`. */
    void set_slot_spatial_neighbors(uint32_t p_slot_id, std::span<const SpatialNeighborEdgePOD> p_neighbors);

    /** @brief Appends a generation rule and its associated `BitmaskDomain256POD` target mask. */
    uint32_t add_generation_rule(
        const GenerationRulePOD &p_rule,
        const BitmaskDomain256POD &p_target_token_mask = BitmaskDomain256POD{}
    );

    /** @brief Synthesizes tokens and cascading `GenerationRulePOD`s from harvested scene descriptors. */
    void synthesize_pattern_from_harvested_nodes(
        std::span<const HarvestedSceneNodeDescriptor> p_nodes,
        std::span<const AnalysisRulePOD> p_analysis_rules,
        std::string_view p_required_class_filter = {},
        std::string_view p_required_suffix_filter = {}
    );

    /** @brief Sorts `active_rules_`, binds coherence masks, and initializes `slots_` from `ADMIT_ARCHETYPE`. */
    void compile_cascade_and_initialize_domains();

    /** @brief Propagates parent acceptance, child cardinality, and sibling dependencies across slots. */
    bool propagate_hierarchy_and_cardinality_constraints();

    /** @brief Computes Quantum Darwinism Einselection Redundancy scores across all slots. */
    void compute_einselection_redundancy_scores(float p_pointer_threshold = 0.75f) noexcept;
};

} // namespace ideam::core
