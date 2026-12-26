#include "godot/geometry/sdf_volume_node_3d.h"

#include "core/design/design_common.h"

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {
constexpr const char *kRaymarchShaderPath = "res://addons/ideam/shaders/sdf/ideam_sdf_raymarch_pbr.gdshader";
constexpr const char *kImpostorShaderPath = "res://addons/ideam/shaders/sdf/ideam_octahedral_impostor.gdshader";
constexpr const char *kSliceShaderPath    = "res://addons/ideam/shaders/sdf/ideam_sdf_slice_preview.gdshader";
} // namespace

SDFVolumeNode3D::SDFVolumeNode3D() {
    gpu_bridge_.instantiate();
}

SDFVolumeNode3D::~SDFVolumeNode3D() {
    _disconnect_field_signals(sdf_field_);
    if (gpu_bridge_.is_valid()) {
        gpu_bridge_->release_gpu_resources();
    }
}

void SDFVolumeNode3D::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(MODE_AUTO_TIER);
    BIND_ENUM_CONSTANT(MODE_BAKED_MESH);
    BIND_ENUM_CONSTANT(MODE_LIVE_SDF);
    BIND_ENUM_CONSTANT(MODE_IMPOSTOR);

    BIND_ENUM_CONSTANT(SLICE_AXIS_Y);
    BIND_ENUM_CONSTANT(SLICE_AXIS_X);
    BIND_ENUM_CONSTANT(SLICE_AXIS_Z);

    ADD_SIGNAL(MethodInfo("selected_layer_changed", PropertyInfo(Variant::INT, "layer_index")));

    ClassDB::bind_method(D_METHOD("set_sdf_field", "field"), &SDFVolumeNode3D::set_sdf_field);
    ClassDB::bind_method(D_METHOD("get_sdf_field"), &SDFVolumeNode3D::get_sdf_field);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "sdf_field", PROPERTY_HINT_RESOURCE_TYPE, "SDFFieldResource"), "set_sdf_field", "get_sdf_field");

    ClassDB::bind_method(D_METHOD("set_impostor_atlas", "atlas"), &SDFVolumeNode3D::set_impostor_atlas);
    ClassDB::bind_method(D_METHOD("get_impostor_atlas"), &SDFVolumeNode3D::get_impostor_atlas);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "impostor_atlas", PROPERTY_HINT_RESOURCE_TYPE, "OctahedralImpostorAtlas"), "set_impostor_atlas", "get_impostor_atlas");

    ClassDB::bind_method(D_METHOD("set_vector_tile_cache", "cache"), &SDFVolumeNode3D::set_vector_tile_cache);
    ClassDB::bind_method(D_METHOD("get_vector_tile_cache"), &SDFVolumeNode3D::get_vector_tile_cache);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "vector_tile_cache", PROPERTY_HINT_RESOURCE_TYPE, "PagedVectorTileCache"), "set_vector_tile_cache", "get_vector_tile_cache");

    ClassDB::bind_method(D_METHOD("set_theme_3d", "theme"), &SDFVolumeNode3D::set_theme_3d);
    ClassDB::bind_method(D_METHOD("get_theme_3d"), &SDFVolumeNode3D::get_theme_3d);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "theme_3d", PROPERTY_HINT_RESOURCE_TYPE, "Theme3DResource"), "set_theme_3d", "get_theme_3d");

    ClassDB::bind_method(D_METHOD("set_palette_budget", "palette"), &SDFVolumeNode3D::set_palette_budget);
    ClassDB::bind_method(D_METHOD("get_palette_budget"), &SDFVolumeNode3D::get_palette_budget);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette_budget", PROPERTY_HINT_RESOURCE_TYPE, "PaletteBudgetResource"), "set_palette_budget", "get_palette_budget");

    ClassDB::bind_method(D_METHOD("set_weathering_profile", "profile"), &SDFVolumeNode3D::set_weathering_profile);
    ClassDB::bind_method(D_METHOD("get_weathering_profile"), &SDFVolumeNode3D::get_weathering_profile);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "weathering_profile", PROPERTY_HINT_RESOURCE_TYPE, "SurfaceAccumulationProfile"), "set_weathering_profile", "get_weathering_profile");

    ClassDB::bind_method(D_METHOD("set_render_mode", "mode"), &SDFVolumeNode3D::set_render_mode);
    ClassDB::bind_method(D_METHOD("get_render_mode"), &SDFVolumeNode3D::get_render_mode);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "render_mode", PROPERTY_HINT_ENUM, "Auto Tier,Baked Mesh,Live SDF,Impostor"), "set_render_mode", "get_render_mode");

    ClassDB::bind_method(D_METHOD("set_active_render_tier", "tier"), &SDFVolumeNode3D::set_active_render_tier);
    ClassDB::bind_method(D_METHOD("get_active_render_tier"), &SDFVolumeNode3D::get_active_render_tier);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_render_tier", PROPERTY_HINT_RANGE, "0,3,1"), "set_active_render_tier", "get_active_render_tier");

    ClassDB::bind_method(D_METHOD("set_bake_resolution", "resolution"), &SDFVolumeNode3D::set_bake_resolution);
    ClassDB::bind_method(D_METHOD("get_bake_resolution"), &SDFVolumeNode3D::get_bake_resolution);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "bake_resolution", PROPERTY_HINT_RANGE, "8,64,1"), "set_bake_resolution", "get_bake_resolution");

    ClassDB::bind_method(D_METHOD("set_focus_tier", "focus_tier"), &SDFVolumeNode3D::set_focus_tier);
    ClassDB::bind_method(D_METHOD("get_focus_tier"), &SDFVolumeNode3D::get_focus_tier);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "focus_tier", PROPERTY_HINT_RANGE, "0,3,1"), "set_focus_tier", "get_focus_tier");

    ClassDB::bind_method(D_METHOD("set_auto_sync_collider", "enable"), &SDFVolumeNode3D::set_auto_sync_collider);
    ClassDB::bind_method(D_METHOD("get_auto_sync_collider"), &SDFVolumeNode3D::get_auto_sync_collider);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_sync_collider"), "set_auto_sync_collider", "get_auto_sync_collider");

    ClassDB::bind_method(D_METHOD("set_slice_preview_enabled", "enabled"), &SDFVolumeNode3D::set_slice_preview_enabled);
    ClassDB::bind_method(D_METHOD("is_slice_preview_enabled"), &SDFVolumeNode3D::is_slice_preview_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "slice_preview_enabled"), "set_slice_preview_enabled", "is_slice_preview_enabled");

    ClassDB::bind_method(D_METHOD("set_slice_axis", "axis"), &SDFVolumeNode3D::set_slice_axis);
    ClassDB::bind_method(D_METHOD("get_slice_axis"), &SDFVolumeNode3D::get_slice_axis);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "slice_axis", PROPERTY_HINT_ENUM, "Y (XZ Plane),X (YZ Plane),Z (XY Plane)"), "set_slice_axis", "get_slice_axis");

    ClassDB::bind_method(D_METHOD("set_slice_offset", "offset"), &SDFVolumeNode3D::set_slice_offset);
    ClassDB::bind_method(D_METHOD("get_slice_offset"), &SDFVolumeNode3D::get_slice_offset);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "slice_offset", PROPERTY_HINT_RANGE, "-5.0,5.0,0.01,or_greater,or_less"), "set_slice_offset", "get_slice_offset");

    ClassDB::bind_method(D_METHOD("set_selected_layer_index", "index"), &SDFVolumeNode3D::set_selected_layer_index);
    ClassDB::bind_method(D_METHOD("get_selected_layer_index"), &SDFVolumeNode3D::get_selected_layer_index);
    ClassDB::bind_method(D_METHOD("_on_sdf_field_changed"), &SDFVolumeNode3D::_on_sdf_field_changed);

    ClassDB::bind_method(D_METHOD("refresh_representation"), &SDFVolumeNode3D::refresh_representation);
    ClassDB::bind_method(D_METHOD("transition_to_live_sdf"), &SDFVolumeNode3D::transition_to_live_sdf);
    ClassDB::bind_method(D_METHOD("transition_to_baked_mesh"), &SDFVolumeNode3D::transition_to_baked_mesh);
    ClassDB::bind_method(
        D_METHOD("bake_array_mesh", "resolution"),
        &SDFVolumeNode3D::bake_array_mesh,
        DEFVAL(24)
    );
    ClassDB::bind_method(
        D_METHOD("bake_collision_shape", "convex", "resolution"),
        &SDFVolumeNode3D::bake_collision_shape,
        DEFVAL(false), DEFVAL(16)
    );
    ClassDB::bind_method(
        D_METHOD("bake_impostor_atlas", "grid_dim", "tile_size_px", "hemisphere_only"),
        &SDFVolumeNode3D::bake_impostor_atlas,
        DEFVAL(8), DEFVAL(32), DEFVAL(true)
    );
    ClassDB::bind_method(
        D_METHOD("carve_sphere", "local_pos", "radius", "smooth_k", "style_slot"),
        &SDFVolumeNode3D::carve_sphere,
        DEFVAL(0.25f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("add_delta_sphere", "local_pos", "radius", "smooth_k", "style_slot"),
        &SDFVolumeNode3D::add_delta_sphere,
        DEFVAL(0.25f), DEFVAL(0.04f), DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("apply_paged_vector_tile", "tile_id"), &SDFVolumeNode3D::apply_paged_vector_tile);
    ClassDB::bind_method(D_METHOD("get_entity_flags"), &SDFVolumeNode3D::get_entity_flags);
    ClassDB::bind_method(D_METHOD("clear_entity_flags", "mask"), &SDFVolumeNode3D::clear_entity_flags);
    ClassDB::bind_method(D_METHOD("get_gpu_bridge"), &SDFVolumeNode3D::get_gpu_bridge);
    ClassDB::bind_method(D_METHOD("get_active_representation_name"), &SDFVolumeNode3D::get_active_representation_name);
}

