#include "godot/vfx/vfx_particle_profile_resource.h"

#include <algorithm>

namespace ideam::godot_ext {

void VfxParticleProfileResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_emitter_shape", "shape"), &VfxParticleProfileResource::set_emitter_shape);
    ClassDB::bind_method(D_METHOD("get_emitter_shape"), &VfxParticleProfileResource::get_emitter_shape);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "emitter_shape", PROPERTY_HINT_ENUM, "Sphere Volume:0,Box Extents:1,Directional Cone:2"), "set_emitter_shape", "get_emitter_shape");

    ClassDB::bind_method(D_METHOD("set_integrator_order", "order"), &VfxParticleProfileResource::set_integrator_order);
    ClassDB::bind_method(D_METHOD("get_integrator_order"), &VfxParticleProfileResource::get_integrator_order);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "integrator_order", PROPERTY_HINT_ENUM, "Explicit Euler:0,Midpoint RK2:1,Classical RK4:2"), "set_integrator_order", "get_integrator_order");

    ClassDB::bind_method(D_METHOD("set_emitter_extents", "extents"), &VfxParticleProfileResource::set_emitter_extents);
    ClassDB::bind_method(D_METHOD("get_emitter_extents"), &VfxParticleProfileResource::get_emitter_extents);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "emitter_extents"), "set_emitter_extents", "get_emitter_extents");

    ClassDB::bind_method(D_METHOD("set_initial_velocity", "velocity"), &VfxParticleProfileResource::set_initial_velocity);
    ClassDB::bind_method(D_METHOD("get_initial_velocity"), &VfxParticleProfileResource::get_initial_velocity);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "initial_velocity"), "set_initial_velocity", "get_initial_velocity");

    ClassDB::bind_method(D_METHOD("set_velocity_spread", "spread"), &VfxParticleProfileResource::set_velocity_spread);
    ClassDB::bind_method(D_METHOD("get_velocity_spread"), &VfxParticleProfileResource::get_velocity_spread);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "velocity_spread", PROPERTY_HINT_RANGE, "0.0,50.0,0.05,or_greater"), "set_velocity_spread", "get_velocity_spread");

    ClassDB::bind_method(D_METHOD("set_gravity", "gravity"), &VfxParticleProfileResource::set_gravity);
    ClassDB::bind_method(D_METHOD("get_gravity"), &VfxParticleProfileResource::get_gravity);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "gravity"), "set_gravity", "get_gravity");

    ClassDB::bind_method(D_METHOD("set_drag", "drag"), &VfxParticleProfileResource::set_drag);
    ClassDB::bind_method(D_METHOD("get_drag"), &VfxParticleProfileResource::get_drag);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "drag", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_drag", "get_drag");

    ClassDB::bind_method(D_METHOD("set_base_lifetime", "lifetime"), &VfxParticleProfileResource::set_base_lifetime);
    ClassDB::bind_method(D_METHOD("get_base_lifetime"), &VfxParticleProfileResource::get_base_lifetime);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_lifetime", PROPERTY_HINT_RANGE, "0.01,60.0,0.01,or_greater"), "set_base_lifetime", "get_base_lifetime");

    ClassDB::bind_method(D_METHOD("set_lifetime_randomness", "randomness"), &VfxParticleProfileResource::set_lifetime_randomness);
    ClassDB::bind_method(D_METHOD("get_lifetime_randomness"), &VfxParticleProfileResource::get_lifetime_randomness);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "lifetime_randomness", PROPERTY_HINT_RANGE, "0.0,0.99,0.01"), "set_lifetime_randomness", "get_lifetime_randomness");

    ClassDB::bind_method(D_METHOD("set_spawn_rate", "rate"), &VfxParticleProfileResource::set_spawn_rate);
    ClassDB::bind_method(D_METHOD("get_spawn_rate"), &VfxParticleProfileResource::get_spawn_rate);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spawn_rate", PROPERTY_HINT_RANGE, "0.0,5000.0,0.5,or_greater"), "set_spawn_rate", "get_spawn_rate");

    ClassDB::bind_method(D_METHOD("set_burst_count", "count"), &VfxParticleProfileResource::set_burst_count);
    ClassDB::bind_method(D_METHOD("get_burst_count"), &VfxParticleProfileResource::get_burst_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "burst_count", PROPERTY_HINT_RANGE, "0,65535,1"), "set_burst_count", "get_burst_count");

    ADD_GROUP("Curves", "");
    ClassDB::bind_method(D_METHOD("set_scale_birth", "scale"), &VfxParticleProfileResource::set_scale_birth);
    ClassDB::bind_method(D_METHOD("get_scale_birth"), &VfxParticleProfileResource::get_scale_birth);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scale_birth", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_scale_birth", "get_scale_birth");

    ClassDB::bind_method(D_METHOD("set_scale_peak", "scale"), &VfxParticleProfileResource::set_scale_peak);
    ClassDB::bind_method(D_METHOD("get_scale_peak"), &VfxParticleProfileResource::get_scale_peak);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scale_peak", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_scale_peak", "get_scale_peak");

    ClassDB::bind_method(D_METHOD("set_scale_death", "scale"), &VfxParticleProfileResource::set_scale_death);
    ClassDB::bind_method(D_METHOD("get_scale_death"), &VfxParticleProfileResource::get_scale_death);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scale_death", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"), "set_scale_death", "get_scale_death");

    ClassDB::bind_method(D_METHOD("set_peak_normalized_time", "time"), &VfxParticleProfileResource::set_peak_normalized_time);
    ClassDB::bind_method(D_METHOD("get_peak_normalized_time"), &VfxParticleProfileResource::get_peak_normalized_time);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "peak_normalized_time", PROPERTY_HINT_RANGE, "0.01,0.99,0.01"), "set_peak_normalized_time", "get_peak_normalized_time");

    ClassDB::bind_method(D_METHOD("set_color_birth", "color"), &VfxParticleProfileResource::set_color_birth);
    ClassDB::bind_method(D_METHOD("get_color_birth"), &VfxParticleProfileResource::get_color_birth);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_birth"), "set_color_birth", "get_color_birth");

    ClassDB::bind_method(D_METHOD("set_color_death", "color"), &VfxParticleProfileResource::set_color_death);
    ClassDB::bind_method(D_METHOD("get_color_death"), &VfxParticleProfileResource::get_color_death);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_death"), "set_color_death", "get_color_death");

    ClassDB::bind_method(D_METHOD("set_seed_offset", "seed"), &VfxParticleProfileResource::set_seed_offset);
    ClassDB::bind_method(D_METHOD("get_seed_offset"), &VfxParticleProfileResource::get_seed_offset);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "seed_offset"), "set_seed_offset", "get_seed_offset");

    ClassDB::bind_static_method("VfxParticleProfileResource", D_METHOD("create_fire_sparks_preset"), &VfxParticleProfileResource::create_fire_sparks_preset);
    ClassDB::bind_static_method("VfxParticleProfileResource", D_METHOD("create_smoke_plume_preset"), &VfxParticleProfileResource::create_smoke_plume_preset);
    ClassDB::bind_static_method("VfxParticleProfileResource", D_METHOD("create_magic_vortex_preset"), &VfxParticleProfileResource::create_magic_vortex_preset);

    BIND_ENUM_CONSTANT(SHAPE_SPHERE_VOLUME);
    BIND_ENUM_CONSTANT(SHAPE_BOX_EXTENTS);
    BIND_ENUM_CONSTANT(SHAPE_DIRECTIONAL_CONE);

    BIND_ENUM_CONSTANT(INTEGRATOR_EULER);
    BIND_ENUM_CONSTANT(INTEGRATOR_RK2);
    BIND_ENUM_CONSTANT(INTEGRATOR_RK4);
}

