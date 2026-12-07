#pragma once

#include "export.h"

/**
 * csg_polygon_node_2d.h
 * SceneTree Hierarchical 2D Polygon & Spline CSG Builder (`godot::Node2D`).
 *
 * Strictly decoupled from runtime rendering: `CSGPolygonNode2D` focuses on authoring and
 * evaluating arbitrary parent/child hierarchies of 2D polygons and `Spline2DResource` shapes
 * using the 4 standard Boolean operations (`Combine / Union`, `Subtract / Difference`,
 * `Intersection`, `Non-Intersection / XOR`) with full multi-island and hole support.
 *
 * Downstream renderers and consumers stay completely separate:
 *   - 2D game rendering: consume `get_evaluated_contours()`, `get_outer_polygons()`,
 *     `get_hole_polygons()`, `get_primary_polygon()`, or `get_triangulated_mesh_data()`.
 *   - UI Controls / 3D Projection (`Geometry2DProjector3D`, `Polygon2DControl`, `GeometryComposer`):
 *     bind an `output_polygon_resource` (`Ref<Polygon2DResource>`) so every CSG rebuild
 *     automatically pushes the live evaluated polygon and emits `changed`.
 *   - Editor-only wireframe/translucent preview (`draw_editor_preview`, active only in editor hint)
 *     so runtime builds incur zero draw overhead.
 */