void SDFVolumeNode3D::_notification(int p_what) {
    if (p_what == NOTIFICATION_READY) {
        _ensure_child_nodes();
        _connect_field_signals(sdf_field_);
        refresh_representation();
    } else if (p_what == NOTIFICATION_EXIT_TREE) {
        _disconnect_field_signals(sdf_field_);
        if (gpu_bridge_.is_valid()) {
            gpu_bridge_->release_gpu_resources();
        }
    }
}

void SDFVolumeNode3D::_connect_field_signals(const godot::Ref<SDFFieldResource> &p_field) {
    if (p_field.is_valid()) {
        const godot::Callable cb(this, "_on_sdf_field_changed");
        if (!p_field->is_connected("changed", cb)) {
            p_field->connect("changed", cb);
        }
    }
}

void SDFVolumeNode3D::_disconnect_field_signals(const godot::Ref<SDFFieldResource> &p_field) {
    if (p_field.is_valid()) {
        const godot::Callable cb(this, "_on_sdf_field_changed");
        if (p_field->is_connected("changed", cb)) {
            p_field->disconnect("changed", cb);
        }
    }
}

void SDFVolumeNode3D::_on_sdf_field_changed() {
    cached_baked_revision_ = -1;
    if (is_inside_tree()) {
        refresh_representation();
        update_gizmos();
    }
}

