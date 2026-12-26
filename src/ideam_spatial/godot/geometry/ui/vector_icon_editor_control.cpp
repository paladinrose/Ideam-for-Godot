#include "godot/geometry/ui/vector_icon_editor_control.h"

#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

VectorIconEditorControl::VectorIconEditorControl() {
    set_custom_minimum_size(godot::Vector2(192.0f, 192.0f));
    create_new_icon(16);
    domain_tool::attach_help_topic(this, get_domain_tool_id());
    domain_tool::attach_semantic_tags(this, get_domain_semantic_tags());
}

void VectorIconEditorControl::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(TOOL_CIRCLE);
    BIND_ENUM_CONSTANT(TOOL_RECT);
    BIND_ENUM_CONSTANT(TOOL_POLYGON);
    BIND_ENUM_CONSTANT(TOOL_LINE);
    BIND_ENUM_CONSTANT(TOOL_QUADRATIC_BEZIER);
    BIND_ENUM_CONSTANT(TOOL_SELECT);
    BIND_ENUM_CONSTANT(TOOL_EYEDROPPER);

    ADD_SIGNAL(MethodInfo("graphic_modified"));
    ADD_SIGNAL(MethodInfo("eyedropper_picked", PropertyInfo(Variant::INT, "slot_index")));

    ClassDB::bind_method(D_METHOD("get_domain_tool_id"), &VectorIconEditorControl::get_domain_tool_id);
    ClassDB::bind_method(D_METHOD("get_domain_semantic_tags"), &VectorIconEditorControl::get_domain_semantic_tags);

    ClassDB::bind_method(D_METHOD("create_new_icon", "grid_size"), &VectorIconEditorControl::create_new_icon, DEFVAL(16));
    ClassDB::bind_method(D_METHOD("set_vector_graphic", "graphic"), &VectorIconEditorControl::set_vector_graphic);
    ClassDB::bind_method(D_METHOD("get_vector_graphic"), &VectorIconEditorControl::get_vector_graphic);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "vector_graphic", PROPERTY_HINT_RESOURCE_TYPE, "VectorGraphicResource"), "set_vector_graphic", "get_vector_graphic");

    ClassDB::bind_method(D_METHOD("set_palette_budget", "palette"), &VectorIconEditorControl::set_palette_budget);
    ClassDB::bind_method(D_METHOD("get_palette_budget"), &VectorIconEditorControl::get_palette_budget);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette_budget", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"), "set_palette_budget", "get_palette_budget");

    ClassDB::bind_method(D_METHOD("set_grid_size", "size"), &VectorIconEditorControl::set_grid_size);
    ClassDB::bind_method(D_METHOD("get_grid_size"), &VectorIconEditorControl::get_grid_size);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "grid_size", PROPERTY_HINT_RANGE, "8,64,1"), "set_grid_size", "get_grid_size");

    ClassDB::bind_method(D_METHOD("set_snap_step", "step"), &VectorIconEditorControl::set_snap_step);
    ClassDB::bind_method(D_METHOD("get_snap_step"), &VectorIconEditorControl::get_snap_step);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "snap_step"), "set_snap_step", "get_snap_step");

    ClassDB::bind_method(D_METHOD("set_snap_enabled", "enabled"), &VectorIconEditorControl::set_snap_enabled);
    ClassDB::bind_method(D_METHOD("is_snap_enabled"), &VectorIconEditorControl::is_snap_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "snap_enabled"), "set_snap_enabled", "is_snap_enabled");

    ClassDB::bind_method(D_METHOD("set_active_tool", "tool"), &VectorIconEditorControl::set_active_tool);
    ClassDB::bind_method(D_METHOD("get_active_tool"), &VectorIconEditorControl::get_active_tool);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_tool", PROPERTY_HINT_ENUM, "Circle,Rect,Polygon,Line,QuadraticBezier,Select,Eyedropper"), "set_active_tool", "get_active_tool");

    ClassDB::bind_method(D_METHOD("set_active_fill_slot", "slot"), &VectorIconEditorControl::set_active_fill_slot);
    ClassDB::bind_method(D_METHOD("get_active_fill_slot"), &VectorIconEditorControl::get_active_fill_slot);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_fill_slot"), "set_active_fill_slot", "get_active_fill_slot");

    ClassDB::bind_method(D_METHOD("set_active_stroke_slot", "slot"), &VectorIconEditorControl::set_active_stroke_slot);
    ClassDB::bind_method(D_METHOD("get_active_stroke_slot"), &VectorIconEditorControl::get_active_stroke_slot);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_stroke_slot"), "set_active_stroke_slot", "get_active_stroke_slot");

    ClassDB::bind_method(D_METHOD("set_stroke_width", "width"), &VectorIconEditorControl::set_stroke_width);
    ClassDB::bind_method(D_METHOD("get_stroke_width"), &VectorIconEditorControl::get_stroke_width);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "stroke_width"), "set_stroke_width", "get_stroke_width");

    ClassDB::bind_method(D_METHOD("snap_point", "point"), &VectorIconEditorControl::snap_point);
    ClassDB::bind_method(
        D_METHOD("add_snapped_circle", "center", "radius", "fill_slot", "stroke_slot", "stroke_width"),
        &VectorIconEditorControl::add_snapped_circle,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_snapped_rect", "min_pt", "max_pt", "rounding", "fill_slot", "stroke_slot", "stroke_width"),
        &VectorIconEditorControl::add_snapped_rect,
        DEFVAL(0.0f), DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_snapped_polygon", "points", "fill_slot", "stroke_slot", "stroke_width"),
        &VectorIconEditorControl::add_snapped_polygon,
        DEFVAL(0), DEFVAL(-1), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_snapped_line", "a", "b", "stroke_slot", "stroke_width"),
        &VectorIconEditorControl::add_snapped_line,
        DEFVAL(0), DEFVAL(1.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_snapped_quadratic_bezier", "p0", "p1", "p2", "stroke_slot", "stroke_width"),
        &VectorIconEditorControl::add_snapped_quadratic_bezier,
        DEFVAL(0), DEFVAL(1.0f)
    );

    ClassDB::bind_method(D_METHOD("export_icon_svg_string"), &VectorIconEditorControl::export_icon_svg_string);
    ClassDB::bind_method(D_METHOD("export_icon_svg_file", "path"), &VectorIconEditorControl::export_icon_svg_file);
    ClassDB::bind_method(D_METHOD("import_icon_svg_string", "svg_xml"), &VectorIconEditorControl::import_icon_svg_string);
    ClassDB::bind_method(
        D_METHOD("render_preview_image", "resolution"),
        &VectorIconEditorControl::render_preview_image,
        DEFVAL(Vector2i(64, 64))
    );
}

