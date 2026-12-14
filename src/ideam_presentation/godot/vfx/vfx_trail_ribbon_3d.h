#pragma once

/**
 * @file vfx_trail_ribbon_3d.h
 * @brief DOD ring-history trail ribbon generator (`VfxTrailRibbon3D`) producing
 *        camera-billboarded or velocity/world-up triangle-list `ArrayMesh` ribbons.
 *
 * @note Thread-safety: Scene-tree Node managing `MeshInstance3D` and `ArrayMesh`;
 *       all methods must run on the Godot main thread.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"
#include "godot/vfx/vfx_dod.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief SceneTree ring-history trail ribbon renderer backed by `VfxDOD`.
 */
class IDEAM_PRESENTATION_API VfxTrailRibbon3D : public godot::Node3D {
    GDCLASS(VfxTrailRibbon3D, godot::Node3D)

public:
    enum AlignmentMode : int32_t {
        ALIGN_CAMERA_BILLBOARD = static_cast<int32_t>(core::VfxTrailAlignmentMode::CAMERA_BILLBOARD),
        ALIGN_VELOCITY_UP      = static_cast<int32_t>(core::VfxTrailAlignmentMode::VELOCITY_UP),
        ALIGN_WORLD_UP         = static_cast<int32_t>(core::VfxTrailAlignmentMode::WORLD_UP)
    };

private:
    bool enabled_                 = true;
    bool emitting_                = true;
    bool auto_process_            = true;
    godot::NodePath follow_target_path_;
    int32_t alignment_mode_       = ALIGN_CAMERA_BILLBOARD;
    int32_t history_steps_        = 24;
    float head_half_width_        = 0.15f;
    float tail_half_width_        = 0.01f;
    float min_segment_length_     = 0.02f;
    float uv_tile_v_              = 1.0f;
    godot::Ref<godot::Material> ribbon_material_;

    std::vector<godot::Vector3> history_points_;
    uint32_t emitted_vertex_count_ = 0u;
    bool coordinator_managed_      = false;

    godot::ObjectID mesh_instance_id_;
    godot::Ref<godot::ArrayMesh> array_mesh_;

    void _update_process_flag();
    void _ensure_mesh_instance();

protected:
    static void _bind_methods();

public:
    VfxTrailRibbon3D() = default;
    ~VfxTrailRibbon3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_emitting(bool p_emitting);
    [[nodiscard]] bool is_emitting() const noexcept { return emitting_; }

    void set_auto_process(bool p_auto);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    void set_follow_target_path(const godot::NodePath &p_path);
    [[nodiscard]] godot::NodePath get_follow_target_path() const { return follow_target_path_; }

    void set_alignment_mode(int32_t p_mode);
    [[nodiscard]] int32_t get_alignment_mode() const noexcept { return alignment_mode_; }

    void set_history_steps(int32_t p_steps);
    [[nodiscard]] int32_t get_history_steps() const noexcept { return history_steps_; }

    void set_head_half_width(float p_width);
    [[nodiscard]] float get_head_half_width() const noexcept { return head_half_width_; }

    void set_tail_half_width(float p_width);
    [[nodiscard]] float get_tail_half_width() const noexcept { return tail_half_width_; }

    void set_min_segment_length(float p_len);
    [[nodiscard]] float get_min_segment_length() const noexcept { return min_segment_length_; }

    void set_uv_tile_v(float p_tile);
    [[nodiscard]] float get_uv_tile_v() const noexcept { return uv_tile_v_; }

    void set_ribbon_material(const godot::Ref<godot::Material> &p_mat);
    [[nodiscard]] godot::Ref<godot::Material> get_ribbon_material() const { return ribbon_material_; }

    /** @brief Appends a new head position into the trail history if moved past `min_segment_length`. */
    void sample_point(const godot::Vector3 &p_world_pos);

    /** @brief Regenerates triangle-list ribbon geometry facing `p_camera_origin` and returns emitted vertex count. */
    int32_t rebuild_mesh(const godot::Vector3 &p_camera_origin);

    /** @brief Coordinator entry point regenerating ribbon geometry via a shared `VfxDOD` instance. */
    int32_t rebuild_mesh_with_dod(const godot::Vector3 &p_camera_origin, VfxDOD *p_opt_dod);

    /** @brief Clears trail history and mesh surfaces. */
    void clear_trail();

    [[nodiscard]] int32_t get_emitted_vertex_count() const noexcept { return static_cast<int32_t>(emitted_vertex_count_); }

    void set_coordinator_managed(bool p_managed);
    [[nodiscard]] bool is_coordinator_managed() const noexcept { return coordinator_managed_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::VfxTrailRibbon3D::AlignmentMode);