void SDFVolumeNode3D::_ensure_child_nodes() {
    if (!display_mesh_instance_) {
        display_mesh_instance_ = memnew(godot::MeshInstance3D);
        display_mesh_instance_->set_name("SDFDisplayMesh");
        add_child(display_mesh_instance_, false, godot::Node::INTERNAL_MODE_BACK);
    }
    if (!slice_preview_mesh_instance_) {
        slice_preview_mesh_instance_ = memnew(godot::MeshInstance3D);
        slice_preview_mesh_instance_->set_name("SDFSlicePreviewMesh");
        slice_preview_mesh_instance_->set_visible(false);
        add_child(slice_preview_mesh_instance_, false, godot::Node::INTERNAL_MODE_BACK);
    }
}

void SDFVolumeNode3D::_ensure_materials() {
    if (baked_mesh_material_.is_null()) {
        baked_mesh_material_.instantiate();
        baked_mesh_material_->set_albedo(godot::Color(0.80f, 0.76f, 0.70f, 1.0f));
        baked_mesh_material_->set_roughness(0.55f);
    }
    if (raymarch_material_.is_null()) {
        raymarch_material_.instantiate();
        godot::ResourceLoader *rl = godot::ResourceLoader::get_singleton();
        if (rl && rl->exists(kRaymarchShaderPath)) {
            godot::Ref<godot::Shader> sh = rl->load(kRaymarchShaderPath);
            if (sh.is_valid()) {
                raymarch_material_->set_shader(sh);
            }
        }
    }
    if (impostor_material_.is_null()) {
        if (impostor_atlas_.is_valid()) {
            impostor_material_ = impostor_atlas_->create_shader_material();
        } else {
            impostor_material_.instantiate();
            godot::ResourceLoader *rl = godot::ResourceLoader::get_singleton();
            if (rl && rl->exists(kImpostorShaderPath)) {
                godot::Ref<godot::Shader> sh = rl->load(kImpostorShaderPath);
                if (sh.is_valid()) {
                    impostor_material_->set_shader(sh);
                }
            }
        }
    }
    if (slice_preview_material_.is_null()) {
        slice_preview_material_.instantiate();
        godot::ResourceLoader *rl = godot::ResourceLoader::get_singleton();
        if (rl && rl->exists(kSliceShaderPath)) {
            godot::Ref<godot::Shader> sh = rl->load(kSliceShaderPath);
            if (sh.is_valid()) {
                slice_preview_material_->set_shader(sh);
            }
        }
    }
}

