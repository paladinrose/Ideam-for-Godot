#pragma once

/**
 * @file form_scaffold_node_3d.h
 * @brief 3D Volumetric Loomis Scaffold SceneTree Node (`FormScaffoldNode3D`) and
 *        Trans-Environment 3D Gizmo (`FormScaffoldGizmo`) in `src/ideam_spatial/godot/design/`.
 *
 * @note Thread-safety: SceneTree nodes and gizmos must be used on the Godot main thread.
 */

#include "export.h"
#include "godot/design/form_scaffold_resource.h"
#include "godot/gizmos/ideam_gizmo.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <functional>

namespace ideam::godot_ext {

/**
 * @brief Renders a live `FormScaffoldResource` via `RenderingServer` and exports `Skeleton3D` / ragdoll plans.
 */
class IDEAM_SPATIAL_API FormScaffoldNode3D : public godot::Node3D {
    GDCLASS(FormScaffoldNode3D, godot::Node3D)

private:
    godot::Ref<FormScaffoldResource> scaffold_;
    int preview_subdivs_          = 10;
    bool show_proportion_ruler_   = true;
    bool show_balance_plumb_line_ = true;
    bool show_bone_hierarchy_     = true;

    godot::Ref<godot::Material> material_override_;
    godot::Ref<godot::ArrayMesh> preview_mesh_;
    godot::RID mesh_instance_rid_;

    void _on_scaffold_changed();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    FormScaffoldNode3D();
    ~FormScaffoldNode3D() override;

    /** @brief Binds the `FormScaffoldResource` visualized and exported by this node. */
    void set_scaffold(const godot::Ref<FormScaffoldResource> &p_scaffold);
    /** @brief Returns the bound `FormScaffoldResource`. */
    [[nodiscard]] godot::Ref<FormScaffoldResource> get_scaffold() const { return scaffold_; }

    /** @brief Sets surface tessellation subdivision resolution (`4..24`). */
    void set_preview_subdivs(int p_subdivs);
    /** @brief Returns surface tessellation subdivision resolution. */
    [[nodiscard]] int get_preview_subdivs() const noexcept { return preview_subdivs_; }

    /** @brief Toggles rendering of the Loomis proportion ruler staff in `FormScaffoldGizmo`. */
    void set_show_proportion_ruler(bool p_show);
    /** @brief Returns `true` if the proportion ruler staff is shown. */
    [[nodiscard]] bool get_show_proportion_ruler() const noexcept { return show_proportion_ruler_; }

    /** @brief Toggles rendering of the Center-of-Gravity plumb line in `FormScaffoldGizmo`. */
    void set_show_balance_plumb_line(bool p_show);
    /** @brief Returns `true` if the balance plumb line is shown. */
    [[nodiscard]] bool get_show_balance_plumb_line() const noexcept { return show_balance_plumb_line_; }

    /** @brief Toggles rendering of socket/bone hierarchy links and node handles. */
    void set_show_bone_hierarchy(bool p_show);
    /** @brief Returns `true` if bone hierarchy links are shown. */
    [[nodiscard]] bool get_show_bone_hierarchy() const noexcept { return show_bone_hierarchy_; }

    /** @brief Sets an optional `Material` override for the `RenderingServer` preview instance. */
    void set_material_override(const godot::Ref<godot::Material> &p_mat);
    /** @brief Returns the optional `Material` override. */
    [[nodiscard]] godot::Ref<godot::Material> get_material_override() const { return material_override_; }

    /** @brief Returns the latest tessellated `ArrayMesh` preview. */
    [[nodiscard]] godot::Ref<godot::ArrayMesh> get_preview_mesh() const { return preview_mesh_; }
    /** @brief Samples a world-space curvilinear `Transform3D` surface frame on `p_node_id` at `(p_u, p_v)`. */
    [[nodiscard]] godot::Transform3D sample_world_scaffold_frame(int p_node_id, real_t p_u, real_t p_v) const;

    /** @brief Builds a new Godot `Skeleton3D` node matching the scaffold's `SocketPod` hierarchy. */
    [[nodiscard]] godot::Skeleton3D *build_skeleton_3d() const;
    /** @brief Returns ragdoll collider and joint-limit descriptors derived from the scaffold. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> build_ragdoll_collider_descriptors() const;

    /** @brief Rebuilds `preview_mesh_` from `scaffold_` and updates the `RenderingServer` instance. */
    void rebuild_preview();
};

/**
 * @brief Trans-environment Loomis Form Scaffold Gizmo (`IdeamGizmo` subclass).
 *
 * Supports an optional offset clamp callback (used by `BodyPlanResource` in `IdeamCharacters`).
 */
class IDEAM_SPATIAL_API FormScaffoldGizmo : public IdeamGizmo {
    GDCLASS(FormScaffoldGizmo, IdeamGizmo)

public:
    static constexpr int32_t HANDLE_NODE_BASE = 0;

    using OffsetClampCallback = std::function<godot::Vector3(int p_node_id, const godot::Vector3 &p_proposed, bool &r_clamped)>;

private:
    struct ScaffoldDragState {
        int node_id = -1;
        godot::Vector3 initial_local_offset;
        bool active = false;
        bool limit_reached = false;
    };

    mutable godot::HashMap<uint64_t, ScaffoldDragState> active_drags_;
    OffsetClampCallback offset_clamp_cb_;

protected:
    static void _bind_methods() {}

public:
    FormScaffoldGizmo() = default;
    ~FormScaffoldGizmo() override = default;

    /** @brief Installs an optional constraint callback clamping dragged node offsets. */
    void set_offset_clamp_callback(OffsetClampCallback p_cb) { offset_clamp_cb_ = std::move(p_cb); }

    [[nodiscard]] bool can_handle(godot::Node3D *p_target) const override;
    [[nodiscard]] godot::String get_gizmo_name() const override;
    [[nodiscard]] int32_t get_priority() const override;

    void build_draw_list(
        godot::Node3D *p_target,
        IdeamGizmoDrawList &r_out,
        const GizmoViewState &p_view
    ) const override;

    [[nodiscard]] godot::String get_handle_name(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        bool p_secondary
    ) const override;

    [[nodiscard]] godot::Variant get_handle_value(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        bool p_secondary
    ) const override;

    void on_handle_drag_begin(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        const GizmoRay &p_ray
    ) override;

    void on_handle_drag_update(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        const GizmoRay &p_ray,
        godot::BitField<godot::KeyModifierMask> p_modifiers
    ) override;

    void on_handle_drag_commit(
        godot::Node3D *p_target,
        int32_t p_handle_id,
        bool p_cancel
    ) override;
};

} // namespace ideam::godot_ext
