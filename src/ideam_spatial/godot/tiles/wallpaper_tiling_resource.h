#pragma once

/**
 * @file wallpaper_tiling_resource.h
 * @brief Concrete Godot `TilingResource` wrapping `ideam::core::IsohedralTiling2D<real_t>`.
 *
 * Unites:
 * - 17 Crystallographic Wallpaper Groups (`P1`..`P6M`) & 81 Tactile Isohedral types (`IH01`..`IH93`).
 * - Parametric symmetry element handles (`axes_of_symmetry`, `points_of_rotation`, `glides`).
 * - Escher-style curved `edge_splines` (`TypedArray<Spline2DResource>`) respecting `J / U / S / I` symmetry.
 *
 * @note Thread-safety: Mutating methods and Undo/Redo commits must run on the Godot main thread.
 */

#include "export.h"
#include "core/tiles/isohedral_tiling_2d.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"
#include "godot/tiles/tiling_resource.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform2d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3i.hpp>

namespace ideam::godot_ext {

/**
 * @brief Crystallographic Wallpaper Group & Tactile Isohedral prototile resource.
 */
class IDEAM_SPATIAL_API WallpaperTilingResource : public TilingResource {
    GDCLASS(WallpaperTilingResource, TilingResource)

private:
    using CoreTiling = core::IsohedralTiling2D<real_t>;
    using Vec2       = typename CoreTiling::Vec2;

    CoreTiling core_tiling;
    godot::TypedArray<Spline2DResource> edge_splines;

    void _sync_edge_splines_to_core();
    void _disconnect_edge_spline_signals();
    void _connect_edge_spline_signals();
    void _on_edge_spline_changed();

    [[nodiscard]] static inline Vec2 _to_glm(const godot::Vector2 &p_v) noexcept {
        return Vec2(static_cast<real_t>(p_v.x), static_cast<real_t>(p_v.y));
    }
    [[nodiscard]] static inline godot::Vector2 _to_godot(const Vec2 &p_v) noexcept {
        return godot::Vector2(static_cast<float>(p_v.x), static_cast<float>(p_v.y));
    }

protected:
    static void _bind_methods();

public:
    WallpaperTilingResource();
    ~WallpaperTilingResource() override;

    /** @brief Direct read-only access to the underlying pure C++26 `IsohedralTiling2D`. */
    [[nodiscard]] const CoreTiling &get_core_tiling() const noexcept { return core_tiling; }
    /** @brief Direct mutable access to the underlying pure C++26 `IsohedralTiling2D`. */
    [[nodiscard]] CoreTiling &get_core_tiling_mut() noexcept { return core_tiling; }

    // ========================================================================
    // TilingResource Virtual Overrides
    // ========================================================================

    [[nodiscard]] int get_vertex_count() const override;
    [[nodiscard]] int get_aspect_count() const override;
    [[nodiscard]] int get_edge_shape_count() const override;

    [[nodiscard]] godot::PackedVector2Array get_prototile_outline(int p_subdivisions = 12) const override;
    [[nodiscard]] godot::PackedInt32Array get_prototile_triangles(int p_subdivisions = 12) const override;

    [[nodiscard]] godot::Dictionary get_snapshot_state() const override;
    void apply_snapshot_state(const godot::Dictionary &p_state) override;

    // ========================================================================
    // Symmetry Group, Tactile IH Type & Shape Preset Properties
    // ========================================================================

    void set_authoring_mode(TilingAuthoringModeType p_mode);
    [[nodiscard]] TilingAuthoringModeType get_authoring_mode() const;

    void set_wallpaper_group(WallpaperGroupType p_group);
    [[nodiscard]] WallpaperGroupType get_wallpaper_group() const;

    void set_tactile_ih_type(int p_ih_type);
    [[nodiscard]] int get_tactile_ih_type() const;

    void set_shape_preset(TilingShapePresetType p_preset);
    [[nodiscard]] TilingShapePresetType get_shape_preset() const;

    [[nodiscard]] TilingLatticeFamily get_lattice_family() const;
    [[nodiscard]] godot::String get_iucr_symbol() const;
    [[nodiscard]] godot::String get_orbifold_symbol() const;
    [[nodiscard]] int get_rotational_order() const;
    [[nodiscard]] bool has_reflection() const;
    [[nodiscard]] bool has_glide_reflection() const;

    // ========================================================================
    // Tactile Parameters (0..6 Vertex Parameters)
    // ========================================================================