void SDFVolumeNode3D::_sync_slice_preview() {
    if (!slice_preview_mesh_instance_) {
        return;
    }
    const bool show = slice_preview_enabled_ && sdf_field_.is_valid() &&
        (sdf_field_->get_base_op_count() + sdf_field_->get_delta_op_count()) > 0;
    slice_preview_mesh_instance_->set_visible(show);
    if (!show || slice_preview_material_.is_null() || gpu_bridge_.is_null()) {
        return;
    }

    const godot::AABB bounds = sdf_field_->get_bounds_3d().grow(0.35f);
    const godot::Vector3 center = bounds.get_center();
    const godot::Vector3 sz = bounds.size;

    godot::Vector3 origin = center;
    godot::Vector3 axis_u(1.0f, 0.0f, 0.0f);
    godot::Vector3 axis_v(0.0f, 0.0f, 1.0f);
    godot::Vector2 quad_size(std::max(1.0f, sz.x), std::max(1.0f, sz.z));
    godot::Basis basis;

    if (slice_axis_ == SLICE_AXIS_X) {
        origin = godot::Vector3(slice_offset_, center.y, center.z);
        axis_u = godot::Vector3(0.0f, 0.0f, -1.0f);
        axis_v = godot::Vector3(0.0f, 1.0f, 0.0f);
        quad_size = godot::Vector2(std::max(1.0f, sz.z), std::max(1.0f, sz.y));
        basis = godot::Basis::from_euler(godot::Vector3(0.0f, static_cast<real_t>(1.5707963), 0.0f));
    } else if (slice_axis_ == SLICE_AXIS_Z) {
        origin = godot::Vector3(center.x, center.y, slice_offset_);
        axis_u = godot::Vector3(1.0f, 0.0f, 0.0f);
        axis_v = godot::Vector3(0.0f, 1.0f, 0.0f);
        quad_size = godot::Vector2(std::max(1.0f, sz.x), std::max(1.0f, sz.y));
        basis = godot::Basis();
    } else {
        origin = godot::Vector3(center.x, slice_offset_, center.z);
        axis_u = godot::Vector3(1.0f, 0.0f, 0.0f);
        axis_v = godot::Vector3(0.0f, 0.0f, -1.0f);
        quad_size = godot::Vector2(std::max(1.0f, sz.x), std::max(1.0f, sz.z));
        basis = godot::Basis::from_euler(godot::Vector3(static_cast<real_t>(-1.5707963), 0.0f, 0.0f));
    }

    godot::Ref<godot::QuadMesh> quad;
    quad.instantiate();
    quad->set_size(quad_size);
    slice_preview_mesh_instance_->set_mesh(quad);
    slice_preview_mesh_instance_->set_transform(godot::Transform3D(basis, origin));

    gpu_bridge_->bind_sdf_to_shader_material(slice_preview_material_, sdf_field_, weathering_profile_, palette_budget_, focus_tier_);
    slice_preview_material_->set_shader_parameter("slice_origin", origin);
    slice_preview_material_->set_shader_parameter("slice_axis_u", axis_u);
    slice_preview_material_->set_shader_parameter("slice_axis_v", axis_v);
    slice_preview_mesh_instance_->set_material_override(slice_preview_material_);
}