void VectorIconEditorControl::bind_domain_asset(
    const godot::Ref<godot::Resource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) {
    tool_context_ = p_context;
    godot::Ref<VectorGraphicResource> vg = p_asset;
    if (vg.is_valid()) {
        set_vector_graphic(vg);
    }
}

godot::StringName VectorIconEditorControl::get_domain_tool_id() const {
    return godot::StringName("VectorIconEditor16x16");
}

godot::PackedStringArray VectorIconEditorControl::get_domain_semantic_tags() const {
    godot::PackedStringArray tags;
    tags.push_back("2D");
    tags.push_back("Vector");
    tags.push_back("SVG");
    tags.push_back("Icon16x16");
    return tags;
}

godot::Vector2 VectorIconEditorControl::_screen_to_grid(const godot::Vector2 &p_pos) const {
    const godot::Vector2 sz = get_size();
    const float cell_span = std::max(1.0f, std::min(sz.x, sz.y));
    const float gx = (p_pos.x / cell_span) * static_cast<float>(grid_size_);
    const float gy = (p_pos.y / cell_span) * static_cast<float>(grid_size_);
    return snap_point(godot::Vector2(gx, gy));
}

godot::Vector2 VectorIconEditorControl::_grid_to_screen(const godot::Vector2 &p_grid) const {
    const godot::Vector2 sz = get_size();
    const float cell_span = std::max(1.0f, std::min(sz.x, sz.y));
    return p_grid * (cell_span / static_cast<float>(std::max(1, grid_size_)));
}

