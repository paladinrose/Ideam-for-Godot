#include "godot/lighting/lighting_dod.h"

#include "core/lighting/lighting_ops.h"

#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

LightingDOD::~LightingDOD() {
    release_gpu_resources();
}

void LightingDOD::clear() {
    release_gpu_resources();
    lights_.clear();
    modulators_.clear();
    results_.clear();
    gpu_lights_.clear();
    probes_.clear();
    telemetry_ = core::LightingBatchTelemetryPOD{};
    packed_gpu_light_count_ = 0u;
}

void LightingDOD::resize_lights(size_t p_count) {
    lights_.resize(p_count);
    results_.resize(p_count);
}

void LightingDOD::step_and_budget(float p_delta, const core::LightBudgetConfigPOD &p_config) {
    if (!modulators_.empty()) {
        (void)core::lighting::step_light_modulators_batch(modulators_.data(), modulators_.size(), p_delta);
    }

    if (results_.size() != lights_.size()) {
        results_.resize(lights_.size());
    }

    core::lighting::evaluate_light_importance_budget_batch(
        lights_.data(),
        lights_.size(),
        p_config,
        modulators_.data(),
        modulators_.size(),
        results_.data(),
        &telemetry_
    );

    telemetry_.probe_count = static_cast<uint32_t>(probes_.size());
    ++telemetry_.frame_counter;
    ++telemetry_.total_steps;
}

uint32_t LightingDOD::pack_gpu_lights(uint32_t p_max_lights) {
    const size_t cap = (p_max_lights > 0u) ? static_cast<size_t>(p_max_lights) : lights_.size();
    if (gpu_lights_.size() < cap) {
        gpu_lights_.resize(cap);
    }

    packed_gpu_light_count_ = core::lighting::pack_lights_std430_batch(
        lights_.data(),
        results_.empty() ? nullptr : results_.data(),
        lights_.size(),
        gpu_lights_.data(),
        cap
    );
    telemetry_.gpu_packed_light_count = packed_gpu_light_count_;
    return packed_gpu_light_count_;
}

bool LightingDOD::sync_gpu_light_ssbo() {
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    if (!rs) {
        return false;
    }
    godot::RenderingDevice *rd = rs->get_rendering_device();
    if (!rd) {
        return false;
    }

    if (packed_gpu_light_count_ == 0u) {
        return false;
    }

    const uint32_t needed_bytes = static_cast<uint32_t>(
        static_cast<size_t>(packed_gpu_light_count_) * sizeof(core::LightGpuStd430POD)
    );
    if (needed_bytes == 0u) {
        return false;
    }

    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(needed_bytes));
    std::memcpy(bytes.ptrw(), gpu_lights_.data(), needed_bytes);

    if (!gpu_ssbo_rid_.is_valid() || needed_bytes > gpu_ssbo_capacity_bytes_) {
        if (gpu_ssbo_rid_.is_valid()) {
            rd->free_rid(gpu_ssbo_rid_);
            gpu_ssbo_rid_ = godot::RID();
        }
        const uint32_t alloc_bytes = std::max<uint32_t>(needed_bytes, static_cast<uint32_t>(sizeof(core::LightGpuStd430POD) * 16u));
        godot::PackedByteArray alloc_buf;
        alloc_buf.resize(static_cast<int64_t>(alloc_bytes));
        std::memcpy(alloc_buf.ptrw(), bytes.ptr(), needed_bytes);
        gpu_ssbo_rid_ = rd->storage_buffer_create(alloc_bytes, alloc_buf);
        if (!gpu_ssbo_rid_.is_valid()) {
            gpu_ssbo_capacity_bytes_ = 0u;
            return false;
        }
        gpu_ssbo_capacity_bytes_ = alloc_bytes;
        return true;
    }

    rd->buffer_update(gpu_ssbo_rid_, 0u, needed_bytes, bytes);
    return true;
}

void LightingDOD::release_gpu_resources() noexcept {
    if (!gpu_ssbo_rid_.is_valid()) {
        gpu_ssbo_capacity_bytes_ = 0u;
        return;
    }
    if (godot::RenderingServer *rs = godot::RenderingServer::get_singleton()) {
        if (godot::RenderingDevice *rd = rs->get_rendering_device()) {
            rd->free_rid(gpu_ssbo_rid_);
        }
    }
    gpu_ssbo_rid_ = godot::RID();
    gpu_ssbo_capacity_bytes_ = 0u;
}

void LightingDOD::bake_sh_probes(const float p_ambient_rgb[3]) {
    core::lighting::project_lights_to_sh_probes_batch(
        lights_.data(),
        results_.empty() ? nullptr : results_.data(),
        lights_.size(),
        probes_.data(),
        probes_.size(),
        p_ambient_rgb
    );
    telemetry_.probe_count = static_cast<uint32_t>(probes_.size());
}

void LightingDOD::sample_sh_irradiance(
    const float *p_positions_xyz,
    const float *p_normals_xyz,
    size_t p_query_count,
    float *r_out_rgb3
) const {
    core::lighting::sample_sh_probes_irradiance_batch(
        probes_.data(),
        probes_.size(),
        p_positions_xyz,
        p_normals_xyz,
        p_query_count,
        r_out_rgb3
    );
}

void LightingDOD::record_rid_writes(uint32_t p_write_count) noexcept {
    telemetry_.dirty_rid_writes += p_write_count;
}

void LightingDOD::set_probe_count_telemetry(uint32_t p_probe_count) noexcept {
    telemetry_.probe_count = p_probe_count;
}

} // namespace ideam::godot_ext