void SDFVolumeNode3D::_sync_baked_material_tint() {
    if (baked_mesh_material_.is_null()) {
        return;
    }
    godot::Color col(0.80f, 0.76f, 0.70f, 1.0f);
    if (theme_3d_.is_valid()) {
        godot::Ref<Style3DResource> st = theme_3d_->resolve_cascaded_style(static_cast<int>(core::SEMANTIC_ROLE_SURFACE_WALL));
        if (st.is_null()) {
            st = theme_3d_->resolve_cascaded_style(0);
        }
        if (st.is_valid()) {
            godot::Ref<godot::BaseMaterial3D> bm = st->get_material_override();
            if (bm.is_valid()) {
                col = bm->get_albedo();
                baked_mesh_material_->set_roughness(bm->get_roughness());
                baked_mesh_material_->set_metallic(bm->get_metallic());
            }
        }
    }
    if (palette_budget_.is_valid()) {
        col = palette_budget_->clamp_color(col, focus_tier_);
    }
    baked_mesh_material_->set_albedo(col);
}

void SDFVolumeNode3D::_sync_raymarch_material() {
    if (raymarch_material_.is_null() || sdf_field_.is_null() || gpu_bridge_.is_null()) {
        return;
    }
    gpu_bridge_->bind_sdf_to_shader_material(
        raymarch_material_,
        sdf_field_,
        weathering_profile_,
        palette_budget_,
        focus_tier_
    );
    if (theme_3d_.is_valid()) {
        gpu_bridge_->bind_theme_3d_to_shader_material(
            raymarch_material_,
            theme_3d_,
            palette_budget_,
            focus_tier_
        );
    }
}

void SDFVolumeNode3D::_sync_impostor_material() {
    if (impostor_atlas_.is_null()) {
        return;
    }
    if (impostor_material_.is_null()) {
        impostor_material_ = impostor_atlas_->create_shader_material();
    }
    if (impostor_material_.is_valid()) {
        impostor_material_->set_shader_parameter("albedo_atlas", impostor_atlas_->get_albedo_texture());
        impostor_material_->set_shader_parameter("normal_depth_atlas", impostor_atlas_->get_normal_depth_texture());
        impostor_material_->set_shader_parameter("impostor_radius", impostor_atlas_->get_bounding_radius());
        impostor_material_->set_shader_parameter("grid_dim", impostor_atlas_->get_grid_dim());
    }
}

void SDFVolumeNode3D::_apply_collider_shape(const godot::Ref<godot::Shape3D> &p_shape) {
    if (!collider_body_) {
        collider_body_ = memnew(godot::StaticBody3D);
        collider_body_->set_name("SDFStaticBody");
        add_child(collider_body_, false, godot::Node::INTERNAL_MODE_BACK);
    }
    if (!collider_shape_node_) {
        collider_shape_node_ = memnew(godot::CollisionShape3D);
        collider_shape_node_->set_name("SDFCollisionShape");
        collider_body_->add_child(collider_shape_node_, false, godot::Node::INTERNAL_MODE_BACK);
    }
    collider_shape_node_->set_shape(p_shape);
}

void SDFVolumeNode3D::set_sdf_field(const godot::Ref<SDFFieldResource> &p_field) {
    if (sdf_field_ == p_field) {
        return;
    }
    _disconnect_field_signals(sdf_field_);
    sdf_field_ = p_field;
    _connect_field_signals(sdf_field_);
    cached_baked_revision_ = -1;
    cached_baked_mesh_.unref();
    if (sdf_field_.is_null() || selected_layer_index_ >= sdf_field_->get_layer_count()) {
        selected_layer_index_ = -1;
    }
    refresh_representation();
    update_gizmos();
}

void SDFVolumeNode3D::set_impostor_atlas(const godot::Ref<OctahedralImpostorAtlas> &p_atlas) {
    impostor_atlas_ = p_atlas;
    impostor_material_.unref();
    refresh_representation();
}

void SDFVolumeNode3D::set_vector_tile_cache(const godot::Ref<PagedVectorTileCache> &p_cache) {
    vector_tile_cache_ = p_cache;
    refresh_representation();
}

