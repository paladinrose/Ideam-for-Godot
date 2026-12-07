#pragma once

/**
 * @file metamorphic_core.h
 * @brief Progressive Metamorphic Body-Horror Mutation Engine (`ideam::core::MetamorphicCore`).
 *
 * Pure C++26 core powering non-destructive, phase-driven (`mutation_phase` in `[0..1]`)
 * biological mutations over `FormScaffoldCore` and `Container3D` hierarchies, plus a
 * thread-safe preset factory registry breaking the `design <-> characters` compile cycle.
 *
 * @note Layer isolation: Pure C++26 STL/GLM with zero `godot_cpp` dependencies.
 */

#include "export.h"
#include "core/design/form_scaffold.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ideam::core {

/**
 * @brief Mutation operator category applied by a `MetamorphicRule`.
 */
enum class MetamorphicOp : uint8_t {
    META_OP_BREAK_SYMMETRY         = 0,
    META_OP_HYPERTROPHY            = 1,
    META_OP_RADIAL_PROLIFERATION   = 2,
    META_OP_CHAIN_EXTRUSION        = 3,
    META_OP_BRANCH_ERUPTION        = 4,
    META_OP_SPLINE_CAGE_DISTORTION = 5,
    META_OP_CSG_BIOMASS_GRAFT      = 6
};

/**
 * @brief Single phase-windowed mutation rule targeting a named node or wildcard `"*"`.
 */
struct MetamorphicRule {
    std::string rule_name;
    std::string target_name; ///< Scaffold node / container name, or `"*"` for global.
    MetamorphicOp op               = MetamorphicOp::META_OP_HYPERTROPHY;
    float phase_start              = 0.0f;
    float phase_end                = 1.0f;
    float intensity                = 1.0f;
    glm::vec3 offset_delta         = glm::vec3(0.0f);
    glm::vec3 rotation_delta_deg   = glm::vec3(0.0f);
    glm::vec3 scale_multiplier     = glm::vec3(1.0f);
    float radial_arc_delta_deg     = 0.0f;
    float radial_radius_delta      = 0.0f;
    float csg_smooth_k             = 0.12f;
    uint32_t branch_generations    = 2u;
    uint32_t seed                  = 1337u;
    bool force_break_symmetry      = true;

    /** @brief Evaluates smoothstep Hermite weight for `p_phase` in `[phase_start, phase_end]`. */
    [[nodiscard]] float evaluate_weight(float p_phase) const noexcept {
        if (p_phase <= phase_start) return 0.0f;
        const float span = std::max(1e-4f, phase_end - phase_start);
        const float t    = std::clamp((p_phase - phase_start) / span, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t) * intensity;
    }
};

/**
 * @brief Aggregated per-target mutation delta evaluated at a specific `mutation_phase`.
 */
struct EvaluatedMetamorphicNodeDelta {
    std::string target_name;
    glm::vec3 offset_delta         = glm::vec3(0.0f);
    glm::vec3 rotation_delta_deg   = glm::vec3(0.0f);
    glm::vec3 scale_factor         = glm::vec3(1.0f);
    bool break_symmetry            = false;
    bool promote_radial            = false;
    bool promote_chain             = false;
    bool promote_branching         = false;
    float radial_arc_delta_deg     = 0.0f;
    float radial_radius_delta      = 0.0f;
    float cage_noise_amp           = 0.0f;
    float csg_graft_weight         = 0.0f;
    float csg_smooth_k             = 0.12f;
    uint32_t branch_generations    = 0u;
    uint32_t seed                  = 1337u;
};

/**
 * @brief Non-destructive progressive mutation evaluator with external preset factory registry.
 *
 * @note Thread-safety: Static preset factory registry methods are guarded by an internal
 *       `std::mutex`; instance mutations are not thread-safe.
 */
class IDEAM_SPATIAL_API MetamorphicCore {
public:
    /** @brief Factory callback signature for externally registered metamorphic presets (e.g., `IdeamCharacters`). */
    using PresetFactoryFn = MetamorphicCore (*)();

private:
    std::string profile_name_ = "Metamorphic Profile";
    float mutation_phase_     = 0.0f;
    uint32_t global_seed_     = 1337u;
    std::vector<MetamorphicRule> rules_;

public:
    MetamorphicCore() = default;
    ~MetamorphicCore() = default;

