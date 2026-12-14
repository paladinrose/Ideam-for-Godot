#include "godot/lighting/light_probe_grid_3d.h"

#include "core/lighting/lighting_ops.h"
#include "godot/lighting/data_oriented_lighting.h"

#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

void LightProbeGrid3D::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_grid_extents", "extents"), &LightProbeGrid3D::set_grid_extents);
    ClassDB::bind_method(D_METHOD("get_grid_extents"), &LightProbeGrid3D::get_grid_extents);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "grid_extents"), "set_grid_extents", "get_grid_extents");

    ClassDB::bind_method(D_METHOD("set_grid_resolution", "resolution"), &LightProbeGrid3D::set_grid_resolution);
    ClassDB::bind_method(D_METHOD("get_grid_resolution"), &LightProbeGrid3D::get_grid_resolution);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3I, "grid_resolution"), "set_grid_resolution", "get_grid_resolution");

    ClassDB::bind_method(D_METHOD("set_probe_radius", "radius"), &LightProbeGrid3D::set_probe_radius);
    ClassDB::bind_method(D_METHOD("get_probe_radius"), &LightProbeGrid3D::get_probe_radius);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "probe_radius", PROPERTY_HINT_RANGE, "0.25,256.0,0.25,or_greater"), "set_probe_radius", "get_probe_radius");

    ClassDB::bind_method(D_METHOD("set_ambient_color", "color"), &LightProbeGrid3D::set_ambient_color);
    ClassDB::bind_method(D_METHOD("get_ambient_color"), &LightProbeGrid3D::get_ambient_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "ambient_color"), "set_ambient_color", "get_ambient_color");

    ClassDB::bind_method(D_METHOD("set_ambient_energy", "energy"), &LightProbeGrid3D::set_ambient_energy);
    ClassDB::bind_method(D_METHOD("get_ambient_energy"), &LightProbeGrid3D::get_ambient_energy);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "ambient_energy", PROPERTY_HINT_RANGE, "0.0,16.0,0.05,or_greater"), "set_ambient_energy", "get_ambient_energy");

    ClassDB::bind_method(D_METHOD("set_auto_rebuild_on_ready", "enabled"), &LightProbeGrid3D::set_auto_rebuild_on_ready);
    ClassDB::bind_method(D_METHOD("get_auto_rebuild_on_ready"), &LightProbeGrid3D::get_auto_rebuild_on_ready);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_rebuild_on_ready"), "set_auto_rebuild_on_ready", "get_auto_rebuild_on_ready");

    ClassDB::bind_method(D_METHOD("rebuild_grid"), &LightProbeGrid3D::rebuild_grid);
    ClassDB::bind_method(D_METHOD("get_probe_count"), &LightProbeGrid3D::get_probe_count);
    ClassDB::bind_method(D_METHOD("get_probe_world_position", "index"), &LightProbeGrid3D::get_probe_world_position);
    ClassDB::bind_method(D_METHOD("bake_from_lighting_coordinator", "coordinator"), &LightProbeGrid3D::bake_from_lighting_coordinator);
    ClassDB::bind_method(D_METHOD("bake_ambient_only"), &LightProbeGrid3D::bake_ambient_only);
    ClassDB::bind_method(D_METHOD("sample_irradiance", "world_pos", "normal"), &LightProbeGrid3D::sample_irradiance);
    ClassDB::bind_method(D_METHOD("sample_irradiance_batch", "positions", "normals"), &LightProbeGrid3D::sample_irradiance_batch);
    ClassDB::bind_method(D_METHOD("pack_sh_buffer"), &LightProbeGrid3D::pack_sh_buffer);

    ADD_SIGNAL(MethodInfo("probes_baked", PropertyInfo(Variant::INT, "probe_count")));
}

void LightProbeGrid3D::_ready() {
    is_ready_ = true;
    if (auto_rebuild_on_ready_) {
        rebuild_grid();
    }
}