void SDFVolumeNode3D::set_theme_3d(const godot::Ref<Theme3DResource> &p_theme) {
    theme_3d_ = p_theme;
    refresh_representation();
}

void SDFVolumeNode3D::set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette) {
    palette_budget_ = p_palette;
    refresh_representation();
}

void SDFVolumeNode3D::set_weathering_profile(const godot::Ref<SurfaceAccumulationProfile> &p_profile) {
    weathering_profile_ = p_profile;
    refresh_representation();
}

void SDFVolumeNode3D::set_render_mode(int p_mode) {
    render_mode_ = std::clamp<int>(p_mode, MODE_AUTO_TIER, MODE_IMPOSTOR);
    refresh_representation();
}

void SDFVolumeNode3D::set_active_render_tier(int p_tier) {
    active_render_tier_ = std::clamp(p_tier, 0, 3);
    refresh_representation();
}

void SDFVolumeNode3D::set_bake_resolution(int p_resolution) {
    bake_resolution_ = std::clamp(p_resolution, 8, 64);
    cached_baked_revision_ = -1;
}

void SDFVolumeNode3D::set_focus_tier(int p_focus_tier) {
    focus_tier_ = std::clamp(p_focus_tier, 0, 3);
    refresh_representation();
}

void SDFVolumeNode3D::set_auto_sync_collider(bool p_enable) {
    auto_sync_collider_ = p_enable;
}

void SDFVolumeNode3D::set_slice_preview_enabled(bool p_enabled) {
    slice_preview_enabled_ = p_enabled;
    _sync_slice_preview();
    update_gizmos();
}

void SDFVolumeNode3D::set_slice_axis(int p_axis) {
    slice_axis_ = std::clamp<int>(p_axis, SLICE_AXIS_Y, SLICE_AXIS_Z);
    _sync_slice_preview();
    update_gizmos();
}

void SDFVolumeNode3D::set_slice_offset(float p_offset) {
    slice_offset_ = p_offset;
    _sync_slice_preview();
    update_gizmos();
}

void SDFVolumeNode3D::set_selected_layer_index(int p_index) {
    const int max_idx = sdf_field_.is_valid() ? (sdf_field_->get_layer_count() - 1) : -1;
    const int clamped = (p_index < 0 || max_idx < 0) ? -1 : std::clamp(p_index, 0, max_idx);
    if (selected_layer_index_ == clamped) {
        return;
    }
    selected_layer_index_ = clamped;
    emit_signal("selected_layer_changed", selected_layer_index_);
    update_gizmos();
}

