#include "godot/vfx/vfx_field_volume_3d.h"

#include "core/vfx/vfx_ops.h"
#include "godot/vfx/data_oriented_vfx.h"

#include <algorithm>

namespace ideam::godot_ext {

void VfxFieldVolume3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &VfxFieldVolume3D::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &VfxFieldVolume3D::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_auto_animate", "animate"), &VfxFieldVolume3D::set_auto_animate);
    ClassDB::bind_method(D_METHOD("get_auto_animate"), &VfxFieldVolume3D::get_auto_animate);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_animate"), "set_auto_animate", "get_auto_animate");

    ClassDB::bind_method(D_METHOD("set_field_kind", "kind"), &VfxFieldVolume3D::set_field_kind);
    ClassDB::bind_method(D_METHOD("get_field_kind"), &VfxFieldVolume3D::get_field_kind);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "field_kind", PROPERTY_HINT_ENUM, "Curl Noise:0,Vortex Swirl:1,Radial Attractor:2,Directional Wind:3"), "set_field_kind", "get_field_kind");

    ClassDB::bind_method(D_METHOD("set_grid_dimensions", "dimensions"), &VfxFieldVolume3D::set_grid_dimensions);
    ClassDB::bind_method(D_METHOD("get_grid_dimensions"), &VfxFieldVolume3D::get_grid_dimensions);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3I, "grid_dimensions"), "set_grid_dimensions", "get_grid_dimensions");

    ClassDB::bind_method(D_METHOD("set_voxel_size", "size"), &VfxFieldVolume3D::set_voxel_size);
    ClassDB::bind_method(D_METHOD("get_voxel_size"), &VfxFieldVolume3D::get_voxel_size);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "voxel_size"), "set_voxel_size", "get_voxel_size");

    ClassDB::bind_method(D_METHOD("set_noise_frequency", "frequency"), &VfxFieldVolume3D::set_noise_frequency);
    ClassDB::bind_method(D_METHOD("get_noise_frequency"), &VfxFieldVolume3D::get_noise_frequency);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "noise_frequency", PROPERTY_HINT_RANGE, "0.005,5.0,0.005,or_greater"), "set_noise_frequency", "get_noise_frequency");

    ClassDB::bind_method(D_METHOD("set_curl_amplitude", "amplitude"), &VfxFieldVolume3D::set_curl_amplitude);
    ClassDB::bind_method(D_METHOD("get_curl_amplitude"), &VfxFieldVolume3D::get_curl_amplitude);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "curl_amplitude"), "set_curl_amplitude", "get_curl_amplitude");

    ClassDB::bind_method(D_METHOD("set_time_scale", "scale"), &VfxFieldVolume3D::set_time_scale);
    ClassDB::bind_method(D_METHOD("get_time_scale"), &VfxFieldVolume3D::get_time_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "time_scale"), "set_time_scale", "get_time_scale");

    ClassDB::bind_method(D_METHOD("set_advection_strength", "strength"), &VfxFieldVolume3D::set_advection_strength);
    ClassDB::bind_method(D_METHOD("get_advection_strength"), &VfxFieldVolume3D::get_advection_strength);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "advection_strength"), "set_advection_strength", "get_advection_strength");

    ClassDB::bind_method(D_METHOD("set_density_decay", "decay"), &VfxFieldVolume3D::set_density_decay);
    ClassDB::bind_method(D_METHOD("get_density_decay"), &VfxFieldVolume3D::get_density_decay);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "density_decay", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_density_decay", "get_density_decay");

    ClassDB::bind_method(D_METHOD("rebuild_field", "delta"), &VfxFieldVolume3D::rebuild_field, DEFVAL(0.0f));
    ClassDB::bind_method(D_METHOD("sample_velocity", "world_pos"), &VfxFieldVolume3D::sample_velocity);
    ClassDB::bind_method(D_METHOD("splat_positions", "positions", "weight"), &VfxFieldVolume3D::splat_positions, DEFVAL(1.0f));
    ClassDB::bind_method(D_METHOD("clear_density"), &VfxFieldVolume3D::clear_density);
    ClassDB::bind_method(D_METHOD("get_voxel_count"), &VfxFieldVolume3D::get_voxel_count);

    BIND_ENUM_CONSTANT(FIELD_CURL_NOISE);
    BIND_ENUM_CONSTANT(FIELD_VORTEX_SWIRL);
    BIND_ENUM_CONSTANT(FIELD_RADIAL_ATTRACTOR);
    BIND_ENUM_CONSTANT(FIELD_DIRECTIONAL_WIND);
}