void VectorIconEditorControl::_draw() {
    const godot::Vector2 sz = get_size();
    const float side = std::max(16.0f, std::min(sz.x, sz.y));
    const float cell = side / static_cast<float>(std::max(1, grid_size_));

    // Checkerboard background + 16×16 snap grid
    for (int y = 0; y < grid_size_; ++y) {
        for (int x = 0; x < grid_size_; ++x) {
            const bool dark = ((x + y) & 1) != 0;
            draw_rect(
                godot::Rect2(x * cell, y * cell, cell, cell),
                dark ? godot::Color(0.16f, 0.17f, 0.19f, 1.0f) : godot::Color(0.21f, 0.22f, 0.25f, 1.0f)
            );
        }
    }

    // Live vector rasterized preview
    if (graphic_.is_valid() && graphic_->get_base_op_count() > 0) {
        const godot::Ref<godot::Image> img = graphic_->rasterize_to_image(godot::Vector2i(grid_size_ * 4, grid_size_ * 4));
        if (img.is_valid()) {
            const int iw = img->get_width();
            const int ih = img->get_height();
            const float px = side / static_cast<float>(iw);
            const float py = side / static_cast<float>(ih);
            for (int y = 0; y < ih; ++y) {
                for (int x = 0; x < iw; ++x) {
                    const godot::Color c = img->get_pixel(x, y);
                    if (c.a > 0.02f) {
                        draw_rect(godot::Rect2(x * px, y * py, px + 0.5f, py + 0.5f), c);
                    }
                }
            }
        }
    }

    // Grid lines
    const godot::Color line_col(1.0f, 1.0f, 1.0f, 0.14f);
    for (int i = 0; i <= grid_size_; ++i) {
        const float p = static_cast<float>(i) * cell;
        draw_line(godot::Vector2(p, 0.0f), godot::Vector2(p, side), line_col, 1.0f);
        draw_line(godot::Vector2(0.0f, p), godot::Vector2(side, p), line_col, 1.0f);
    }

    // Live drag rubber-band preview
    if (dragging_) {
        const godot::Vector2 a = _grid_to_screen(drag_start_);
        const godot::Vector2 b = _grid_to_screen(hover_grid_pos_);
        const godot::Color prev_col(0.35f, 0.85f, 1.0f, 0.85f);
        if (active_tool_ == TOOL_RECT) {
            const godot::Vector2 lo(std::min(a.x, b.x), std::min(a.y, b.y));
            const godot::Vector2 hi(std::max(a.x, b.x), std::max(a.y, b.y));
            draw_rect(godot::Rect2(lo, hi - lo), prev_col, false, 1.5f);
        } else if (active_tool_ == TOOL_CIRCLE) {
            draw_arc(a, std::max(2.0f, a.distance_to(b)), 0.0f, 6.283185f, 24, prev_col, 1.5f);
        } else if (active_tool_ == TOOL_LINE || active_tool_ == TOOL_QUADRATIC_BEZIER || active_tool_ == TOOL_POLYGON) {
            draw_line(a, b, prev_col, 1.5f);
        }
    }

    // Snapped hover cursor
    const godot::Vector2 hs = _grid_to_screen(hover_grid_pos_);
    draw_circle(hs, std::max(2.0f, cell * 0.2f), godot::Color(0.35f, 0.85f, 1.0f, 0.9f));
}

void VectorIconEditorControl::_gui_input(const godot::Ref<godot::InputEvent> &p_event) {
    godot::Ref<godot::InputEventMouseMotion> mm = p_event;
    if (mm.is_valid()) {
        hover_grid_pos_ = _screen_to_grid(mm->get_position());
        queue_redraw();
        return;
    }
    godot::Ref<godot::InputEventMouseButton> mb = p_event;
    if (mb.is_valid() && mb->get_button_index() == godot::MOUSE_BUTTON_LEFT) {
        const godot::Vector2 gp = _screen_to_grid(mb->get_position());
        if (mb->is_pressed()) {
            if (active_tool_ == TOOL_EYEDROPPER && graphic_.is_valid()) {
                const godot::Color sampled = graphic_->sample_color(gp);
                int best_slot = 0;
                float best_dist = 1e9f;
                for (int s = 0; s < 8; ++s) {
                    const godot::Color sc = graphic_->get_style_slot_color(s);
                    const float dr = sc.r - sampled.r;
                    const float dg = sc.g - sampled.g;
                    const float db = sc.b - sampled.b;
                    const float d = dr * dr + dg * dg + db * db;
                    if (d < best_dist) {
                        best_dist = d;
                        best_slot = s;
                    }
                }
                active_fill_slot_ = best_slot;
                emit_signal("eyedropper_picked", best_slot);
                queue_redraw();
                accept_event();
                return;
            }
            if (active_tool_ == TOOL_SELECT) {
                return;
            }
            dragging_ = true;
            drag_start_ = gp;
        } else if (dragging_) {
            dragging_ = false;
            if (active_tool_ == TOOL_RECT) {
                add_snapped_rect(drag_start_, gp, 0.0f, active_fill_slot_, active_stroke_slot_, stroke_width_);
            } else if (active_tool_ == TOOL_CIRCLE) {
                add_snapped_circle(drag_start_, std::max(0.5f, drag_start_.distance_to(gp)), active_fill_slot_, active_stroke_slot_, stroke_width_);
            } else if (active_tool_ == TOOL_LINE) {
                const int slot = (active_stroke_slot_ >= 0) ? active_stroke_slot_ : active_fill_slot_;
                add_snapped_line(drag_start_, gp, slot, stroke_width_);
            } else if (active_tool_ == TOOL_POLYGON) {
                const float r = std::max(1.0f, drag_start_.distance_to(gp));
                godot::PackedVector2Array pts;
                for (int k = 0; k < 3; ++k) {
                    const float a = static_cast<float>(k) * 2.0943951f - 1.5707963f;
                    pts.push_back(drag_start_ + godot::Vector2(std::cos(a), std::sin(a)) * r);
                }
                add_snapped_polygon(pts, active_fill_slot_, active_stroke_slot_, stroke_width_);
            } else if (active_tool_ == TOOL_QUADRATIC_BEZIER) {
                const godot::Vector2 mid = (drag_start_ + gp) * 0.5f;
                const godot::Vector2 delta = gp - drag_start_;
                const godot::Vector2 perp(-delta.y, delta.x);
                const godot::Vector2 ctrl = mid + perp * 0.35f;
                const int slot = (active_stroke_slot_ >= 0) ? active_stroke_slot_ : active_fill_slot_;
                add_snapped_quadratic_bezier(drag_start_, ctrl, gp, slot, stroke_width_);
            }
            emit_signal("graphic_modified");
            queue_redraw();
        }
    }
}