void LightProbeGrid3D::_sync_probe_world_positions() {
    const int32_t rx = std::clamp(grid_resolution_.x, 1, 32);
    const int32_t ry = std::clamp(grid_resolution_.y, 1, 32);
    const int32_t rz = std::clamp(grid_resolution_.z, 1, 32);
    const size_t total = static_cast<size_t>(rx) * static_cast<size_t>(ry) * static_cast<size_t>(rz);

    if (probes_.size() != total) {
        probes_.assign(total, core::LightProbeSHPOD{});
    }

    const godot::Vector3 half = godot::Vector3(
        std::max(0.1f, grid_extents_.x) * 0.5f,
        std::max(0.1f, grid_extents_.y) * 0.5f,
        std::max(0.1f, grid_extents_.z) * 0.5f
    );
    const godot::Transform3D xf = is_inside_tree() ? get_global_transform() : get_transform();

    size_t idx = 0u;
    for (int32_t z = 0; z < rz; ++z) {
        const float tz = (rz > 1) ? (static_cast<float>(z) / static_cast<float>(rz - 1)) * 2.0f - 1.0f : 0.0f;
        for (int32_t y = 0; y < ry; ++y) {
            const float ty = (ry > 1) ? (static_cast<float>(y) / static_cast<float>(ry - 1)) * 2.0f - 1.0f : 0.0f;
            for (int32_t x = 0; x < rx; ++x) {
                const float tx = (rx > 1) ? (static_cast<float>(x) / static_cast<float>(rx - 1)) * 2.0f - 1.0f : 0.0f;
                const godot::Vector3 local_p(tx * half.x, ty * half.y, tz * half.z);
                const godot::Vector3 world_p = xf.xform(local_p);

                core::LightProbeSHPOD &pr = probes_[idx++];
                pr.position[0] = world_p.x;
                pr.position[1] = world_p.y;
                pr.position[2] = world_p.z;
                pr.radius      = std::max(0.25f, probe_radius_);
                pr.flags       = 1u;
            }
        }
    }
}

void LightProbeGrid3D::set_grid_extents(const godot::Vector3 &p_extents) {
    grid_extents_ = godot::Vector3(
        std::max(0.1f, p_extents.x),
        std::max(0.1f, p_extents.y),
        std::max(0.1f, p_extents.z)
    );
    if (is_ready_) {
        rebuild_grid();
    }
}

void LightProbeGrid3D::set_grid_resolution(const godot::Vector3i &p_res) {
    grid_resolution_ = godot::Vector3i(
        std::clamp(p_res.x, 1, 32),
        std::clamp(p_res.y, 1, 32),
        std::clamp(p_res.z, 1, 32)
    );
    if (is_ready_) {
        rebuild_grid();
    }
}

void LightProbeGrid3D::set_probe_radius(float p_radius) {
    probe_radius_ = std::max(0.25f, p_radius);
    for (auto &pr : probes_) {
        pr.radius = probe_radius_;
    }
}

void LightProbeGrid3D::set_ambient_color(const godot::Color &p_color) {
    ambient_color_ = p_color;
}

void LightProbeGrid3D::set_ambient_energy(float p_energy) {
    ambient_energy_ = std::max(0.0f, p_energy);
}

void LightProbeGrid3D::set_auto_rebuild_on_ready(bool p_enabled) {
    auto_rebuild_on_ready_ = p_enabled;
}

void LightProbeGrid3D::rebuild_grid() {
    _sync_probe_world_positions();
    bake_ambient_only();
}

godot::Vector3 LightProbeGrid3D::get_probe_world_position(int32_t p_index) const {
    if (p_index < 0 || static_cast<size_t>(p_index) >= probes_.size()) {
        return godot::Vector3();
    }
    const auto &pr = probes_[static_cast<size_t>(p_index)];
    return godot::Vector3(pr.position[0], pr.position[1], pr.position[2]);
}

bool LightProbeGrid3D::bake_from_lighting_coordinator(godot::Node *p_coordinator) {
    auto *coord = godot::Object::cast_to<DataOrientedLighting>(p_coordinator);
    if (!coord) {
        return false;
    }
    bake_from_dod(coord->get_dod());
    return true;
}

void LightProbeGrid3D::bake_from_dod(const LightingDOD &p_dod) {
    if (probes_.empty()) {
        _sync_probe_world_positions();
    }
    const float amb[3] = {
        ambient_color_.r * ambient_energy_,
        ambient_color_.g * ambient_energy_,
        ambient_color_.b * ambient_energy_
    };
    const auto &lights  = p_dod.lights();
    const auto &results = p_dod.results();
    core::lighting::project_lights_to_sh_probes_batch(
        lights.empty() ? nullptr : lights.data(),
        (results.size() == lights.size() && !results.empty()) ? results.data() : nullptr,
        lights.size(),
        probes_.data(),
        probes_.size(),
        amb
    );
    emit_signal("probes_baked", static_cast<int32_t>(probes_.size()));
}

