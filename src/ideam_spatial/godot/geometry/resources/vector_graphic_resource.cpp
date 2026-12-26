#include "godot/geometry/resources/vector_graphic_resource.h"
#include "core/geometry/svg_subset_io.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] inline uint16_t to_slot_u16(int p_slot) noexcept {
    return (p_slot < 0) ? core::kVectorStyleNone : static_cast<uint16_t>(std::min(p_slot, 0xFFFE));
}

[[nodiscard]] inline core::VectorCSGMode to_csg_mode(int p_mode) noexcept {
    return static_cast<core::VectorCSGMode>(std::clamp(p_mode, 0, 6));
}

} // namespace

void VectorGraphicResource::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(OP_CIRCLE);
    BIND_ENUM_CONSTANT(OP_RECT);
    BIND_ENUM_CONSTANT(OP_ELLIPSE);
    BIND_ENUM_CONSTANT(OP_LINE_SEGMENT);
    BIND_ENUM_CONSTANT(OP_QUADRATIC_BEZ);
    BIND_ENUM_CONSTANT(OP_CUBIC_BEZ);
    BIND_ENUM_CONSTANT(OP_ARC);
    BIND_ENUM_CONSTANT(OP_POLYGON_REF);
    BIND_ENUM_CONSTANT(OP_CSG_COMBINE);

    BIND_ENUM_CONSTANT(CSG_NONE);
    BIND_ENUM_CONSTANT(CSG_UNION);
    BIND_ENUM_CONSTANT(CSG_SUBTRACTION);
    BIND_ENUM_CONSTANT(CSG_INTERSECTION);
    BIND_ENUM_CONSTANT(CSG_XOR);
    BIND_ENUM_CONSTANT(CSG_SMOOTH_UNION);
    BIND_ENUM_CONSTANT(CSG_SMOOTH_SUBTRACTION);

    ClassDB::bind_method(D_METHOD("set_view_box", "rect"), &VectorGraphicResource::set_view_box);
    ClassDB::bind_method(D_METHOD("get_view_box"), &VectorGraphicResource::get_view_box);
    ADD_PROPERTY(PropertyInfo(Variant::RECT2, "view_box"), "set_view_box", "get_view_box");

    ClassDB::bind_method(D_METHOD("set_palette_budget", "budget"), &VectorGraphicResource::set_palette_budget);
    ClassDB::bind_method(D_METHOD("get_palette_budget"), &VectorGraphicResource::get_palette_budget);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "palette_budget", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"),
        "set_palette_budget",
        "get_palette_budget"
    );

    ClassDB::bind_method(D_METHOD("clear_graphic"), &VectorGraphicResource::clear_graphic);
    ClassDB::bind_method(
        D_METHOD("add_circle", "center", "radius", "fill_slot", "stroke_slot", "stroke_width", "csg_mode", "smooth_k"),
        &VectorGraphicResource::add_circle,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f), DEFVAL(static_cast<int>(CSG_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_rect", "center", "half_extents", "rounding", "fill_slot", "stroke_slot", "stroke_width", "csg_mode", "smooth_k"),
        &VectorGraphicResource::add_rect,
        DEFVAL(0.0f), DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f), DEFVAL(static_cast<int>(CSG_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_ellipse", "center", "radii", "fill_slot", "stroke_slot", "stroke_width", "csg_mode"),
        &VectorGraphicResource::add_ellipse,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f), DEFVAL(static_cast<int>(CSG_UNION))
    );
    ClassDB::bind_method(
        D_METHOD("add_segment", "a", "b", "stroke_slot", "stroke_width"),
        &VectorGraphicResource::add_segment,
        DEFVAL(0), DEFVAL(0.02f)
    );
    ClassDB::bind_method(
        D_METHOD("add_quadratic_bezier", "p0", "p1", "p2", "stroke_slot", "stroke_width"),
        &VectorGraphicResource::add_quadratic_bezier,
        DEFVAL(0), DEFVAL(0.02f)
    );
    ClassDB::bind_method(
        D_METHOD("add_cubic_bezier", "p0", "p1", "p2", "p3", "stroke_slot", "stroke_width"),
        &VectorGraphicResource::add_cubic_bezier,
        DEFVAL(0), DEFVAL(0.02f)
    );
    ClassDB::bind_method(
        D_METHOD("add_arc", "center", "radius", "start_angle_rad", "end_angle_rad", "stroke_slot", "stroke_width"),
        &VectorGraphicResource::add_arc,
        DEFVAL(0), DEFVAL(0.02f)
    );
    ClassDB::bind_method(
        D_METHOD("add_polygon", "points", "fill_slot", "stroke_slot", "stroke_width", "csg_mode", "smooth_k"),
        &VectorGraphicResource::add_polygon,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f), DEFVAL(static_cast<int>(CSG_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_spline_2d", "spline", "fill_slot", "stroke_slot", "stroke_width", "fill_closed_polygon", "subdivisions"),
        &VectorGraphicResource::add_spline_2d,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.02f), DEFVAL(true), DEFVAL(10)
    );
    ClassDB::bind_method(
        D_METHOD("add_spline_2d_fitted", "spline", "fill_slot", "stroke_slot", "stroke_width", "fill_closed_polygon", "subdivisions", "fit_to_view_box"),
        &VectorGraphicResource::add_spline_2d_fitted,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.02f), DEFVAL(true), DEFVAL(10), DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("import_spline_2d_file", "path", "fill_slot", "stroke_slot", "stroke_width", "fill_closed_polygon", "subdivisions", "fit_to_view_box"),
        &VectorGraphicResource::import_spline_2d_file,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.02f), DEFVAL(true), DEFVAL(10), DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("add_csg_combine", "csg_mode", "smooth_k"),
        &VectorGraphicResource::add_csg_combine,
        DEFVAL(0.0f)
    );

    ClassDB::bind_method(
        D_METHOD("append_surface_mark_circle", "center", "radius", "fill_slot", "opacity", "feather"),
        &VectorGraphicResource::append_surface_mark_circle,
        DEFVAL(0), DEFVAL(1.0f), DEFVAL(0.005f)
    );
    ClassDB::bind_method(
        D_METHOD("append_surface_mark_scratch", "a", "b", "width", "stroke_slot", "opacity"),
        &VectorGraphicResource::append_surface_mark_scratch,
        DEFVAL(0.015f), DEFVAL(0), DEFVAL(1.0f)
    );
    ClassDB::bind_method(
        D_METHOD("append_surface_mark_splash", "center", "radius", "seed", "fill_slot", "opacity"),
        &VectorGraphicResource::append_surface_mark_splash,
        DEFVAL(0.08f), DEFVAL(static_cast<int64_t>(42)), DEFVAL(0), DEFVAL(0.9f)
    );
    ClassDB::bind_method(D_METHOD("clear_surface_marks"), &VectorGraphicResource::clear_surface_marks);

    ClassDB::bind_method(
        D_METHOD("bind_style_slot", "slot_index", "color", "palette_swatch_index", "focus_tier", "force_bypass", "roughness", "metallic"),
        &VectorGraphicResource::bind_style_slot,
        DEFVAL(0), DEFVAL(0), DEFVAL(false), DEFVAL(0.5f), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("resolve_palette_slots", "force_bypass"),
        &VectorGraphicResource::resolve_palette_slots,
        DEFVAL(false)
    );
    ClassDB::bind_method(D_METHOD("get_style_slot_color", "slot_index"), &VectorGraphicResource::get_style_slot_color);

    ClassDB::bind_method(D_METHOD("get_base_op_count"), &VectorGraphicResource::get_base_op_count);
    ClassDB::bind_method(D_METHOD("get_overlay_op_count"), &VectorGraphicResource::get_overlay_op_count);
    ClassDB::bind_method(D_METHOD("get_revision"), &VectorGraphicResource::get_revision);
    ClassDB::bind_method(D_METHOD("get_op_summaries"), &VectorGraphicResource::get_op_summaries);
    ClassDB::bind_method(D_METHOD("sample_distance", "point"), &VectorGraphicResource::sample_distance);
    ClassDB::bind_method(
        D_METHOD("sample_color", "point", "aa_width"),
        &VectorGraphicResource::sample_color,
        DEFVAL(0.002f)
    );
    ClassDB::bind_method(
        D_METHOD("rasterize_to_image", "resolution"),
        &VectorGraphicResource::rasterize_to_image,
        DEFVAL(Vector2i(128, 128))
    );
    ClassDB::bind_method(D_METHOD("import_svg_string", "svg_xml"), &VectorGraphicResource::import_svg_string);
    ClassDB::bind_method(
        D_METHOD("export_svg_string", "snap_to_grid", "grid_step", "include_overlays"),
        &VectorGraphicResource::export_svg_string,
        DEFVAL(false), DEFVAL(1.0f), DEFVAL(false)
    );
    ClassDB::bind_method(D_METHOD("load_svg_file", "path"), &VectorGraphicResource::load_svg_file);
    ClassDB::bind_method(
        D_METHOD("save_svg_file", "path", "snap_to_grid", "grid_step", "include_overlays"),
        &VectorGraphicResource::save_svg_file,
        DEFVAL(false), DEFVAL(1.0f), DEFVAL(false)
    );
    ClassDB::bind_method(
        D_METHOD("export_png_file", "path", "resolution"),
        &VectorGraphicResource::export_png_file,
        DEFVAL(Vector2i(256, 256))
    );
    ClassDB::bind_method(D_METHOD("pack_ops_ssbo"), &VectorGraphicResource::pack_ops_ssbo);
    ClassDB::bind_method(D_METHOD("pack_style_slots_ssbo"), &VectorGraphicResource::pack_style_slots_ssbo);
}

