#pragma once

/**
 * @file spatial_scene_tree_visualizer_3d.h
 * @brief In-scene 3D SceneTree hierarchy line and directional chevron visualizer for VR and runtime viewports.
 *
 * Renders color-coded parent -> child connection segments directly in 3D space with directional
 * chevron arrowheads spaced along each edge, selected-lineage highlighting, optional X-ray depth
 * override, and a single batched `ImmediateMesh` draw call per refresh.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated and drawn on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/immediate_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Edge coloring mode used by `SpatialSceneTreeVisualizer3D`.
 */
enum SceneTreeColorMode : int32_t {
    TREE_COLOR_BY_NODE_TYPE = 0, ///< Distinct colors for Mesh, Physics/Area, Light/Camera, and generic Node3D.
    TREE_COLOR_BY_DEPTH     = 1  ///< Smooth HSV hue gradient across hierarchy depth.
};

/**
 * @brief Draws 3D parent-to-child hierarchy lines and animated directional chevrons via a single `ImmediateMesh`.
 */
class IDEAM_FOUNDATION_API SpatialSceneTreeVisualizer3D : public godot::Node3D {
    GDCLASS(SpatialSceneTreeVisualizer3D, godot::Node3D)

private:
    godot::ObjectID target_root_id_;
    godot::ObjectID selected_node_id_;

    bool visualizer_enabled_ = true;
    bool xray_no_depth_test_ = true;
    SceneTreeColorMode color_mode_ = TREE_COLOR_BY_NODE_TYPE;

    float arrow_spacing_ = 0.65f;      ///< Meters between directional arrowheads along each segment.
    float arrow_size_ = 0.06f;         ///< Half-width / length of chevron arrowheads in meters.
    float min_edge_length_ = 0.02f;    ///< Skip coincident parent/child origins.
    float refresh_interval_sec_ = 0.05f;
    float refresh_accum_ = 0.0f;
    bool animate_arrow_flow_ = true;
    float arrow_flow_speed_ = 0.35f;   ///< Meters/sec parent -> child flow phase.
    float arrow_flow_phase_ = 0.0f;

    godot::Color selected_lineage_color_ = godot::Color(1.0f, 0.85f, 0.22f, 1.0f);
    float unselected_alpha_scale_ = 0.45f;

    godot::MeshInstance3D *mesh_instance_ = nullptr;
    godot::Ref<godot::ImmediateMesh> immediate_mesh_;
    godot::Ref<godot::StandardMaterial3D> line_material_;

    // Reusable contiguous scratch buffer avoiding per-refresh heap allocations.
    std::vector<uint64_t> lineage_ids_scratch_;

    void _ensure_mesh_resources();
    void _update_material_flags();
    [[nodiscard]] godot::Color _resolve_edge_color(
        godot::Node3D *p_child,
        int32_t p_depth,
        bool p_in_selected_lineage,
        bool p_has_selection
    ) const;
    void _emit_directed_edge(
        const godot::Vector3 &p_from,
        const godot::Vector3 &p_to,
        const godot::Color &p_color,
        bool &r_surface_started
    );
    void _collect_selected_lineage(godot::Node *p_selected);
    [[nodiscard]] bool _is_in_selected_lineage(uint64_t p_instance_id) const;
    void _traverse_and_draw(
        godot::Node *p_node,
        godot::Node3D *p_nearest_parent_3d,
        int32_t p_depth,
        bool p_has_selection,
        bool &r_surface_started
    );

protected:
    static void _bind_methods();

public:
    SpatialSceneTreeVisualizer3D() = default;
    ~SpatialSceneTreeVisualizer3D() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    /** @brief Sets the root `Node` whose spatial hierarchy is visualized. */
    void set_target_root(godot::Node *p_root);
    /** @brief Returns the active target root `Node`, or `nullptr`. */
    [[nodiscard]] godot::Node *get_target_root() const;

    /** @brief Highlights the ancestor and descendant lineage of `p_node`. */
    void set_selected_node(godot::Node *p_node);
    /** @brief Returns the currently highlighted `Node`, or `nullptr`. */
    [[nodiscard]] godot::Node *get_selected_node() const;

    /** @brief Enables or disables rendering of hierarchy connection lines. */
    void set_visualizer_enabled(bool p_enabled);
    /** @brief Returns `true` when the 3D scene-tree visualizer is enabled. */
    [[nodiscard]] bool is_visualizer_enabled() const noexcept { return visualizer_enabled_; }

    /** @brief Enables or disables `FLAG_DISABLE_DEPTH_TEST` (X-ray visibility through geometry). */
    void set_xray_no_depth_test(bool p_xray);
    /** @brief Returns `true` when X-ray depth override is enabled. */
    [[nodiscard]] bool get_xray_no_depth_test() const noexcept { return xray_no_depth_test_; }

    /** @brief Sets the hierarchy edge coloring mode (`TREE_COLOR_BY_NODE_TYPE` or `TREE_COLOR_BY_DEPTH`). */
    void set_color_mode(SceneTreeColorMode p_mode);
    /** @brief Returns the active `SceneTreeColorMode`. */
    [[nodiscard]] SceneTreeColorMode get_color_mode() const noexcept { return color_mode_; }

    /** @brief Sets directional chevron spacing in meters (`[0.1, 5.0]`, clamped). */
    void set_arrow_spacing(float p_spacing);
    /** @brief Returns directional chevron spacing in meters. */
    [[nodiscard]] float get_arrow_spacing() const noexcept { return arrow_spacing_; }

    /** @brief Sets directional chevron half-width/length in meters (`[0.01, 0.5]`, clamped). */
    void set_arrow_size(float p_size);
    /** @brief Returns directional chevron size in meters. */
    [[nodiscard]] float get_arrow_size() const noexcept { return arrow_size_; }

    /** @brief Enables or disables continuous parent-to-child chevron flow animation. */
    void set_animate_arrow_flow(bool p_animate);
    /** @brief Returns `true` when chevron flow animation is enabled. */
    [[nodiscard]] bool get_animate_arrow_flow() const noexcept { return animate_arrow_flow_; }

    /** @brief Sets the rebuild interval in seconds (`[0.0, 1.0]`, clamped). */
    void set_refresh_interval_sec(float p_interval);
    /** @brief Returns the rebuild interval in seconds. */
    [[nodiscard]] float get_refresh_interval_sec() const noexcept { return refresh_interval_sec_; }

    /** @brief Immediately clears and rebuilds the batched `ImmediateMesh` line geometry. */
    void refresh_now();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SceneTreeColorMode);