void VfxParticleProfileResource::set_emitter_shape(int32_t p_shape) {
    emitter_shape_ = std::clamp<int32_t>(p_shape, 0, 2);
    emit_changed();
}

void VfxParticleProfileResource::set_integrator_order(int32_t p_order) {
    integrator_order_ = std::clamp<int32_t>(p_order, 0, 2);
    emit_changed();
}

void VfxParticleProfileResource::set_emitter_extents(const godot::Vector3 &p_extents) {
    emitter_extents_ = p_extents;
    emit_changed();
}

void VfxParticleProfileResource::set_initial_velocity(const godot::Vector3 &p_vel) {
    initial_velocity_ = p_vel;
    emit_changed();
}

void VfxParticleProfileResource::set_velocity_spread(float p_spread) {
    velocity_spread_ = std::max(0.0f, p_spread);
    emit_changed();
}

void VfxParticleProfileResource::set_gravity(const godot::Vector3 &p_gravity) {
    gravity_ = p_gravity;
    emit_changed();
}

void VfxParticleProfileResource::set_drag(float p_drag) {
    drag_ = std::max(0.0f, p_drag);
    emit_changed();
}

void VfxParticleProfileResource::set_base_lifetime(float p_life) {
    base_lifetime_ = std::max(0.01f, p_life);
    emit_changed();
}

