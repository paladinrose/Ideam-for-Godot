#pragma once

/**
 * @file symmetrical_container_3d.h
 * @brief Biological & Hierarchical Symmetry Layout Container (`SymmetricalContainer3D`)
 *        in `src/ideam_spatial/godot/design/`.
 *
 * Enforces right-handed spatial & nested-container lockstep across paired anatomical
 * subtrees (Bilateral X/Y/Z, Radial-N, Glide-Alternating, and Central Inversion)
 * without ever using negative scale (`det > 0`).
 *
 * @note Thread-safety: SceneTree operations must occur on the Godot main thread.
 */

#include "export.h"
#include "godot/design/container_3d.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Symmetry transformation mode applied by `SymmetricalContainer3D`.
 */
enum SymmetryContainerMode : int32_t {
    SYM_MODE_BILATERAL_X       = 0, ///< Mirror across YZ plane (X = 0).
    SYM_MODE_BILATERAL_Y       = 1, ///< Mirror across XZ plane (Y = 0).
    SYM_MODE_BILATERAL_Z       = 2, ///< Mirror across XY plane (Z = 0).
    SYM_MODE_RADIAL_N          = 3, ///< N-fold rotational symmetry around Y axis.
    SYM_MODE_GLIDE_ALTERNATING = 4, ///< Bilateral X mirror + alternating glide offset.
    SYM_MODE_CENTRAL_INVERSION = 5  ///< Point reflection through local origin.
};

/**
 * @brief `Container3D` maintaining right-handed lockstep across paired symmetric child subtrees.
 */
class IDEAM_SPATIAL_API SymmetricalContainer3D : public Container3D {
    GDCLASS(SymmetricalContainer3D, Container3D)

private:
    SymmetryContainerMode symmetry_mode_ = SYM_MODE_BILATERAL_X;
    int radial_fold_count_               = 2;
    godot::Vector3 glide_offset_         = godot::Vector3(0.0f, 0.15f, 0.0f);
    bool symmetry_locked_                = true;
    bool clamp_midline_children_         = true;
    godot::Dictionary pair_registry_;

    bool is_syncing_lockstep_            = false;

    void _connect_descendant_containers(godot::Node *p_node);
    void _disconnect_descendant_containers(godot::Node *p_node);
    void _on_descendant_container_layout_changed(godot::Object *p_container);

    [[nodiscard]] godot::Node3D *_find_direct_branch_ancestor(godot::Node *p_node) const;
    [[nodiscard]] godot::String _resolve_partner_branch_name(const godot::String &p_branch_name) const;
    [[nodiscard]] static godot::String _swap_lr_name(const godot::String &p_name);

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    SymmetricalContainer3D() = default;
    ~SymmetricalContainer3D() override = default;

    /** @brief Sets the symmetry reflection/rotation mode. */
    void set_symmetry_mode(SymmetryContainerMode p_mode);
    /** @brief Returns the active symmetry reflection/rotation mode. */
    [[nodiscard]] SymmetryContainerMode get_symmetry_mode() const noexcept { return symmetry_mode_; }

    /** @brief Sets rotational fold count for `SYM_MODE_RADIAL_N` (`2..16`). */
    void set_radial_fold_count(int p_folds);
    /** @brief Returns rotational fold count for `SYM_MODE_RADIAL_N`. */
    [[nodiscard]] int get_radial_fold_count() const noexcept { return radial_fold_count_; }

    /** @brief Sets glide translation offset applied in `SYM_MODE_GLIDE_ALTERNATING`. */
    void set_glide_offset(const godot::Vector3 &p_offset);
    /** @brief Returns glide translation offset. */
    [[nodiscard]] godot::Vector3 get_glide_offset() const noexcept { return glide_offset_; }

    /** @brief Enables or disables lockstep mirroring across pairs. */
    void set_symmetry_locked(bool p_locked);
    /** @brief Returns `true` if lockstep mirroring is active. */
    [[nodiscard]] bool is_symmetry_locked() const noexcept { return symmetry_locked_; }

    /** @brief Enables or disables snapping unpaired midline children onto the symmetry plane. */
    void set_clamp_midline_children(bool p_clamp);
    /** @brief Returns `true` if unpaired midline children snap to the symmetry plane. */
    [[nodiscard]] bool get_clamp_midline_children() const noexcept { return clamp_midline_children_; }

    /** @brief Sets explicit child pair mappings (`String(name_a) -> String(name_b)`). */
    void set_pair_registry(const godot::Dictionary &p_reg);
    /** @brief Returns explicit child pair mappings. */
    [[nodiscard]] godot::Dictionary get_pair_registry() const { return pair_registry_; }

    /** @brief Explicitly pairs two named child branches for lockstep mirroring. */
    void register_symmetry_pair(const godot::String &p_name_a, const godot::String &p_name_b);
    /** @brief Removes an explicit symmetry pairing by branch name. */
    void unregister_symmetry_pair(const godot::String &p_name);

    /** @brief Locates the mirrored partner node corresponding to `p_node`, if any. */
    [[nodiscard]] godot::Node3D *find_mirror_partner_node(godot::Node3D *p_node) const;

    /**
     * @brief Right-handed mirror of `p_xform` across the configured symmetry plane/mode.
     *        Preserves positive scale (`det > 0`) so normals, colliders, and bones never invert.
     */
    [[nodiscard]] static godot::Transform3D mirror_transform_right_handed(
        const godot::Transform3D &p_xform,
        SymmetryContainerMode p_mode,
        const godot::Vector3 &p_glide_offset = godot::Vector3()
    );

    /** @brief Maps `p_mode` to the primary mirror axis index (`0=X, 1=Y, 2=Z`). */
    [[nodiscard]] static int get_mirror_axis_index(SymmetryContainerMode p_mode) noexcept;

    /**
     * @brief Propagates spatial transform and nested `Container3D` layout parameters from
     *        `p_edited_node` to its mirror partner in lockstep.
     */
    bool propagate_subtree_edit(godot::Node3D *p_edited_node);

    /** @brief Synchronizes all paired direct child branches once from primary to partner. */
    void sync_all_pairs();
    void refit_children_3d() override;

    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SymmetryContainerMode);
