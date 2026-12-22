#pragma once

/**
 * @file container_3d.h
 * @brief 3D Layout Objects (`Container3D`, `BoxContainer3D`, `GridContainer3D`,
 *        `RadialContainer3D`, `SplineContainer3D`, `ProportionContainer3D`) and the
 *        Functional Shell Node (`SemanticStructure3D`) in `src/ideam_spatial/godot/design/`.
 *
 * @note Thread-safety: SceneTree nodes must be accessed on the Godot main thread.
 */

#include "export.h"
#include "core/design/design_common.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/design/proportion_ruler_resource.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base 3D layout container propagating spacing and mirrored layout contracts to child `Node3D`s.
 */
class IDEAM_SPATIAL_API Container3D : public godot::Node3D {
    GDCLASS(Container3D, godot::Node3D)

private:
    godot::Vector3 cell_spacing_ = godot::Vector3(1.0f, 1.0f, 1.0f);
    bool auto_refit_children_    = true;

protected:
    static void _bind_methods();

    void notify_layout_changed();

public:
    Container3D() = default;
    ~Container3D() override = default;

    /** @brief Sets spacing vector applied between laid-out children. */
    void set_cell_spacing(const godot::Vector3 &p_spacing);
    /** @brief Returns spacing vector applied between laid-out children. */
    [[nodiscard]] godot::Vector3 get_cell_spacing() const noexcept { return cell_spacing_; }

    /** @brief Enables or disables automatic child refit when layout properties change. */
    void set_auto_refit_children(bool p_auto);
    /** @brief Returns `true` if property mutations automatically trigger `refit_children_3d()`. */
    [[nodiscard]] bool get_auto_refit_children() const noexcept { return auto_refit_children_; }

    /** @brief Recomputes child transforms according to this container's layout algorithm. */
    virtual void refit_children_3d();

    /** @brief Exports layout parameters so a parent `SymmetricalContainer3D` can mirror this container in lockstep. */
    [[nodiscard]] virtual godot::Dictionary export_layout_params() const;
    /** @brief Applies mirrored layout parameters along `p_mirror_axis` (`0=X, 1=Y, 2=Z`) and refits children. */
    virtual void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis);
};

/**
 * @brief 1D linear stack container along `primary_axis` (`X=0, Y=1, Z=2`).
 */
class IDEAM_SPATIAL_API BoxContainer3D : public Container3D {
    GDCLASS(BoxContainer3D, Container3D)

private:
    int primary_axis_  = 1; ///< `0 = X, 1 = Y (Vertical), 2 = Z`
    bool center_align_ = false;

protected:
    static void _bind_methods();

public:
    BoxContainer3D() = default;
    ~BoxContainer3D() override = default;

    /** @brief Sets primary stacking axis (`0=X, 1=Y, 2=Z`). */
    void set_primary_axis(int p_axis);
    /** @brief Returns primary stacking axis (`0=X, 1=Y, 2=Z`). */
    [[nodiscard]] int get_primary_axis() const noexcept { return primary_axis_; }

    /** @brief Enables or disables centered alignment along the primary axis. */
    void set_center_align(bool p_center);
    /** @brief Returns `true` if children are center-aligned. */
    [[nodiscard]] bool get_center_align() const noexcept { return center_align_; }

    void refit_children_3d() override;
    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

/**
 * @brief 3D lattice grid container arranging children across `columns_x` and `rows_y`.
 */
class IDEAM_SPATIAL_API GridContainer3D : public Container3D {
    GDCLASS(GridContainer3D, Container3D)

private:
    int columns_x_ = 2;
    int rows_y_    = 1;

protected:
    static void _bind_methods();

public:
    GridContainer3D() = default;
    ~GridContainer3D() override = default;

    /** @brief Sets grid column count along X (`>= 1`). */
    void set_columns_x(int p_cols);
    /** @brief Returns grid column count along X. */
    [[nodiscard]] int get_columns_x() const noexcept { return columns_x_; }

    /** @brief Sets grid row count along Y (`>= 1`). */
    void set_rows_y(int p_rows);
    /** @brief Returns grid row count along Y. */
    [[nodiscard]] int get_rows_y() const noexcept { return rows_y_; }

    void refit_children_3d() override;
    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

/**
 * @brief Circular / helical arc layout container in XZ with optional height stepping.
 */
class IDEAM_SPATIAL_API RadialContainer3D : public Container3D {
    GDCLASS(RadialContainer3D, Container3D)

private:
    real_t radius_              = static_cast<real_t>(3.0);
    real_t arc_angle_degrees_   = static_cast<real_t>(360.0);
    real_t helix_height_step_   = static_cast<real_t>(0.0);
    real_t start_angle_degrees_ = static_cast<real_t>(0.0);
    bool mirror_arc_direction_  = false;

protected:
    static void _bind_methods();

public:
    RadialContainer3D() = default;
    ~RadialContainer3D() override = default;

    /** @brief Sets radial circle/helix radius in meters. */
    void set_radius(real_t p_radius);
    /** @brief Returns radial circle/helix radius in meters. */
    [[nodiscard]] real_t get_radius() const noexcept { return radius_; }