void VfxParticleProfileResource::set_lifetime_randomness(float p_rand) {
    lifetime_randomness_ = std::clamp(p_rand, 0.0f, 0.99f);
    emit_changed();
}

void VfxParticleProfileResource::set_spawn_rate(float p_rate) {
    spawn_rate_ = std::max(0.0f, p_rate);
    emit_changed();
}

void VfxParticleProfileResource::set_burst_count(int32_t p_count) {
    burst_count_ = std::clamp<int32_t>(p_count, 0, 65535);
    emit_changed();
}

void VfxParticleProfileResource::set_scale_birth(float p_scale) {
    scale_birth_ = std::max(0.0f, p_scale);
    emit_changed();
}

void VfxParticleProfileResource::set_scale_peak(float p_scale) {
    scale_peak_ = std::max(0.0f, p_scale);
    emit_changed();
}

void VfxParticleProfileResource::set_scale_death(float p_scale) {
    scale_death_ = std::max(0.0f, p_scale);
    emit_changed();
}

void VfxParticleProfileResource::set_peak_normalized_time(float p_time) {
    peak_normalized_time_ = std::clamp(p_time, 0.01f, 0.99f);
    emit_changed();
}

void VfxParticleProfileResource::set_color_birth(const godot::Color &p_color) {
    color_birth_ = p_color;
    emit_changed();
}

void VfxParticleProfileResource::set_color_death(const godot::Color &p_color) {
    color_death_ = p_color;
    emit_changed();
}

void VfxParticleProfileResource::set_seed_offset(uint32_t p_seed) {
    seed_offset_ = p_seed;
    emit_changed();
}

core::VfxEmitterConfigPOD VfxParticleProfileResource::to_config_pod(
    const godot::Vector3 &p_origin,
    uint32_t p_flags
) const noexcept {
    core::VfxEmitterConfigPOD cfg{};
    cfg.origin[0] = static_cast<float>(p_origin.x);
    cfg.origin[1] = static_cast<float>(p_origin.y);
    cfg.origin[2] = static_cast<float>(p_origin.z);
    cfg.extents[0] = static_cast<float>(emitter_extents_.x);
    cfg.extents[1] = static_cast<float>(emitter_extents_.y);
    cfg.extents[2] = static_cast<float>(emitter_extents_.z);
    cfg.initial_velocity[0] = static_cast<float>(initial_velocity_.x);
    cfg.initial_velocity[1] = static_cast<float>(initial_velocity_.y);
    cfg.initial_velocity[2] = static_cast<float>(initial_velocity_.z);
    cfg.velocity_spread     = velocity_spread_;
    cfg.gravity[0] = static_cast<float>(gravity_.x);
    cfg.gravity[1] = static_cast<float>(gravity_.y);
    cfg.gravity[2] = static_cast<float>(gravity_.z);
    cfg.drag                = drag_;
    cfg.base_lifetime       = base_lifetime_;
    cfg.lifetime_randomness = lifetime_randomness_;
    cfg.color_birth[0] = color_birth_.r; cfg.color_birth[1] = color_birth_.g;
    cfg.color_birth[2] = color_birth_.b; cfg.color_birth[3] = color_birth_.a;
    cfg.color_death[0] = color_death_.r; cfg.color_death[1] = color_death_.g;
    cfg.color_death[2] = color_death_.b; cfg.color_death[3] = color_death_.a;
    cfg.scale_birth         = scale_birth_;
    cfg.scale_peak          = scale_peak_;
    cfg.scale_death         = scale_death_;
    cfg.peak_time           = peak_normalized_time_;
    cfg.spawn_rate          = spawn_rate_;
    cfg.burst_count         = static_cast<uint16_t>(std::clamp<int32_t>(burst_count_, 0, 65535));
    cfg.shape               = static_cast<uint8_t>(emitter_shape_);
    cfg.integrator_order    = static_cast<uint8_t>(integrator_order_);
    cfg.seed_lo             = seed_offset_;
    cfg.flags               = p_flags;
    return cfg;
}