void VfxFieldVolume3D::_enter_tree() {
    if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
        coord->register_field_volume(this);
    }
    _update_process_flag();
}

void VfxFieldVolume3D::_exit_tree() {
    if (DataOrientedVFX *coord = DataOrientedVFX::get_active_coordinator()) {
        coord->unregister_field_volume(this);
    }
    coordinator_managed_ = false;
}

void VfxFieldVolume3D::_ready() {
    rebuild_field(0.0f);
    _update_process_flag();
}

void VfxFieldVolume3D::_process(double p_delta) {
    if (!enabled_ || coordinator_managed_ || (!auto_animate_ && !field_dirty_)) {
        return;
    }
    rebuild_field(static_cast<float>(p_delta));
}

void VfxFieldVolume3D::_update_process_flag() {
    if (!is_inside_tree()) {
        return;
    }
    set_process(enabled_ && !coordinator_managed_);
}

void VfxFieldVolume3D::set_enabled(bool p_enabled) {
    enabled_ = p_enabled;
    _update_process_flag();
}

void VfxFieldVolume3D::set_auto_animate(bool p_animate) { auto_animate_ = p_animate; }

void VfxFieldVolume3D::set_field_kind(int32_t p_kind) {
    field_kind_  = std::clamp<int32_t>(p_kind, 0, 3);
    field_dirty_ = true;
}

void VfxFieldVolume3D::set_grid_dimensions(const godot::Vector3i &p_dims) {
    grid_dimensions_ = godot::Vector3i(
        std::clamp<int32_t>(p_dims.x, 2, 64),
        std::clamp<int32_t>(p_dims.y, 2, 64),
        std::clamp<int32_t>(p_dims.z, 2, 64)
    );
    field_dirty_ = true;
}

void VfxFieldVolume3D::set_voxel_size(const godot::Vector3 &p_size) {
    voxel_size_ = godot::Vector3(
        std::max(0.01f, static_cast<float>(p_size.x)),
        std::max(0.01f, static_cast<float>(p_size.y)),
        std::max(0.01f, static_cast<float>(p_size.z))
    );
    field_dirty_ = true;
}

void VfxFieldVolume3D::set_noise_frequency(float p_freq) {
    noise_frequency_ = std::max(0.001f, p_freq);
    field_dirty_ = true;
}

void VfxFieldVolume3D::set_curl_amplitude(float p_amp) {
    curl_amplitude_ = p_amp;
    field_dirty_ = true;
}

void VfxFieldVolume3D::set_time_scale(float p_scale) { time_scale_ = p_scale; }
void VfxFieldVolume3D::set_advection_strength(float p_strength) { advection_strength_ = p_strength; }
void VfxFieldVolume3D::set_density_decay(float p_decay) { density_decay_ = std::clamp(p_decay, 0.0f, 1.0f); }

void VfxFieldVolume3D::set_coordinator_managed(bool p_managed) {
    coordinator_managed_ = p_managed;
    _update_process_flag();
}

int32_t VfxFieldVolume3D::get_voxel_count() const noexcept {
    return grid_dimensions_.x * grid_dimensions_.y * grid_dimensions_.z;
}

