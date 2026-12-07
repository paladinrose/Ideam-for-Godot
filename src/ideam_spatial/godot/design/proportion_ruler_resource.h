#pragma once

/**
 * @file proportion_ruler_resource.h
 * @brief Godot `Resource` wrapping `ideam::core::ProportionRulerGraph` (`src/ideam_spatial/godot/design/`).
 *
 * Exposes relational proportion-ruler DAGs across all Andrew Loomis body plans
 * (Biped, Quadruped, Avian, Serpentine) and domain-general Props/Architecture (Chair/Custom),
 * with `IdeamUndoRedo` and `IdeamTutorials` help-topic hooks.
 *
 * @note Thread-safety: Resource mutations must occur on the Godot main thread.
 */

#include "export.h"
#include "core/design/proportion_ruler_graph.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Canonical measurement unit category exposed for `ProportionRulerGraphResource`.
 */
enum ProportionRulerUnitType : int32_t {
    RULER_UNIT_HEAD_HEIGHT     = 0,
    RULER_UNIT_SHOULDER_HEIGHT = 1,
    RULER_UNIT_KEEL_LENGTH     = 2,
    RULER_UNIT_SKULL_LENGTH    = 3,
    RULER_UNIT_SEAT_HEIGHT     = 4,
    RULER_UNIT_CUSTOM          = 5
};

/**
 * @brief Standard Andrew Loomis biped proportion presets exposed to GDScript.
 */
enum LoomisBipedCanonPreset : int32_t {
    LOOMIS_BIPED_CHILD_5H      = 0,
    LOOMIS_BIPED_NORMAL_7_5H   = 1,
    LOOMIS_BIPED_IDEALISTIC_8H = 2,
    LOOMIS_BIPED_HEROIC_8_5H   = 3,
    LOOMIS_BIPED_STYLIZED_4_5H = 4
};

/**
 * @brief Godot `Resource` facade for a topological `ProportionRulerGraph` proportion DAG.
 */
class IDEAM_SPATIAL_API ProportionRulerGraphResource : public godot::Resource {
    GDCLASS(ProportionRulerGraphResource, godot::Resource)

private:
    core::ProportionRulerGraph core_graph_;
    godot::Ref<IdeamUndoRedo> undo_redo_;
    godot::StringName help_topic_id_;
    godot::PackedStringArray semantic_tags_;

protected:
    static void _bind_methods();

public:
    ProportionRulerGraphResource();
    ~ProportionRulerGraphResource() override = default;

    /** @brief Returns a read-only reference to the underlying `core::ProportionRulerGraph`. */
    [[nodiscard]] const core::ProportionRulerGraph &get_core_graph() const noexcept { return core_graph_; }
    /** @brief Returns a mutable reference to the underlying `core::ProportionRulerGraph`. */
    [[nodiscard]] core::ProportionRulerGraph &get_core_graph_mut() noexcept { return core_graph_; }
    /** @brief Replaces the underlying core graph, evaluates it, and emits `changed`. */
    void set_core_graph(const core::ProportionRulerGraph &p_graph);

    /** @brief Sets the human-readable canon label. */
    void set_canon_name(const godot::String &p_name);
    /** @brief Returns the human-readable canon label. */
    [[nodiscard]] godot::String get_canon_name() const;

    /** @brief Sets the canonical root measurement unit category. */
    void set_unit_type(ProportionRulerUnitType p_type);
    /** @brief Returns the canonical root measurement unit category. */
    [[nodiscard]] ProportionRulerUnitType get_unit_type() const noexcept;

    /** @brief Sets the root canonical unit length in meters and re-evaluates the DAG. */
    void set_base_unit_meters(real_t p_meters);
    /** @brief Returns the root canonical unit length in meters. */
    [[nodiscard]] real_t get_base_unit_meters() const noexcept;

    /** @brief Attaches an `IdeamUndoRedo` instance for inspector/editor actions. */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_ur) { undo_redo_ = p_ur; }
    /** @brief Returns the attached `IdeamUndoRedo` instance, if any. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    /** @brief Sets the Help/Tutorials topic identifier. */
    void set_help_topic_id(const godot::StringName &p_topic) { help_topic_id_ = p_topic; }
    /** @brief Returns the Help/Tutorials topic identifier. */
    [[nodiscard]] godot::StringName get_help_topic_id() const;

    /** @brief Sets semantic rubric tags associated with this ruler graph. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags);
    /** @brief Returns semantic rubric tags associated with this ruler graph. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Adds a relational ruler node and re-evaluates the DAG. */
    int add_ruler_node(
        const godot::String &p_name,
        int p_parent_id,
        real_t p_ratio,
        real_t p_bias = 0.0f,
        bool p_is_landmark = false
    );
    /** @brief Updates a node's parent multiplier and re-evaluates. */
    bool set_node_ratio(int p_node_id, real_t p_ratio);
    /** @brief Updates a node's additive meter bias and re-evaluates. */
    bool set_node_bias(int p_node_id, real_t p_bias);
    /** @brief Toggles whether a node appears as a landmark tick on ruler staves. */
    bool set_node_landmark(int p_node_id, bool p_is_landmark);
    /** @brief Removes a node by index and re-evaluates remaining nodes. */
    bool remove_ruler_node(int p_node_id);
    /** @brief Evaluates the topological DAG and emits `changed`. */
    bool evaluate();

    /** @brief Looks up a node's evaluated meter value by name, or returns `p_fallback`. */
    [[nodiscard]] real_t get_value_by_name(const godot::String &p_name, real_t p_fallback = 0.0f) const;
    /** @brief Returns an array of landmark dictionaries (`id`, `name`, `ratio`, `computed_value`). */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_landmarks() const;
    /** @brief Returns all ruler nodes as dictionaries. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_all_nodes() const;

    /** @brief Populates a canonical Loomis biped proportion graph. */
    void setup_loomis_biped(LoomisBipedCanonPreset p_preset = LOOMIS_BIPED_NORMAL_7_5H, real_t p_head_height_m = 0.23f);
    /** @brief Populates a canonical Loomis quadruped proportion graph. */
    void setup_loomis_quadruped(real_t p_shoulder_height_m = 0.80f);
    /** @brief Populates a canonical Loomis avian proportion graph. */
    void setup_loomis_avian(real_t p_keel_length_m = 0.22f);
    /** @brief Populates a canonical Loomis serpentine proportion graph. */
    void setup_loomis_serpentine(real_t p_skull_length_m = 0.14f);
    /** @brief Populates an ergonomic chair prop proportion graph. */
    void setup_prop_chair(real_t p_seat_height_m = 0.45f);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ProportionRulerUnitType);
VARIANT_ENUM_CAST(ideam::godot_ext::LoomisBipedCanonPreset);