void SDFVolumeNode3D::refresh_representation() {
    _ensure_child_nodes();
    _ensure_materials();

    int effective_tier = active_render_tier_;
    if (render_mode_ == MODE_IMPOSTOR) {
        effective_tier = static_cast<int>(core::RenderTier::TIER_0_IMPOSTOR_HLOD);
    } else if (render_mode_ == MODE_BAKED_MESH) {
        effective_tier = (active_render_tier_ == static_cast<int>(core::RenderTier::TIER_2_HIGH_POLY_VECTOR_TILE))
            ? static_cast<int>(core::RenderTier::TIER_2_HIGH_POLY_VECTOR_TILE)
            : static_cast<int>(core::RenderTier::TIER_1_LOW_POLY);
    } else if (render_mode_ == MODE_LIVE_SDF) {
        effective_tier = static_cast<int>(core::RenderTier::TIER_3_LIVE_SDF_RAYMARCH);
    }

    if (effective_tier == static_cast<int>(core::RenderTier::TIER_0_IMPOSTOR_HLOD)) {
        godot::Ref<godot::QuadMesh> quad;
        quad.instantiate();
        const float r = impostor_atlas_.is_valid()
            ? std::max(0.25f, impostor_atlas_->get_bounding_radius() * 2.0f)
            : 2.0f;
        quad->set_size(godot::Vector2(r, r));
        _sync_impostor_material();
        display_mesh_instance_->set_mesh(quad);
        display_mesh_instance_->set_material_override(impostor_material_);
        display_mesh_instance_->set_position(godot::Vector3());
    } else if (effective_tier == static_cast<int>(core::RenderTier::TIER_3_LIVE_SDF_RAYMARCH)) {
        godot::Ref<godot::BoxMesh> box;
        box.instantiate();
        if (sdf_field_.is_valid()) {
            const godot::AABB bounds = sdf_field_->get_bounds_3d().grow(0.15f);
            box->set_size(bounds.size);
            display_mesh_instance_->set_position(bounds.get_center());
        } else {
            box->set_size(godot::Vector3(2.0f, 2.0f, 2.0f));
            display_mesh_instance_->set_position(godot::Vector3());
        }
        _sync_raymarch_material();
        display_mesh_instance_->set_mesh(box);
        display_mesh_instance_->set_material_override(raymarch_material_);
    } else {
        // Tier 1 (Baked Mesh) or Tier 2 (Baked Mesh + Paged Vector Tile)
        _sync_baked_material_tint();
        if (effective_tier == static_cast<int>(core::RenderTier::TIER_2_HIGH_POLY_VECTOR_TILE) &&
            vector_tile_cache_.is_valid()) {
            godot::Ref<godot::Texture2D> albedo_tex = vector_tile_cache_->get_albedo_atlas_texture();
            godot::Ref<godot::Texture2D> normal_tex = vector_tile_cache_->get_normal_atlas_texture();
            if (albedo_tex.is_valid()) {
                baked_mesh_material_->set_texture(godot::BaseMaterial3D::TEXTURE_ALBEDO, albedo_tex);
            }
            if (normal_tex.is_valid()) {
                baked_mesh_material_->set_feature(godot::BaseMaterial3D::FEATURE_NORMAL_MAPPING, true);
                baked_mesh_material_->set_texture(godot::BaseMaterial3D::TEXTURE_NORMAL, normal_tex);
            }
        }
        const int64_t cur_rev = sdf_field_.is_valid() ? static_cast<int64_t>(sdf_field_->get_revision()) : -1;
        if (sdf_field_.is_valid() && (cached_baked_mesh_.is_null() || cached_baked_revision_ != cur_rev)) {
            cached_baked_mesh_ = bake_array_mesh(bake_resolution_);
            cached_baked_revision_ = cur_rev;
        }
        display_mesh_instance_->set_mesh(cached_baked_mesh_);
        display_mesh_instance_->set_material_override(baked_mesh_material_);
        display_mesh_instance_->set_position(godot::Vector3());
    }

    _sync_slice_preview();
}

void SDFVolumeNode3D::transition_to_live_sdf() {
    active_render_tier_ = static_cast<int>(core::RenderTier::TIER_3_LIVE_SDF_RAYMARCH);
    render_mode_        = MODE_LIVE_SDF;
    refresh_representation();
}

void SDFVolumeNode3D::transition_to_baked_mesh() {
    active_render_tier_ = static_cast<int>(core::RenderTier::TIER_1_LOW_POLY);
    render_mode_        = MODE_BAKED_MESH;
    refresh_representation();
}

godot::Ref<godot::ArrayMesh> SDFVolumeNode3D::bake_array_mesh(int p_resolution) {
    if (sdf_field_.is_null()) {
        godot::Ref<godot::ArrayMesh> empty;
        empty.instantiate();
        return empty;
    }
    const int res = std::clamp(p_resolution, 4, 64);
    cached_baked_mesh_ = sdf_field_->bake_array_mesh(res);
    cached_baked_revision_ = static_cast<int64_t>(sdf_field_->get_revision());
    return cached_baked_mesh_;
}

godot::Ref<godot::Shape3D> SDFVolumeNode3D::bake_collision_shape(bool p_convex, int p_resolution) {
    godot::Ref<godot::ArrayMesh> mesh = bake_array_mesh(std::clamp(p_resolution, 4, 32));
    if (mesh.is_null() || mesh->get_surface_count() == 0) {
        return {};
    }
    const godot::Array arrays = mesh->surface_get_arrays(0);
    if (arrays.size() <= godot::Mesh::ARRAY_VERTEX) {
        return {};
    }
    const godot::PackedVector3Array verts = arrays[godot::Mesh::ARRAY_VERTEX];
    if (verts.is_empty()) {
        return {};
    }

    godot::Ref<godot::Shape3D> shape;
    if (p_convex) {
        godot::Ref<godot::ConvexPolygonShape3D> convex;
        convex.instantiate();
        convex->set_points(verts);
        shape = convex;
    } else {
        const godot::PackedVector3Array faces = mesh->get_faces();
        if (faces.is_empty() || (faces.size() % 3) != 0) {
            return {};
        }
        godot::Ref<godot::ConcavePolygonShape3D> concave;
        concave.instantiate();
        concave->set_faces(faces);
        shape = concave;
    }

    if (auto_sync_collider_) {
        _apply_collider_shape(shape);
    }
    entity_flags_ &= ~core::render_tier_flags::NEEDS_PHYSICS_REBAKE;
    return shape;
}

