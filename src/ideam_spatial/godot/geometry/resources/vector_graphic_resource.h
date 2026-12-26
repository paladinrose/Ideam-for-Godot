#pragma once

/**
 * @file vector_graphic_resource.h
 * @brief Godot `Resource` wrapping `ideam::core::VectorGraphicCore` (64B `VectorPathOpPod` IR).
 *
 * Supports Bézier/arc segments from `Spline2DResource`, 2D primitives, `CSG2D` booleans,
 * `PaletteBudgetResource`-bound fill/stroke style slots, appendable per-instance surface-mark
 * overlays (scratches, scorch marks, potion splashes), rasterization to `Image`, and `std430`
 * SSBO packing.
 */

#include "export.h"
#include "core/geometry/vector_ir.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>

namespace ideam::godot_ext {

/**
 * @brief Contiguous 2D vector graphic `Resource` with palette-clamped style slots and
 *        immutable base + appendable per-instance surface-mark overlays.
 */
class IDEAM_SPATIAL_API VectorGraphicResource : public GeometryResource {
    GDCLASS(VectorGraphicResource, GeometryResource)

public:
    enum VectorOpType : int32_t {
        OP_CIRCLE         = 0,
        OP_RECT           = 1,
        OP_ELLIPSE        = 2,
        OP_LINE_SEGMENT   = 3,
        OP_QUADRATIC_BEZ  = 4,
        OP_CUBIC_BEZ      = 5,
        OP_ARC            = 6,
        OP_POLYGON_REF    = 7,
        OP_CSG_COMBINE    = 8
    };

    enum VectorCSGMode : int32_t {
        CSG_NONE               = 0,
        CSG_UNION              = 1,
        CSG_SUBTRACTION        = 2,
        CSG_INTERSECTION       = 3,
        CSG_XOR                = 4,
        CSG_SMOOTH_UNION       = 5,
        CSG_SMOOTH_SUBTRACTION = 6
    };

private:
    core::VectorGraphicCore core_graphic_;
    godot::Ref<PaletteBudgetResource> palette_budget_;

    void _sync_palette_to_core();

protected:
    static void _bind_methods();

public:
    VectorGraphicResource() = default;
    ~VectorGraphicResource() override = default;

    [[nodiscard]] const core::VectorGraphicCore &get_core_graphic() const noexcept { return core_graphic_; }
    [[nodiscard]] core::VectorGraphicCore &get_core_graphic_mut() noexcept { return core_graphic_; }

    // --- GeometryResource Overrides ---
    [[nodiscard]] int get_geometry_dimension() const override { return 2; }
    [[nodiscard]] godot::Rect2 get_bounds_2d() const override;
    [[nodiscard]] godot::Dictionary get_snapshot_state() const override;
    void apply_snapshot_state(const godot::Dictionary &p_state) override;

    // --- Properties ---
    void set_view_box(const godot::Rect2 &p_rect);
    [[nodiscard]] godot::Rect2 get_view_box() const;

    void set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_budget);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette_budget() const { return palette_budget_; }

    // --- Authoring (Immutable Base Layer) ---
    void clear_graphic();
    void add_circle(
        const godot::Vector2 &p_center,
        float p_radius,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f,
        int p_csg_mode = CSG_UNION,
        float p_smooth_k = 0.0f
    );
    void add_rect(
        const godot::Vector2 &p_center,
        const godot::Vector2 &p_half_extents,
        float p_rounding = 0.0f,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f,
        int p_csg_mode = CSG_UNION,
        float p_smooth_k = 0.0f
    );
    void add_ellipse(
        const godot::Vector2 &p_center,
        const godot::Vector2 &p_radii,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f,
        int p_csg_mode = CSG_UNION
    );
    void add_segment(
        const godot::Vector2 &p_a,
        const godot::Vector2 &p_b,
        int p_stroke_slot = 0,
        float p_stroke_width = 0.02f
    );
    void add_quadratic_bezier(
        const godot::Vector2 &p_p0,
        const godot::Vector2 &p_p1,
        const godot::Vector2 &p_p2,
        int p_stroke_slot = 0,
        float p_stroke_width = 0.02f
    );
    void add_cubic_bezier(
        const godot::Vector2 &p_p0,
        const godot::Vector2 &p_p1,
        const godot::Vector2 &p_p2,
        const godot::Vector2 &p_p3,
        int p_stroke_slot = 0,
        float p_stroke_width = 0.02f
    );
    void add_arc(
        const godot::Vector2 &p_center,
        float p_radius,
        float p_start_angle_rad,
        float p_end_angle_rad,
        int p_stroke_slot = 0,
        float p_stroke_width = 0.02f
    );
    void add_polygon(
        const godot::PackedVector2Array &p_points,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f,
        int p_csg_mode = CSG_UNION,
        float p_smooth_k = 0.0f
    );
    void add_spline_2d(
        const godot::Ref<Spline2DResource> &p_spline,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.02f,
        bool p_fill_closed_polygon = true,
        int p_subdivisions = 10
    );
    bool add_spline_2d_fitted(
        const godot::Ref<Spline2DResource> &p_spline,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.02f,
        bool p_fill_closed_polygon = true,
        int p_subdivisions = 10,
        bool p_fit_to_view_box = true
    );
    bool import_spline_2d_file(
        const godot::String &p_path,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.02f,
        bool p_fill_closed_polygon = true,
        int p_subdivisions = 10,
        bool p_fit_to_view_box = true
    );
    void add_csg_combine(int p_csg_mode, float p_smooth_k = 0.0f);