void VectorIconEditorControl::create_new_icon(int p_grid_size) {
    grid_size_ = std::clamp(p_grid_size, 8, 64);
    graphic_.instantiate();
    graphic_->set_view_box(godot::Rect2(0.0f, 0.0f, static_cast<float>(grid_size_), static_cast<float>(grid_size_)));
    graphic_->bind_style_slot(0, godot::Color(0.92f, 0.94f, 0.96f, 1.0f), 0, 0, false, 0.5f, 0.0f);
    graphic_->bind_style_slot(1, godot::Color(0.32f, 0.62f, 0.94f, 1.0f), 1, 1, false, 0.5f, 0.0f);
    graphic_->bind_style_slot(2, godot::Color(0.90f, 0.44f, 0.32f, 1.0f), 2, 2, false, 0.5f, 0.0f);
    graphic_->bind_style_slot(3, godot::Color(0.32f, 0.78f, 0.56f, 1.0f), 3, 3, false, 0.5f, 0.0f);
    if (palette_budget_.is_valid()) {
        graphic_->set_palette_budget(palette_budget_);
        graphic_->resolve_palette_slots(false);
    }
    queue_redraw();
}

void VectorIconEditorControl::set_vector_graphic(const godot::Ref<VectorGraphicResource> &p_graphic) {
    graphic_ = p_graphic;
    if (graphic_.is_valid() && palette_budget_.is_valid()) {
        graphic_->set_palette_budget(palette_budget_);
        graphic_->resolve_palette_slots(false);
    }
    queue_redraw();
}

void VectorIconEditorControl::set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette) {
    palette_budget_ = p_palette;
    if (graphic_.is_valid()) {
        graphic_->set_palette_budget(palette_budget_);
        graphic_->resolve_palette_slots(false);
    }
    queue_redraw();
}

void VectorIconEditorControl::set_grid_size(int p_size) {
    grid_size_ = std::clamp(p_size, 8, 64);
    if (graphic_.is_valid()) {
        graphic_->set_view_box(godot::Rect2(0.0f, 0.0f, static_cast<float>(grid_size_), static_cast<float>(grid_size_)));
    }
    queue_redraw();
}

void VectorIconEditorControl::set_snap_step(float p_step) {
    snap_step_ = std::max(0.125f, p_step);
}

void VectorIconEditorControl::set_snap_enabled(bool p_enabled) {
    snap_enabled_ = p_enabled;
}

void VectorIconEditorControl::set_active_tool(int p_tool) {
    active_tool_ = std::clamp<int>(p_tool, TOOL_CIRCLE, TOOL_EYEDROPPER);
}

void VectorIconEditorControl::set_active_fill_slot(int p_slot) {
    active_fill_slot_ = p_slot;
}

void VectorIconEditorControl::set_active_stroke_slot(int p_slot) {
    active_stroke_slot_ = p_slot;
}

void VectorIconEditorControl::set_stroke_width(float p_width) {
    stroke_width_ = std::max(0.25f, p_width);
}