void VectorGraphicResource::_sync_palette_to_core() {
    if (palette_budget_.is_null()) {
        return;
    }
    const auto swatches = palette_budget_->compile_swatch_pods();
    std::vector<core::primitives::PaletteTierClampPOD> clamps;
    clamps.reserve(4u);
    for (uint8_t tier = 0u; tier < 4u; ++tier) {
        clamps.push_back(palette_budget_->get_tier_clamp_pod(tier));
    }
    core_graphic_.apply_palette_clamps(swatches, clamps, false);
}

godot::Rect2 VectorGraphicResource::get_bounds_2d() const {
    return get_view_box();
}

godot::Dictionary VectorGraphicResource::get_snapshot_state() const {
    godot::Dictionary d;
    d["view_box"]         = get_view_box();
    d["base_op_count"]    = get_base_op_count();
    d["overlay_op_count"] = get_overlay_op_count();
    d["ops_ssbo"]         = pack_ops_ssbo();
    d["styles_ssbo"]      = pack_style_slots_ssbo();
    return d;
}

void VectorGraphicResource::apply_snapshot_state(const godot::Dictionary &p_state) {
    if (p_state.has("view_box")) {
        set_view_box(p_state["view_box"]);
    }
    emit_changed();
}

void VectorGraphicResource::set_view_box(const godot::Rect2 &p_rect) {
    core_graphic_.set_view_box(glm::vec4(p_rect.position.x, p_rect.position.y, p_rect.size.x, p_rect.size.y));
    emit_changed();
}

