#include "godot/geometry/csg_polygon_node_2d.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/geometry2d.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace godot;

namespace ideam::godot_ext {

void CSGPolygonNode2D::_bind_methods() {
    // --- CSG Operation & State ---
    ClassDB::bind_method(D_METHOD("set_csg_operation", "operation"), &CSGPolygonNode2D::set_csg_operation);
    ClassDB::bind_method(D_METHOD("get_csg_operation"), &CSGPolygonNode2D::get_csg_operation);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "csg_operation",
            PROPERTY_HINT_ENUM,
            "Combine (Union),Intersection,Subtract (Difference),Non-Intersection (XOR)"
        ),
        "set_csg_operation",
        "get_csg_operation"
    );

    ClassDB::bind_method(D_METHOD("set_csg_enabled", "enabled"), &CSGPolygonNode2D::set_csg_enabled);
    ClassDB::bind_method(D_METHOD("get_csg_enabled"), &CSGPolygonNode2D::get_csg_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "csg_enabled"), "set_csg_enabled", "get_csg_enabled");

    ClassDB::bind_method(D_METHOD("set_invert_winding", "invert"), &CSGPolygonNode2D::set_invert_winding);
    ClassDB::bind_method(D_METHOD("get_invert_winding"), &CSGPolygonNode2D::get_invert_winding);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "invert_winding"), "set_invert_winding", "get_invert_winding");

    // --- Operand Sources ---
    ADD_GROUP("Operand Source", "");
    ClassDB::bind_method(D_METHOD("set_polygon_resource", "polygon"), &CSGPolygonNode2D::set_polygon_resource);
    ClassDB::bind_method(D_METHOD("get_polygon_resource"), &CSGPolygonNode2D::get_polygon_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "polygon_resource", PROPERTY_HINT_RESOURCE_TYPE, "Polygon2DResource"),
        "set_polygon_resource",
        "get_polygon_resource"
    );

    ClassDB::bind_method(D_METHOD("set_spline_resource", "spline"), &CSGPolygonNode2D::set_spline_resource);
    ClassDB::bind_method(D_METHOD("get_spline_resource"), &CSGPolygonNode2D::get_spline_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "spline_resource", PROPERTY_HINT_RESOURCE_TYPE, "Spline2DResource"),
        "set_spline_resource",
        "get_spline_resource"
    );

    ClassDB::bind_method(D_METHOD("set_spline_subdivisions", "subdivisions"), &CSGPolygonNode2D::set_spline_subdivisions);
    ClassDB::bind_method(D_METHOD("get_spline_subdivisions"), &CSGPolygonNode2D::get_spline_subdivisions);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "spline_subdivisions", PROPERTY_HINT_RANGE, "2,128,1"),
        "set_spline_subdivisions",
        "get_spline_subdivisions"
    );

    ClassDB::bind_method(D_METHOD("set_local_polygon", "polygon"), &CSGPolygonNode2D::set_local_polygon);
    ClassDB::bind_method(D_METHOD("get_local_polygon"), &CSGPolygonNode2D::get_local_polygon);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_VECTOR2_ARRAY, "local_polygon"), "set_local_polygon", "get_local_polygon");

    ClassDB::bind_method(D_METHOD("set_polygon_offset", "offset"), &CSGPolygonNode2D::set_polygon_offset);
    ClassDB::bind_method(D_METHOD("get_polygon_offset"), &CSGPolygonNode2D::get_polygon_offset);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "polygon_offset"), "set_polygon_offset", "get_polygon_offset");

    // --- Decoupled Output Bridge ---
    ADD_GROUP("Output Bridge", "");
    ClassDB::bind_method(D_METHOD("set_output_polygon_resource", "output"), &CSGPolygonNode2D::set_output_polygon_resource);
    ClassDB::bind_method(D_METHOD("get_output_polygon_resource"), &CSGPolygonNode2D::get_output_polygon_resource);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "output_polygon_resource", PROPERTY_HINT_RESOURCE_TYPE, "Polygon2DResource"),
        "set_output_polygon_resource",
        "get_output_polygon_resource"
    );

    ClassDB::bind_method(D_METHOD("set_sync_to_output_resource", "sync"), &CSGPolygonNode2D::set_sync_to_output_resource);
    ClassDB::bind_method(D_METHOD("get_sync_to_output_resource"), &CSGPolygonNode2D::get_sync_to_output_resource);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "sync_to_output_resource"), "set_sync_to_output_resource", "get_sync_to_output_resource");

    // --- Editor Preview ---
    ADD_GROUP("Editor Preview", "preview_");
    ClassDB::bind_method(D_METHOD("set_draw_editor_preview", "draw"), &CSGPolygonNode2D::set_draw_editor_preview);
    ClassDB::bind_method(D_METHOD("get_draw_editor_preview"), &CSGPolygonNode2D::get_draw_editor_preview);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "preview_enabled"), "set_draw_editor_preview", "get_draw_editor_preview");

    ClassDB::bind_method(D_METHOD("set_preview_fill_color", "color"), &CSGPolygonNode2D::set_preview_fill_color);
    ClassDB::bind_method(D_METHOD("get_preview_fill_color"), &CSGPolygonNode2D::get_preview_fill_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "preview_fill_color"), "set_preview_fill_color", "get_preview_fill_color");

    ClassDB::bind_method(D_METHOD("set_preview_outer_color", "color"), &CSGPolygonNode2D::set_preview_outer_color);
    ClassDB::bind_method(D_METHOD("get_preview_outer_color"), &CSGPolygonNode2D::get_preview_outer_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "preview_outer_color"), "set_preview_outer_color", "get_preview_outer_color");

    ClassDB::bind_method(D_METHOD("set_preview_hole_color", "color"), &CSGPolygonNode2D::set_preview_hole_color);
    ClassDB::bind_method(D_METHOD("get_preview_hole_color"), &CSGPolygonNode2D::get_preview_hole_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "preview_hole_color"), "set_preview_hole_color", "get_preview_hole_color");

    ClassDB::bind_method(D_METHOD("set_preview_line_width", "width"), &CSGPolygonNode2D::set_preview_line_width);
    ClassDB::bind_method(D_METHOD("get_preview_line_width"), &CSGPolygonNode2D::get_preview_line_width);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "preview_line_width", PROPERTY_HINT_RANGE, "0.5,12.0,0.5"), "set_preview_line_width", "get_preview_line_width");

    // --- Evaluation & Consumer Output API ---
    ClassDB::bind_method(D_METHOD("rebuild_csg"), &CSGPolygonNode2D::rebuild_csg);
    ClassDB::bind_method(D_METHOD("is_csg_root"), &CSGPolygonNode2D::is_csg_root);
    ClassDB::bind_method(D_METHOD("get_evaluated_contours"), &CSGPolygonNode2D::get_evaluated_contours);
    ClassDB::bind_method(D_METHOD("get_outer_polygons"), &CSGPolygonNode2D::get_outer_polygons);
    ClassDB::bind_method(D_METHOD("get_hole_polygons"), &CSGPolygonNode2D::get_hole_polygons);
    ClassDB::bind_method(D_METHOD("get_primary_polygon"), &CSGPolygonNode2D::get_primary_polygon);
    ClassDB::bind_method(D_METHOD("bake_to_polygon_resource"), &CSGPolygonNode2D::bake_to_polygon_resource);
    ClassDB::bind_method(D_METHOD("get_triangulated_mesh_data"), &CSGPolygonNode2D::get_triangulated_mesh_data);
    ClassDB::bind_method(D_METHOD("get_evaluated_bounds"), &CSGPolygonNode2D::get_evaluated_bounds);

    ClassDB::bind_method(D_METHOD("_on_operand_changed"), &CSGPolygonNode2D::_on_operand_changed);

    ADD_SIGNAL(MethodInfo("csg_rebuilt"));
}

