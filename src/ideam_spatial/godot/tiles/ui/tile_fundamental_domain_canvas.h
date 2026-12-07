#pragma once

/**
 * @file tile_fundamental_domain_canvas.h
 * @brief Interactive 2D Crystallographic & Isohedral Prototile Canvas extending `GeometryCanvas2DBase`.
 *
 * Renders prototile outline, triangulation, lattice neighborhood, 3-coloring, `T1`/`T2` basis
 * vectors, symmetry element handles, and `J / U / S / I` edge constraint badges with custom grip
 * dragging and `IdeamUndoRedo` snapshot commits.
 *
 * @note Thread-safety: UI `Control` methods must run on the Godot main thread.
 */

#include "export.h"
#include "godot/geometry/ui/geometry_canvas_2d_base.h"
#include "godot/tiles/wallpaper_tiling_resource.h"

#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief Interactive 2D canvas for authoring `WallpaperTilingResource` fundamental domains.
 */
class IDEAM_SPATIAL_API TileFundamentalDomainCanvas : public GeometryCanvas2DBase {
    GDCLASS(TileFundamentalDomainCanvas, GeometryCanvas2DBase)

private:
    enum CustomGripKind : int32_t {
        GRIP_NONE           = 0,
        GRIP_LATTICE_ORIGIN = 1,
        GRIP_BASIS_T1       = 2,
        GRIP_BASIS_T2       = 3,
        GRIP_ROTATION_PIVOT = 4,
        GRIP_SYMMETRY_AXIS  = 5,
        GRIP_GLIDE_AXIS     = 6
    };

    bool show_lattice_neighborhood_ = true;
    bool show_three_coloring_       = true;
    bool show_lattice_vectors_      = true;
    bool show_symmetry_elements_    = true;
    bool show_edge_constraints_     = true;
    bool show_triangulation_        = false;
    int neighborhood_radius_        = 1;
    int edge_subdivisions_          = 12;
    int selected_edge_shape_id_     = 0;
    int hovered_edge_shape_id_      = -1;

    [[nodiscard]] static godot::Color _palette_color_for_index(int p_colour_idx, float p_alpha);
    [[nodiscard]] static godot::String _edge_shape_badge_text(TilingEdgeShapeType p_shape);
    [[nodiscard]] static godot::Color _edge_shape_badge_color(TilingEdgeShapeType p_shape);

protected:
    static void _bind_methods();

    [[nodiscard]] int _get_canvas_point_count() const override;
    [[nodiscard]] int _get_canvas_section_count() const override;
    [[nodiscard]] bool _is_canvas_wrapped() const override { return true; }

    [[nodiscard]] godot::Vector2 _get_point_world_pos(int p_index) const override;
    void _set_point_world_pos(int p_index, const godot::Vector2 &p_world_pos) override;

    [[nodiscard]] godot::PackedVector2Array _sample_curve_screen_points(
        const godot::Rect2 &p_plot
    ) const override;
    [[nodiscard]] bool _compute_world_bounds(godot::Rect2 &r_bounds) const override;

    void _draw_plot_background_overlay(const godot::Rect2 &p_plot) override;
    void _draw_plot_foreground_overlay(const godot::Rect2 &p_plot) override;

    [[nodiscard]] bool _try_begin_custom_drag(
        const godot::Ref<godot::InputEvent> &p_event,
        const godot::Rect2 &p_plot
    ) override;
    [[nodiscard]] bool _update_custom_drag(
        const godot::Ref<godot::InputEvent> &p_event,
        const godot::Rect2 &p_plot
    ) override;
    void _update_custom_hover(
        const godot::Vector2 &p_mouse_pos,
        const godot::Rect2 &p_plot
    ) override;
    void _on_resource_bound() override;

public:
    TileFundamentalDomainCanvas();
    ~TileFundamentalDomainCanvas() override = default;

    void set_wallpaper_tiling(const godot::Ref<WallpaperTilingResource> &p_tiling);
    [[nodiscard]] godot::Ref<WallpaperTilingResource> get_wallpaper_tiling() const;

    void set_show_lattice_neighborhood(bool p_show);
    [[nodiscard]] bool get_show_lattice_neighborhood() const noexcept { return show_lattice_neighborhood_; }

    void set_show_three_coloring(bool p_show);
    [[nodiscard]] bool get_show_three_coloring() const noexcept { return show_three_coloring_; }

    void set_show_lattice_vectors(bool p_show);
    [[nodiscard]] bool get_show_lattice_vectors() const noexcept { return show_lattice_vectors_; }

    void set_show_symmetry_elements(bool p_show);
    [[nodiscard]] bool get_show_symmetry_elements() const noexcept { return show_symmetry_elements_; }

    void set_show_edge_constraints(bool p_show);
    [[nodiscard]] bool get_show_edge_constraints() const noexcept { return show_edge_constraints_; }

    void set_show_triangulation(bool p_show);
    [[nodiscard]] bool get_show_triangulation() const noexcept { return show_triangulation_; }

    void set_neighborhood_radius(int p_radius);
    [[nodiscard]] int get_neighborhood_radius() const noexcept { return neighborhood_radius_; }

    void set_edge_subdivisions(int p_subdivs);
    [[nodiscard]] int get_edge_subdivisions() const noexcept { return edge_subdivisions_; }

    void set_selected_edge_shape_id(int p_edge_shape_id);
    [[nodiscard]] int get_selected_edge_shape_id() const noexcept { return selected_edge_shape_id_; }
};

} // namespace ideam::godot_ext