godot::Rect2 VectorGraphicResource::get_view_box() const {
    const glm::vec4 vb = core_graphic_.view_box();
    return godot::Rect2(vb.x, vb.y, vb.z, vb.w);
}

void VectorGraphicResource::set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_budget) {
    palette_budget_ = p_budget;
    _sync_palette_to_core();
    emit_changed();
}

void VectorGraphicResource::clear_graphic() {
    core_graphic_.clear();
    emit_changed();
}

void VectorGraphicResource::add_circle(
    const godot::Vector2 &p_center,
    float p_radius,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    int p_csg_mode,
    float p_smooth_k
) {
    core_graphic_.add_circle(
        glm::vec2(p_center.x, p_center.y),
        p_radius,
        to_slot_u16(p_fill_slot),
        to_slot_u16(p_stroke_slot),
        p_stroke_width,
        to_csg_mode(p_csg_mode),
        p_smooth_k
    );
    emit_changed();
}

void VectorGraphicResource::add_rect(
    const godot::Vector2 &p_center,
    const godot::Vector2 &p_half_extents,
    float p_rounding,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    int p_csg_mode,
    float p_smooth_k
) {
    core_graphic_.add_rect(
        glm::vec2(p_center.x, p_center.y),
        glm::vec2(p_half_extents.x, p_half_extents.y),
        p_rounding,
        to_slot_u16(p_fill_slot),
        to_slot_u16(p_stroke_slot),
        p_stroke_width,
        to_csg_mode(p_csg_mode),
        p_smooth_k
    );
    emit_changed();
}