    // --- Appendable Per-Instance Surface Marks ---
    void append_surface_mark_circle(
        const godot::Vector2 &p_center,
        float p_radius,
        int p_fill_slot = 0,
        float p_opacity = 1.0f,
        float p_feather = 0.005f
    );
    void append_surface_mark_scratch(
        const godot::Vector2 &p_a,
        const godot::Vector2 &p_b,
        float p_width = 0.015f,
        int p_stroke_slot = 0,
        float p_opacity = 1.0f
    );
    void append_surface_mark_splash(
        const godot::Vector2 &p_center,
        float p_radius = 0.08f,
        int64_t p_seed = 42,
        int p_fill_slot = 0,
        float p_opacity = 0.9f
    );
    void clear_surface_marks();

    // --- Palette Style Slots ---
    void bind_style_slot(
        int p_slot_index,
        const godot::Color &p_color,
        int p_palette_swatch_index = 0,
        int p_focus_tier = 0,
        bool p_force_bypass = false,
        float p_roughness = 0.5f,
        float p_metallic = 0.0f
    );
    void resolve_palette_slots(bool p_force_bypass = false);
    [[nodiscard]] godot::Color get_style_slot_color(int p_slot_index) const;

    // --- Introspection, Sampling, Rasterization & GPU Packing ---
    [[nodiscard]] int get_base_op_count() const;
    [[nodiscard]] int get_overlay_op_count() const;
    [[nodiscard]] int get_revision() const;
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_op_summaries() const;
    [[nodiscard]] float sample_distance(const godot::Vector2 &p_point) const;
    [[nodiscard]] godot::Color sample_color(const godot::Vector2 &p_point, float p_aa_width = 0.002f) const;
    [[nodiscard]] godot::Ref<godot::Image> rasterize_to_image(const godot::Vector2i &p_resolution = godot::Vector2i(128, 128)) const;
    [[nodiscard]] godot::PackedByteArray pack_ops_ssbo() const;
    [[nodiscard]] godot::PackedByteArray pack_style_slots_ssbo() const;

    // --- Clean Geometric `.svg` Subset I/O ---
    /** @brief Imports a clean geometric SVG XML string (viewBox, path M/L/H/V/Q/C/A/Z, rect, circle, ellipse, polygon, solid/gradient fills). */
    godot::Dictionary import_svg_string(const godot::String &p_svg_xml);
    /** @brief Exports this vector graphic as clean SVG 1.1 XML, optionally snapping coordinates to `p_grid_step`. */
    [[nodiscard]] godot::String export_svg_string(
        bool p_snap_to_grid = false,
        float p_grid_step = 1.0f,
        bool p_include_overlays = false
    ) const;
    /** @brief Loads and imports a geometric SVG file from `p_path` (`res://` or `user://` or filesystem). */
    godot::Dictionary load_svg_file(const godot::String &p_path);
    /** @brief Exports and writes this vector graphic as a geometric SVG file at `p_path`. */
    bool save_svg_file(
        const godot::String &p_path,
        bool p_snap_to_grid = false,
        float p_grid_step = 1.0f,
        bool p_include_overlays = false
    ) const;
    /** @brief Rasterizes this vector graphic to `FORMAT_RGBA8` and saves it as a PNG file at `p_path`. */
    bool export_png_file(
        const godot::String &p_path,
        const godot::Vector2i &p_resolution = godot::Vector2i(256, 256)
    ) const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::VectorGraphicResource::VectorOpType);
VARIANT_ENUM_CAST(ideam::godot_ext::VectorGraphicResource::VectorCSGMode);