    /** @brief Sets total angular span in degrees (`1..360`). */
    void set_arc_angle_degrees(real_t p_degrees);
    /** @brief Returns total angular span in degrees. */
    [[nodiscard]] real_t get_arc_angle_degrees() const noexcept { return arc_angle_degrees_; }

    /** @brief Sets vertical helix increment per child in meters. */
    void set_helix_height_step(real_t p_step);
    /** @brief Returns vertical helix increment per child in meters. */
    [[nodiscard]] real_t get_helix_height_step() const noexcept { return helix_height_step_; }

    /** @brief Sets initial azimuth angle in degrees (`-360..360`). */
    void set_start_angle_degrees(real_t p_degrees);
    /** @brief Returns initial azimuth angle in degrees. */
    [[nodiscard]] real_t get_start_angle_degrees() const noexcept { return start_angle_degrees_; }

    /** @brief Reverses angular sweep direction (used for bilateral symmetry mirroring). */
    void set_mirror_arc_direction(bool p_mirror);
    /** @brief Returns `true` if angular sweep direction is reversed. */
    [[nodiscard]] bool get_mirror_arc_direction() const noexcept { return mirror_arc_direction_; }

    void refit_children_3d() override;
    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

/**
 * @brief Distributes child nodes along a polyline of 3D control points with scale tapering.
 */
class IDEAM_SPATIAL_API SplineContainer3D : public Container3D {
    GDCLASS(SplineContainer3D, Container3D)

private:
    godot::PackedVector3Array curve_points_3d_;
    float taper_scale_start_ = 1.0f;
    float taper_scale_end_   = 0.5f;

protected:
    static void _bind_methods();

public:
    SplineContainer3D() = default;
    ~SplineContainer3D() override = default;

    /** @brief Sets polyline control points along which children are interpolated. */
    void set_curve_points_3d(const godot::PackedVector3Array &p_points);
    /** @brief Returns polyline control points. */
    [[nodiscard]] godot::PackedVector3Array get_curve_points_3d() const { return curve_points_3d_; }

    /** @brief Sets uniform scale multiplier at the start (`t=0`) of the path. */
    void set_taper_scale_start(float p_start);
    /** @brief Returns uniform scale multiplier at the start of the path. */
    [[nodiscard]] float get_taper_scale_start() const noexcept { return taper_scale_start_; }

    /** @brief Sets uniform scale multiplier at the end (`t=1`) of the path. */
    void set_taper_scale_end(float p_end);
    /** @brief Returns uniform scale multiplier at the end of the path. */
    [[nodiscard]] float get_taper_scale_end() const noexcept { return taper_scale_end_; }

    void refit_children_3d() override;
    [[nodiscard]] godot::Dictionary export_layout_params() const override;
    void apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) override;
};

/**
 * @brief `Container3D` bound to a live `ProportionRulerGraphResource` driving child positions and scales.
 */
class IDEAM_SPATIAL_API ProportionContainer3D : public Container3D {
    GDCLASS(ProportionContainer3D, Container3D)

public:
    enum ProportionalAnchorMode : int32_t {
        ANCHOR_CENTER = 0,
        ANCHOR_BASE   = 1,
        ANCHOR_TOP    = 2
    };

private:
    godot::Ref<ProportionRulerGraphResource> ruler_graph_;
    godot::Dictionary child_bindings_;
    bool sync_child_scaffolds_ = true;
    bool is_refitting_         = false;

    void _on_ruler_graph_changed();

protected:
    static void _bind_methods();

public:
    ProportionContainer3D() = default;
    ~ProportionContainer3D() override;

    /** @brief Binds the `ProportionRulerGraphResource` driving child dimensions. */
    void set_ruler_graph(const godot::Ref<ProportionRulerGraphResource> &p_graph);
    /** @brief Returns the bound `ProportionRulerGraphResource`. */
    [[nodiscard]] godot::Ref<ProportionRulerGraphResource> get_ruler_graph() const { return ruler_graph_; }

    /** @brief Sets per-child ruler binding dictionaries keyed by child node name. */
    void set_child_bindings(const godot::Dictionary &p_bindings);
    /** @brief Returns per-child ruler binding dictionaries. */
    [[nodiscard]] godot::Dictionary get_child_bindings() const { return child_bindings_; }

    /** @brief Enables or disables propagating `ruler_graph_` to child `FormScaffoldNode3D`s. */
    void set_sync_child_scaffolds(bool p_sync);
    /** @brief Returns `true` if child `FormScaffoldNode3D`s sync to `ruler_graph_`. */
    [[nodiscard]] bool get_sync_child_scaffolds() const noexcept { return sync_child_scaffolds_; }