CSGPolygonNode2D::CSGPolygonNode2D() {
    set_notify_local_transform(true);
}

CSGPolygonNode2D::~CSGPolygonNode2D() {
    _disconnect_resource(polygon_resource, "_on_operand_changed");
    _disconnect_resource(spline_resource, "_on_operand_changed");
}

void CSGPolygonNode2D::_connect_resource(const Ref<Resource>& p_res, const char* p_method) {
    if (p_res.is_valid()) {
        const Callable cb(this, p_method);
        if (!p_res->is_connected("changed", cb)) {
            p_res->connect("changed", cb);
        }
    }
}

void CSGPolygonNode2D::_disconnect_resource(const Ref<Resource>& p_res, const char* p_method) {
    if (p_res.is_valid()) {
        const Callable cb(this, p_method);
        if (p_res->is_connected("changed", cb)) {
            p_res->disconnect("changed", cb);
        }
    }
}

void CSGPolygonNode2D::_on_operand_changed() {
    if (is_syncing_output) return;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::_mark_dirty_and_propagate() {
    cache_dirty = true;
    queue_redraw();

    // Propagate dirty state up to parent CSGPolygonNode2D combiners so the root updates live
    if (Node* parent = get_parent()) {
        if (auto* parent_csg = Object::cast_to<CSGPolygonNode2D>(parent)) {
            parent_csg->_mark_dirty_and_propagate();
        }
    }
}

void CSGPolygonNode2D::_notification(int p_what) {
    switch (p_what) {
        case NOTIFICATION_LOCAL_TRANSFORM_CHANGED:
        case NOTIFICATION_CHILD_ORDER_CHANGED:
        case NOTIFICATION_ENTER_TREE:
        case NOTIFICATION_EXIT_TREE: {
            _mark_dirty_and_propagate();
        } break;
        default:
            break;
    }
}

void CSGPolygonNode2D::_ready() {
    rebuild_csg();
}

bool CSGPolygonNode2D::is_csg_root() const {
    Node* parent = get_parent();
    return !parent || Object::cast_to<CSGPolygonNode2D>(parent) == nullptr;
}

PackedVector2Array CSGPolygonNode2D::_transform_contour(
    const PackedVector2Array& p_contour,
    const Transform2D& p_xform
) {
    const int64_t n = p_contour.size();
    PackedVector2Array out;
    out.resize(n);
    const Vector2* src = p_contour.ptr();
    Vector2* dst = out.ptrw();
    for (int64_t i = 0; i < n; ++i) {
        dst[i] = p_xform.xform(src[i]);
    }
    return out;
}

PackedVector2Array CSGPolygonNode2D::_ensure_contour_winding(
    const PackedVector2Array& p_contour,
    bool p_want_clockwise
) {
    if (p_contour.size() < 3) return p_contour;
    Geometry2D* g2d = Geometry2D::get_singleton();
    if (!g2d) return p_contour;

    const bool is_cw = g2d->is_polygon_clockwise(p_contour);
    if (is_cw == p_want_clockwise) return p_contour;

    PackedVector2Array flipped = p_contour;
    flipped.reverse();
    return flipped;
}

std::vector<PackedVector2Array> CSGPolygonNode2D::_extract_own_contours() const {
    std::vector<PackedVector2Array> out;
    PackedVector2Array raw;

    if (polygon_resource.is_valid()) {
        raw = polygon_resource->get_vertices();
    } else if (spline_resource.is_valid() && spline_resource->has_method("get_smoothed_points")) {
        raw = spline_resource->call("get_smoothed_points", spline_subdivisions);
        if (raw.size() > 3 && raw[0].distance_to(raw[raw.size() - 1]) < 1e-4f) {
            raw.resize(raw.size() - 1);
        }
    } else if (local_polygon.size() >= 3) {
        raw = local_polygon;
    }

    if (raw.size() < 3) return out;

    // Normalize base operand to CCW outer shell (or CW if invert_winding is requested)
    raw = _ensure_contour_winding(raw, invert_winding);

    Geometry2D* g2d = Geometry2D::get_singleton();
    if (g2d && std::abs(polygon_offset) > 1e-5) {
        TypedArray<PackedVector2Array> offset_res = g2d->offset_polygon(raw, static_cast<float>(polygon_offset));
        for (int i = 0; i < offset_res.size(); ++i) {
            PackedVector2Array p = offset_res[i];
            if (p.size() >= 3) {
                out.push_back(p);
            }
        }
    } else {
        out.push_back(raw);
    }

    return out;
}

std::vector<PackedVector2Array> CSGPolygonNode2D::_apply_boolean_sets(
    const std::vector<PackedVector2Array>& p_set_a,
    const std::vector<PackedVector2Array>& p_set_b,
    GeometryCSGOperation2D p_op
) {
    Geometry2D* g2d = Geometry2D::get_singleton();
    if (!g2d) return p_set_a;

    if (p_set_b.empty()) {
        return (p_op == CSG_OP_INTERSECTION) ? std::vector<PackedVector2Array>{} : p_set_a;
    }
    if (p_set_a.empty()) {
        if (p_op == CSG_OP_UNION || p_op == CSG_OP_XOR) return p_set_b;
        return {};
    }

    auto split_shells_and_holes = [&](
        const std::vector<PackedVector2Array>& p_in,
        std::vector<PackedVector2Array>& r_outers,
        std::vector<PackedVector2Array>& r_holes
    ) {
        for (const auto& poly : p_in) {
            if (poly.size() < 3) continue;
            if (g2d->is_polygon_clockwise(poly)) {
                r_holes.push_back(poly);
            } else {
                r_outers.push_back(poly);
            }
        }
    };

    auto append_typed = [](std::vector<PackedVector2Array>& r_dst, const TypedArray<PackedVector2Array>& p_arr) {
        for (int i = 0; i < p_arr.size(); ++i) {
            PackedVector2Array p = p_arr[i];
            if (p.size() >= 3) r_dst.push_back(p);
        }
    };

    auto clip_shells_by_cutters = [&](
        const std::vector<PackedVector2Array>& p_shells,
        const std::vector<PackedVector2Array>& p_cutters
    ) -> std::vector<PackedVector2Array> {
        std::vector<PackedVector2Array> cur_outers;
        std::vector<PackedVector2Array> accum_holes;
        split_shells_and_holes(p_shells, cur_outers, accum_holes);

        for (const auto& raw_cutter : p_cutters) {
            // Godot clip_polygons expects CCW cutter polygon
            const PackedVector2Array cutter = _ensure_contour_winding(raw_cutter, false);
            std::vector<PackedVector2Array> next_outers;
            for (const auto& shell : cur_outers) {
                TypedArray<PackedVector2Array> clipped = g2d->clip_polygons(shell, cutter);
                for (int i = 0; i < clipped.size(); ++i) {
                    PackedVector2Array p = clipped[i];
                    if (p.size() < 3) continue;
                    if (g2d->is_polygon_clockwise(p)) {
                        accum_holes.push_back(p);
                    } else {
                        next_outers.push_back(p);
                    }
                }
            }
            cur_outers = std::move(next_outers);
            if (cur_outers.empty()) break;
        }

        std::vector<PackedVector2Array> result = std::move(cur_outers);
        result.insert(result.end(), accum_holes.begin(), accum_holes.end());
        return result;
    };

    auto union_outer_list = [&](const std::vector<PackedVector2Array>& p_outers) -> std::vector<PackedVector2Array> {
        std::vector<PackedVector2Array> merged_outers;
        std::vector<PackedVector2Array> merged_holes;

        for (const auto& raw_poly : p_outers) {
            if (raw_poly.size() < 3) continue;
            PackedVector2Array candidate = _ensure_contour_winding(raw_poly, false);
            bool absorbed = false;

            for (size_t i = 0; i < merged_outers.size(); ) {
                TypedArray<PackedVector2Array> u = g2d->merge_polygons(merged_outers[i], candidate);
                int outer_cnt = 0;
                for (int k = 0; k < u.size(); ++k) {
                    PackedVector2Array p = u[k];
                    if (p.size() >= 3 && !g2d->is_polygon_clockwise(p)) outer_cnt++;
                }

                // If the two polygons overlapped/touched, merge_polygons collapses them into 1 outer (+ optional holes)
                if (outer_cnt == 1) {
                    merged_outers.erase(merged_outers.begin() + static_cast<ptrdiff_t>(i));
                    for (int k = 0; k < u.size(); ++k) {
                        PackedVector2Array p = u[k];
                        if (p.size() < 3) continue;
                        if (g2d->is_polygon_clockwise(p)) {
                            merged_holes.push_back(p);
                        } else {
                            candidate = p;
                        }
                    }
                    absorbed = true;
                    i = 0; // Re-test expanded candidate against earlier shells
                } else {
                    ++i;
                }
            }

            (void)absorbed;
            merged_outers.push_back(candidate);
        }

        std::vector<PackedVector2Array> out = std::move(merged_outers);
        out.insert(out.end(), merged_holes.begin(), merged_holes.end());
        return out;
    };

    std::vector<PackedVector2Array> a_outers, a_holes;
    std::vector<PackedVector2Array> b_outers, b_holes;
    split_shells_and_holes(p_set_a, a_outers, a_holes);
    split_shells_and_holes(p_set_b, b_outers, b_holes);

    switch (p_op) {
        case CSG_OP_UNION: {
            std::vector<PackedVector2Array> all_outers = a_outers;
            all_outers.insert(all_outers.end(), b_outers.begin(), b_outers.end());
            std::vector<PackedVector2Array> res = union_outer_list(all_outers);

            // Preserve surviving holes from A that are not filled by B, and from B not filled by A
            auto preserve_holes = [&](const std::vector<PackedVector2Array>& p_holes, const std::vector<PackedVector2Array>& p_fillers) {
                for (const auto& h : p_holes) {
                    std::vector<PackedVector2Array> h_as_ccw = { _ensure_contour_winding(h, false) };
                    std::vector<PackedVector2Array> rem = clip_shells_by_cutters(h_as_ccw, p_fillers);
                    for (const auto& r : rem) {
                        if (!g2d->is_polygon_clockwise(r)) {
                            res.push_back(_ensure_contour_winding(r, true));
                        }
                    }
                }
            };
            preserve_holes(a_holes, b_outers);
            preserve_holes(b_holes, a_outers);
            return res;
        }

        case CSG_OP_DIFFERENCE: {
            std::vector<PackedVector2Array> res = clip_shells_by_cutters(p_set_a, b_outers);

            // If B itself had holes, any part of A falling inside B's holes survives as an island
            if (!b_holes.empty() && !a_outers.empty()) {
                std::vector<PackedVector2Array> readded;
                for (const auto& bh : b_holes) {
                    const PackedVector2Array bh_ccw = _ensure_contour_winding(bh, false);
                    for (const auto& ao : a_outers) {
                        TypedArray<PackedVector2Array> inter = g2d->intersect_polygons(ao, bh_ccw);
                        append_typed(readded, inter);
                    }
                }
                if (!readded.empty()) {
                    readded = clip_shells_by_cutters(readded, a_holes);
                    res.insert(res.end(), readded.begin(), readded.end());
                }
            }
            return res;
        }

        case CSG_OP_INTERSECTION: {
            std::vector<PackedVector2Array> raw_inter;
            for (const auto& ao : a_outers) {
                for (const auto& bo : b_outers) {
                    TypedArray<PackedVector2Array> inter = g2d->intersect_polygons(ao, bo);
                    append_typed(raw_inter, inter);
                }
            }
            std::vector<PackedVector2Array> all_holes = a_holes;
            all_holes.insert(all_holes.end(), b_holes.begin(), b_holes.end());
            return clip_shells_by_cutters(raw_inter, all_holes);
        }

        case CSG_OP_XOR: {
            // Exact symmetric difference: (A - B) U (B - A)
            std::vector<PackedVector2Array> a_minus_b = _apply_boolean_sets(p_set_a, p_set_b, CSG_OP_DIFFERENCE);
            std::vector<PackedVector2Array> b_minus_a = _apply_boolean_sets(p_set_b, p_set_a, CSG_OP_DIFFERENCE);
            return _apply_boolean_sets(a_minus_b, b_minus_a, CSG_OP_UNION);
        }
    }

    return p_set_a;
}

void CSGPolygonNode2D::_rebuild_if_dirty() const {
    if (!cache_dirty) return;
    cache_dirty = false;
    cached_contours.clear();

    if (!csg_enabled) {
        _sync_output_resource_if_needed();
        return;
    }

    // 1. Seed with this node's own operand (if present)
    std::vector<PackedVector2Array> running = _extract_own_contours();

    // 2. Evaluate child CSGPolygonNode2D (and duck-typed SplinePolygon2D) operands in SceneTree order
    const int child_count = get_child_count();
    for (int i = 0; i < child_count; ++i) {
        Node* child = get_child(i);
        if (!child) continue;

        if (auto* child_csg = Object::cast_to<CSGPolygonNode2D>(child)) {
            if (!child_csg->get_csg_enabled()) continue;

            child_csg->_rebuild_if_dirty();
            const Transform2D rel_xform = child_csg->get_transform();

            std::vector<PackedVector2Array> child_contours;
            child_contours.reserve(child_csg->cached_contours.size());
            for (const auto& c : child_csg->cached_contours) {
                if (c.size() >= 3) {
                    child_contours.push_back(_transform_contour(c, rel_xform));
                }
            }

            if (child_contours.empty()) continue;

            if (running.empty()) {
                // First active child seeds a pure combiner group
                if (child_csg->get_csg_operation() == CSG_OP_UNION || child_csg->get_csg_operation() == CSG_OP_XOR) {
                    running = std::move(child_contours);
                }
            } else {
                running = _apply_boolean_sets(running, child_contours, child_csg->get_csg_operation());
            }
        } else if (auto* child_n2d = Object::cast_to<Node2D>(child)) {
            // Lateral compatibility with SplinePolygon2D children without circular includes
            if (child_n2d->has_method("get_cached_polygon")) {
                PackedVector2Array poly = child_n2d->call("get_cached_polygon");
                if (poly.size() >= 3) {
                    std::vector<PackedVector2Array> child_contours = {
                        _ensure_contour_winding(_transform_contour(poly, child_n2d->get_transform()), false)
                    };
                    running = running.empty()
                        ? std::move(child_contours)
                        : _apply_boolean_sets(running, child_contours, CSG_OP_UNION);
                }
            }
        }
    }

    cached_contours = std::move(running);
    _sync_output_resource_if_needed();
}

void CSGPolygonNode2D::_sync_output_resource_if_needed() const {
    if (!sync_to_output_resource || output_polygon_resource.is_null()) return;

    auto* self = const_cast<CSGPolygonNode2D*>(this);
    self->is_syncing_output = true;
    output_polygon_resource->set_vertices(get_primary_polygon());
    self->is_syncing_output = false;
}

void CSGPolygonNode2D::rebuild_csg() {
    cache_dirty = true;
    _rebuild_if_dirty();
    queue_redraw();
    emit_signal("csg_rebuilt");
}

void CSGPolygonNode2D::_draw() {
    // Rendering at runtime is handled separately by 2D game nodes, Controls, or Geometry2DProjector3D.
    // Draw only an editor-hint authoring preview on root CSG builders (or standalone nodes).
    if (!draw_editor_preview) return;
    Engine* eng = Engine::get_singleton();
    if (!eng || !eng->is_editor_hint()) return;
    if (!is_csg_root()) return;

    _rebuild_if_dirty();
    Geometry2D* g2d = Geometry2D::get_singleton();

    for (const auto& contour : cached_contours) {
        if (contour.size() < 3) continue;
        const bool is_hole = g2d && g2d->is_polygon_clockwise(contour);

        if (!is_hole && preview_fill_color.a > 0.001f) {
            PackedInt32Array tris = g2d ? g2d->triangulate_polygon(contour) : PackedInt32Array();
            if (tris.size() >= 3) {
                PackedColorArray colors;
                colors.resize(contour.size());
                for (int64_t i = 0; i < contour.size(); ++i) colors.set(i, preview_fill_color);
                draw_polygon(contour, colors);
            }
        }

        PackedVector2Array closed = contour;
        closed.push_back(contour[0]);
        draw_polyline(closed, is_hole ? preview_hole_color : preview_outer_color, preview_line_width, true);
    }
}

// ============================================================================
// Property Setters
// ============================================================================

void CSGPolygonNode2D::set_csg_operation(GeometryCSGOperation2D p_op) {
    if (csg_operation == p_op) return;
    csg_operation = p_op;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_csg_enabled(bool p_enabled) {
    if (csg_enabled == p_enabled) return;
    csg_enabled = p_enabled;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_invert_winding(bool p_invert) {
    if (invert_winding == p_invert) return;
    invert_winding = p_invert;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_polygon_resource(const Ref<Polygon2DResource>& p_poly) {
    if (polygon_resource == p_poly) return;
    _disconnect_resource(polygon_resource, "_on_operand_changed");
    polygon_resource = p_poly;
    _connect_resource(polygon_resource, "_on_operand_changed");
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_spline_resource(const Ref<Resource>& p_spline) {
    if (spline_resource == p_spline) return;
    _disconnect_resource(spline_resource, "_on_operand_changed");
    spline_resource = p_spline;
    _connect_resource(spline_resource, "_on_operand_changed");
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_spline_subdivisions(int p_subdivisions) {
    const int clamped = std::clamp(p_subdivisions, 2, 128);
    if (spline_subdivisions == clamped) return;
    spline_subdivisions = clamped;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_local_polygon(const PackedVector2Array& p_polygon) {
    local_polygon = p_polygon;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_polygon_offset(real_t p_offset) {
    if (std::abs(polygon_offset - p_offset) <= 1e-6) return;
    polygon_offset = p_offset;
    _mark_dirty_and_propagate();
}

void CSGPolygonNode2D::set_output_polygon_resource(const Ref<Polygon2DResource>& p_output) {
    if (output_polygon_resource == p_output) return;
    output_polygon_resource = p_output;
    _rebuild_if_dirty();
    _sync_output_resource_if_needed();
}

void CSGPolygonNode2D::set_sync_to_output_resource(bool p_sync) {
    sync_to_output_resource = p_sync;
    if (sync_to_output_resource) {
        _rebuild_if_dirty();
        _sync_output_resource_if_needed();
    }
}

void CSGPolygonNode2D::set_draw_editor_preview(bool p_draw) {
    draw_editor_preview = p_draw;
    queue_redraw();
}

void CSGPolygonNode2D::set_preview_fill_color(const Color& p_color) {
    preview_fill_color = p_color;
    queue_redraw();
}

void CSGPolygonNode2D::set_preview_outer_color(const Color& p_color) {
    preview_outer_color = p_color;
    queue_redraw();
}

void CSGPolygonNode2D::set_preview_hole_color(const Color& p_color) {
    preview_hole_color = p_color;
    queue_redraw();
}

void CSGPolygonNode2D::set_preview_line_width(float p_width) {
    preview_line_width = std::clamp(p_width, 0.5f, 12.0f);
    queue_redraw();
}

// ============================================================================
// Consumer Output API
// ============================================================================

TypedArray<PackedVector2Array> CSGPolygonNode2D::get_evaluated_contours() const {
    _rebuild_if_dirty();
    TypedArray<PackedVector2Array> out;
    for (const auto& c : cached_contours) {
        out.push_back(c);
    }
    return out;
}

TypedArray<PackedVector2Array> CSGPolygonNode2D::get_outer_polygons() const {
    _rebuild_if_dirty();
    Geometry2D* g2d = Geometry2D::get_singleton();
    TypedArray<PackedVector2Array> out;
    for (const auto& c : cached_contours) {
        if (c.size() >= 3 && (!g2d || !g2d->is_polygon_clockwise(c))) {
            out.push_back(c);
        }
    }
    return out;
}

TypedArray<PackedVector2Array> CSGPolygonNode2D::get_hole_polygons() const {
    _rebuild_if_dirty();
    Geometry2D* g2d = Geometry2D::get_singleton();
    TypedArray<PackedVector2Array> out;
    for (const auto& c : cached_contours) {
        if (c.size() >= 3 && g2d && g2d->is_polygon_clockwise(c)) {
            out.push_back(c);
        }
    }
    return out;
}

PackedVector2Array CSGPolygonNode2D::get_primary_polygon() const {
    _rebuild_if_dirty();
    Geometry2D* g2d = Geometry2D::get_singleton();

    const PackedVector2Array* best = nullptr;
    double best_area = -1.0;

    for (const auto& c : cached_contours) {
        if (c.size() < 3) continue;
        if (g2d && g2d->is_polygon_clockwise(c)) continue;

        double area2 = 0.0;
        const int64_t n = c.size();
        for (int64_t i = 0; i < n; ++i) {
            const Vector2& a = c[i];
            const Vector2& b = c[(i + 1) % n];
            area2 += static_cast<double>(a.x) * static_cast<double>(b.y) -
                     static_cast<double>(b.x) * static_cast<double>(a.y);
        }
        const double abs_area = std::abs(area2) * 0.5;
        if (abs_area > best_area) {
            best_area = abs_area;
            best = &c;
        }
    }

    return best ? *best : PackedVector2Array();
}

Ref<Polygon2DResource> CSGPolygonNode2D::bake_to_polygon_resource() const {
    Ref<Polygon2DResource> res;
    res.instantiate();
    res->set_vertices(get_primary_polygon());
    return res;
}

Dictionary CSGPolygonNode2D::get_triangulated_mesh_data() const {
    _rebuild_if_dirty();
    Geometry2D* g2d = Geometry2D::get_singleton();

    PackedVector2Array vertices;
    PackedInt32Array indices;

    if (g2d) {
        for (const auto& c : cached_contours) {
            if (c.size() < 3 || g2d->is_polygon_clockwise(c)) continue;
            PackedInt32Array tris = g2d->triangulate_polygon(c);
            if (tris.size() < 3) continue;

            const int32_t base_v = static_cast<int32_t>(vertices.size());
            for (int64_t i = 0; i < c.size(); ++i) {
                vertices.push_back(c[i]);
            }
            for (int64_t i = 0; i < tris.size(); ++i) {
                indices.push_back(base_v + tris[i]);
            }
        }
    }

    Dictionary result;
    result["vertices"] = vertices;
    result["indices"] = indices;
    result["contours"] = get_evaluated_contours();
    return result;
}

Rect2 CSGPolygonNode2D::get_evaluated_bounds() const {
    _rebuild_if_dirty();
    bool has_pt = false;
    Vector2 min_pt(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    Vector2 max_pt(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());

    for (const auto& c : cached_contours) {
        for (int64_t i = 0; i < c.size(); ++i) {
            const Vector2& p = c[i];
            min_pt.x = std::min(min_pt.x, p.x);
            min_pt.y = std::min(min_pt.y, p.y);
            max_pt.x = std::max(max_pt.x, p.x);
            max_pt.y = std::max(max_pt.y, p.y);
            has_pt = true;
        }
    }

    return has_pt ? Rect2(min_pt, max_pt - min_pt) : Rect2();
}

} // namespace ideam::godot_ext