void VectorGraphicResource::add_ellipse(
    const godot::Vector2 &p_center,
    const godot::Vector2 &p_radii,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    int p_csg_mode
) {
    core_graphic_.add_ellipse(
        glm::vec2(p_center.x, p_center.y),
        glm::vec2(p_radii.x, p_radii.y),
        to_slot_u16(p_fill_slot),
        to_slot_u16(p_stroke_slot),
        p_stroke_width,
        to_csg_mode(p_csg_mode)
    );
    emit_changed();
}

void VectorGraphicResource::add_segment(
    const godot::Vector2 &p_a,
    const godot::Vector2 &p_b,
    int p_stroke_slot,
    float p_stroke_width
) {
    core_graphic_.add_segment(glm::vec2(p_a.x, p_a.y), glm::vec2(p_b.x, p_b.y), to_slot_u16(p_stroke_slot), p_stroke_width);
    emit_changed();
}

void VectorGraphicResource::add_quadratic_bezier(
    const godot::Vector2 &p_p0,
    const godot::Vector2 &p_p1,
    const godot::Vector2 &p_p2,
    int p_stroke_slot,
    float p_stroke_width
) {
    core_graphic_.add_quadratic_bezier(
        glm::vec2(p_p0.x, p_p0.y),
        glm::vec2(p_p1.x, p_p1.y),
        glm::vec2(p_p2.x, p_p2.y),
        to_slot_u16(p_stroke_slot),
        p_stroke_width
    );
    emit_changed();
}

void VectorGraphicResource::add_cubic_bezier(
    const godot::Vector2 &p_p0,
    const godot::Vector2 &p_p1,
    const godot::Vector2 &p_p2,
    const godot::Vector2 &p_p3,
    int p_stroke_slot,
    float p_stroke_width
) {
    core_graphic_.add_cubic_bezier(
        glm::vec2(p_p0.x, p_p0.y),
        glm::vec2(p_p1.x, p_p1.y),
        glm::vec2(p_p2.x, p_p2.y),
        glm::vec2(p_p3.x, p_p3.y),
        to_slot_u16(p_stroke_slot),
        p_stroke_width
    );
    emit_changed();
}

void VectorGraphicResource::add_arc(
    const godot::Vector2 &p_center,
    float p_radius,
    float p_start_angle_rad,
    float p_end_angle_rad,
    int p_stroke_slot,
    float p_stroke_width
) {
    core_graphic_.add_arc(
        glm::vec2(p_center.x, p_center.y),
        p_radius,
        p_start_angle_rad,
        p_end_angle_rad,
        to_slot_u16(p_stroke_slot),
        p_stroke_width
    );
    emit_changed();
}

void VectorGraphicResource::add_polygon(
    const godot::PackedVector2Array &p_points,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    int p_csg_mode,
    float p_smooth_k
) {
    std::vector<glm::vec2> pts;
    pts.reserve(static_cast<size_t>(p_points.size()));
    for (int64_t i = 0; i < p_points.size(); ++i) {
        pts.emplace_back(p_points[i].x, p_points[i].y);
    }
    core_graphic_.add_polygon(pts, to_slot_u16(p_fill_slot), to_slot_u16(p_stroke_slot), p_stroke_width, to_csg_mode(p_csg_mode), p_smooth_k);
    emit_changed();
}