#include "godot/geometry/geometry_resource.h"
#include "godot/geometry/resources/polygon_2d_resource.h"

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/transform2d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <vector>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API CSGPolygonNode2D : public godot::Node2D {
    GDCLASS(CSGPolygonNode2D, godot::Node2D)

private:
    // --- Boolean Operation & Node State ---
    GeometryCSGOperation2D csg_operation = CSG_OP_UNION;
    bool csg_enabled                     = true;
    bool invert_winding                  = false;

    // --- Operand Sources (Priority: polygon_resource > spline_resource > local_polygon; or pure child combiner) ---
    godot::Ref<Polygon2DResource> polygon_resource;
    godot::Ref<godot::Resource> spline_resource; // Accepts Spline2DResource via duck-typed get_smoothed_points()
    int spline_subdivisions              = 16;
    godot::PackedVector2Array local_polygon;
    real_t polygon_offset                = static_cast<real_t>(0.0);

    // --- Decoupled Output Bridge (Feeds 2D renderers, Controls, or Geometry2DProjector3D) ---
    godot::Ref<Polygon2DResource> output_polygon_resource;
    bool sync_to_output_resource         = true;

    // --- Editor-Only Authoring Preview (Zero Runtime Draw Overhead) ---
    bool draw_editor_preview             = true;
    godot::Color preview_fill_color      = godot::Color(0.18f, 0.72f, 0.92f, 0.22f);
    godot::Color preview_outer_color     = godot::Color(0.28f, 0.86f, 1.0f, 0.95f);
    godot::Color preview_hole_color      = godot::Color(1.0f, 0.42f, 0.36f, 0.90f);
    float preview_line_width             = 2.0f;

    // --- Cached Evaluation Results (Local Space of this Node) ---
    mutable std::vector<godot::PackedVector2Array> cached_contours;
    mutable bool cache_dirty = true;
    bool is_syncing_output   = false;

    void _connect_resource(const godot::Ref<godot::Resource>& p_res, const char* p_method);
    void _disconnect_resource(const godot::Ref<godot::Resource>& p_res, const char* p_method);
    void _on_operand_changed();
    void _mark_dirty_and_propagate();
    void _rebuild_if_dirty() const;
    void _sync_output_resource_if_needed() const;

    // --- Core Multi-Contour & Hole-Aware Boolean Evaluation Helpers ---
    [[nodiscard]] std::vector<godot::PackedVector2Array> _extract_own_contours() const;
    static godot::PackedVector2Array _transform_contour(
        const godot::PackedVector2Array& p_contour,
        const godot::Transform2D& p_xform
    );
    static godot::PackedVector2Array _ensure_contour_winding(
        const godot::PackedVector2Array& p_contour,
        bool p_want_clockwise
    );
    static std::vector<godot::PackedVector2Array> _apply_boolean_sets(
        const std::vector<godot::PackedVector2Array>& p_set_a,
        const std::vector<godot::PackedVector2Array>& p_set_b,
        GeometryCSGOperation2D p_op
    );

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    CSGPolygonNode2D();
    ~CSGPolygonNode2D() override;

    void _ready() override;
    void _draw() override;

    // --- CSG Operation & State ---
    void set_csg_operation(GeometryCSGOperation2D p_op);
    [[nodiscard]] GeometryCSGOperation2D get_csg_operation() const noexcept { return csg_operation; }

    void set_csg_enabled(bool p_enabled);
    [[nodiscard]] bool get_csg_enabled() const noexcept { return csg_enabled; }

    void set_invert_winding(bool p_invert);
    [[nodiscard]] bool get_invert_winding() const noexcept { return invert_winding; }

    // --- Operand Sources ---
    void set_polygon_resource(const godot::Ref<Polygon2DResource>& p_poly);
    [[nodiscard]] godot::Ref<Polygon2DResource> get_polygon_resource() const { return polygon_resource; }

    void set_spline_resource(const godot::Ref<godot::Resource>& p_spline);
    [[nodiscard]] godot::Ref<godot::Resource> get_spline_resource() const { return spline_resource; }

    void set_spline_subdivisions(int p_subdivisions);
    [[nodiscard]] int get_spline_subdivisions() const noexcept { return spline_subdivisions; }

    void set_local_polygon(const godot::PackedVector2Array& p_polygon);
    [[nodiscard]] godot::PackedVector2Array get_local_polygon() const { return local_polygon; }

    void set_polygon_offset(real_t p_offset);
    [[nodiscard]] real_t get_polygon_offset() const noexcept { return polygon_offset; }

    // --- Decoupled Output Bridge ---
    void set_output_polygon_resource(const godot::Ref<Polygon2DResource>& p_output);
    [[nodiscard]] godot::Ref<Polygon2DResource> get_output_polygon_resource() const { return output_polygon_resource; }

    void set_sync_to_output_resource(bool p_sync);
    [[nodiscard]] bool get_sync_to_output_resource() const noexcept { return sync_to_output_resource; }

    // --- Editor-Only Preview ---
    void set_draw_editor_preview(bool p_draw);
    [[nodiscard]] bool get_draw_editor_preview() const noexcept { return draw_editor_preview; }

    void set_preview_fill_color(const godot::Color& p_color);
    [[nodiscard]] godot::Color get_preview_fill_color() const noexcept { return preview_fill_color; }

    void set_preview_outer_color(const godot::Color& p_color);
    [[nodiscard]] godot::Color get_preview_outer_color() const noexcept { return preview_outer_color; }

    void set_preview_hole_color(const godot::Color& p_color);
    [[nodiscard]] godot::Color get_preview_hole_color() const noexcept { return preview_hole_color; }

    void set_preview_line_width(float p_width);
    [[nodiscard]] float get_preview_line_width() const noexcept { return preview_line_width; }

    // --- Evaluation & Consumer Output API ---
    void rebuild_csg();
    [[nodiscard]] bool is_csg_root() const;

    [[nodiscard]] godot::TypedArray<godot::PackedVector2Array> get_evaluated_contours() const;
    [[nodiscard]] godot::TypedArray<godot::PackedVector2Array> get_outer_polygons() const;
    [[nodiscard]] godot::TypedArray<godot::PackedVector2Array> get_hole_polygons() const;
    [[nodiscard]] godot::PackedVector2Array get_primary_polygon() const;
    [[nodiscard]] godot::Ref<Polygon2DResource> bake_to_polygon_resource() const;
    [[nodiscard]] godot::Dictionary get_triangulated_mesh_data() const;
    [[nodiscard]] godot::Rect2 get_evaluated_bounds() const;
};

} // namespace ideam::godot_ext
