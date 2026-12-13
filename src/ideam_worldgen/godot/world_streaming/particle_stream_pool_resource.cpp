#include "godot/world_streaming/particle_stream_pool_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

ParticleStreamPoolResource::ParticleStreamPoolResource() {
    _ensure_default_arrays();
}

void ParticleStreamPoolResource::_ensure_default_arrays() {
    if (tier_amount_ratios_.is_empty()) {
        tier_amount_ratios_.resize(4);
        tier_amount_ratios_.set(0, 1.0f);
        tier_amount_ratios_.set(1, 0.6f);
        tier_amount_ratios_.set(2, 0.3f);
        tier_amount_ratios_.set(3, 0.1f);
    }
    if (tier_max_distances_.is_empty()) {
        tier_max_distances_.resize(4);
        tier_max_distances_.set(0, 48.0f);
        tier_max_distances_.set(1, 96.0f);
        tier_max_distances_.set(2, 160.0f);
        tier_max_distances_.set(3, 256.0f);
    }
}

void ParticleStreamPoolResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_pool_name", "name"), &ParticleStreamPoolResource::set_pool_name);
    ClassDB::bind_method(D_METHOD("get_pool_name"), &ParticleStreamPoolResource::get_pool_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "pool_name"), "set_pool_name", "get_pool_name");

    ClassDB::bind_method(D_METHOD("set_process_material", "material"), &ParticleStreamPoolResource::set_process_material);
    ClassDB::bind_method(D_METHOD("get_process_material"), &ParticleStreamPoolResource::get_process_material);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "process_material", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_process_material", "get_process_material");

    ClassDB::bind_method(D_METHOD("set_lod_draw_pass_meshes", "meshes"), &ParticleStreamPoolResource::set_lod_draw_pass_meshes);
    ClassDB::bind_method(D_METHOD("get_lod_draw_pass_meshes"), &ParticleStreamPoolResource::get_lod_draw_pass_meshes);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "lod_draw_pass_meshes", PROPERTY_HINT_TYPE_STRING, "24/17:Mesh"), "set_lod_draw_pass_meshes", "get_lod_draw_pass_meshes");

    ClassDB::bind_method(D_METHOD("set_tier_amount_ratios", "ratios"), &ParticleStreamPoolResource::set_tier_amount_ratios);
    ClassDB::bind_method(D_METHOD("get_tier_amount_ratios"), &ParticleStreamPoolResource::get_tier_amount_ratios);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "tier_amount_ratios"), "set_tier_amount_ratios", "get_tier_amount_ratios");

    ClassDB::bind_method(D_METHOD("set_tier_max_distances", "distances"), &ParticleStreamPoolResource::set_tier_max_distances);
    ClassDB::bind_method(D_METHOD("get_tier_max_distances"), &ParticleStreamPoolResource::get_tier_max_distances);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "tier_max_distances"), "set_tier_max_distances", "get_tier_max_distances");

    ClassDB::bind_method(D_METHOD("set_prewarm_time", "seconds"), &ParticleStreamPoolResource::set_prewarm_time);
    ClassDB::bind_method(D_METHOD("get_prewarm_time"), &ParticleStreamPoolResource::get_prewarm_time);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "prewarm_time", PROPERTY_HINT_RANGE, "0.0,30.0,0.1"), "set_prewarm_time", "get_prewarm_time");

    ClassDB::bind_method(D_METHOD("set_max_active_emitters", "count"), &ParticleStreamPoolResource::set_max_active_emitters);
    ClassDB::bind_method(D_METHOD("get_max_active_emitters"), &ParticleStreamPoolResource::get_max_active_emitters);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_active_emitters", PROPERTY_HINT_RANGE, "1,4096,1"), "set_max_active_emitters", "get_max_active_emitters");

    ClassDB::bind_method(D_METHOD("set_particle_amount", "amount"), &ParticleStreamPoolResource::set_particle_amount);
    ClassDB::bind_method(D_METHOD("get_particle_amount"), &ParticleStreamPoolResource::get_particle_amount);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "particle_amount", PROPERTY_HINT_RANGE, "1,65536,1"), "set_particle_amount", "get_particle_amount");

    ClassDB::bind_method(D_METHOD("set_lifetime", "seconds"), &ParticleStreamPoolResource::set_lifetime);
    ClassDB::bind_method(D_METHOD("get_lifetime"), &ParticleStreamPoolResource::get_lifetime);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "lifetime", PROPERTY_HINT_RANGE, "0.05,60.0,0.05"), "set_lifetime", "get_lifetime");
}

void ParticleStreamPoolResource::set_pool_name(const godot::String &p_name) {
    pool_name_ = p_name;
    emit_changed();
}

void ParticleStreamPoolResource::set_process_material(const godot::Ref<godot::Material> &p_material) {
    process_material_ = p_material;
    emit_changed();
}

void ParticleStreamPoolResource::set_lod_draw_pass_meshes(const godot::TypedArray<godot::Mesh> &p_meshes) {
    lod_draw_pass_meshes_.clear();
    const int n = std::min<int>(p_meshes.size(), static_cast<int>(core::WS_MAX_RENDER_LODS));
    for (int i = 0; i < n; ++i) {
        lod_draw_pass_meshes_.push_back(p_meshes[i]);
    }
    emit_changed();
}

void ParticleStreamPoolResource::set_tier_amount_ratios(const godot::PackedFloat32Array &p_ratios) {
    tier_amount_ratios_ = p_ratios;
    _ensure_default_arrays();
    emit_changed();
}

void ParticleStreamPoolResource::set_tier_max_distances(const godot::PackedFloat32Array &p_distances) {
    tier_max_distances_ = p_distances;
    _ensure_default_arrays();
    emit_changed();
}

void ParticleStreamPoolResource::set_prewarm_time(float p_seconds) {
    prewarm_time_ = std::max(0.0f, p_seconds);
    emit_changed();
}

void ParticleStreamPoolResource::set_max_active_emitters(int p_count) {
    max_active_emitters_ = std::max(1, p_count);
    emit_changed();
}

void ParticleStreamPoolResource::set_particle_amount(int p_amount) {
    particle_amount_ = std::max(1, p_amount);
    emit_changed();
}

void ParticleStreamPoolResource::set_lifetime(float p_seconds) {
    lifetime_ = std::max(0.05f, p_seconds);
    emit_changed();
}

core::ParticlePoolPOD ParticleStreamPoolResource::to_pool_pod(uint16_t p_pool_id) const noexcept {
    core::ParticlePoolPOD pod{};
    pod.pool_id = p_pool_id;
    pod.prewarm_time = std::max(0.0f, prewarm_time_);
    pod.max_active_emitters = static_cast<uint32_t>(std::max(1, max_active_emitters_));
    pod.lod_count = static_cast<uint8_t>(std::clamp<int>(
        lod_draw_pass_meshes_.size(),
        1,
        static_cast<int>(core::WS_MAX_RENDER_LODS)
    ));

    for (int i = 0; i < static_cast<int>(core::WS_MAX_RENDER_LODS); ++i) {
        if (i < tier_amount_ratios_.size()) {
            pod.tier_amount_ratios[i] = std::clamp(tier_amount_ratios_[i], 0.0f, 1.0f);
        }
        if (i < tier_max_distances_.size()) {
            pod.tier_max_distances[i] = std::max(1.0f, tier_max_distances_[i]);
        }
    }
    return pod;
}

} // namespace ideam::godot_ext
