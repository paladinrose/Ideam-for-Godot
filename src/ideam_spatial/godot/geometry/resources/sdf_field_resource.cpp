#include "godot/geometry/resources/sdf_field_resource.h"
#include "core/geometry/sdf_mesh_baker.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] glm::mat4 godot_transform_to_glm(const godot::Transform3D &p_xf) noexcept {
    glm::mat4 m(1.0f);
    const godot::Basis &b   = p_xf.basis;
    const godot::Vector3 &o = p_xf.origin;
    m[0] = glm::vec4(static_cast<float>(b.rows[0].x), static_cast<float>(b.rows[1].x), static_cast<float>(b.rows[2].x), 0.0f);
    m[1] = glm::vec4(static_cast<float>(b.rows[0].y), static_cast<float>(b.rows[1].y), static_cast<float>(b.rows[2].y), 0.0f);
    m[2] = glm::vec4(static_cast<float>(b.rows[0].z), static_cast<float>(b.rows[1].z), static_cast<float>(b.rows[2].z), 0.0f);
    m[3] = glm::vec4(static_cast<float>(o.x), static_cast<float>(o.y), static_cast<float>(o.z), 1.0f);
    return m;
}

[[nodiscard]] godot::Basis euler_deg_to_basis(const godot::Vector3 &p_deg) noexcept {
    constexpr real_t kDegToRad = static_cast<real_t>(3.14159265358979323846 / 180.0);
    return godot::Basis::from_euler(godot::Vector3(p_deg.x * kDegToRad, p_deg.y * kDegToRad, p_deg.z * kDegToRad));
}

void expand_oriented_box_bounds(
    core::SDFBytecodeStream &r_stream,
    const godot::Transform3D &p_xf,
    const godot::Vector3 &p_half
) {
    godot::Vector3 mn(1e9f, 1e9f, 1e9f);
    godot::Vector3 mx(-1e9f, -1e9f, -1e9f);
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                const godot::Vector3 c = p_xf.xform(godot::Vector3(p_half.x * sx, p_half.y * sy, p_half.z * sz));
                mn.x = std::min(mn.x, c.x); mn.y = std::min(mn.y, c.y); mn.z = std::min(mn.z, c.z);
                mx.x = std::max(mx.x, c.x); mx.y = std::max(mx.y, c.y); mx.z = std::max(mx.z, c.z);
            }
        }
    }
    r_stream.expand_bounds(glm::vec3(mn.x, mn.y, mn.z), glm::vec3(mx.x, mx.y, mx.z));
}

[[nodiscard]] bool intersect_aabb_ray(
    const godot::Vector3 &p_ro,
    const godot::Vector3 &p_rd,
    const godot::Vector3 &p_min,
    const godot::Vector3 &p_max,
    float &r_tmin,
    float &r_tmax
) noexcept {
    float tmin = 0.0f;
    float tmax = 1e9f;
    for (int i = 0; i < 3; ++i) {
        const float ro = (i == 0) ? p_ro.x : ((i == 1) ? p_ro.y : p_ro.z);
        const float rd = (i == 0) ? p_rd.x : ((i == 1) ? p_rd.y : p_rd.z);
        const float b0 = (i == 0) ? p_min.x : ((i == 1) ? p_min.y : p_min.z);
        const float b1 = (i == 0) ? p_max.x : ((i == 1) ? p_max.y : p_max.z);
        if (std::abs(rd) < 1e-6f) {
            if (ro < b0 || ro > b1) return false;
        } else {
            const float inv = 1.0f / rd;
            float t0 = (b0 - ro) * inv;
            float t1 = (b1 - ro) * inv;
            if (t0 > t1) std::swap(t0, t1);
            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);
            if (tmax < tmin) return false;
        }
    }
    r_tmin = tmin;
    r_tmax = tmax;
    return tmax > tmin;
}

} // namespace

core::SDFOpCode SDFFieldResource::_to_opcode(int p_mode) noexcept {
    switch (p_mode) {
        case COMBINE_UNION:               return core::SDFOpCode::OP_UNION;
        case COMBINE_SUBTRACTION:         return core::SDFOpCode::OP_SUBTRACTION;
        case COMBINE_INTERSECTION:        return core::SDFOpCode::OP_INTERSECTION;
        case COMBINE_XOR:                 return core::SDFOpCode::OP_XOR;
        case COMBINE_SMOOTH_UNION:        return core::SDFOpCode::OP_SMOOTH_UNION;
        case COMBINE_SMOOTH_SUBTRACTION:  return core::SDFOpCode::OP_SMOOTH_SUBTRACTION;
        case COMBINE_SMOOTH_INTERSECTION: return core::SDFOpCode::OP_SMOOTH_INTERSECTION;
        default:                          return core::SDFOpCode::OP_UNION;
    }
}

