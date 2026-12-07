#pragma once

/**
 * @file spline_cage_volume_resource.h
 * @brief Godot `Resource` wrapping `ideam::core::SplineCageVolume3D<real_t>`.
 *
 * Exposes a multi-spline volumetric cage (`meridians`, `latitudes`, `latitude_v_params`)
 * with `.tres`/`.res` serialization, automatic pole/junction pinning and bilateral X-symmetry,
 * atomic `IdeamUndoRedo` snapshot commits, curvilinear frame sampling, and `SurfaceMeshUpload`
 * quad `ArrayMesh` generation.
 *
 * @note Thread-safety: Resource mutations and `ArrayMesh` uploads must run on the Godot main thread.
 */

#include "export.h"
#include "core/splines/spline_cage_3d.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Multi-spline sculptural 3D volume `Resource` for cages, CSG leaves, and organic forms.
 */
class IDEAM_SPATIAL_API SplineCageVolumeResource : public godot::Resource {
    GDCLASS(SplineCageVolumeResource, godot::Resource)

private:
    using CoreCage = core::SplineCageVolume3D<real_t>;

    godot::TypedArray<Spline3DResource> meridians_;
    godot::TypedArray<Spline3DResource> latitudes_;
    godot::PackedFloat32Array latitude_v_params_;
    bool bilateral_symmetry_ = true;
    godot::Color base_color_ = godot::Color(0.84f, 0.90f, 0.96f, 1.0f);

    mutable godot::Ref<IdeamUndoRedo> undo_redo_;

    mutable CoreCage core_cage_;
    mutable bool core_dirty_  = true;
    bool is_propagating_edit_ = false;

    void _connect_spline(const godot::Ref<Spline3DResource> &p_spline);
    void _disconnect_spline(const godot::Ref<Spline3DResource> &p_spline);
    void _disconnect_all();
    void _on_child_spline_changed();
    void _sync_core() const;
    void _pull_from_core_into_resources();
    [[nodiscard]] godot::Ref<IdeamUndoRedo> _resolve_undo_redo() const;

protected:
    static void _bind_methods();

public:
    SplineCageVolumeResource();
    ~SplineCageVolumeResource() override;

    // --- Direct Core Accessors ---
    [[nodiscard]] const CoreCage &get_core_cage() const;
    void set_from_core_cage(const core::SplineCageVolume3D<float> &p_core);
    [[nodiscard]] core::SplineCageVolume3D<float> to_core_cage_float() const;

    // --- Serialized Properties ---
    void set_meridians(const godot::TypedArray<Spline3DResource> &p_meridians);
    [[nodiscard]] godot::TypedArray<Spline3DResource> get_meridians() const { return meridians_; }

    void set_latitudes(const godot::TypedArray<Spline3DResource> &p_latitudes);
    [[nodiscard]] godot::TypedArray<Spline3DResource> get_latitudes() const { return latitudes_; }

    void set_latitude_v_params(const godot::PackedFloat32Array &p_params);
    [[nodiscard]] godot::PackedFloat32Array get_latitude_v_params() const { return latitude_v_params_; }

    void set_bilateral_symmetry(bool p_enable);
    [[nodiscard]] bool get_bilateral_symmetry() const noexcept { return bilateral_symmetry_; }

    void set_base_color(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_base_color() const noexcept { return base_color_; }

    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_ur) { undo_redo_ = p_ur; }
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const;

    // --- Slot Indexing & Coupled Cage Editing ---
    [[nodiscard]] int get_meridian_count() const { return static_cast<int>(meridians_.size()); }
    [[nodiscard]] int get_latitude_count() const { return static_cast<int>(latitudes_.size()); }
    [[nodiscard]] int get_total_spline_count() const { return get_meridian_count() + get_latitude_count(); }
    [[nodiscard]] godot::Ref<Spline3DResource> get_spline_at_slot(int p_slot_index) const;
    [[nodiscard]] bool is_slot_meridian(int p_slot_index) const noexcept {
        return p_slot_index >= 0 && p_slot_index < static_cast<int>(meridians_.size());
    }

    /**
     * @brief Returns `true` if `(p_slot_index, p_point_index)` is the canonical handle owner
     *        for its pin group (prevents duplicate handles at shared poles and intersections).
     */
    [[nodiscard]] bool is_canonical_slot_point(int p_slot_index, int p_point_index) const;

    /**
     * @brief Propagates an anchor edit on `p_slot_index`/`p_point_index` to all pinned mates
     *        and optionally mirrors across `X = 0` when `bilateral_symmetry` is enabled.
     */
    void propagate_slot_point_edit(
        int p_slot_index,
        int p_point_index,
        const godot::Vector3 &p_new_pos,
        bool p_apply_symmetry = true
    );

    void rebuild_junction_pins(real_t p_tolerance = static_cast<real_t>(1e-3));

    // --- Atomic Multi-Spline Snapshot Undo/Redo ---
    [[nodiscard]] godot::Dictionary get_snapshot_state() const;
    void apply_snapshot_state(const godot::Dictionary &p_state);
    void commit_snapshot_action(
        const godot::String &p_action_name,
        const godot::Dictionary &p_before_state,
        const godot::Dictionary &p_after_state
    );

    // --- Presets, Surface Queries & Mesh Generation ---
    void setup_ellipsoid_cage(
        const godot::Vector3 &p_half_extents = godot::Vector3(0.45f, 0.65f, 0.40f),
        real_t p_egg_taper = static_cast<real_t>(0.15),
        int p_meridians = 4,
        int p_latitudes = 1
    );

    [[nodiscard]] godot::Vector3 sample_position(real_t p_u, real_t p_v) const;
    [[nodiscard]] godot::Transform3D sample_frame(real_t p_u, real_t p_v) const;
    [[nodiscard]] godot::Ref<godot::ArrayMesh> build_array_mesh(int p_u_subdivs = 16, int p_v_subdivs = 12) const;
};

} // namespace ideam::godot_ext