godot::Ref<OctahedralImpostorAtlas> SDFVolumeNode3D::bake_impostor_atlas(
    int p_grid_dim,
    int p_tile_size_px,
    bool p_hemisphere_only
) {
    if (sdf_field_.is_null()) {
        return {};
    }
    if (impostor_atlas_.is_null()) {
        impostor_atlas_.instantiate();
    }
    impostor_atlas_->bake_from_sdf_field(sdf_field_, p_grid_dim, p_tile_size_px, p_hemisphere_only);
    impostor_material_.unref();
    refresh_representation();
    return impostor_atlas_;
}

void SDFVolumeNode3D::carve_sphere(
    const godot::Vector3 &p_local_pos,
    float p_radius,
    float p_smooth_k,
    int p_style_slot
) {
    if (sdf_field_.is_null()) {
        return;
    }
    entity_flags_ |= (core::render_tier_flags::DIRTY_SDF_DELTA | core::render_tier_flags::NEEDS_PHYSICS_REBAKE);
    if (render_mode_ == MODE_AUTO_TIER) {
        active_render_tier_ = static_cast<int>(core::RenderTier::TIER_3_LIVE_SDF_RAYMARCH);
    }
    sdf_field_->append_delta_carve_sphere(p_local_pos, p_radius, p_smooth_k, p_style_slot);
}

void SDFVolumeNode3D::add_delta_sphere(
    const godot::Vector3 &p_local_pos,
    float p_radius,
    float p_smooth_k,
    int p_style_slot
) {
    if (sdf_field_.is_null()) {
        return;
    }
    entity_flags_ |= (core::render_tier_flags::DIRTY_SDF_DELTA | core::render_tier_flags::NEEDS_PHYSICS_REBAKE);
    if (render_mode_ == MODE_AUTO_TIER) {
        active_render_tier_ = static_cast<int>(core::RenderTier::TIER_3_LIVE_SDF_RAYMARCH);
    }
    sdf_field_->append_delta_union_sphere(p_local_pos, p_radius, p_smooth_k, p_style_slot);
}

bool SDFVolumeNode3D::apply_paged_vector_tile(int p_tile_id) {
    if (vector_tile_cache_.is_null()) {
        return false;
    }
    if (!vector_tile_cache_->request_tile(p_tile_id, false)) {
        return false;
    }
    vector_tile_cache_->step_dirty_rasterize(1);
    active_vector_tile_ = p_tile_id;
    active_render_tier_ = static_cast<int>(core::RenderTier::TIER_2_HIGH_POLY_VECTOR_TILE);
    refresh_representation();
    return true;
}

void SDFVolumeNode3D::clear_entity_flags(int p_mask) {
    entity_flags_ &= ~static_cast<uint32_t>(p_mask);
}

godot::String SDFVolumeNode3D::get_active_representation_name() const {
    int tier = active_render_tier_;
    if (render_mode_ == MODE_IMPOSTOR) {
        tier = static_cast<int>(core::RenderTier::TIER_0_IMPOSTOR_HLOD);
    } else if (render_mode_ == MODE_LIVE_SDF) {
        tier = static_cast<int>(core::RenderTier::TIER_3_LIVE_SDF_RAYMARCH);
    } else if (render_mode_ == MODE_BAKED_MESH && tier != static_cast<int>(core::RenderTier::TIER_2_HIGH_POLY_VECTOR_TILE)) {
        tier = static_cast<int>(core::RenderTier::TIER_1_LOW_POLY);
    }
    switch (tier) {
        case 0:  return "IMPOSTOR";
        case 1:  return "BAKED_MESH";
        case 2:  return "BAKED_MESH_VECTOR_TILE";
        case 3:  return "LIVE_SDF";
        default: return "UNKNOWN";
    }
}

} // namespace ideam::godot_ext