void SDFFieldResource::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(COMBINE_UNION);
    BIND_ENUM_CONSTANT(COMBINE_SUBTRACTION);
    BIND_ENUM_CONSTANT(COMBINE_INTERSECTION);
    BIND_ENUM_CONSTANT(COMBINE_XOR);
    BIND_ENUM_CONSTANT(COMBINE_SMOOTH_UNION);
    BIND_ENUM_CONSTANT(COMBINE_SMOOTH_SUBTRACTION);
    BIND_ENUM_CONSTANT(COMBINE_SMOOTH_INTERSECTION);

    BIND_ENUM_CONSTANT(LAYER_SPHERE);
    BIND_ENUM_CONSTANT(LAYER_BOX);
    BIND_ENUM_CONSTANT(LAYER_ROUNDED_BOX);
    BIND_ENUM_CONSTANT(LAYER_CAPSULE);
    BIND_ENUM_CONSTANT(LAYER_CYLINDER);
    BIND_ENUM_CONSTANT(LAYER_TORUS);
    BIND_ENUM_CONSTANT(LAYER_ELLIPSOID);
    BIND_ENUM_CONSTANT(LAYER_DOMAIN_MIRROR);
    BIND_ENUM_CONSTANT(LAYER_DOMAIN_REPEAT);
    BIND_ENUM_CONSTANT(LAYER_UNARY_SHELL);
    BIND_ENUM_CONSTANT(LAYER_SOURCE_FORM_SCAFFOLD);
    BIND_ENUM_CONSTANT(LAYER_SOURCE_BLUEPRINT);
    BIND_ENUM_CONSTANT(LAYER_SOURCE_SPLINE_3D);
    BIND_ENUM_CONSTANT(LAYER_SOURCE_VECTOR_GRAPHIC);
    BIND_ENUM_CONSTANT(LAYER_SOURCE_SPLINE_LATHE);

    ClassDB::bind_method(D_METHOD("set_layers", "layers"), &SDFFieldResource::set_layers);
    ClassDB::bind_method(D_METHOD("get_layers"), &SDFFieldResource::get_layers);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "layers", PROPERTY_HINT_ARRAY_TYPE, "Dictionary"),
        "set_layers",
        "get_layers"
    );

    ClassDB::bind_static_method(
        "SDFFieldResource",
        D_METHOD("make_default_layer", "kind", "name"),
        &SDFFieldResource::make_default_layer,
        DEFVAL(String())
    );
    ClassDB::bind_static_method(
        "SDFFieldResource",
        D_METHOD("make_lathe_profile_preset", "preset_name"),
        &SDFFieldResource::make_lathe_profile_preset,
        DEFVAL(String("flask"))
    );
    ClassDB::bind_method(D_METHOD("_on_source_resource_changed"), &SDFFieldResource::_on_source_resource_changed);
    ClassDB::bind_method(D_METHOD("add_layer", "layer"), &SDFFieldResource::add_layer);
    ClassDB::bind_method(
        D_METHOD("add_primitive_layer", "kind", "pos", "combine", "smooth_k", "style_slot"),
        &SDFFieldResource::add_primitive_layer,
        DEFVAL(Vector3()),
        DEFVAL(static_cast<int>(COMBINE_SMOOTH_UNION)),
        DEFVAL(0.05f),
        DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("remove_layer", "index"), &SDFFieldResource::remove_layer);
    ClassDB::bind_method(D_METHOD("move_layer", "from_index", "to_index"), &SDFFieldResource::move_layer);
    ClassDB::bind_method(D_METHOD("duplicate_layer", "index"), &SDFFieldResource::duplicate_layer);
    ClassDB::bind_method(D_METHOD("update_layer", "index", "layer"), &SDFFieldResource::update_layer);
    ClassDB::bind_method(D_METHOD("get_layer", "index"), &SDFFieldResource::get_layer);
    ClassDB::bind_method(D_METHOD("get_layer_count"), &SDFFieldResource::get_layer_count);
    ClassDB::bind_method(D_METHOD("recompile_layers"), &SDFFieldResource::recompile_layers);
    ClassDB::bind_method(D_METHOD("bake_deltas_into_base"), &SDFFieldResource::bake_deltas_into_base);
    ClassDB::bind_method(
        D_METHOD("begin_undo_transaction", "action_name"),
        &SDFFieldResource::begin_undo_transaction,
        DEFVAL(String("Edit SDF Field"))
    );
    ClassDB::bind_method(D_METHOD("commit_undo_transaction"), &SDFFieldResource::commit_undo_transaction);
    ClassDB::bind_method(D_METHOD("cancel_undo_transaction"), &SDFFieldResource::cancel_undo_transaction);
    ClassDB::bind_method(D_METHOD("is_undo_transaction_active"), &SDFFieldResource::is_undo_transaction_active);

    ClassDB::bind_method(D_METHOD("clear_field"), &SDFFieldResource::clear_field);
    ClassDB::bind_method(
        D_METHOD("add_sphere_3d", "center", "radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_sphere_3d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_box_3d", "center", "half_extents", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_box_3d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_rounded_box_3d", "center", "half_extents", "rounding", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_rounded_box_3d,
        DEFVAL(0.05f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_capsule_3d", "a", "b", "radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_capsule_3d,
        DEFVAL(0.1f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_torus_3d", "center", "major_radius", "minor_radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_torus_3d,
        DEFVAL(0.5f), DEFVAL(0.15f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_cylinder_3d", "center", "radius", "half_height", "rounding", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_cylinder_3d,
        DEFVAL(0.3f), DEFVAL(0.5f), DEFVAL(0.0f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_ellipsoid_3d", "center", "radii", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_ellipsoid_3d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_circle_2d", "center", "radius", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_circle_2d,
        DEFVAL(0.5f), DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("add_box_2d", "center", "half_extents", "style_slot", "combine", "smooth_k"),
        &SDFFieldResource::add_box_2d,
        DEFVAL(0), DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f)
    );
    ClassDB::bind_method(
        D_METHOD("combine_last", "combine", "smooth_k", "style_slot"),
        &SDFFieldResource::combine_last,
        DEFVAL(static_cast<int>(COMBINE_UNION)), DEFVAL(0.0f), DEFVAL(0)
    );

    // 4-Domain Emitters
    ClassDB::bind_method(
        D_METHOD("compile_from_polygon_2d", "polygon", "rounding", "style_slot"),
        &SDFFieldResource::compile_from_polygon_2d,
        DEFVAL(0.0f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_vector_graphic", "graphic"),
        &SDFFieldResource::compile_from_vector_graphic
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_spline_2d", "spline", "radius", "closed_polygon", "style_slot", "subdivisions"),
        &SDFFieldResource::compile_from_spline_2d,
        DEFVAL(0.05f), DEFVAL(true), DEFVAL(0), DEFVAL(12)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_spline_3d", "spline", "radius", "style_slot", "subdivisions", "smooth_k"),
        &SDFFieldResource::compile_from_spline_3d,
        DEFVAL(0.1f), DEFVAL(0), DEFVAL(12), DEFVAL(0.02f)
    );
    ClassDB::bind_method(
        D_METHOD(
            "compile_from_spline_lathe",
            "spline", "closed_solid", "wall_thickness", "radial_offset",
            "axis", "flute_count", "flute_depth", "style_slot",
            "subdivisions", "combine", "smooth_k"
        ),
        &SDFFieldResource::compile_from_spline_lathe,
        DEFVAL(false), DEFVAL(0.045f), DEFVAL(0.0f),
        DEFVAL(0), DEFVAL(0), DEFVAL(0.0f), DEFVAL(0),
        DEFVAL(6), DEFVAL(static_cast<int>(COMBINE_SMOOTH_UNION)), DEFVAL(0.04f)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_csg_spline_node", "node", "style_slot"),
        &SDFFieldResource::compile_from_csg_spline_node,
        DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_wallpaper_tiling", "tiling", "style_slot", "subdivisions", "with_wallpaper_fold"),
        &SDFFieldResource::compile_from_wallpaper_tiling,
        DEFVAL(0), DEFVAL(8), DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_form_scaffold", "scaffold", "smooth_k"),
        &SDFFieldResource::compile_from_form_scaffold,
        DEFVAL(0.04f)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_metamorphic_scaffold", "scaffold", "mutation", "phase", "smooth_k"),
        &SDFFieldResource::compile_from_metamorphic_scaffold,
        DEFVAL(1.0f), DEFVAL(0.04f)
    );
    ClassDB::bind_method(
        D_METHOD("subtract_aperture_cutout", "local_center", "half_extents", "wall_thickness", "arch_crown_radius", "wall_transform", "style_slot"),
        &SDFFieldResource::subtract_aperture_cutout,
        DEFVAL(0.30f), DEFVAL(0.0f), DEFVAL(Transform3D()), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("compile_from_blueprint", "blueprint", "wall_style_slot"),
        &SDFFieldResource::compile_from_blueprint,
        DEFVAL(0)
    );

    // Appendable Deltas
    ClassDB::bind_method(
        D_METHOD("append_delta_carve_sphere", "center", "radius", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_carve_sphere,
        DEFVAL(0.25f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("append_delta_carve_box", "center", "half_extents", "rounding", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_carve_box,
        DEFVAL(0.02f), DEFVAL(0.0f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("append_delta_carve_capsule", "a", "b", "radius", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_carve_capsule,
        DEFVAL(0.15f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("append_delta_union_sphere", "center", "radius", "smooth_k", "style_slot"),
        &SDFFieldResource::append_delta_union_sphere,
        DEFVAL(0.25f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("clear_deltas"), &SDFFieldResource::clear_deltas);

    // Evaluation & Introspection
    ClassDB::bind_method(D_METHOD("evaluate_sdf_3d", "pos"), &SDFFieldResource::evaluate_sdf_3d);
    ClassDB::bind_method(D_METHOD("evaluate_sample_3d", "pos"), &SDFFieldResource::evaluate_sample_3d);
    ClassDB::bind_method(
        D_METHOD("evaluate_gradient_3d", "pos", "epsilon"),
        &SDFFieldResource::evaluate_gradient_3d,
        DEFVAL(0.001f)
    );
    ClassDB::bind_method(D_METHOD("evaluate_sdf_2d", "pos"), &SDFFieldResource::evaluate_sdf_2d);
    ClassDB::bind_method(
        D_METHOD("raycast_local", "origin", "dir", "max_dist"),
        &SDFFieldResource::raycast_local,
        DEFVAL(20.0f)
    );
    ClassDB::bind_method(D_METHOD("pick_layer_at_point", "local_pos"), &SDFFieldResource::pick_layer_at_point);
    ClassDB::bind_method(D_METHOD("get_bounds_3d"), &SDFFieldResource::get_bounds_3d);
    ClassDB::bind_method(D_METHOD("get_base_op_count"), &SDFFieldResource::get_base_op_count);
    ClassDB::bind_method(D_METHOD("get_delta_op_count"), &SDFFieldResource::get_delta_op_count);
    ClassDB::bind_method(D_METHOD("get_payload_count"), &SDFFieldResource::get_payload_count);
    ClassDB::bind_method(D_METHOD("get_revision"), &SDFFieldResource::get_revision);

    // GPU Packing & Baking
    ClassDB::bind_method(D_METHOD("pack_instructions_ssbo"), &SDFFieldResource::pack_instructions_ssbo);
    ClassDB::bind_method(D_METHOD("pack_payloads_ssbo"), &SDFFieldResource::pack_payloads_ssbo);
    ClassDB::bind_method(D_METHOD("build_instruction_texture_image"), &SDFFieldResource::build_instruction_texture_image);
    ClassDB::bind_method(D_METHOD("build_payload_texture_image"), &SDFFieldResource::build_payload_texture_image);
    ClassDB::bind_method(
        D_METHOD("bake_array_mesh", "resolution", "bounds_override"),
        &SDFFieldResource::bake_array_mesh,
        DEFVAL(24), DEFVAL(AABB())
    );
    ClassDB::bind_method(
        D_METHOD("bake_to_sdf_grid_2d", "resolution", "bounds"),
        &SDFFieldResource::bake_to_sdf_grid_2d,
        DEFVAL(Vector2i(64, 64)), DEFVAL(Rect2(-2.0f, -2.0f, 4.0f, 4.0f))
    );
    ClassDB::bind_method(
        D_METHOD("bake_3d_distance_field_bytes", "resolution", "bounds"),
        &SDFFieldResource::bake_3d_distance_field_bytes,
        DEFVAL(Vector3i(16, 16, 16)), DEFVAL(AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2)))
    );
}

godot::Rect2 SDFFieldResource::get_bounds_2d() const {
    const auto &s = compiler_.get_stream();
    const glm::vec3 mn = s.bounds_min();
    const glm::vec3 mx = s.bounds_max();
    return godot::Rect2(mn.x, mn.y, std::max(0.01f, mx.x - mn.x), std::max(0.01f, mx.y - mn.y));
}

godot::TypedArray<godot::Dictionary> SDFFieldResource::_serialize_recorded_deltas() const {
    godot::TypedArray<godot::Dictionary> out;
    for (const RecordedDelta &rd : recorded_deltas_) {
        godot::Dictionary d;
        d["kind"]       = rd.kind;
        d["pos_a"]      = rd.pos_a;
        d["pos_b"]      = rd.pos_b;
        d["size"]       = rd.size;
        d["radius"]     = rd.radius;
        d["rounding"]   = rd.rounding;
        d["smooth_k"]   = rd.smooth_k;
        d["style_slot"] = rd.style_slot;
        d["additive"]   = rd.additive;
        out.push_back(d);
    }
    return out;
}

void SDFFieldResource::_deserialize_recorded_deltas(const godot::TypedArray<godot::Dictionary> &p_arr) {
    recorded_deltas_.clear();
    recorded_deltas_.reserve(static_cast<size_t>(p_arr.size()));
    for (int i = 0; i < p_arr.size(); ++i) {
        if (p_arr[i].get_type() != godot::Variant::DICTIONARY) continue;
        const godot::Dictionary d = p_arr[i];
        RecordedDelta rd{};
        rd.kind       = static_cast<int>(d.get("kind", static_cast<int>(LAYER_SPHERE)));
        rd.pos_a      = godot::Vector3(d.get("pos_a", godot::Vector3()));
        rd.pos_b      = godot::Vector3(d.get("pos_b", godot::Vector3()));
        rd.size       = godot::Vector3(d.get("size", godot::Vector3(0.25f, 0.25f, 0.25f)));
        rd.radius     = static_cast<float>(static_cast<double>(d.get("radius", 0.25)));
        rd.rounding   = static_cast<float>(static_cast<double>(d.get("rounding", 0.02)));
        rd.smooth_k   = static_cast<float>(static_cast<double>(d.get("smooth_k", 0.04)));
        rd.style_slot = static_cast<int>(d.get("style_slot", 0));
        rd.additive   = static_cast<bool>(d.get("additive", false));
        recorded_deltas_.push_back(rd);
    }
}

bool SDFFieldResource::_should_record_undo() const {
    if (applying_undo_redo_ || undo_tx_active_) {
        return false;
    }
    if (undo_redo.is_valid()) {
        return true;
    }
    auto *eng = godot::Engine::get_singleton();
    return eng != nullptr && eng->is_editor_hint();
}

void SDFFieldResource::_commit_mutation(
    const godot::String &p_action_name,
    const godot::Dictionary &p_before,
    godot::UndoRedo::MergeMode p_merge
) {
    const godot::Dictionary after = get_snapshot_state();
    godot::Ref<IdeamUndoRedo> ur = _resolve_undo_redo();
    if (ur.is_valid()) {
        ur->create_action(p_action_name, p_merge, nullptr);
        ur->add_do_method(godot::Callable(this, "apply_snapshot_state").bind(after));
        ur->add_undo_method(godot::Callable(this, "apply_snapshot_state").bind(p_before));
        ur->commit_action(false);
    }
    ToolRegistry::get_singleton().mark_external_resource_dirty(godot::Ref<godot::Resource>(this));
}

void SDFFieldResource::begin_undo_transaction(const godot::String &p_action_name) {
    if (undo_tx_active_) {
        return;
    }
    undo_tx_active_ = true;
    undo_tx_dirty_  = false;
    undo_tx_name_   = p_action_name.is_empty() ? godot::String("Edit SDF Field") : p_action_name;
    undo_tx_before_ = get_snapshot_state();
}

void SDFFieldResource::commit_undo_transaction() {
    if (!undo_tx_active_) {
        return;
    }
    undo_tx_active_ = false;
    const bool was_dirty = undo_tx_dirty_;
    undo_tx_dirty_ = false;
    const godot::Dictionary before = undo_tx_before_;
    const godot::String name = undo_tx_name_;
    undo_tx_before_.clear();
    undo_tx_name_ = godot::String();
    if (!was_dirty) {
        return;
    }
    if (undo_redo.is_valid() || (godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint())) {
        _commit_mutation(name, before);
    } else {
        ToolRegistry::get_singleton().mark_external_resource_dirty(godot::Ref<godot::Resource>(this));
    }
}

void SDFFieldResource::cancel_undo_transaction() {
    if (!undo_tx_active_) {
        return;
    }
    undo_tx_active_ = false;
    const bool was_dirty = undo_tx_dirty_;
    undo_tx_dirty_ = false;
    const godot::Dictionary before = undo_tx_before_;
    undo_tx_before_.clear();
    undo_tx_name_ = godot::String();
    if (was_dirty) {
        apply_snapshot_state(before);
    }
}

godot::Dictionary SDFFieldResource::get_snapshot_state() const {
    godot::Dictionary d;
    godot::TypedArray<godot::Dictionary> layers_copy;
    for (int i = 0; i < layers_.size(); ++i) {
        layers_copy.push_back(godot::Dictionary(layers_[i]).duplicate(true));
    }
    d["layers"]          = layers_copy;
    d["recorded_deltas"] = _serialize_recorded_deltas();
    d["base_op_count"]   = get_base_op_count();
    d["delta_op_count"]  = get_delta_op_count();
    d["payload_count"]   = get_payload_count();
    d["bounds_3d"]       = get_bounds_3d();
    return d;
}

void SDFFieldResource::apply_snapshot_state(const godot::Dictionary &p_state) {
    const bool prev_applying = applying_undo_redo_;
    applying_undo_redo_ = true;
    if (p_state.has("recorded_deltas") && p_state["recorded_deltas"].get_type() == godot::Variant::ARRAY) {
        _deserialize_recorded_deltas(godot::TypedArray<godot::Dictionary>(p_state["recorded_deltas"]));
    } else {
        recorded_deltas_.clear();
    }
    if (p_state.has("layers") && p_state["layers"].get_type() == godot::Variant::ARRAY) {
        set_layers(godot::TypedArray<godot::Dictionary>(p_state["layers"]));
    } else {
        recompile_layers();
    }
    applying_undo_redo_ = prev_applying;
    ToolRegistry::get_singleton().mark_external_resource_dirty(godot::Ref<godot::Resource>(this));
}

godot::String SDFFieldResource::_default_layer_name(int p_kind, int p_index) {
    const int n = p_index + 1;
    switch (p_kind) {
        case LAYER_SPHERE:                return godot::vformat("Sphere %d", n);
        case LAYER_BOX:                   return godot::vformat("Box %d", n);
        case LAYER_ROUNDED_BOX:           return godot::vformat("Rounded Box %d", n);
        case LAYER_CAPSULE:               return godot::vformat("Capsule %d", n);
        case LAYER_CYLINDER:              return godot::vformat("Cylinder %d", n);
        case LAYER_TORUS:                 return godot::vformat("Torus %d", n);
        case LAYER_ELLIPSOID:             return godot::vformat("Ellipsoid %d", n);
        case LAYER_DOMAIN_MIRROR:         return godot::vformat("Mirror Fold %d", n);
        case LAYER_DOMAIN_REPEAT:         return godot::vformat("Repeat 3D %d", n);
        case LAYER_UNARY_SHELL:           return godot::vformat("Shell (Onion) %d", n);
        case LAYER_SOURCE_FORM_SCAFFOLD:  return godot::vformat("FormScaffold %d", n);
        case LAYER_SOURCE_BLUEPRINT:      return godot::vformat("Blueprint %d", n);
        case LAYER_SOURCE_SPLINE_3D:      return godot::vformat("Spline3D %d", n);
        case LAYER_SOURCE_VECTOR_GRAPHIC: return godot::vformat("VectorGraphic %d", n);
        case LAYER_SOURCE_SPLINE_LATHE:   return godot::vformat("Spline Lathe %d", n);
        default:                          return godot::vformat("Layer %d", n);
    }
}

godot::Dictionary SDFFieldResource::_normalize_layer_dict(const godot::Dictionary &p_raw, int p_index) {
    const int kind = std::clamp<int>(
        p_raw.has("kind") ? static_cast<int>(p_raw["kind"]) : static_cast<int>(LAYER_SPHERE),
        static_cast<int>(LAYER_SPHERE),
        static_cast<int>(LAYER_SOURCE_SPLINE_LATHE)
    );
    godot::Dictionary d;
    const godot::String raw_name = p_raw.has("name") ? godot::String(p_raw["name"]) : godot::String();
    d["name"]             = raw_name.is_empty() ? _default_layer_name(kind, p_index) : raw_name;
    d["kind"]             = kind;
    d["visible"]          = p_raw.has("visible") ? static_cast<bool>(p_raw["visible"]) : true;
    d["locked"]           = p_raw.has("locked") ? static_cast<bool>(p_raw["locked"]) : false;
    d["combine"]          = std::clamp<int>(
        p_raw.has("combine") ? static_cast<int>(p_raw["combine"]) : static_cast<int>(COMBINE_SMOOTH_UNION),
        static_cast<int>(COMBINE_UNION),
        static_cast<int>(COMBINE_SMOOTH_INTERSECTION)
    );
    d["smooth_k"]         = std::clamp<float>(p_raw.has("smooth_k") ? static_cast<float>(p_raw["smooth_k"]) : 0.05f, 0.0f, 2.0f);
    d["style_slot"]       = std::clamp<int>(p_raw.has("style_slot") ? static_cast<int>(p_raw["style_slot"]) : 0, 0, 7);
    d["position"]         = p_raw.has("position") ? godot::Vector3(p_raw["position"]) : godot::Vector3();
    d["rotation_deg"]     = p_raw.has("rotation_deg") ? godot::Vector3(p_raw["rotation_deg"]) : godot::Vector3();
    d["size"]             = p_raw.has("size") ? godot::Vector3(p_raw["size"]) : (
        kind == LAYER_DOMAIN_REPEAT ? godot::Vector3(2.0f, 2.0f, 2.0f) : godot::Vector3(0.5f, 0.5f, 0.5f)
    );
    d["radius"]           = std::max<float>(0.01f, p_raw.has("radius") ? static_cast<float>(p_raw["radius"]) : (
        kind == LAYER_SOURCE_SPLINE_LATHE ? 0.045f : (kind == LAYER_CAPSULE ? 0.18f : (kind == LAYER_CYLINDER ? 0.35f : 0.5f))
    ));
    d["secondary_radius"] = std::max<float>(0.0f, p_raw.has("secondary_radius") ? static_cast<float>(p_raw["secondary_radius"]) : (
        kind == LAYER_SOURCE_SPLINE_LATHE ? 0.0f : (kind == LAYER_TORUS ? 0.14f : (kind == LAYER_UNARY_SHELL ? 0.06f : (kind == LAYER_ROUNDED_BOX ? 0.08f : 0.02f)))
    ));
    d["point_a"]          = p_raw.has("point_a") ? godot::Vector3(p_raw["point_a"]) : godot::Vector3(0.0f, -0.35f, 0.0f);
    d["point_b"]          = p_raw.has("point_b") ? godot::Vector3(p_raw["point_b"]) : godot::Vector3(0.0f, 0.35f, 0.0f);
    d["mirror_axes"]      = p_raw.has("mirror_axes") ? godot::Vector3i(p_raw["mirror_axes"]) : godot::Vector3i(1, 0, 0);
    d["source_resource"]  = p_raw.has("source_resource") ? p_raw["source_resource"] : godot::Variant();
    d["lathe_closed"]     = p_raw.has("lathe_closed") ? static_cast<bool>(p_raw["lathe_closed"]) : false;
    d["lathe_axis"]       = std::clamp<int>(p_raw.has("lathe_axis") ? static_cast<int>(p_raw["lathe_axis"]) : 0, 0, 2);
    d["lathe_flute_count"] = std::clamp<int>(p_raw.has("lathe_flute_count") ? static_cast<int>(p_raw["lathe_flute_count"]) : 0, 0, 24);
    d["lathe_flute_depth"] = std::clamp<float>(p_raw.has("lathe_flute_depth") ? static_cast<float>(p_raw["lathe_flute_depth"]) : 0.0f, -0.25f, 0.25f);
    d["lathe_subdivisions"] = std::clamp<int>(p_raw.has("lathe_subdivisions") ? static_cast<int>(p_raw["lathe_subdivisions"]) : 6, 2, 16);
    return d;
}

godot::Dictionary SDFFieldResource::make_default_layer(int p_kind, const godot::String &p_name) {
    godot::Dictionary raw;
    raw["kind"] = p_kind;
    if (!p_name.is_empty()) {
        raw["name"] = p_name;
    }
    if (p_kind == LAYER_SOURCE_SPLINE_LATHE) {
        raw["source_resource"] = make_lathe_profile_preset("flask");
    }
    return _normalize_layer_dict(raw, 0);
}

SDFFieldResource::~SDFFieldResource() {
    _disconnect_source_connections();
}

void SDFFieldResource::_disconnect_source_connections() {
    const godot::Callable cb(this, "_on_source_resource_changed");
    for (uint64_t id : connected_source_ids_) {
        if (auto *obj = godot::ObjectDB::get_instance(id)) {
            if (obj->is_connected("changed", cb)) {
                obj->disconnect("changed", cb);
            }
        }
    }
    connected_source_ids_.clear();
}

void SDFFieldResource::_sync_source_connections() {
    std::vector<uint64_t> desired;
    for (int i = 0; i < layers_.size(); ++i) {
        const godot::Dictionary layer = layers_[i];
        const int kind = static_cast<int>(layer["kind"]);
        if (kind != LAYER_SOURCE_SPLINE_LATHE && kind != LAYER_SOURCE_SPLINE_3D) {
            continue;
        }
        const godot::Variant src_var = layer["source_resource"];
        if (src_var.get_type() != godot::Variant::OBJECT) {
            continue;
        }
        auto *res = godot::Object::cast_to<godot::Resource>(static_cast<godot::Object *>(src_var));
        if (!res) {
            continue;
        }
        const uint64_t id = res->get_instance_id();
        if (std::find(desired.begin(), desired.end(), id) == desired.end()) {
            desired.push_back(id);
        }
    }

    const godot::Callable cb(this, "_on_source_resource_changed");
    for (uint64_t old_id : connected_source_ids_) {
        if (std::find(desired.begin(), desired.end(), old_id) == desired.end()) {
            if (auto *obj = godot::ObjectDB::get_instance(old_id)) {
                if (obj->is_connected("changed", cb)) {
                    obj->disconnect("changed", cb);
                }
            }
        }
    }
    for (uint64_t new_id : desired) {
        if (auto *obj = godot::ObjectDB::get_instance(new_id)) {
            if (!obj->is_connected("changed", cb)) {
                obj->connect("changed", cb);
            }
        }
    }
    connected_source_ids_ = std::move(desired);
}

void SDFFieldResource::_on_source_resource_changed() {
    if (recompiling_layers_) {
        return;
    }
    recompile_layers();
}

godot::Ref<Spline2DResource> SDFFieldResource::make_lathe_profile_preset(const godot::String &p_preset_name) {
    godot::Ref<Spline2DResource> sp;
    sp.instantiate();
    sp->clear();
    sp->set_wrap(false);
    sp->set_default_curve_type(CURVE_CATMULL_ROM);

    const godot::String key = p_preset_name.to_lower().strip_edges();
    if (key == "cauldron") {
        sp->add_point(godot::Vector2(0.00f, -0.42f));
        sp->add_point(godot::Vector2(0.26f, -0.40f));
        sp->add_point(godot::Vector2(0.48f, -0.20f));
        sp->add_point(godot::Vector2(0.46f,  0.12f));
        sp->add_point(godot::Vector2(0.36f,  0.30f));
        sp->add_point(godot::Vector2(0.42f,  0.40f));
    } else if (key == "chalice") {
        sp->add_point(godot::Vector2(0.00f, -0.48f));
        sp->add_point(godot::Vector2(0.24f, -0.46f));
        sp->add_point(godot::Vector2(0.07f, -0.34f));
        sp->add_point(godot::Vector2(0.06f, -0.08f));
        sp->add_point(godot::Vector2(0.14f,  0.04f));
        sp->add_point(godot::Vector2(0.30f,  0.22f));
        sp->add_point(godot::Vector2(0.32f,  0.46f));
    } else if (key == "bottle") {
        sp->add_point(godot::Vector2(0.00f, -0.48f));
        sp->add_point(godot::Vector2(0.20f, -0.47f));
        sp->add_point(godot::Vector2(0.24f, -0.36f));
        sp->add_point(godot::Vector2(0.24f,  0.04f));
        sp->add_point(godot::Vector2(0.12f,  0.20f));
        sp->add_point(godot::Vector2(0.08f,  0.40f));
        sp->add_point(godot::Vector2(0.11f,  0.48f));
    } else {
        // Default: alchemist "flask"
        sp->add_point(godot::Vector2(0.00f, -0.45f));
        sp->add_point(godot::Vector2(0.22f, -0.44f));
        sp->add_point(godot::Vector2(0.36f, -0.22f));
        sp->add_point(godot::Vector2(0.28f,  0.02f));
        sp->add_point(godot::Vector2(0.11f,  0.20f));
        sp->add_point(godot::Vector2(0.10f,  0.42f));
        sp->add_point(godot::Vector2(0.14f,  0.48f));
    }
    return sp;
}

void SDFFieldResource::set_layers(const godot::TypedArray<godot::Dictionary> &p_layers) {
    layers_.clear();
    for (int i = 0; i < p_layers.size(); ++i) {
        if (p_layers[i].get_type() == godot::Variant::DICTIONARY) {
            layers_.push_back(_normalize_layer_dict(godot::Dictionary(p_layers[i]), i));
        }
    }
    recompile_layers();
}

godot::TypedArray<godot::Dictionary> SDFFieldResource::get_layers() const {
    godot::TypedArray<godot::Dictionary> out;
    for (int i = 0; i < layers_.size(); ++i) {
        out.push_back(godot::Dictionary(layers_[i]).duplicate(true));
    }
    return out;
}

int SDFFieldResource::add_layer(const godot::Dictionary &p_layer) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const int idx = static_cast<int>(layers_.size());
    layers_.push_back(_normalize_layer_dict(p_layer, idx));
    recompile_layers();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Add SDF Layer", before);
    return idx;
}

int SDFFieldResource::add_primitive_layer(
    int p_kind,
    const godot::Vector3 &p_pos,
    int p_combine,
    float p_smooth_k,
    int p_style_slot
) {
    godot::Dictionary d = make_default_layer(p_kind, _default_layer_name(p_kind, static_cast<int>(layers_.size())));
    d["position"]   = p_pos;
    d["combine"]    = p_combine;
    d["smooth_k"]   = p_smooth_k;
    d["style_slot"] = p_style_slot;
    if (p_kind == LAYER_CAPSULE) {
        d["point_a"] = p_pos + godot::Vector3(0.0f, -0.35f, 0.0f);
        d["point_b"] = p_pos + godot::Vector3(0.0f, 0.35f, 0.0f);
    }
    return add_layer(d);
}

bool SDFFieldResource::remove_layer(int p_index) {
    if (p_index < 0 || p_index >= layers_.size()) {
        return false;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    layers_.remove_at(p_index);
    recompile_layers();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Remove SDF Layer", before);
    return true;
}

bool SDFFieldResource::move_layer(int p_from_index, int p_to_index) {
    const int count = static_cast<int>(layers_.size());
    if (p_from_index < 0 || p_from_index >= count || p_to_index < 0 || p_to_index >= count || p_from_index == p_to_index) {
        return false;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const godot::Variant item = layers_[p_from_index];
    layers_.remove_at(p_from_index);
    layers_.insert(p_to_index, item);
    recompile_layers();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Reorder SDF Layer", before);
    return true;
}

int SDFFieldResource::duplicate_layer(int p_index) {
    if (p_index < 0 || p_index >= layers_.size()) {
        return -1;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    godot::Dictionary copy = godot::Dictionary(layers_[p_index]).duplicate(true);
    copy["name"] = godot::String(copy["name"]) + " Copy";
    const int insert_idx = p_index + 1;
    layers_.insert(insert_idx, copy);
    recompile_layers();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Duplicate SDF Layer", before);
    return insert_idx;
}

bool SDFFieldResource::update_layer(int p_index, const godot::Dictionary &p_layer) {
    if (p_index < 0 || p_index >= layers_.size()) {
        return false;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    layers_[p_index] = _normalize_layer_dict(p_layer, p_index);
    recompile_layers();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Edit SDF Layer", before, godot::UndoRedo::MERGE_ENDS);
    return true;
}

godot::Dictionary SDFFieldResource::get_layer(int p_index) const {
    if (p_index < 0 || p_index >= layers_.size()) {
        return godot::Dictionary();
    }
    return godot::Dictionary(layers_[p_index]).duplicate(true);
}

int SDFFieldResource::get_layer_count() const {
    return static_cast<int>(layers_.size());
}

void SDFFieldResource::_replay_recorded_deltas() {
    for (const RecordedDelta &rd : recorded_deltas_) {
        const uint8_t slot = static_cast<uint8_t>(std::clamp(rd.style_slot, 0, 255));
        if (rd.kind == LAYER_SPHERE) {
            const core::SDFOpCode op = rd.additive
                ? (rd.smooth_k > 1.0e-5f ? core::SDFOpCode::OP_SMOOTH_UNION : core::SDFOpCode::OP_UNION)
                : (rd.smooth_k > 1.0e-5f ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION);
            compiler_.append_delta_sphere_3d(glm::vec3(rd.pos_a.x, rd.pos_a.y, rd.pos_a.z), rd.radius, op, rd.smooth_k, slot);
        } else if (rd.kind == LAYER_ROUNDED_BOX) {
            const core::SDFOpCode op = rd.additive
                ? (rd.smooth_k > 1.0e-5f ? core::SDFOpCode::OP_SMOOTH_UNION : core::SDFOpCode::OP_UNION)
                : (rd.smooth_k > 1.0e-5f ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION);
            compiler_.append_delta_box_3d(
                glm::vec3(rd.pos_a.x, rd.pos_a.y, rd.pos_a.z),
                glm::vec3(rd.size.x, rd.size.y, rd.size.z),
                rd.rounding,
                op,
                rd.smooth_k,
                slot
            );
        } else if (rd.kind == LAYER_CAPSULE) {
            const core::SDFOpCode op = rd.additive
                ? (rd.smooth_k > 1.0e-5f ? core::SDFOpCode::OP_SMOOTH_UNION : core::SDFOpCode::OP_UNION)
                : (rd.smooth_k > 1.0e-5f ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION);
            compiler_.append_delta_capsule_3d(
                glm::vec3(rd.pos_a.x, rd.pos_a.y, rd.pos_a.z),
                glm::vec3(rd.pos_b.x, rd.pos_b.y, rd.pos_b.z),
                rd.radius,
                op,
                rd.smooth_k,
                slot
            );
        }
    }
}

void SDFFieldResource::recompile_layers() {
    if (recompiling_layers_) {
        return;
    }
    recompiling_layers_ = true;
    compiler_.clear();

    int active_domain_pushes = 0;
    int emitted_prims        = 0;
    bool has_mirror_x = false, has_mirror_y = false, has_mirror_z = false;
    godot::Vector3 mirror_origin;
    bool has_repeat = false;
    godot::Vector3 repeat_period;

    for (int i = 0; i < layers_.size(); ++i) {
        const godot::Dictionary layer = layers_[i];
        if (!static_cast<bool>(layer["visible"])) {
            continue;
        }
        const int kind          = static_cast<int>(layer["kind"]);
        const int combine       = static_cast<int>(layer["combine"]);
        const float smooth_k    = static_cast<float>(layer["smooth_k"]);
        const uint8_t slot      = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(layer["style_slot"]), 0, 255));
        const godot::Vector3 pos(layer["position"]);
        const godot::Vector3 rot_deg(layer["rotation_deg"]);
        const godot::Vector3 size(layer["size"]);
        const float radius      = std::max(0.01f, static_cast<float>(layer["radius"]));
        const float sec_radius  = std::max(0.0f, static_cast<float>(layer["secondary_radius"]));
        const godot::Vector3 pa(layer["point_a"]);
        const godot::Vector3 pb(layer["point_b"]);

        if (kind == LAYER_DOMAIN_MIRROR) {
            const godot::Vector3i axes(layer["mirror_axes"]);
            const bool mx = axes.x != 0;
            const bool my = axes.y != 0;
            const bool mz = axes.z != 0;
            if (mx || my || mz) {
                compiler_.emit_domain_mirror(mx, my, mz, glm::vec3(pos.x, pos.y, pos.z));
                ++active_domain_pushes;
                has_mirror_x = has_mirror_x || mx;
                has_mirror_y = has_mirror_y || my;
                has_mirror_z = has_mirror_z || mz;
                mirror_origin = pos;
            }
            continue;
        }

        if (kind == LAYER_DOMAIN_REPEAT) {
            const glm::vec3 per(
                std::max(0.1f, static_cast<float>(size.x)),
                std::max(0.1f, static_cast<float>(size.y)),
                std::max(0.1f, static_cast<float>(size.z))
            );
            compiler_.emit_domain_repeat_3d(per);
            ++active_domain_pushes;
            has_repeat = true;
            repeat_period = godot::Vector3(per.x, per.y, per.z);
            continue;
        }

        if (kind == LAYER_UNARY_SHELL) {
            compiler_.emit_onion(std::max(0.005f, sec_radius), slot);
            continue;
        }

        // Source-emitter layers
        if (kind == LAYER_SOURCE_FORM_SCAFFOLD || kind == LAYER_SOURCE_BLUEPRINT ||
            kind == LAYER_SOURCE_SPLINE_3D || kind == LAYER_SOURCE_VECTOR_GRAPHIC ||
            kind == LAYER_SOURCE_SPLINE_LATHE) {
            const godot::Variant src_var = layer["source_resource"];
            godot::Object *src_obj = src_var.get_type() == godot::Variant::OBJECT
                ? static_cast<godot::Object *>(src_var)
                : nullptr;
            if (!src_obj) {
                continue;
            }
            const bool has_rot_or_pos = pos.length_squared() > 1e-6f || rot_deg.length_squared() > 1e-6f;
            const godot::Transform3D xf(euler_deg_to_basis(rot_deg), pos);
            if (has_rot_or_pos) {
                compiler_.emit_domain_transform_push(godot_transform_to_glm(xf));
            }
            if (kind == LAYER_SOURCE_FORM_SCAFFOLD) {
                if (auto *sc = godot::Object::cast_to<FormScaffoldResource>(src_obj)) {
                    compiler_.emit_form_scaffold(sc->get_core_scaffold(), smooth_k);
                    ++emitted_prims;
                }
            } else if (kind == LAYER_SOURCE_BLUEPRINT) {
                if (auto *bp = godot::Object::cast_to<BlueprintResource>(src_obj)) {
                    compiler_.emit_blueprint_walls(bp->get_core_blueprint(), slot);
                    ++emitted_prims;
                }
            } else if (kind == LAYER_SOURCE_SPLINE_3D) {
                if (auto *sp = godot::Object::cast_to<Spline3DResource>(src_obj)) {
                    compiler_.emit_spline_3d_tube(sp->get_core_spline(), radius, slot, 12, smooth_k);
                    ++emitted_prims;
                }
            } else if (kind == LAYER_SOURCE_VECTOR_GRAPHIC) {
                if (auto *vg = godot::Object::cast_to<VectorGraphicResource>(src_obj)) {
                    compiler_.emit_vector_graphic(vg->get_core_graphic());
                    ++emitted_prims;
                }
            } else if (kind == LAYER_SOURCE_SPLINE_LATHE) {
                const bool closed_solid = static_cast<bool>(layer["lathe_closed"]);
                const uint8_t axis = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(layer["lathe_axis"]), 0, 2));
                const float flute_count = static_cast<float>(static_cast<int>(layer["lathe_flute_count"]));
                const float flute_depth = static_cast<float>(layer["lathe_flute_depth"]);
                const int subdivs = std::clamp<int>(static_cast<int>(layer["lathe_subdivisions"]), 2, 16);
                const core::SDFOpCode comb_op = (emitted_prims == 0) ? core::SDFOpCode::NOP : _to_opcode(combine);
                const core::SDFOpCode emit_comb = has_rot_or_pos ? core::SDFOpCode::NOP : comb_op;
                const glm::vec3 prev_mn = compiler_.get_stream().bounds_min();
                const glm::vec3 prev_mx = compiler_.get_stream().bounds_max();
                const bool had_bounds = compiler_.get_stream().has_bounds();

                bool emitted_lathe = false;
                if (auto *sp2 = godot::Object::cast_to<Spline2DResource>(src_obj)) {
                    compiler_.emit_spline_2d_lathe(
                        sp2->get_core_spline(), closed_solid, radius, sec_radius,
                        axis, flute_count, flute_depth, slot, subdivs, emit_comb, smooth_k
                    );
                    emitted_lathe = true;
                } else if (auto *sp3 = godot::Object::cast_to<Spline3DResource>(src_obj)) {
                    compiler_.emit_spline_3d_lathe(
                        sp3->get_core_spline(), closed_solid, radius, sec_radius,
                        axis, flute_count, flute_depth, slot, subdivs, emit_comb, smooth_k
                    );
                    emitted_lathe = true;
                } else if (auto *sp4 = godot::Object::cast_to<Spline4DResource>(src_obj)) {
                    compiler_.emit_spline_4d_lathe(
                        sp4->get_core_spline(), closed_solid, radius, sec_radius,
                        axis, flute_count, flute_depth, slot, subdivs, emit_comb, smooth_k
                    );
                    emitted_lathe = true;
                }

                if (has_rot_or_pos) {
                    compiler_.emit_domain_pop();
                    if (emitted_lathe && comb_op != core::SDFOpCode::NOP && emitted_prims > 0) {
                        compiler_.emit_combine(comb_op, smooth_k, slot);
                    }
                    if (emitted_lathe) {
                        float max_r = 0.0f;
                        float min_h = 0.0f;
                        float max_h = 0.0f;
                        bool first_pt = true;
                        auto accum_pts = [&](const auto &raw_pts) {
                            for (const auto &v : raw_pts) {
                                const float px = static_cast<float>(v.x);
                                const float py = static_cast<float>(v.y);
                                max_r = std::max(max_r, std::abs(px) + sec_radius);
                                if (first_pt) { min_h = py; max_h = py; first_pt = false; }
                                else { min_h = std::min(min_h, py); max_h = std::max(max_h, py); }
                            }
                        };
                        if (auto *sp2 = godot::Object::cast_to<Spline2DResource>(src_obj)) accum_pts(sp2->get_core_spline().get_smoothed_points(subdivs));
                        else if (auto *sp3 = godot::Object::cast_to<Spline3DResource>(src_obj)) accum_pts(sp3->get_core_spline().get_smoothed_points(subdivs));
                        else if (auto *sp4 = godot::Object::cast_to<Spline4DResource>(src_obj)) accum_pts(sp4->get_core_spline().get_smoothed_points(subdivs));
                        max_r += radius + std::abs(flute_depth);
                        const float h_pad = radius;
                        godot::Vector3 lmn, lmx;
                        if (axis == 1u) {
                            lmn = godot::Vector3(min_h - h_pad, -max_r, -max_r);
                            lmx = godot::Vector3(max_h + h_pad,  max_r,  max_r);
                        } else if (axis == 2u) {
                            lmn = godot::Vector3(-max_r, -max_r, min_h - h_pad);
                            lmx = godot::Vector3( max_r,  max_r, max_h + h_pad);
                        } else {
                            lmn = godot::Vector3(-max_r, min_h - h_pad, -max_r);
                            lmx = godot::Vector3( max_r, max_h + h_pad,  max_r);
                        }
                        if (had_bounds) {
                            compiler_.get_stream_mut().set_bounds(prev_mn, prev_mx);
                        }
                        godot::Transform3D box_xf = xf;
                        box_xf.origin = xf.xform((lmn + lmx) * static_cast<real_t>(0.5));
                        expand_oriented_box_bounds(compiler_.get_stream_mut(), box_xf, (lmx - lmn) * static_cast<real_t>(0.5));
                    }
                }
                if (emitted_lathe) {
                    ++emitted_prims;
                }
                continue;
            }
            if (has_rot_or_pos) {
                compiler_.emit_domain_pop();
            }
            continue;
        }

        // Standard 3D primitive layers
        const core::SDFOpCode comb_op = (emitted_prims == 0) ? core::SDFOpCode::NOP : _to_opcode(combine);
        const bool has_rot = rot_deg.length_squared() > 1e-6f;
        const godot::Transform3D xf(euler_deg_to_basis(rot_deg), pos);

        const core::SDFOpCode emit_comb = has_rot ? core::SDFOpCode::NOP : comb_op;
        const glm::vec3 c = has_rot ? glm::vec3(0.0f) : glm::vec3(pos.x, pos.y, pos.z);
        godot::Vector3 local_half(radius, radius, radius);

        if (has_rot) {
            compiler_.emit_domain_transform_push(godot_transform_to_glm(xf));
        }

        switch (kind) {
            case LAYER_SPHERE:
                compiler_.emit_sphere_3d(c, radius, slot, emit_comb, smooth_k);
                local_half = godot::Vector3(radius, radius, radius);
                break;
            case LAYER_BOX:
                compiler_.emit_box_3d(
                    c,
                    glm::vec3(std::max(0.01f, size.x), std::max(0.01f, size.y), std::max(0.01f, size.z)),
                    slot, emit_comb, smooth_k
                );
                local_half = size;
                break;
            case LAYER_ROUNDED_BOX:
                compiler_.emit_rounded_box_3d(
                    c,
                    glm::vec3(std::max(0.01f, size.x), std::max(0.01f, size.y), std::max(0.01f, size.z)),
                    sec_radius, slot, emit_comb, smooth_k
                );
                local_half = size;
                break;
            case LAYER_CAPSULE: {
                const godot::Vector3 a_emit = has_rot ? (pa - pos) : pa;
                const godot::Vector3 b_emit = has_rot ? (pb - pos) : pb;
                compiler_.emit_capsule_3d(
                    glm::vec3(a_emit.x, a_emit.y, a_emit.z),
                    glm::vec3(b_emit.x, b_emit.y, b_emit.z),
                    radius, slot, emit_comb, smooth_k
                );
                const godot::Vector3 half_span = (pb - pa).abs() * 0.5f + godot::Vector3(radius, radius, radius);
                local_half = half_span;
                break;
            }
            case LAYER_CYLINDER:
                compiler_.emit_cylinder_3d(
                    c,
                    radius,
                    std::max(0.01f, size.y),
                    sec_radius, slot, emit_comb, smooth_k
                );
                local_half = godot::Vector3(radius, std::max(0.01f, size.y), radius);
                break;
            case LAYER_TORUS:
                compiler_.emit_torus_3d(c, radius, std::max(0.01f, sec_radius), slot, emit_comb, smooth_k);
                local_half = godot::Vector3(radius + sec_radius, sec_radius, radius + sec_radius);
                break;
            case LAYER_ELLIPSOID:
                compiler_.emit_ellipsoid_3d(
                    c,
                    glm::vec3(std::max(0.01f, size.x), std::max(0.01f, size.y), std::max(0.01f, size.z)),
                    slot, emit_comb, smooth_k
                );
                local_half = size;
                break;
            default:
                break;
        }

        if (has_rot) {
            compiler_.emit_domain_pop();
            if (comb_op != core::SDFOpCode::NOP && emitted_prims > 0) {
                compiler_.emit_combine(comb_op, smooth_k, slot);
            }
            expand_oriented_box_bounds(compiler_.get_stream_mut(), xf, local_half);
        }
        ++emitted_prims;
    }

    for (int d = 0; d < active_domain_pushes; ++d) {
        compiler_.emit_domain_pop();
    }

    if (emitted_prims > 0) {
        auto &stream = compiler_.get_stream_mut();
        glm::vec3 mn = stream.bounds_min();
        glm::vec3 mx = stream.bounds_max();
        if (has_mirror_x) {
            const float dx = std::max(std::abs(mx.x - mirror_origin.x), std::abs(mn.x - mirror_origin.x));
            mn.x = mirror_origin.x - dx;
            mx.x = mirror_origin.x + dx;
        }
        if (has_mirror_y) {
            const float dy = std::max(std::abs(mx.y - mirror_origin.y), std::abs(mn.y - mirror_origin.y));
            mn.y = mirror_origin.y - dy;
            mx.y = mirror_origin.y + dy;
        }
        if (has_mirror_z) {
            const float dz = std::max(std::abs(mx.z - mirror_origin.z), std::abs(mn.z - mirror_origin.z));
            mn.z = mirror_origin.z - dz;
            mx.z = mirror_origin.z + dz;
        }
        if (has_repeat) {
            mn = glm::min(mn, glm::vec3(-repeat_period.x, -repeat_period.y, -repeat_period.z));
            mx = glm::max(mx, glm::vec3(repeat_period.x, repeat_period.y, repeat_period.z));
        }
        stream.set_bounds(mn, mx);
    }

    _replay_recorded_deltas();
    _sync_source_connections();
    recompiling_layers_ = false;
    emit_changed();
}

void SDFFieldResource::bake_deltas_into_base() {
    if (compiler_.get_stream().delta_op_count() == 0u && recorded_deltas_.empty()) {
        return;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    if (layers_.is_empty() && compiler_.get_stream().base_op_count() > 0u) {
        compiler_.get_stream_mut().bake_deltas_into_base();
        recorded_deltas_.clear();
        emit_changed();
        if (undo_tx_active_) undo_tx_dirty_ = true;
        else if (rec) _commit_mutation("Bake SDF Deltas to Base", before);
        return;
    }

    for (const RecordedDelta &rd : recorded_deltas_) {
        godot::Dictionary d = make_default_layer(
            rd.kind,
            rd.additive ? godot::String("Baked Add Delta") : godot::String("Baked Carve Delta")
        );
        d["position"]   = rd.pos_a;
        d["radius"]     = rd.radius;
        d["size"]       = rd.size;
        d["secondary_radius"] = rd.rounding;
        d["point_a"]    = rd.pos_a;
        d["point_b"]    = rd.pos_b;
        d["smooth_k"]   = rd.smooth_k;
        d["style_slot"] = rd.style_slot;
        d["combine"]    = rd.additive
            ? (rd.smooth_k > 1.0e-5f ? static_cast<int>(COMBINE_SMOOTH_UNION) : static_cast<int>(COMBINE_UNION))
            : (rd.smooth_k > 1.0e-5f ? static_cast<int>(COMBINE_SMOOTH_SUBTRACTION) : static_cast<int>(COMBINE_SUBTRACTION));
        layers_.push_back(_normalize_layer_dict(d, static_cast<int>(layers_.size())));
    }
    recorded_deltas_.clear();
    recompile_layers();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Bake SDF Deltas to Base", before);
}

void SDFFieldResource::clear_field() {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    compiler_.clear();
    layers_.clear();
    recorded_deltas_.clear();
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Clear SDF Field", before);
}

void SDFFieldResource::add_sphere_3d(const godot::Vector3 &p_center, float p_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_sphere_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_box_3d(const godot::Vector3 &p_center, const godot::Vector3 &p_half_extents, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_box_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_rounded_box_3d(const godot::Vector3 &p_center, const godot::Vector3 &p_half_extents, float p_rounding, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_rounded_box_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z),
        p_rounding,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_capsule_3d(const godot::Vector3 &p_a, const godot::Vector3 &p_b, float p_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_capsule_3d(
        glm::vec3(p_a.x, p_a.y, p_a.z),
        glm::vec3(p_b.x, p_b.y, p_b.z),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_torus_3d(const godot::Vector3 &p_center, float p_major_radius, float p_minor_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_torus_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_major_radius,
        p_minor_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_cylinder_3d(const godot::Vector3 &p_center, float p_radius, float p_half_height, float p_rounding, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_cylinder_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        p_half_height,
        p_rounding,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_ellipsoid_3d(const godot::Vector3 &p_center, const godot::Vector3 &p_radii, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_ellipsoid_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_radii.x, p_radii.y, p_radii.z),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_circle_2d(const godot::Vector2 &p_center, float p_radius, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_circle_2d(
        glm::vec2(p_center.x, p_center.y),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::add_box_2d(const godot::Vector2 &p_center, const godot::Vector2 &p_half_extents, int p_style_slot, int p_combine, float p_smooth_k) {
    compiler_.emit_box_2d(
        glm::vec2(p_center.x, p_center.y),
        glm::vec2(p_half_extents.x, p_half_extents.y),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        _to_opcode(p_combine),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::combine_last(int p_combine, float p_smooth_k, int p_style_slot) {
    compiler_.emit_combine(_to_opcode(p_combine), p_smooth_k, static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)));
    emit_changed();
}

void SDFFieldResource::compile_from_polygon_2d(const godot::Ref<Polygon2DResource> &p_polygon, float p_rounding, int p_style_slot) {
    if (p_polygon.is_null()) {
        return;
    }
    const auto verts = p_polygon->get_vertices_span();
    if (verts.size() < 3u) {
        return;
    }
    std::vector<glm::vec2> pts;
    pts.reserve(verts.size());
    for (const auto &v : verts) {
        pts.emplace_back(static_cast<float>(v.x), static_cast<float>(v.y));
    }
    compiler_.emit_polygon_2d(pts, p_rounding, static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)));
    emit_changed();
}

void SDFFieldResource::compile_from_vector_graphic(const godot::Ref<VectorGraphicResource> &p_graphic) {
    if (p_graphic.is_null()) {
        return;
    }
    compiler_.emit_vector_graphic(p_graphic->get_core_graphic());
    emit_changed();
}

void SDFFieldResource::compile_from_spline_2d(
    const godot::Ref<Spline2DResource> &p_spline,
    float p_radius,
    bool p_closed_polygon,
    int p_style_slot,
    int p_subdivisions
) {
    if (p_spline.is_null()) {
        return;
    }
    compiler_.emit_spline_2d(
        p_spline->get_core_spline(),
        p_radius,
        p_closed_polygon,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        std::max(1, p_subdivisions)
    );
    emit_changed();
}

void SDFFieldResource::compile_from_spline_3d(
    const godot::Ref<Spline3DResource> &p_spline,
    float p_radius,
    int p_style_slot,
    int p_subdivisions,
    float p_smooth_k
) {
    if (p_spline.is_null()) {
        return;
    }
    compiler_.emit_spline_3d_tube(
        p_spline->get_core_spline(),
        p_radius,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        std::max(1, p_subdivisions),
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::compile_from_spline_lathe(
    const godot::Ref<godot::Resource> &p_spline,
    bool p_closed_solid,
    float p_wall_thickness,
    float p_radial_offset,
    int p_axis,
    int p_flute_count,
    float p_flute_depth,
    int p_style_slot,
    int p_subdivisions,
    int p_combine,
    float p_smooth_k
) {
    if (p_spline.is_null()) {
        return;
    }
    const uint8_t axis = static_cast<uint8_t>(std::clamp(p_axis, 0, 2));
    const uint8_t slot = static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255));
    const int subdivs  = std::clamp(p_subdivisions, 2, 16);
    const core::SDFOpCode comb = _to_opcode(p_combine);

    if (auto *sp2 = godot::Object::cast_to<Spline2DResource>(p_spline.ptr())) {
        compiler_.emit_spline_2d_lathe(
            sp2->get_core_spline(), p_closed_solid, p_wall_thickness, p_radial_offset,
            axis, static_cast<float>(p_flute_count), p_flute_depth, slot, subdivs, comb, p_smooth_k
        );
        emit_changed();
    } else if (auto *sp3 = godot::Object::cast_to<Spline3DResource>(p_spline.ptr())) {
        compiler_.emit_spline_3d_lathe(
            sp3->get_core_spline(), p_closed_solid, p_wall_thickness, p_radial_offset,
            axis, static_cast<float>(p_flute_count), p_flute_depth, slot, subdivs, comb, p_smooth_k
        );
        emit_changed();
    } else if (auto *sp4 = godot::Object::cast_to<Spline4DResource>(p_spline.ptr())) {
        compiler_.emit_spline_4d_lathe(
            sp4->get_core_spline(), p_closed_solid, p_wall_thickness, p_radial_offset,
            axis, static_cast<float>(p_flute_count), p_flute_depth, slot, subdivs, comb, p_smooth_k
        );
        emit_changed();
    }
}

void SDFFieldResource::compile_from_csg_spline_node(CSGSplineNode3D *p_node, int p_style_slot) {
    if (!p_node) {
        return;
    }
    p_node->rebuild_csg();
    compiler_.emit_csg_spline_tree(p_node->get_compiled_tree(), static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)));
    emit_changed();
}

void SDFFieldResource::compile_from_wallpaper_tiling(
    const godot::Ref<WallpaperTilingResource> &p_tiling,
    int p_style_slot,
    int p_subdivisions,
    bool p_with_wallpaper_fold
) {
    if (p_tiling.is_null()) {
        return;
    }
    compiler_.emit_prototile_sdf_2d(
        p_tiling->get_core_tiling(),
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255)),
        std::max(1, p_subdivisions),
        p_with_wallpaper_fold
    );
    emit_changed();
}

void SDFFieldResource::compile_from_form_scaffold(const godot::Ref<FormScaffoldResource> &p_scaffold, float p_smooth_k) {
    if (p_scaffold.is_null()) {
        return;
    }
    compiler_.emit_form_scaffold(p_scaffold->get_core_scaffold(), p_smooth_k);
    emit_changed();
}

void SDFFieldResource::compile_from_blueprint(const godot::Ref<BlueprintResource> &p_blueprint, int p_wall_style_slot) {
    if (p_blueprint.is_null()) {
        return;
    }
    compiler_.emit_blueprint_walls(
        p_blueprint->get_core_blueprint(),
        static_cast<uint8_t>(std::clamp(p_wall_style_slot, 0, 255))
    );
    emit_changed();
}

void SDFFieldResource::append_delta_carve_sphere(const godot::Vector3 &p_center, float p_radius, float p_smooth_k, int p_style_slot) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION;
    compiler_.append_delta_sphere_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    RecordedDelta rd{};
    rd.kind = LAYER_SPHERE; rd.pos_a = p_center; rd.radius = p_radius; rd.smooth_k = p_smooth_k; rd.style_slot = p_style_slot; rd.additive = false;
    recorded_deltas_.push_back(rd);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Carve SDF Sphere", before);
}

void SDFFieldResource::append_delta_carve_box(
    const godot::Vector3 &p_center,
    const godot::Vector3 &p_half_extents,
    float p_rounding,
    float p_smooth_k,
    int p_style_slot
) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION;
    compiler_.append_delta_box_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z),
        p_rounding,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    RecordedDelta rd{};
    rd.kind = LAYER_ROUNDED_BOX; rd.pos_a = p_center; rd.size = p_half_extents; rd.rounding = p_rounding; rd.smooth_k = p_smooth_k; rd.style_slot = p_style_slot; rd.additive = false;
    recorded_deltas_.push_back(rd);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Carve SDF Box", before);
}

void SDFFieldResource::append_delta_carve_capsule(
    const godot::Vector3 &p_a,
    const godot::Vector3 &p_b,
    float p_radius,
    float p_smooth_k,
    int p_style_slot
) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_SUBTRACTION : core::SDFOpCode::OP_SUBTRACTION;
    compiler_.append_delta_capsule_3d(
        glm::vec3(p_a.x, p_a.y, p_a.z),
        glm::vec3(p_b.x, p_b.y, p_b.z),
        p_radius,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    RecordedDelta rd{};
    rd.kind = LAYER_CAPSULE; rd.pos_a = p_a; rd.pos_b = p_b; rd.radius = p_radius; rd.smooth_k = p_smooth_k; rd.style_slot = p_style_slot; rd.additive = false;
    recorded_deltas_.push_back(rd);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Carve SDF Capsule", before);
}

void SDFFieldResource::append_delta_union_sphere(const godot::Vector3 &p_center, float p_radius, float p_smooth_k, int p_style_slot) {
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    const core::SDFOpCode op = (p_smooth_k > 1.0e-5f) ? core::SDFOpCode::OP_SMOOTH_UNION : core::SDFOpCode::OP_UNION;
    compiler_.append_delta_sphere_3d(
        glm::vec3(p_center.x, p_center.y, p_center.z),
        p_radius,
        op,
        p_smooth_k,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    RecordedDelta rd{};
    rd.kind = LAYER_SPHERE; rd.pos_a = p_center; rd.radius = p_radius; rd.smooth_k = p_smooth_k; rd.style_slot = p_style_slot; rd.additive = true;
    recorded_deltas_.push_back(rd);
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Add SDF Sphere Delta", before);
}

void SDFFieldResource::clear_deltas() {
    if (compiler_.get_stream().delta_op_count() == 0u && recorded_deltas_.empty()) {
        return;
    }
    const bool rec = _should_record_undo();
    const godot::Dictionary before = rec ? get_snapshot_state() : godot::Dictionary();
    recorded_deltas_.clear();
    compiler_.clear_deltas();
    emit_changed();
    if (undo_tx_active_) undo_tx_dirty_ = true;
    else if (rec) _commit_mutation("Clear SDF Deltas", before);
}

float SDFFieldResource::evaluate_sdf_3d(const godot::Vector3 &p_pos) const {
    return compiler_.get_stream().evaluate_sdf_3d(glm::vec3(p_pos.x, p_pos.y, p_pos.z));
}

godot::Dictionary SDFFieldResource::evaluate_sample_3d(const godot::Vector3 &p_pos) const {
    const core::SDFSamplePOD s = compiler_.get_stream().evaluate_sample_3d(glm::vec3(p_pos.x, p_pos.y, p_pos.z));
    godot::Dictionary d;
    d["distance"] = s.distance;
    d["style_a"]  = static_cast<int>(s.style_a);
    d["style_b"]  = static_cast<int>(s.style_b);
    d["blend"]    = s.blend;
    return d;
}

godot::Vector3 SDFFieldResource::evaluate_gradient_3d(const godot::Vector3 &p_pos, float p_epsilon) const {
    const glm::vec3 g = compiler_.get_stream().evaluate_gradient_3d(glm::vec3(p_pos.x, p_pos.y, p_pos.z), p_epsilon);
    return godot::Vector3(g.x, g.y, g.z);
}

float SDFFieldResource::evaluate_sdf_2d(const godot::Vector2 &p_pos) const {
    return compiler_.get_stream().evaluate_sdf_2d(glm::vec2(p_pos.x, p_pos.y));
}

float SDFFieldResource::_eval_single_primitive_local(const godot::Dictionary &p_layer, const godot::Vector3 &p_local_pos) {
    const int kind = static_cast<int>(p_layer["kind"]);
    const godot::Vector3 pos(p_layer["position"]);
    const godot::Vector3 rot_deg(p_layer["rotation_deg"]);
    const godot::Vector3 size(p_layer["size"]);
    const float radius     = std::max(0.01f, static_cast<float>(p_layer["radius"]));
    const float sec_radius = std::max(0.0f, static_cast<float>(p_layer["secondary_radius"]));

    godot::Vector3 q = p_local_pos - pos;
    if (rot_deg.length_squared() > 1e-6f) {
        q = euler_deg_to_basis(rot_deg).transposed().xform(q);
    }
    const glm::vec3 gp(q.x, q.y, q.z);

    switch (kind) {
        case LAYER_SPHERE:
            return core::SDFMath<float>::sd_sphere(gp, glm::vec3(0.0f), radius);
        case LAYER_BOX:
            return core::SDFMath<float>::sd_box_3d(gp, glm::vec3(0.0f), glm::vec3(size.x, size.y, size.z));
        case LAYER_ROUNDED_BOX: {
            const float r = std::max(0.0f, sec_radius);
            const glm::vec3 d = glm::abs(gp) - (glm::vec3(size.x, size.y, size.z) - glm::vec3(r));
            return glm::length(glm::max(d, glm::vec3(0.0f))) + std::min(std::max(d.x, std::max(d.y, d.z)), 0.0f) - r;
        }
        case LAYER_CAPSULE: {
            const godot::Vector3 pa_rel = godot::Vector3(p_layer["point_a"]) - pos;
            const godot::Vector3 pb_rel = godot::Vector3(p_layer["point_b"]) - pos;
            return core::SDFMath<float>::sd_capsule_3d(
                gp,
                glm::vec3(pa_rel.x, pa_rel.y, pa_rel.z),
                glm::vec3(pb_rel.x, pb_rel.y, pb_rel.z),
                radius
            );
        }
        case LAYER_CYLINDER: {
            const float r = std::max(0.0f, sec_radius);
            const glm::vec2 d(
                glm::length(glm::vec2(gp.x, gp.z)) - std::max(0.0f, radius - r),
                std::abs(gp.y) - std::max(0.0f, static_cast<float>(size.y) - r)
            );
            return std::min(std::max(d.x, d.y), 0.0f) + glm::length(glm::max(d, glm::vec2(0.0f))) - r;
        }
        case LAYER_TORUS:
            return core::SDFMath<float>::sd_torus_3d(gp, radius, std::max(0.01f, sec_radius));
        case LAYER_ELLIPSOID: {
            const glm::vec3 r = glm::max(glm::vec3(size.x, size.y, size.z), glm::vec3(1.0e-4f));
            const float k0 = glm::length(gp / r);
            const float k1 = glm::length(gp / (r * r));
            return (k1 > 1.0e-6f) ? (k0 * (k0 - 1.0f) / k1) : -std::min({r.x, r.y, r.z});
        }
        case LAYER_SOURCE_SPLINE_LATHE: {
            const godot::Variant src_var = p_layer["source_resource"];
            godot::Object *src_obj = src_var.get_type() == godot::Variant::OBJECT
                ? static_cast<godot::Object *>(src_var)
                : nullptr;
            if (!src_obj) return 1.0e6f;
            const int axis = std::clamp<int>(static_cast<int>(p_layer["lathe_axis"]), 0, 2);
            const float r_q = (axis == 1)
                ? glm::length(glm::vec2(gp.y, gp.z))
                : ((axis == 2) ? glm::length(glm::vec2(gp.x, gp.y)) : glm::length(glm::vec2(gp.x, gp.z)));
            const float h_q = (axis == 1) ? gp.x : ((axis == 2) ? gp.z : gp.y);
            const glm::vec2 q2(r_q - sec_radius, h_q);
            float min_d = 1.0e6f;
            auto eval_pts = [&](const auto &raw_pts) {
                for (size_t k = 0; k + 1u < raw_pts.size(); ++k) {
                    const glm::vec2 a(static_cast<float>(raw_pts[k].x), static_cast<float>(raw_pts[k].y));
                    const glm::vec2 b(static_cast<float>(raw_pts[k + 1u].x), static_cast<float>(raw_pts[k + 1u].y));
                    min_d = std::min(min_d, core::SDFMath<float>::sd_segment_2d(q2, a, b, radius));
                }
            };
            if (auto *sp2 = godot::Object::cast_to<Spline2DResource>(src_obj)) {
                eval_pts(sp2->get_core_spline().get_smoothed_points(4));
            } else if (auto *sp3 = godot::Object::cast_to<Spline3DResource>(src_obj)) {
                eval_pts(sp3->get_core_spline().get_smoothed_points(4));
            } else if (auto *sp4 = godot::Object::cast_to<Spline4DResource>(src_obj)) {
                eval_pts(sp4->get_core_spline().get_smoothed_points(4));
            }
            return min_d;
        }
        default:
            return 1.0e6f;
    }
}

int SDFFieldResource::pick_layer_at_point(const godot::Vector3 &p_local_pos) const {
    if (layers_.is_empty()) {
        return -1;
    }
    godot::Vector3 cur_pos = p_local_pos;
    int best_idx   = -1;
    float best_abs = 1.0e9f;

    for (int i = 0; i < layers_.size(); ++i) {
        const godot::Dictionary layer = layers_[i];
        if (!static_cast<bool>(layer["visible"])) {
            continue;
        }
        const int kind = static_cast<int>(layer["kind"]);
        if (kind == LAYER_DOMAIN_MIRROR) {
            const godot::Vector3 origin(layer["position"]);
            const godot::Vector3i axes(layer["mirror_axes"]);
            if (axes.x != 0) cur_pos.x = std::abs(cur_pos.x - origin.x) + origin.x;
            if (axes.y != 0) cur_pos.y = std::abs(cur_pos.y - origin.y) + origin.y;
            if (axes.z != 0) cur_pos.z = std::abs(cur_pos.z - origin.z) + origin.z;
            continue;
        }
        if (kind == LAYER_DOMAIN_REPEAT) {
            const godot::Vector3 per(layer["size"]);
            if (per.x > 0.1f) cur_pos.x -= per.x * std::round(cur_pos.x / per.x);
            if (per.y > 0.1f) cur_pos.y -= per.y * std::round(cur_pos.y / per.y);
            if (per.z > 0.1f) cur_pos.z -= per.z * std::round(cur_pos.z / per.z);
            continue;
        }
        if (kind > LAYER_ELLIPSOID && kind != LAYER_SOURCE_SPLINE_LATHE) {
            continue;
        }
        const float d = std::abs(_eval_single_primitive_local(layer, cur_pos));
        if (d < best_abs) {
            best_abs = d;
            best_idx = i;
        }
    }
    return best_idx;
}

godot::Dictionary SDFFieldResource::raycast_local(
    const godot::Vector3 &p_origin,
    const godot::Vector3 &p_dir,
    float p_max_dist
) const {
    godot::Dictionary res;
    res["hit"]         = false;
    res["position"]    = godot::Vector3();
    res["normal"]      = godot::Vector3(0.0f, 1.0f, 0.0f);
    res["distance"]    = -1.0f;
    res["layer_index"] = -1;

    if (compiler_.get_stream().total_op_count() == 0u || p_dir.length_squared() < 1e-8f) {
        return res;
    }

    const godot::Vector3 rd = p_dir.normalized();
    const godot::AABB bounds = get_bounds_3d().grow(0.25f);
    float tmin = 0.0f;
    float tmax = p_max_dist;
    if (!intersect_aabb_ray(p_origin, rd, bounds.position, bounds.position + bounds.size, tmin, tmax)) {
        return res;
    }
    tmax = std::min(tmax, std::max(0.01f, p_max_dist));

    constexpr float kHitEps = 0.0025f;
    float t = std::max(0.0f, tmin);
    for (int i = 0; i < 128 && t <= tmax; ++i) {
        const godot::Vector3 p = p_origin + rd * t;
        const float d = evaluate_sdf_3d(p);
        if (d < kHitEps) {
            res["hit"]         = true;
            res["position"]    = p;
            res["normal"]      = evaluate_gradient_3d(p, 0.002f);
            res["distance"]    = t;
            res["layer_index"] = pick_layer_at_point(p);
            return res;
        }
        t += std::max(d, kHitEps * 0.5f);
    }
    return res;
}

godot::AABB SDFFieldResource::get_bounds_3d() const {
    const auto &s = compiler_.get_stream();
    const glm::vec3 mn = s.bounds_min();
    const glm::vec3 mx = s.bounds_max();
    return godot::AABB(godot::Vector3(mn.x, mn.y, mn.z), godot::Vector3(std::max(0.01f, mx.x - mn.x), std::max(0.01f, mx.y - mn.y), std::max(0.01f, mx.z - mn.z)));
}

int SDFFieldResource::get_base_op_count() const {
    return static_cast<int>(compiler_.get_stream().base_op_count());
}

int SDFFieldResource::get_delta_op_count() const {
    return static_cast<int>(compiler_.get_stream().delta_op_count());
}

int SDFFieldResource::get_payload_count() const {
    return static_cast<int>(compiler_.get_stream().payload_count());
}

int SDFFieldResource::get_revision() const {
    return static_cast<int>(compiler_.get_stream().revision());
}

godot::PackedByteArray SDFFieldResource::pack_instructions_ssbo() const {
    const std::vector<uint8_t> raw = compiler_.get_stream().pack_instructions_ssbo();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(raw.size()));
    if (!raw.empty()) {
        std::memcpy(out.ptrw(), raw.data(), raw.size());
    }
    return out;
}

godot::PackedByteArray SDFFieldResource::pack_payloads_ssbo() const {
    const std::vector<uint8_t> raw = compiler_.get_stream().pack_payloads_ssbo();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(raw.size()));
    if (!raw.empty()) {
        std::memcpy(out.ptrw(), raw.data(), raw.size());
    }
    return out;
}

godot::Ref<godot::Image> SDFFieldResource::build_instruction_texture_image() const {
    const std::vector<float> rgba = compiler_.get_stream().pack_instructions_rgba32f();
    const int32_t width = std::max<int32_t>(1, static_cast<int32_t>(rgba.size() / 4u));
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgba.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), rgba.data(), rgba.size() * sizeof(float));
    return godot::Image::create_from_data(width, 1, false, godot::Image::FORMAT_RGBAF, bytes);
}

godot::Ref<godot::Image> SDFFieldResource::build_payload_texture_image() const {
    const std::vector<float> rgba = compiler_.get_stream().pack_payloads_rgba32f();
    const int32_t width = std::max<int32_t>(1, static_cast<int32_t>(rgba.size() / 4u));
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(rgba.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), rgba.data(), rgba.size() * sizeof(float));
    return godot::Image::create_from_data(width, 1, false, godot::Image::FORMAT_RGBAF, bytes);
}

godot::Ref<SDFGrid2DResource> SDFFieldResource::bake_to_sdf_grid_2d(
    const godot::Vector2i &p_resolution,
    const godot::Rect2 &p_bounds
) const {
    const uint32_t w = static_cast<uint32_t>(std::max(2, p_resolution.x));
    const uint32_t h = static_cast<uint32_t>(std::max(2, p_resolution.y));
    const glm::vec2 mn(p_bounds.position.x, p_bounds.position.y);
    const glm::vec2 mx(p_bounds.position.x + p_bounds.size.x, p_bounds.position.y + p_bounds.size.y);
    const std::vector<float> vals = compiler_.get_stream().bake_grid_2d(w, h, mn, mx);

    godot::Ref<SDFGrid2DResource> grid;
    grid.instantiate();
    grid->set_resolution(godot::Vector2i(static_cast<int32_t>(w), static_cast<int32_t>(h)));
    grid->set_world_bounds(p_bounds);
    godot::PackedFloat32Array arr;
    arr.resize(static_cast<int64_t>(vals.size()));
    if (!vals.empty()) {
        std::memcpy(arr.ptrw(), vals.data(), vals.size() * sizeof(float));
    }
    grid->set_grid_values(arr);
    return grid;
}

godot::PackedByteArray SDFFieldResource::bake_3d_distance_field_bytes(
    const godot::Vector3i &p_resolution,
    const godot::AABB &p_bounds
) const {
    const uint32_t w = static_cast<uint32_t>(std::max(2, p_resolution.x));
    const uint32_t h = static_cast<uint32_t>(std::max(2, p_resolution.y));
    const uint32_t d = static_cast<uint32_t>(std::max(2, p_resolution.z));
    const glm::vec3 mn(p_bounds.position.x, p_bounds.position.y, p_bounds.position.z);
    const glm::vec3 mx(p_bounds.position.x + p_bounds.size.x, p_bounds.position.y + p_bounds.size.y, p_bounds.position.z + p_bounds.size.z);
    const std::vector<float> vals = compiler_.get_stream().bake_grid_3d(w, h, d, mn, mx);

    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(vals.size() * sizeof(float)));
    if (!vals.empty()) {
        std::memcpy(bytes.ptrw(), vals.data(), vals.size() * sizeof(float));
    }
    return bytes;
}

void SDFFieldResource::compile_from_metamorphic_scaffold(
    const godot::Ref<FormScaffoldResource> &p_scaffold,
    const godot::Ref<MetamorphicMutationResource> &p_mutation,
    float p_phase,
    float p_smooth_k
) {
    if (p_scaffold.is_null() || p_mutation.is_null()) {
        return;
    }
    compiler_.emit_metamorphic_scaffold(
        p_scaffold->get_core_scaffold(),
        p_mutation->get_core(),
        p_phase,
        p_smooth_k
    );
    emit_changed();
}

void SDFFieldResource::subtract_aperture_cutout(
    const godot::Vector3 &p_local_center,
    const godot::Vector3 &p_half_extents,
    float p_wall_thickness,
    float p_arch_crown_radius,
    const godot::Transform3D &p_wall_transform,
    int p_style_slot
) {
    core::ApertureCutoutPod pod{};
    pod.local_center_on_wall = glm::vec3(p_local_center.x, p_local_center.y, p_local_center.z);
    pod.cutout_half_extents  = glm::vec3(p_half_extents.x, p_half_extents.y, p_half_extents.z);
    pod.wall_thickness       = std::max(0.05f, p_wall_thickness);
    pod.arch_crown_radius    = std::max(0.0f, p_arch_crown_radius);

    glm::mat4 xf(1.0f);
    const godot::Basis &b = p_wall_transform.basis;
    const godot::Vector3 &o = p_wall_transform.origin;
    xf[0] = glm::vec4(b.rows[0].x, b.rows[1].x, b.rows[2].x, 0.0f);
    xf[1] = glm::vec4(b.rows[0].y, b.rows[1].y, b.rows[2].y, 0.0f);
    xf[2] = glm::vec4(b.rows[0].z, b.rows[1].z, b.rows[2].z, 0.0f);
    xf[3] = glm::vec4(o.x, o.y, o.z, 1.0f);

    compiler_.emit_aperture_cutouts(
        std::span<const core::ApertureCutoutPod>(&pod, 1u),
        xf,
        static_cast<uint8_t>(std::clamp(p_style_slot, 0, 255))
    );
    emit_changed();
}

godot::Ref<godot::ArrayMesh> SDFFieldResource::bake_array_mesh(
    int p_resolution,
    const godot::AABB &p_bounds_override
) const {
    godot::AABB bounds = p_bounds_override;
    if (bounds.size.x <= 1.0e-5f || bounds.size.y <= 1.0e-5f || bounds.size.z <= 1.0e-5f) {
        bounds = get_bounds_3d().grow(0.15f);
    }
    const glm::vec3 bmin(bounds.position.x, bounds.position.y, bounds.position.z);
    const glm::vec3 bmax(
        bounds.position.x + bounds.size.x,
        bounds.position.y + bounds.size.y,
        bounds.position.z + bounds.size.z
    );
    const core::SDFBakedMeshData data = core::extract_sdf_surface_mesh(
        compiler_.get_stream(),
        bmin,
        bmax,
        std::clamp(p_resolution, 4, 64),
        0.0f
    );
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    if (data.empty()) {
        return mesh;
    }

    const int64_t vc = static_cast<int64_t>(data.positions.size());
    const int64_t ic = static_cast<int64_t>(data.indices.size());
    godot::PackedVector3Array verts;
    godot::PackedVector3Array norms;
    godot::PackedVector2Array uvs;
    godot::PackedInt32Array indices;
    verts.resize(vc);
    norms.resize(vc);
    uvs.resize(vc);
    indices.resize(ic);

    for (int64_t i = 0; i < vc; ++i) {
        const auto &p = data.positions[static_cast<size_t>(i)];
        const auto &n = data.normals[static_cast<size_t>(i)];
        const auto &t = data.uvs[static_cast<size_t>(i)];
        verts.set(i, godot::Vector3(p.x, p.y, p.z));
        norms.set(i, godot::Vector3(n.x, n.y, n.z));
        uvs.set(i, godot::Vector2(t.x, t.y));
    }
    std::memcpy(indices.ptrw(), data.indices.data(), static_cast<size_t>(ic) * sizeof(int32_t));

    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = verts;
    arrays[godot::Mesh::ARRAY_NORMAL] = norms;
    arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
    arrays[godot::Mesh::ARRAY_INDEX]  = indices;
    mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
    return mesh;
}

} // namespace ideam::godot_ext
