#include "godot/world_streaming/instance_pool_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

void InstancePoolResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_pool_name", "name"), &InstancePoolResource::set_pool_name);
    ClassDB::bind_method(D_METHOD("get_pool_name"), &InstancePoolResource::get_pool_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "pool_name"), "set_pool_name", "get_pool_name");

    ClassDB::bind_method(D_METHOD("set_lod_meshes", "meshes"), &InstancePoolResource::set_lod_meshes);
    ClassDB::bind_method(D_METHOD("get_lod_meshes"), &InstancePoolResource::get_lod_meshes);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "lod_meshes", PROPERTY_HINT_TYPE_STRING, "24/17:Mesh"), "set_lod_meshes", "get_lod_meshes");

    ClassDB::bind_method(D_METHOD("set_hlod_proxy_mesh", "mesh"), &InstancePoolResource::set_hlod_proxy_mesh);
    ClassDB::bind_method(D_METHOD("get_hlod_proxy_mesh"), &InstancePoolResource::get_hlod_proxy_mesh);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "hlod_proxy_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_hlod_proxy_mesh", "get_hlod_proxy_mesh");

    ClassDB::bind_method(D_METHOD("set_material_override", "material"), &InstancePoolResource::set_material_override);
    ClassDB::bind_method(D_METHOD("get_material_override"), &InstancePoolResource::get_material_override);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "material_override", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_material_override", "get_material_override");

    ClassDB::bind_method(D_METHOD("set_cast_shadows", "mode"), &InstancePoolResource::set_cast_shadows);
    ClassDB::bind_method(D_METHOD("get_cast_shadows"), &InstancePoolResource::get_cast_shadows);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "cast_shadows", PROPERTY_HINT_ENUM, "Off,On,DoubleSided,ShadowsOnly"), "set_cast_shadows", "get_cast_shadows");

    ClassDB::bind_method(D_METHOD("set_visibility_range_end", "end"), &InstancePoolResource::set_visibility_range_end);
    ClassDB::bind_method(D_METHOD("get_visibility_range_end"), &InstancePoolResource::get_visibility_range_end);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "visibility_range_end", PROPERTY_HINT_RANGE, "0.0,16384.0,1.0"), "set_visibility_range_end", "get_visibility_range_end");

    ClassDB::bind_method(D_METHOD("set_cull_margin", "margin"), &InstancePoolResource::set_cull_margin);
    ClassDB::bind_method(D_METHOD("get_cull_margin"), &InstancePoolResource::get_cull_margin);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cull_margin", PROPERTY_HINT_RANGE, "0.0,256.0,0.25"), "set_cull_margin", "get_cull_margin");

    ClassDB::bind_method(D_METHOD("set_capacity", "capacity"), &InstancePoolResource::set_capacity);
    ClassDB::bind_method(D_METHOD("get_capacity"), &InstancePoolResource::get_capacity);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "capacity", PROPERTY_HINT_RANGE, "1,65536,1"), "set_capacity", "get_capacity");
}

void InstancePoolResource::set_pool_name(const godot::String &p_name) {
    pool_name_ = p_name;
    emit_changed();
}

void InstancePoolResource::set_lod_meshes(const godot::TypedArray<godot::Mesh> &p_meshes) {
    lod_meshes_.clear();
    const int n = std::min<int>(p_meshes.size(), static_cast<int>(core::WS_MAX_RENDER_LODS));
    for (int i = 0; i < n; ++i) {
        lod_meshes_.push_back(p_meshes[i]);
    }
    emit_changed();
}

void InstancePoolResource::set_hlod_proxy_mesh(const godot::Ref<godot::Mesh> &p_mesh) {
    hlod_proxy_mesh_ = p_mesh;
    emit_changed();
}

void InstancePoolResource::set_material_override(const godot::Ref<godot::Material> &p_material) {
    material_override_ = p_material;
    emit_changed();
}

void InstancePoolResource::set_cast_shadows(int p_mode) {
    cast_shadows_ = std::clamp(p_mode, 0, 3);
    emit_changed();
}

void InstancePoolResource::set_visibility_range_end(float p_end) {
    visibility_range_end_ = std::max(0.0f, p_end);
    emit_changed();
}

void InstancePoolResource::set_cull_margin(float p_margin) {
    cull_margin_ = std::max(0.0f, p_margin);
    emit_changed();
}

void InstancePoolResource::set_capacity(int p_capacity) {
    capacity_ = std::max(1, p_capacity);
    emit_changed();
}

core::InstancePoolPOD InstancePoolResource::to_pool_pod(uint16_t p_pool_id) const noexcept {
    core::InstancePoolPOD pod{};
    pod.pool_id        = p_pool_id;
    pod.capacity       = static_cast<uint32_t>(std::max(1, capacity_));
    pod.lod_count      = static_cast<uint8_t>(std::clamp<int>(lod_meshes_.size(), 1, static_cast<int>(core::WS_MAX_RENDER_LODS)));
    pod.cull_margin    = std::max(0.0f, cull_margin_);
    pod.visibility_end = std::max(0.0f, visibility_range_end_);
    pod.flags          = hlod_proxy_mesh_.is_valid() ? 1u : 0u;
    return pod;
}

} // namespace ideam::godot_ext