    [[nodiscard]] int get_parameter_count() const;
    void set_tactile_parameters(const godot::PackedFloat32Array &p_params);
    [[nodiscard]] godot::PackedFloat32Array get_tactile_parameters() const;

    void set_tactile_parameter(int p_index, real_t p_value);
    [[nodiscard]] real_t get_tactile_parameter(int p_index) const;

    // ========================================================================
    // Lattice Basis Transform & Explicit Symmetry Handles
    // ========================================================================

    void set_lattice_scale(const godot::Vector2 &p_scale);
    [[nodiscard]] godot::Vector2 get_lattice_scale() const;

    void set_lattice_rotation_radians(real_t p_rotation_rad);
    [[nodiscard]] real_t get_lattice_rotation_radians() const;

    void set_lattice_origin(const godot::Vector2 &p_origin);
    [[nodiscard]] godot::Vector2 get_lattice_origin() const;

    [[nodiscard]] godot::Vector2 get_translation_vector_t1() const;
    [[nodiscard]] godot::Vector2 get_translation_vector_t2() const;

    void set_axes_of_symmetry(const godot::PackedVector2Array &p_axes);
    [[nodiscard]] godot::PackedVector2Array get_axes_of_symmetry() const;

    void set_points_of_rotation(const godot::PackedVector2Array &p_points);
    [[nodiscard]] godot::PackedVector2Array get_points_of_rotation() const;

    void set_glides(const godot::PackedVector2Array &p_glides);
    [[nodiscard]] godot::PackedVector2Array get_glides() const;

    // ========================================================================
    // Custom `Spline2DResource` Escher Edge Curves (`J`, `U`, `S`, `I`)
    // ========================================================================

    void set_edge_splines(const godot::TypedArray<Spline2DResource> &p_splines);
    [[nodiscard]] godot::TypedArray<Spline2DResource> get_edge_splines() const { return edge_splines; }

    void set_edge_spline(int p_edge_shape_id, const godot::Ref<Spline2DResource> &p_spline);
    [[nodiscard]] godot::Ref<Spline2DResource> get_edge_spline(int p_edge_shape_id) const;
    [[nodiscard]] TilingEdgeShapeType get_edge_shape_constraint(int p_edge_shape_id) const;
    void clear_edge_splines();

    // ========================================================================
    // Undo/Redo Committed Mutations
    // ========================================================================

    void commit_set_wallpaper_group(WallpaperGroupType p_group);
    void commit_set_tactile_ih_type(int p_ih_type);
    void commit_set_shape_preset(TilingShapePresetType p_preset);
    void commit_set_tactile_parameter(int p_index, real_t p_value);
    void commit_set_lattice_scale(const godot::Vector2 &p_scale);
    void commit_set_lattice_rotation_radians(real_t p_rotation_rad);
    void commit_set_lattice_origin(const godot::Vector2 &p_origin);
    void commit_set_edge_spline(int p_edge_shape_id, const godot::Ref<Spline2DResource> &p_spline);

    // ========================================================================
    // Direct Lattice, Aspect & Quotient Queries
    // ========================================================================

    [[nodiscard]] godot::PackedVector2Array get_base_prototile_vertices() const;
    [[nodiscard]] godot::Transform2D get_cell_transform_2d(int p_t1, int p_t2, int p_aspect) const;
    [[nodiscard]] godot::PackedVector2Array get_cell_world_polygon(
        int p_t1,
        int p_t2,
        int p_aspect,
        bool p_use_deformed_edges = true,
        int p_subdivisions = 12
    ) const;
    [[nodiscard]] int get_cell_colour(int p_t1, int p_t2, int p_aspect) const;

    /** @brief Locates the cell `(t1, t2, aspect)` containing `p_world_point` in O(1) time. */
    [[nodiscard]] godot::Vector3i locate_cell_at_world_point(const godot::Vector2 &p_world_point) const;

    /** @brief Steps across local edge `p_edge_slot` using the precomputed quotient-graph table. */
    [[nodiscard]] godot::Vector3i step_to_neighbor(int p_t1, int p_t2, int p_aspect, int p_edge_slot) const;

    /** @brief Returns all 81 valid Tactile Isohedral type IDs (`IH01`..`IH93`). */
    [[nodiscard]] static godot::PackedInt32Array get_all_valid_ih_types();
    /** @brief Returns all Tactile Isohedral type IDs belonging to `p_group`. */
    [[nodiscard]] static godot::PackedInt32Array get_ih_types_for_group(WallpaperGroupType p_group);
};

} // namespace ideam::godot_ext