void VectorGraphicResource::add_spline_2d(
    const godot::Ref<Spline2DResource> &p_spline,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    bool p_fill_closed_polygon,
    int p_subdivisions
) {
    if (p_spline.is_null()) {
        return;
    }
    core_graphic_.add_spline_2d(
        p_spline->get_core_spline(),
        to_slot_u16(p_fill_slot),
        to_slot_u16(p_stroke_slot),
        p_stroke_width,
        p_fill_closed_polygon,
        std::max(1, p_subdivisions)
    );
    emit_changed();
}

bool VectorGraphicResource::add_spline_2d_fitted(
    const godot::Ref<Spline2DResource> &p_spline,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    bool p_fill_closed_polygon,
    int p_subdivisions,
    bool p_fit_to_view_box
) {
    if (p_spline.is_null()) {
        return false;
    }
    const godot::PackedVector2Array raw = p_spline->get_smoothed_points(std::max(1, p_subdivisions));
    if (raw.size() < 2) {
        return false;
    }

    godot::PackedVector2Array pts = raw;
    if (p_fit_to_view_box) {
        const godot::Rect2 vb = get_view_box();
        if (vb.size.x > 1.0e-4f && vb.size.y > 1.0e-4f) {
            godot::Vector2 pmin = raw[0];
            godot::Vector2 pmax = raw[0];
            for (int64_t i = 1; i < raw.size(); ++i) {
                pmin.x = std::min(pmin.x, raw[i].x);
                pmin.y = std::min(pmin.y, raw[i].y);
                pmax.x = std::max(pmax.x, raw[i].x);
                pmax.y = std::max(pmax.y, raw[i].y);
            }
            const godot::Vector2 span = pmax - pmin;
            const godot::Vector2 target = vb.size * static_cast<real_t>(0.8);
            const real_t sx = (span.x > 1.0e-4f) ? (target.x / span.x) : static_cast<real_t>(1e9);
            const real_t sy = (span.y > 1.0e-4f) ? (target.y / span.y) : static_cast<real_t>(1e9);
            const real_t scale = std::min(sx, sy);
            const real_t safe_scale = (scale > 1.0e6f) ? static_cast<real_t>(1.0) : scale;
            const godot::Vector2 src_c = (pmin + pmax) * static_cast<real_t>(0.5);
            const godot::Vector2 dst_c = vb.position + vb.size * static_cast<real_t>(0.5);
            for (int64_t i = 0; i < pts.size(); ++i) {
                pts.set(i, dst_c + (raw[i] - src_c) * safe_scale);
            }
        }
    }

    if (p_fill_closed_polygon && pts.size() >= 3) {
        add_polygon(pts, p_fill_slot, p_stroke_slot, p_stroke_width);
    } else {
        const uint16_t stroke_slot = to_slot_u16(p_stroke_slot >= 0 ? p_stroke_slot : p_fill_slot);
        const float w = std::max(0.01f, p_stroke_width);
        for (int64_t i = 0; i + 1 < pts.size(); ++i) {
            core_graphic_.add_segment(
                glm::vec2(pts[i].x, pts[i].y),
                glm::vec2(pts[i + 1].x, pts[i + 1].y),
                stroke_slot,
                w
            );
        }
        emit_changed();
    }
    return true;
}

bool VectorGraphicResource::import_spline_2d_file(
    const godot::String &p_path,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width,
    bool p_fill_closed_polygon,
    int p_subdivisions,
    bool p_fit_to_view_box
) {
    auto *rl = godot::ResourceLoader::get_singleton();
    if (!rl || p_path.is_empty() || !rl->exists(p_path)) {
        return false;
    }
    godot::Ref<Spline2DResource> sp(rl->load(p_path));
    if (sp.is_null()) {
        return false;
    }
    return add_spline_2d_fitted(
        sp, p_fill_slot, p_stroke_slot, p_stroke_width,
        p_fill_closed_polygon, p_subdivisions, p_fit_to_view_box
    );
}