godot::Ref<VfxParticleProfileResource> VfxParticleProfileResource::create_fire_sparks_preset() {
    godot::Ref<VfxParticleProfileResource> r;
    r.instantiate();
    r->set_emitter_shape(SHAPE_DIRECTIONAL_CONE);
    r->set_emitter_extents(godot::Vector3(0.25f, 0.1f, 0.25f));
    r->set_initial_velocity(godot::Vector3(0.0f, 6.5f, 0.0f));
    r->set_velocity_spread(2.2f);
    r->set_gravity(godot::Vector3(0.0f, -6.0f, 0.0f));
    r->set_drag(0.15f);
    r->set_base_lifetime(1.1f);
    r->set_spawn_rate(80.0f);
    r->set_burst_count(32);
    r->set_scale_birth(0.12f);
    r->set_scale_peak(0.18f);
    r->set_scale_death(0.0f);
    r->set_color_birth(godot::Color(1.0f, 0.85f, 0.35f, 1.0f));
    r->set_color_death(godot::Color(0.95f, 0.18f, 0.02f, 0.0f));
    return r;
}

godot::Ref<VfxParticleProfileResource> VfxParticleProfileResource::create_smoke_plume_preset() {
    godot::Ref<VfxParticleProfileResource> r;
    r.instantiate();
    r->set_emitter_shape(SHAPE_SPHERE_VOLUME);
    r->set_emitter_extents(godot::Vector3(0.6f, 0.3f, 0.6f));
    r->set_initial_velocity(godot::Vector3(0.0f, 2.2f, 0.0f));
    r->set_velocity_spread(0.75f);
    r->set_gravity(godot::Vector3(0.0f, 0.8f, 0.0f));
    r->set_drag(0.6f);
    r->set_base_lifetime(3.5f);
    r->set_spawn_rate(24.0f);
    r->set_burst_count(12);
    r->set_scale_birth(0.35f);
    r->set_scale_peak(1.4f);
    r->set_scale_death(2.0f);
    r->set_peak_normalized_time(0.55f);
    r->set_color_birth(godot::Color(0.42f, 0.42f, 0.45f, 0.75f));
    r->set_color_death(godot::Color(0.2f, 0.2f, 0.22f, 0.0f));
    return r;
}

godot::Ref<VfxParticleProfileResource> VfxParticleProfileResource::create_magic_vortex_preset() {
    godot::Ref<VfxParticleProfileResource> r;
    r.instantiate();
    r->set_emitter_shape(SHAPE_SPHERE_VOLUME);
    r->set_integrator_order(INTEGRATOR_RK4);
    r->set_emitter_extents(godot::Vector3(1.2f, 0.4f, 1.2f));
    r->set_initial_velocity(godot::Vector3(0.0f, 1.5f, 0.0f));
    r->set_velocity_spread(1.5f);
    r->set_gravity(godot::Vector3(0.0f, 0.2f, 0.0f));
    r->set_drag(0.35f);
    r->set_base_lifetime(2.4f);
    r->set_spawn_rate(96.0f);
    r->set_burst_count(48);
    r->set_scale_birth(0.08f);
    r->set_scale_peak(0.28f);
    r->set_scale_death(0.0f);
    r->set_color_birth(godot::Color(0.35f, 0.85f, 1.0f, 1.0f));
    r->set_color_death(godot::Color(0.65f, 0.25f, 1.0f, 0.0f));
    return r;
}

} // namespace ideam::godot_ext