void LightProbeGrid3D::bake_ambient_only() {
    if (probes_.empty()) {
        _sync_probe_world_positions();
    }
    const float amb[3] = {
        ambient_color_.r * ambient_energy_,
        ambient_color_.g * ambient_energy_,
        ambient_color_.b * ambient_energy_
    };
    core::lighting::project_lights_to_sh_probes_batch(
        nullptr,
        nullptr,
        0u,
        probes_.data(),
        probes_.size(),
        amb
    );
    emit_signal("probes_baked", static_cast<int32_t>(probes_.size()));
}

godot::Color LightProbeGrid3D::sample_irradiance(
    const godot::Vector3 &p_world_pos,
    const godot::Vector3 &p_normal
) const {
    if (probes_.empty()) {
        return ambient_color_ * ambient_energy_;
    }
    const float pos[3] = {p_world_pos.x, p_world_pos.y, p_world_pos.z};
    const float nrm[3] = {p_normal.x, p_normal.y, p_normal.z};
    float rgb[3] = {0.0f, 0.0f, 0.0f};
    core::lighting::sample_sh_probes_irradiance_batch(probes_.data(), probes_.size(), pos, nrm, 1u, rgb);
    return godot::Color(rgb[0], rgb[1], rgb[2], 1.0f);
}

godot::PackedColorArray LightProbeGrid3D::sample_irradiance_batch(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedVector3Array &p_normals
) const {
    const int64_t count = std::min<int64_t>(p_positions.size(), p_normals.size());
    godot::PackedColorArray out;
    if (count <= 0) {
        return out;
    }
    out.resize(count);
    if (probes_.empty()) {
        const godot::Color fallback = ambient_color_ * ambient_energy_;
        for (int64_t i = 0; i < count; ++i) {
            out.set(i, fallback);
        }
        return out;
    }

    std::vector<float> pos_xyz(static_cast<size_t>(count) * 3u);
    std::vector<float> nrm_xyz(static_cast<size_t>(count) * 3u);
    std::vector<float> rgb_out(static_cast<size_t>(count) * 3u);

    for (int64_t i = 0; i < count; ++i) {
        const godot::Vector3 p = p_positions[i];
        const godot::Vector3 n = p_normals[i];
        pos_xyz[static_cast<size_t>(i) * 3u + 0u] = p.x;
        pos_xyz[static_cast<size_t>(i) * 3u + 1u] = p.y;
        pos_xyz[static_cast<size_t>(i) * 3u + 2u] = p.z;
        nrm_xyz[static_cast<size_t>(i) * 3u + 0u] = n.x;
        nrm_xyz[static_cast<size_t>(i) * 3u + 1u] = n.y;
        nrm_xyz[static_cast<size_t>(i) * 3u + 2u] = n.z;
    }

    core::lighting::sample_sh_probes_irradiance_batch(
        probes_.data(),
        probes_.size(),
        pos_xyz.data(),
        nrm_xyz.data(),
        static_cast<size_t>(count),
        rgb_out.data()
    );

    for (int64_t i = 0; i < count; ++i) {
        out.set(i, godot::Color(
            rgb_out[static_cast<size_t>(i) * 3u + 0u],
            rgb_out[static_cast<size_t>(i) * 3u + 1u],
            rgb_out[static_cast<size_t>(i) * 3u + 2u],
            1.0f
        ));
    }
    return out;
}

godot::PackedFloat32Array LightProbeGrid3D::pack_sh_buffer() const {
    godot::PackedFloat32Array out;
    if (probes_.empty()) {
        return out;
    }
    out.resize(static_cast<int64_t>(probes_.size() * 27u));
    float *dst = out.ptrw();
    for (size_t i = 0u; i < probes_.size(); ++i) {
        const auto &pr = probes_[i];
        std::memcpy(dst + i * 27u + 0u, pr.sh_r, sizeof(float) * 9u);
        std::memcpy(dst + i * 27u + 9u, pr.sh_g, sizeof(float) * 9u);
        std::memcpy(dst + i * 27u + 18u, pr.sh_b, sizeof(float) * 9u);
    }
    return out;
}

} // namespace ideam::godot_ext