    /** @brief Configures ruler axis bindings for a named child node. */
    void set_child_ruler_binding(
        const godot::String &p_child_name,
        const godot::String &p_pos_x_node = godot::String(),
        const godot::String &p_pos_y_node = godot::String(),
        const godot::String &p_pos_z_node = godot::String(),
        const godot::String &p_scale_x_node = godot::String(),
        const godot::String &p_scale_y_node = godot::String(),
        const godot::String &p_scale_z_node = godot::String(),
        int p_anchor_mode = ANCHOR_CENTER
    );
    /** @brief Removes ruler axis bindings for `p_child_name`. */
    void clear_child_ruler_binding(const godot::String &p_child_name);

    void refit_children_3d() override;
};

/**
 * @brief Functional shell node carrying 3D box-model flags, `SemanticRoleID`, and `Theme3DResource` cascade styling.
 */
class IDEAM_SPATIAL_API SemanticStructure3D : public godot::Node3D {
    GDCLASS(SemanticStructure3D, godot::Node3D)

private:
    uint32_t semantic_role_id_             = core::SEMANTIC_ROLE_SURFACE_WALL;
    godot::Vector3 rest_obb_extents_       = godot::Vector3(0.5f, 0.5f, 0.5f);
    godot::Vector3 margin_extents_         = godot::Vector3(0.0f, 0.0f, 0.0f);
    uint8_t size_flags_x_                  = core::DESIGN_SIZE_FILL;
    uint8_t size_flags_y_                  = core::DESIGN_SIZE_FILL;
    uint8_t size_flags_z_                  = core::DESIGN_SIZE_FILL;
    float stretch_ratio_                   = 1.0f;
    core::DesignScaleMode scale_mode_      = core::DesignScaleMode::UNIFORM_FIT;
    core::EdgeSnapPolicy edge_snap_policy_ = core::EdgeSnapPolicy::SNAP_WATERTIGHT;
    godot::Ref<Theme3DResource> active_theme_3d_;
    godot::Ref<godot::Resource> semantic_tags_;

protected:
    static void _bind_methods();

public:
    SemanticStructure3D() = default;
    ~SemanticStructure3D() override = default;

    /** @brief Sets the 32-bit hierarchical `SemanticRoleID` bitpath for this node. */
    void set_semantic_role_id(int p_role_id);
    /** @brief Returns the 32-bit hierarchical `SemanticRoleID` bitpath. */
    [[nodiscard]] int get_semantic_role_id() const noexcept { return static_cast<int>(semantic_role_id_); }

    /** @brief Sets the unstyled oriented bounding-box half-extents in meters. */
    void set_rest_obb_extents(const godot::Vector3 &p_extents);
    /** @brief Returns the rest oriented bounding-box half-extents in meters. */
    [[nodiscard]] godot::Vector3 get_rest_obb_extents() const noexcept { return rest_obb_extents_; }

    /** @brief Sets 3D box-model margins along X, Y, and Z. */
    void set_margin_extents(const godot::Vector3 &p_margin);
    /** @brief Returns 3D box-model margins along X, Y, and Z. */
    [[nodiscard]] godot::Vector3 get_margin_extents() const noexcept { return margin_extents_; }

    /** @brief Sets proportional expand ratio used by box/layout containers. */
    void set_stretch_ratio(float p_ratio);
    /** @brief Returns proportional expand ratio. */
    [[nodiscard]] float get_stretch_ratio() const noexcept { return stretch_ratio_; }

    /** @brief Sets the geometric `DesignScaleMode` for fitting meshes. */
    void set_scale_mode(int p_mode);
    /** @brief Returns the geometric `DesignScaleMode`. */
    [[nodiscard]] int get_scale_mode() const noexcept { return static_cast<int>(scale_mode_); }

    /** @brief Sets the boundary `EdgeSnapPolicy`. */
    void set_edge_snap_policy(int p_policy);
    /** @brief Returns the boundary `EdgeSnapPolicy`. */
    [[nodiscard]] int get_edge_snap_policy() const noexcept { return static_cast<int>(edge_snap_policy_); }

    /** @brief Assigns a `Theme3DResource` and cascades styles to child meshes and structures. */
    void set_active_theme_3d(const godot::Ref<Theme3DResource> &p_theme);
    /** @brief Returns the active `Theme3DResource`. */
    [[nodiscard]] godot::Ref<Theme3DResource> get_active_theme_3d() const { return active_theme_3d_; }

    /** @brief Attaches an opaque semantic tag `Resource` extracted via `Theme3DResource::extract_semantic_tag_masks()`. */
    void set_semantic_tags(const godot::Ref<godot::Resource> &p_tags);
    /** @brief Returns the attached opaque semantic tag `Resource`. */
    [[nodiscard]] godot::Ref<godot::Resource> get_semantic_tags() const { return semantic_tags_; }

    /** @brief Resolves the active 3D theme cascade and updates child `MeshInstance3D` / `SemanticStructure3D` nodes. */
    void apply_theme_and_bounds_to_children();
    /** @brief Exports this node's layout state as a 128-byte `core::StructureNodePod`. */
    [[nodiscard]] core::StructureNodePod to_structure_node_pod(uint32_t p_node_id = 0u, uint32_t p_parent_id = 0xFFFFFFFFu) const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ProportionContainer3D::ProportionalAnchorMode);