core::VfxFieldGridDescPOD VfxFieldVolume3D::build_grid_desc_pod() const {
    core::VfxFieldGridDescPOD desc{};
    const godot::Vector3 center = is_inside_tree() ? get_global_position() : get_position();
    const godot::Vector3 half_extent(
        static_cast<float>(grid_dimensions_.x - 1) * static_cast<float>(voxel_size_.x) * 0.5f,
        static_cast<float>(grid_dimensions_.y - 1) * static_cast<float>(voxel_size_.y) * 0.5f,
        static_cast<float>(grid_dimensions_.z - 1) * static_cast<float>(voxel_size_.z) * 0.5f
    );
    const godot::Vector3 org = center - half_extent;
    desc.origin[0]          = static_cast<float>(org.x);
    desc.origin[1]          = static_cast<float>(org.y);
    desc.origin[2]          = static_cast<float>(org.z);
    desc.voxel_size[0]      = static_cast<float>(voxel_size_.x);
    desc.voxel_size[1]      = static_cast<float>(voxel_size_.y);
    desc.voxel_size[2]      = static_cast<float>(voxel_size_.z);
    desc.cell_size          = static_cast<float>(voxel_size_.x);
    desc.noise_frequency    = noise_frequency_;
    desc.curl_amplitude     = curl_amplitude_;
    desc.time_offset        = time_accum_;
    desc.advection_strength = advection_strength_;
    desc.grid_decay         = density_decay_;
    desc.grid_x             = static_cast<uint16_t>(grid_dimensions_.x);
    desc.grid_y             = static_cast<uint16_t>(grid_dimensions_.y);
    desc.grid_z             = static_cast<uint16_t>(grid_dimensions_.z);
    desc.field_kind         = static_cast<uint8_t>(field_kind_);
    desc.flags              = enabled_
        ? static_cast<uint8_t>(core::vfx_field_flags::ENABLED | core::vfx_field_flags::PROCEDURAL_CURL | core::vfx_field_flags::DIVERGENCE_FREE)
        : 0u;
    return desc;
}

void VfxFieldVolume3D::rebuild_field(float p_delta) {
    if (auto_animate_ && p_delta > 0.0f) {
        time_accum_ += p_delta * time_scale_;
    }
    const core::VfxFieldGridDescPOD desc = build_grid_desc_pod();
    const size_t total = static_cast<size_t>(get_voxel_count());
    velocity_grid_xyz3_.resize(total * 3u);
    core::vfx::generate_curl_noise_field_batch(desc, nullptr, velocity_grid_xyz3_.data());
    field_dirty_ = false;
}

godot::Vector3 VfxFieldVolume3D::sample_velocity(const godot::Vector3 &p_world_pos) const {
    if (!enabled_ || velocity_grid_xyz3_.empty()) {
        return godot::Vector3();
    }
    const core::VfxFieldGridDescPOD desc = build_grid_desc_pod();
    const float pos[3] = {
        static_cast<float>(p_world_pos.x),
        static_cast<float>(p_world_pos.y),
        static_cast<float>(p_world_pos.z)
    };
    float out_v[3] = {0.0f, 0.0f, 0.0f};
    core::vfx::sample_vec3_grid_trilinear(velocity_grid_xyz3_.data(), desc, pos, out_v);
    return godot::Vector3(out_v[0], out_v[1], out_v[2]);
}

void VfxFieldVolume3D::splat_positions(const godot::PackedVector3Array &p_positions, float p_weight) {
    const core::VfxFieldGridDescPOD desc = build_grid_desc_pod();
    const size_t total = static_cast<size_t>(get_voxel_count());
    if (density_grid_.size() != total) {
        density_grid_.assign(total, 0.0f);
    }
    const int64_t n = p_positions.size();
    std::vector<float> flat;
    flat.resize(static_cast<size_t>(n) * 3u);
    for (int64_t i = 0; i < n; ++i) {
        const godot::Vector3 v = p_positions[i];
        flat[static_cast<size_t>(i) * 3u + 0u] = static_cast<float>(v.x);
        flat[static_cast<size_t>(i) * 3u + 1u] = static_cast<float>(v.y);
        flat[static_cast<size_t>(i) * 3u + 2u] = static_cast<float>(v.z);
    }
    core::vfx::splat_particles_to_density_grid_batch(desc, flat.data(), nullptr, static_cast<size_t>(n), p_weight, density_grid_.data());
}

void VfxFieldVolume3D::clear_density() {
    std::fill(density_grid_.begin(), density_grid_.end(), 0.0f);
}

} // namespace ideam::godot_ext