godot::Vector2 VectorIconEditorControl::snap_point(const godot::Vector2 &p_point) const {
    float x = p_point.x;
    float y = p_point.y;
    if (snap_enabled_ && snap_step_ > 1.0e-5f) {
        x = std::round(x / snap_step_) * snap_step_;
        y = std::round(y / snap_step_) * snap_step_;
    }
    const float max_c = static_cast<float>(grid_size_);
    return godot::Vector2(std::clamp(x, 0.0f, max_c), std::clamp(y, 0.0f, max_c));
}

void VectorIconEditorControl::add_snapped_circle(
    const godot::Vector2 &p_center,
    float p_radius,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width
) {
    if (graphic_.is_null()) {
        create_new_icon(grid_size_);
    }
    const godot::Vector2 c = snap_point(p_center);
    float r = std::max(0.5f, p_radius);
    if (snap_enabled_ && snap_step_ > 1.0e-5f) {
        r = std::max(snap_step_, std::round(r / snap_step_) * snap_step_);
    }
    graphic_->add_circle(c, r, p_fill_slot, p_stroke_slot, p_stroke_width);
    queue_redraw();
}

void VectorIconEditorControl::add_snapped_rect(
    const godot::Vector2 &p_min,
    const godot::Vector2 &p_max,
    float p_rounding,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width
) {
    if (graphic_.is_null()) {
        create_new_icon(grid_size_);
    }
    const godot::Vector2 a = snap_point(p_min);
    const godot::Vector2 b = snap_point(p_max);
    const godot::Vector2 lo(std::min(a.x, b.x), std::min(a.y, b.y));
    const godot::Vector2 hi(std::max(a.x, b.x), std::max(a.y, b.y));
    const godot::Vector2 half = (hi - lo) * 0.5f;
    if (half.x <= 1.0e-4f || half.y <= 1.0e-4f) {
        return;
    }
    graphic_->add_rect(lo + half, half, p_rounding, p_fill_slot, p_stroke_slot, p_stroke_width);
    queue_redraw();
}

void VectorIconEditorControl::add_snapped_polygon(
    const godot::PackedVector2Array &p_points,
    int p_fill_slot,
    int p_stroke_slot,
    float p_stroke_width
) {
    if (graphic_.is_null()) {
        create_new_icon(grid_size_);
    }
    godot::PackedVector2Array snapped;
    snapped.resize(p_points.size());
    for (int64_t i = 0; i < p_points.size(); ++i) {
        snapped.set(i, snap_point(p_points[i]));
    }
    graphic_->add_polygon(snapped, p_fill_slot, p_stroke_slot, p_stroke_width);
    queue_redraw();
}

void VectorIconEditorControl::add_snapped_line(
    const godot::Vector2 &p_a,
    const godot::Vector2 &p_b,
    int p_stroke_slot,
    float p_stroke_width
) {
    if (graphic_.is_null()) {
        create_new_icon(grid_size_);
    }
    graphic_->add_segment(snap_point(p_a), snap_point(p_b), p_stroke_slot, p_stroke_width);
    queue_redraw();
}

void VectorIconEditorControl::add_snapped_quadratic_bezier(
    const godot::Vector2 &p_p0,
    const godot::Vector2 &p_p1,
    const godot::Vector2 &p_p2,
    int p_stroke_slot,
    float p_stroke_width
) {
    if (graphic_.is_null()) {
        create_new_icon(grid_size_);
    }
    graphic_->add_quadratic_bezier(snap_point(p_p0), snap_point(p_p1), snap_point(p_p2), p_stroke_slot, p_stroke_width);
    queue_redraw();
}

godot::String VectorIconEditorControl::export_icon_svg_string() const {
    if (graphic_.is_null()) {
        return godot::String();
    }
    return graphic_->export_svg_string(snap_enabled_, snap_step_, false);
}

bool VectorIconEditorControl::export_icon_svg_file(const godot::String &p_path) const {
    if (graphic_.is_null()) {
        return false;
    }
    return graphic_->save_svg_file(p_path, snap_enabled_, snap_step_, false);
}

godot::Dictionary VectorIconEditorControl::import_icon_svg_string(const godot::String &p_svg_xml) {
    if (graphic_.is_null()) {
        create_new_icon(grid_size_);
    }
    const godot::Dictionary res = graphic_->import_svg_string(p_svg_xml);
    queue_redraw();
    return res;
}

godot::Ref<godot::Image> VectorIconEditorControl::render_preview_image(const godot::Vector2i &p_resolution) const {
    if (graphic_.is_null()) {
        return {};
    }
    return graphic_->rasterize_to_image(p_resolution);
}

} // namespace ideam::godot_ext