void VectorGraphicResource::add_csg_combine(int p_csg_mode, float p_smooth_k) {
    core_graphic_.add_csg_combine(to_csg_mode(p_csg_mode), p_smooth_k);
    emit_changed();
}

void VectorGraphicResource::append_surface_mark_circle(
    const godot::Vector2 &p_center,
    float p_radius,
    int p_fill_slot,
    float p_opacity,
    float p_feather
) {
    core_graphic_.append_surface_mark_circle(glm::vec2(p_center.x, p_center.y), p_radius, to_slot_u16(p_fill_slot), p_opacity, p_feather);
    emit_changed();
}

void VectorGraphicResource::append_surface_mark_scratch(
    const godot::Vector2 &p_a,
    const godot::Vector2 &p_b,
    float p_width,
    int p_stroke_slot,
    float p_opacity
) {
    core_graphic_.append_surface_mark_scratch(glm::vec2(p_a.x, p_a.y), glm::vec2(p_b.x, p_b.y), p_width, to_slot_u16(p_stroke_slot), p_opacity);
    emit_changed();
}

void VectorGraphicResource::append_surface_mark_splash(
    const godot::Vector2 &p_center,
    float p_radius,
    int64_t p_seed,
    int p_fill_slot,
    float p_opacity
) {
    core_graphic_.append_surface_mark_splash(glm::vec2(p_center.x, p_center.y), p_radius, static_cast<uint64_t>(p_seed), to_slot_u16(p_fill_slot), p_opacity);
    emit_changed();
}

void VectorGraphicResource::clear_surface_marks() {
    core_graphic_.clear_surface_marks();
    emit_changed();
}

void VectorGraphicResource::bind_style_slot(
    int p_slot_index,
    const godot::Color &p_color,
    int p_palette_swatch_index,
    int p_focus_tier,
    bool p_force_bypass,
    float p_roughness,
    float p_metallic
) {
    core::VectorStyleSlotPOD slot;
    slot.color_rgba           = glm::vec4(p_color.r, p_color.g, p_color.b, p_color.a);
    slot.palette_swatch_index = static_cast<uint32_t>(std::max(0, p_palette_swatch_index));
    slot.focus_tier           = static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 255));
    slot.force_bypass         = p_force_bypass ? 1u : 0u;
    slot.roughness            = std::clamp(p_roughness, 0.0f, 1.0f);
    slot.metallic             = std::clamp(p_metallic, 0.0f, 1.0f);
    core_graphic_.set_style_slot(to_slot_u16(p_slot_index), slot);
    emit_changed();
}

void VectorGraphicResource::resolve_palette_slots(bool p_force_bypass) {
    if (palette_budget_.is_null()) {
        return;
    }
    const auto swatches = palette_budget_->compile_swatch_pods();
    std::vector<core::primitives::PaletteTierClampPOD> clamps;
    clamps.reserve(4u);
    for (uint8_t tier = 0u; tier < 4u; ++tier) {
        clamps.push_back(palette_budget_->get_tier_clamp_pod(tier));
    }
    core_graphic_.apply_palette_clamps(swatches, clamps, p_force_bypass);
    emit_changed();
}

godot::Color VectorGraphicResource::get_style_slot_color(int p_slot_index) const {
    const core::VectorStyleSlotPOD slot = core_graphic_.get_style_slot(to_slot_u16(p_slot_index));
    return godot::Color(slot.color_rgba.r, slot.color_rgba.g, slot.color_rgba.b, slot.color_rgba.a);
}

int VectorGraphicResource::get_base_op_count() const {
    return static_cast<int>(core_graphic_.base_op_count());
}

int VectorGraphicResource::get_overlay_op_count() const {
    return static_cast<int>(core_graphic_.overlay_op_count());
}