    /** @brief Registers or replaces an external preset factory under `p_preset_id`. */
    static void register_preset_factory(std::string_view p_preset_id, PresetFactoryFn p_fn);
    /** @brief Unregisters an external preset factory by `p_preset_id`. */
    static void unregister_preset_factory(std::string_view p_preset_id);
    /** @brief Returns `true` if `p_preset_id` is currently registered. */
    [[nodiscard]] static bool has_preset_factory(std::string_view p_preset_id);
    /** @brief Invokes a registered preset factory into `r_out`, returning `true` if found. */
    [[nodiscard]] static bool try_create_preset(std::string_view p_preset_id, MetamorphicCore &r_out);
    /** @brief Lists all currently registered external preset identifiers. */
    [[nodiscard]] static std::vector<std::string> list_registered_presets();

    /** @brief Sets the human-readable profile name. */
    void set_profile_name(std::string_view p_name) { profile_name_ = std::string(p_name); }
    /** @brief Returns the human-readable profile name. */
    [[nodiscard]] std::string_view get_profile_name() const noexcept { return profile_name_; }

    /** @brief Sets the normalized mutation progression phase (`[0..1]`). */
    void set_mutation_phase(float p_phase) noexcept { mutation_phase_ = std::clamp(p_phase, 0.0f, 1.0f); }
    /** @brief Returns the normalized mutation progression phase (`[0..1]`). */
    [[nodiscard]] float get_mutation_phase() const noexcept { return mutation_phase_; }

    /** @brief Sets the global deterministic seed used for sporadic/cage distortion rules. */
    void set_global_seed(uint32_t p_seed) noexcept { global_seed_ = p_seed; }
    /** @brief Returns the global deterministic seed. */
    [[nodiscard]] uint32_t get_global_seed() const noexcept { return global_seed_; }

    /** @brief Clears all mutation rules. */
    void clear_rules() { rules_.clear(); }
    /** @brief Appends a mutation rule. */
    void add_rule(const MetamorphicRule &p_rule) { rules_.push_back(p_rule); }
    /** @brief Removes the mutation rule at `p_index`. */
    bool remove_rule(size_t p_index);
    /** @brief Returns read-only view of all mutation rules. */
    [[nodiscard]] const std::vector<MetamorphicRule> &rules() const noexcept { return rules_; }
    /** @brief Returns mutable reference to all mutation rules. */
    [[nodiscard]] std::vector<MetamorphicRule> &rules_mut() noexcept { return rules_; }

    /** @brief Returns `true` if any active rule at `mutation_phase_` breaks bilateral symmetry. */
    [[nodiscard]] bool breaks_bilateral_symmetry() const noexcept;

    /** @brief Evaluates aggregated node deltas across all rules active at `mutation_phase_`. */
    [[nodiscard]] std::vector<EvaluatedMetamorphicNodeDelta> evaluate_deltas() const;

    /**
     * @brief Non-destructively applies all active metamorphic rules at `mutation_phase_`
     *        starting from `p_baseline_scaffold` into `r_target_scaffold`.
     */
    void apply_to_scaffold(
        FormScaffoldCore &r_target_scaffold,
        const FormScaffoldCore &p_baseline_scaffold
    ) const;

    /** @brief Built-in preset: progressive unilateral hypertrophy & symmetry fracture. */
    [[nodiscard]] static MetamorphicCore create_asymmetric_hypertrophy_preset();

    /** @brief Built-in preset: cranial/thoracic radial bloom + tendril branching eruption. */
    [[nodiscard]] static MetamorphicCore create_radial_bloom_preset();

    /** @brief Built-in preset: deterministic sporadic mutation generator across symmetry & branching axes. */
    [[nodiscard]] static MetamorphicCore create_sporadic_mutation_preset(uint32_t p_seed = 1337u);
};

} // namespace ideam::core
