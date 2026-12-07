#pragma once

/**
 * @file metamorphic_container_3d.h
 * @brief Godot `MetamorphicMutationResource` and `MetamorphicContainer3D`
 *        (`src/ideam_spatial/godot/design/`).
 *
 * Non-destructively drives progressive metamorphosis along a live `mutation_phase` (`0.0..1.0`)
 * slider, fracturing `SymmetricalContainer3D` bilateral locks when `auto_unlock_symmetry` is on,
 * and loading externally registered presets via `MetamorphicCore`'s preset factory registry.
 *
 * @note Thread-safety: Resource and SceneTree operations must execute on the Godot main thread.
 */

#include "export.h"
#include "core/design/metamorphic_core.h"
#include "godot/design/container_3d.h"
#include "godot/design/form_scaffold_resource.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Serializable resource holding progressive mutation rules and preset loaders.
 */
class IDEAM_SPATIAL_API MetamorphicMutationResource : public godot::Resource {
    GDCLASS(MetamorphicMutationResource, godot::Resource)

private:
    core::MetamorphicCore core_;

protected:
    static void _bind_methods();

public:
    MetamorphicMutationResource() = default;
    ~MetamorphicMutationResource() override = default;

    /** @brief Returns a read-only reference to the underlying `core::MetamorphicCore`. */
    [[nodiscard]] const core::MetamorphicCore &get_core() const noexcept { return core_; }
    /** @brief Returns a mutable reference to the underlying `core::MetamorphicCore`. */
    [[nodiscard]] core::MetamorphicCore &get_core_mut() noexcept { return core_; }

    /** @brief Sets the human-readable profile name. */
    void set_profile_name(const godot::String &p_name);
    /** @brief Returns the human-readable profile name. */
    [[nodiscard]] godot::String get_profile_name() const;

    /** @brief Sets the deterministic seed for sporadic/cage mutation rules. */
    void set_global_seed(int p_seed);
    /** @brief Returns the deterministic seed. */
    [[nodiscard]] int get_global_seed() const noexcept { return static_cast<int>(core_.get_global_seed()); }

    /** @brief Replaces all rules from an array of serialized rule dictionaries. */
    void set_rules_data(const godot::TypedArray<godot::Dictionary> &p_rules);
    /** @brief Exports all rules as an array of serialized rule dictionaries. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_rules_data() const;

    /** @brief Removes all mutation rules. */
    void clear_rules();
    /** @brief Appends a mutation rule and returns its index. */
    int add_rule(
        const godot::String &p_rule_name,
        const godot::String &p_target_name,
        int p_op = 1,
        real_t p_phase_start = static_cast<real_t>(0.0),
        real_t p_phase_end = static_cast<real_t>(1.0),
        real_t p_intensity = static_cast<real_t>(1.0),
        const godot::Vector3 &p_offset_delta = godot::Vector3(),
        const godot::Vector3 &p_rotation_delta_deg = godot::Vector3(),
        const godot::Vector3 &p_scale_multiplier = godot::Vector3(1.0f, 1.0f, 1.0f),
        bool p_force_break_symmetry = true
    );
    /** @brief Returns the number of configured mutation rules. */
    [[nodiscard]] int get_rule_count() const noexcept { return static_cast<int>(core_.rules().size()); }

    /** @brief Loads the built-in unilateral asymmetric hypertrophy preset. */
    void load_asymmetric_hypertrophy_preset();
    /** @brief Loads the built-in radial bloom and tendril eruption preset. */
    void load_radial_bloom_preset();
    /** @brief Generates a deterministic sporadic mutation preset from `p_seed`. */
    void generate_sporadic_preset(int p_seed = 1337);
    /** @brief Loads a named preset from `MetamorphicCore`'s external preset factory registry. */
    bool load_named_preset(const godot::String &p_preset_id);
    /** @brief Returns all built-in and externally registered preset IDs. */
    [[nodiscard]] godot::PackedStringArray get_available_presets() const;
    /** @brief Loads `"resident_evil_g_stage"` from the preset registry, falling back to asymmetric hypertrophy. */
    void load_resident_evil_g_stage_preset();
};

/**
 * @brief `Container3D` driving non-destructive progressive metamorphosis over child subtrees or scaffolds.
 */
class IDEAM_SPATIAL_API MetamorphicContainer3D : public Container3D {
    GDCLASS(MetamorphicContainer3D, Container3D)

private:
    godot::Ref<MetamorphicMutationResource> mutation_profile_;
    real_t mutation_phase_     = static_cast<real_t>(0.0);
    int sporadic_seed_         = 1337;
    bool auto_unlock_symmetry_ = true;
    bool baseline_captured_    = false;

    godot::HashMap<uint64_t, godot::Transform3D> baseline_transforms_;
    godot::HashMap<uint64_t, godot::Dictionary> baseline_container_params_;
    godot::HashMap<uint64_t, bool> baseline_symmetry_locks_;

    void _on_profile_changed();
    void _capture_subtree_baseline(godot::Node *p_root);
    void _apply_deltas_to_subtree(
        godot::Node *p_root,
        const std::vector<core::EvaluatedMetamorphicNodeDelta> &p_deltas,
        bool p_any_sym_broken
    );

protected:
    static void _bind_methods();

public:
    MetamorphicContainer3D() = default;
    ~MetamorphicContainer3D() override;

    /** @brief Assigns the `MetamorphicMutationResource` evaluated across `mutation_phase`. */
    void set_mutation_profile(const godot::Ref<MetamorphicMutationResource> &p_profile);
    /** @brief Returns the assigned `MetamorphicMutationResource`. */
    [[nodiscard]] godot::Ref<MetamorphicMutationResource> get_mutation_profile() const { return mutation_profile_; }

    /** @brief Sets the normalized mutation progression phase (`0.0..1.0`) and refits children. */
    void set_mutation_phase(real_t p_phase);
    /** @brief Returns the normalized mutation progression phase (`0.0..1.0`). */
    [[nodiscard]] real_t get_mutation_phase() const noexcept { return mutation_phase_; }

    /** @brief Sets the deterministic seed forwarded to `mutation_profile_`. */
    void set_sporadic_seed(int p_seed);
    /** @brief Returns the deterministic sporadic mutation seed. */
    [[nodiscard]] int get_sporadic_seed() const noexcept { return sporadic_seed_; }

    /** @brief Enables or disables unlocking child `SymmetricalContainer3D` nodes when symmetry breaks. */
    void set_auto_unlock_symmetry(bool p_unlock);
    /** @brief Returns `true` if `SymmetricalContainer3D` locks are automatically fractured. */
    [[nodiscard]] bool get_auto_unlock_symmetry() const noexcept { return auto_unlock_symmetry_; }

    /** @brief Captures rest transforms, symmetry locks, and container parameters for non-destructive reset. */
    void capture_baseline();
    /** @brief Restores child subtrees to the last captured baseline state. */
    void reset_to_baseline();

    /** @brief Evaluates the active mutation profile from `p_baseline` into `p_target` `FormScaffoldResource`. */
    void apply_to_scaffold_resource(
        const godot::Ref<FormScaffoldResource> &p_target,
        const godot::Ref<FormScaffoldResource> &p_baseline
    ) const;

    void refit_children_3d() override;
};

} // namespace ideam::godot_ext