int VectorGraphicResource::get_revision() const {
    return static_cast<int>(core_graphic_.revision());
}

godot::TypedArray<godot::Dictionary> VectorGraphicResource::get_op_summaries() const {
    auto type_label = [](core::VectorPathOpType t) -> const char * {
        switch (t) {
            case core::VectorPathOpType::PRIM_CIRCLE:        return "Circle";
            case core::VectorPathOpType::PRIM_RECT:          return "Rect";
            case core::VectorPathOpType::PRIM_ELLIPSE:       return "Ellipse";
            case core::VectorPathOpType::PRIM_LINE_SEGMENT:  return "Line";
            case core::VectorPathOpType::PRIM_QUADRATIC_BEZ: return "Quad Bezier";
            case core::VectorPathOpType::PRIM_CUBIC_BEZ:     return "Cubic Bezier";
            case core::VectorPathOpType::PRIM_ARC:           return "Arc";
            case core::VectorPathOpType::PRIM_POLYGON_REF:   return "Polygon";
            case core::VectorPathOpType::CSG_COMBINE:        return "CSG Combine";
            default:                                         return "Op";
        }
    };

    godot::TypedArray<godot::Dictionary> out;
    const auto &base = core_graphic_.base_ops();
    for (size_t i = 0; i < base.size(); ++i) {
        const auto &op = base[i];
        godot::Dictionary d;
        d["index"]       = static_cast<int>(i);
        d["type"]        = static_cast<int>(op.op_type());
        d["type_name"]   = godot::String(type_label(op.op_type()));
        d["fill_slot"]   = (op.fill_style_slot() == core::kVectorStyleNone) ? -1 : static_cast<int>(op.fill_style_slot());
        d["stroke_slot"] = (op.stroke_style_slot() == core::kVectorStyleNone) ? -1 : static_cast<int>(op.stroke_style_slot());
        d["is_overlay"]  = false;
        out.push_back(d);
    }
    const auto &ov = core_graphic_.overlay_ops();
    for (size_t i = 0; i < ov.size(); ++i) {
        const auto &op = ov[i];
        godot::Dictionary d;
        d["index"]       = static_cast<int>(i);
        d["type"]        = static_cast<int>(op.op_type());
        d["type_name"]   = godot::String(type_label(op.op_type()));
        d["fill_slot"]   = (op.fill_style_slot() == core::kVectorStyleNone) ? -1 : static_cast<int>(op.fill_style_slot());
        d["stroke_slot"] = (op.stroke_style_slot() == core::kVectorStyleNone) ? -1 : static_cast<int>(op.stroke_style_slot());
        d["is_overlay"]  = true;
        out.push_back(d);
    }
    return out;
}

float VectorGraphicResource::sample_distance(const godot::Vector2 &p_point) const {
    return core_graphic_.evaluate_sdf_2d(glm::vec2(p_point.x, p_point.y));
}

godot::Color VectorGraphicResource::sample_color(const godot::Vector2 &p_point, float p_aa_width) const {
    const glm::vec4 c = core_graphic_.evaluate_rgba(glm::vec2(p_point.x, p_point.y), p_aa_width);
    return godot::Color(c.r, c.g, c.b, c.a);
}

godot::Ref<godot::Image> VectorGraphicResource::rasterize_to_image(const godot::Vector2i &p_resolution) const {
    const uint32_t w = static_cast<uint32_t>(std::max(1, p_resolution.x));
    const uint32_t h = static_cast<uint32_t>(std::max(1, p_resolution.y));
    const std::vector<float> rgba = core_graphic_.rasterize_rgba32f(w, h);
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgba.size() * sizeof(float)));
    if (!rgba.empty()) {
        std::memcpy(bytes.ptrw(), rgba.data(), rgba.size() * sizeof(float));
    }
    return godot::Image::create_from_data(static_cast<int32_t>(w), static_cast<int32_t>(h), false, godot::Image::FORMAT_RGBAF, bytes);
}

