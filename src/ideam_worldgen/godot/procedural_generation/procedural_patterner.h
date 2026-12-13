#pragma once

/**
 * @file procedural_patterner.h
 * @brief Reflection harvester (`ProceduralPatterner`) synthesizing a `ProceduralPattern` from Godot scenes/objects.
 */

#include "export.h"
#include "godot/procedural_generation/analysis_rule.h"
#include "godot/procedural_generation/procedural_pattern.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Evaluates an `AnalysisStyle` over `PackedScene`, live `Object` trees, or hierarchy dicts to build a `ProceduralPattern`.
 */
class IDEAM_WORLDGEN_API ProceduralPatterner : public godot::RefCounted {
    GDCLASS(ProceduralPatterner, godot::RefCounted)

private:
    godot::Ref<AnalysisStyle> analysis_style_;

protected:
    static void _bind_methods();

public:
    ProceduralPatterner()           = default;
    ~ProceduralPatterner() override = default;

    void set_analysis_style(const godot::Ref<AnalysisStyle> &p_style) { analysis_style_ = p_style; }
    [[nodiscard]] godot::Ref<AnalysisStyle> get_analysis_style() const { return analysis_style_; }

    /** @brief Harvests node hierarchy, groups, and properties directly from `PackedScene::get_state()`. */
    [[nodiscard]] godot::Ref<ProceduralPattern> create_pattern_from_packed_scene(
        const godot::Ref<godot::PackedScene> &p_scene
    ) const;

    /** @brief Harvests live `Node`/`Object` hierarchy and optional `IdeamLinguistics` seme metadata. */
    [[nodiscard]] godot::Ref<ProceduralPattern> create_pattern_from_object(
        godot::Object *p_root_object
    ) const;

    /** @brief Synthesizes a `ProceduralPattern` from an array of `{class_name, node_name, parent_index}` dictionaries. */
    [[nodiscard]] godot::Ref<ProceduralPattern> create_pattern_from_hierarchy_dicts(
        const godot::Array &p_hierarchy_nodes
    ) const;
};

} // namespace ideam::godot_ext