godot::PackedByteArray VectorGraphicResource::pack_ops_ssbo() const {
    const std::vector<uint8_t> raw = core_graphic_.pack_ops_ssbo();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(raw.size()));
    if (!raw.empty()) {
        std::memcpy(out.ptrw(), raw.data(), raw.size());
    }
    return out;
}

godot::PackedByteArray VectorGraphicResource::pack_style_slots_ssbo() const {
    const std::vector<uint8_t> raw = core_graphic_.pack_style_slots_ssbo();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(raw.size()));
    if (!raw.empty()) {
        std::memcpy(out.ptrw(), raw.data(), raw.size());
    }
    return out;
}

godot::Dictionary VectorGraphicResource::import_svg_string(const godot::String &p_svg_xml) {
    const godot::CharString utf8 = p_svg_xml.utf8();
    core::SVGImportReport report;
    const bool ok = core::import_svg_subset(
        std::string_view(utf8.get_data(), static_cast<size_t>(utf8.length())),
        core_graphic_,
        &report
    );
    if (ok) {
        emit_changed();
    }
    godot::Dictionary d;
    d["ok"]               = ok;
    d["imported_ops"]     = static_cast<int>(report.imported_ops);
    d["skipped_elements"] = static_cast<int>(report.skipped_elements);
    d["warning"]          = godot::String::utf8(report.warning_summary.c_str());
    return d;
}

godot::String VectorGraphicResource::export_svg_string(
    bool p_snap_to_grid,
    float p_grid_step,
    bool p_include_overlays
) const {
    const std::string xml = core::export_svg_subset(core_graphic_, p_snap_to_grid, p_grid_step, p_include_overlays);
    return godot::String::utf8(xml.c_str(), static_cast<int>(xml.size()));
}

godot::Dictionary VectorGraphicResource::load_svg_file(const godot::String &p_path) {
    godot::Ref<godot::FileAccess> f = godot::FileAccess::open(p_path, godot::FileAccess::READ);
    if (f.is_null()) {
        godot::Dictionary err;
        err["ok"]               = false;
        err["imported_ops"]     = 0;
        err["skipped_elements"] = 0;
        err["warning"]          = godot::String("Failed to open SVG file: ") + p_path;
        return err;
    }
    const godot::String text = f->get_as_text();
    f->close();
    return import_svg_string(text);
}

bool VectorGraphicResource::save_svg_file(
    const godot::String &p_path,
    bool p_snap_to_grid,
    float p_grid_step,
    bool p_include_overlays
) const {
    if (p_path.is_empty()) {
        return false;
    }
    const godot::String base_dir = p_path.get_base_dir();
    if (!base_dir.is_empty()) {
        auto *ps = godot::ProjectSettings::get_singleton();
        const godot::String abs_dir = ps ? ps->globalize_path(base_dir) : base_dir;
        godot::DirAccess::make_dir_recursive_absolute(abs_dir);
    }
    godot::Ref<godot::FileAccess> f = godot::FileAccess::open(p_path, godot::FileAccess::WRITE);
    if (f.is_null()) {
        return false;
    }
    f->store_string(export_svg_string(p_snap_to_grid, p_grid_step, p_include_overlays));
    f->close();
    return true;
}

bool VectorGraphicResource::export_png_file(
    const godot::String &p_path,
    const godot::Vector2i &p_resolution
) const {
    if (p_path.is_empty()) {
        return false;
    }
    godot::Ref<godot::Image> img = rasterize_to_image(p_resolution);
    if (img.is_null() || img->is_empty()) {
        return false;
    }
    img->convert(godot::Image::FORMAT_RGBA8);

    const godot::String base_dir = p_path.get_base_dir();
    if (!base_dir.is_empty()) {
        auto *ps = godot::ProjectSettings::get_singleton();
        const godot::String abs_dir = ps ? ps->globalize_path(base_dir) : base_dir;
        godot::DirAccess::make_dir_recursive_absolute(abs_dir);
    }
    return img->save_png(p_path) == godot::OK;
}

} // namespace ideam::godot_ext
