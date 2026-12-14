#include "godot/navigation/navigation_influence_map_resource.h"

#include "core/navigation/navigation_ops.h"
#include "core/navigation/navigation_task_helpers.h"

#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <cstring>
#include <thread>

namespace ideam::godot_ext {

namespace nav_detail = ideam::core::navigation::detail;

void NavigationInfluenceMapResource::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_origin", "origin"), &NavigationInfluenceMapResource::set_origin);
    godot::ClassDB::bind_method(godot::D_METHOD("get_origin"), &NavigationInfluenceMapResource::get_origin);
    godot::ClassDB::bind_method(godot::D_METHOD("set_cell_size", "cell_size"), &NavigationInfluenceMapResource::set_cell_size);
    godot::ClassDB::bind_method(godot::D_METHOD("get_cell_size"), &NavigationInfluenceMapResource::get_cell_size);
    godot::ClassDB::bind_method(godot::D_METHOD("set_width", "width"), &NavigationInfluenceMapResource::set_width);
    godot::ClassDB::bind_method(godot::D_METHOD("get_width"), &NavigationInfluenceMapResource::get_width);
    godot::ClassDB::bind_method(godot::D_METHOD("set_height", "height"), &NavigationInfluenceMapResource::set_height);
    godot::ClassDB::bind_method(godot::D_METHOD("get_height"), &NavigationInfluenceMapResource::get_height);
    godot::ClassDB::bind_method(godot::D_METHOD("set_space_mode", "mode"), &NavigationInfluenceMapResource::set_space_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_space_mode"), &NavigationInfluenceMapResource::get_space_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_decay_rate", "rate"), &NavigationInfluenceMapResource::set_decay_rate);
    godot::ClassDB::bind_method(godot::D_METHOD("get_decay_rate"), &NavigationInfluenceMapResource::get_decay_rate);
    godot::ClassDB::bind_method(godot::D_METHOD("set_diffusion_rate", "rate"), &NavigationInfluenceMapResource::set_diffusion_rate);
    godot::ClassDB::bind_method(godot::D_METHOD("get_diffusion_rate"), &NavigationInfluenceMapResource::get_diffusion_rate);
    godot::ClassDB::bind_method(godot::D_METHOD("set_decay_mode", "mode"), &NavigationInfluenceMapResource::set_decay_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_decay_mode"), &NavigationInfluenceMapResource::get_decay_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_min_value", "val"), &NavigationInfluenceMapResource::set_min_value);
    godot::ClassDB::bind_method(godot::D_METHOD("get_min_value"), &NavigationInfluenceMapResource::get_min_value);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_value", "val"), &NavigationInfluenceMapResource::set_max_value);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_value"), &NavigationInfluenceMapResource::get_max_value);
    godot::ClassDB::bind_method(godot::D_METHOD("set_parallel_execution", "enabled"), &NavigationInfluenceMapResource::set_parallel_execution);
    godot::ClassDB::bind_method(godot::D_METHOD("get_parallel_execution"), &NavigationInfluenceMapResource::get_parallel_execution);

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::VECTOR3, "origin"), "set_origin", "get_origin");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "cell_size", godot::PROPERTY_HINT_RANGE, "0.05,100.0,0.05"), "set_cell_size", "get_cell_size");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "width", godot::PROPERTY_HINT_RANGE, "0,4096,1"), "set_width", "get_width");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "height", godot::PROPERTY_HINT_RANGE, "0,4096,1"), "set_height", "get_height");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "space_mode", godot::PROPERTY_HINT_ENUM, "3D XZ Plane,2D XY Plane,3D Full"), "set_space_mode", "get_space_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "decay_rate", godot::PROPERTY_HINT_RANGE, "0.0,20.0,0.01"), "set_decay_rate", "get_decay_rate");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "diffusion_rate", godot::PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_diffusion_rate", "get_diffusion_rate");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "decay_mode", godot::PROPERTY_HINT_ENUM, "Exponential,Linear"), "set_decay_mode", "get_decay_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "min_value"), "set_min_value", "get_min_value");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "max_value"), "set_max_value", "get_max_value");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "parallel_execution"), "set_parallel_execution", "get_parallel_execution");

    godot::ClassDB::bind_method(godot::D_METHOD("resize", "width", "height", "initial_value"), &NavigationInfluenceMapResource::resize, DEFVAL(0.0f));
    godot::ClassDB::bind_method(godot::D_METHOD("clear", "value"), &NavigationInfluenceMapResource::clear, DEFVAL(0.0f));
    godot::ClassDB::bind_method(godot::D_METHOD("stamp_point", "world_pos", "radius", "magnitude", "falloff_power"), &NavigationInfluenceMapResource::stamp_point, DEFVAL(1.0f));
    godot::ClassDB::bind_method(godot::D_METHOD("stamp_batch", "positions", "radii", "magnitudes", "falloff_power"), &NavigationInfluenceMapResource::stamp_batch, DEFVAL(1.0f));
    godot::ClassDB::bind_method(godot::D_METHOD("step_diffusion_decay", "dt"), &NavigationInfluenceMapResource::step_diffusion_decay);
    godot::ClassDB::bind_method(godot::D_METHOD("sample_value", "world_pos"), &NavigationInfluenceMapResource::sample_value);
    godot::ClassDB::bind_method(godot::D_METHOD("sample_gradient", "world_pos"), &NavigationInfluenceMapResource::sample_gradient);
    godot::ClassDB::bind_method(godot::D_METHOD("combine_with", "other", "self_weight", "other_weight"), &NavigationInfluenceMapResource::combine_with, DEFVAL(1.0f), DEFVAL(1.0f));
    godot::ClassDB::bind_method(godot::D_METHOD("set_values", "values"), &NavigationInfluenceMapResource::set_values);
    godot::ClassDB::bind_method(godot::D_METHOD("get_values"), &NavigationInfluenceMapResource::get_values);
    godot::ClassDB::bind_method(godot::D_METHOD("_dispatch_diffuse_chunk", "chunk_index"), &NavigationInfluenceMapResource::_dispatch_diffuse_chunk);
}

void NavigationInfluenceMapResource::set_origin(const godot::Vector3 &p_origin) {
    desc_.origin = nav_detail::to_glm_vec3(p_origin);
}

godot::Vector3 NavigationInfluenceMapResource::get_origin() const {
    return nav_detail::to_gd_vec3(desc_.origin);
}

void NavigationInfluenceMapResource::set_cell_size(float p_cell_size) {
    desc_.cell_size = std::max(0.05f, p_cell_size);
}

void NavigationInfluenceMapResource::set_width(int p_width) {
    const int clamped = std::max(0, p_width);
    if (clamped != desc_.width) {
        resize(clamped, desc_.height, 0.0f);
    }
}

void NavigationInfluenceMapResource::set_height(int p_height) {
    const int clamped = std::max(0, p_height);
    if (clamped != desc_.height) {
        resize(desc_.width, clamped, 0.0f);
    }
}

void NavigationInfluenceMapResource::set_space_mode(int p_mode) {
    desc_.space_mode = static_cast<core::NavigationSpaceMode>(std::clamp(p_mode, 0, 2));
}

void NavigationInfluenceMapResource::set_decay_rate(float p_rate) {
    desc_.decay_rate = std::max(0.0f, p_rate);
}

void NavigationInfluenceMapResource::set_diffusion_rate(float p_rate) {
    desc_.diffusion_rate = std::clamp(p_rate, 0.0f, 1.0f);
}

void NavigationInfluenceMapResource::set_decay_mode(int p_mode) {
    desc_.decay_mode = static_cast<core::InfluenceDecayMode>(std::clamp(p_mode, 0, 1));
}

void NavigationInfluenceMapResource::set_min_value(float p_val) {
    desc_.min_value = p_val;
}

void NavigationInfluenceMapResource::set_max_value(float p_val) {
    desc_.max_value = p_val;
}

void NavigationInfluenceMapResource::resize(int p_width, int p_height, float p_initial_value) {
    desc_.width  = std::max(0, p_width);
    desc_.height = std::max(0, p_height);
    const size_t total = static_cast<size_t>(desc_.width) * static_cast<size_t>(desc_.height);
    grid_a_.assign(total, p_initial_value);
    grid_b_.assign(total, p_initial_value);
    read_index_ = 0u;
}

void NavigationInfluenceMapResource::clear(float p_value) {
    std::fill(grid_a_.begin(), grid_a_.end(), p_value);
    std::fill(grid_b_.begin(), grid_b_.end(), p_value);
}

void NavigationInfluenceMapResource::stamp_point(
    const godot::Vector3 &p_world_pos,
    float p_radius,
    float p_magnitude,
    float p_falloff_power
) {
    if (desc_.width <= 0 || desc_.height <= 0) {
        return;
    }
    core::InfluenceStampPOD stamp{};
    stamp.position      = nav_detail::to_glm_vec3(p_world_pos);
    stamp.radius        = p_radius;
    stamp.magnitude     = p_magnitude;
    stamp.falloff_power = p_falloff_power;
    float *active = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    core::navigation::stamp_influence_batch(active, desc_, std::span<const core::InfluenceStampPOD>(&stamp, 1u));
}

void NavigationInfluenceMapResource::stamp_batch(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedFloat32Array &p_radii,
    const godot::PackedFloat32Array &p_magnitudes,
    float p_falloff_power
) {
    if (desc_.width <= 0 || desc_.height <= 0 || p_positions.is_empty()) {
        return;
    }
    const int64_t n = std::min({p_positions.size(), p_radii.size(), p_magnitudes.size()});
    if (n <= 0) {
        return;
    }
    std::vector<core::InfluenceStampPOD> stamps(static_cast<size_t>(n));
    for (int64_t i = 0; i < n; ++i) {
        stamps[static_cast<size_t>(i)].position      = nav_detail::to_glm_vec3(p_positions[i]);
        stamps[static_cast<size_t>(i)].radius        = p_radii[i];
        stamps[static_cast<size_t>(i)].magnitude     = p_magnitudes[i];
        stamps[static_cast<size_t>(i)].falloff_power = p_falloff_power;
    }
    float *active = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    core::navigation::stamp_influence_batch(active, desc_, stamps);
}

void NavigationInfluenceMapResource::_dispatch_diffuse_chunk(int32_t p_chunk_index) {
    if (p_chunk_index < 0) {
        return;
    }
    const int32_t row_start = p_chunk_index * worker_state_.rows_per_chunk;
    const int32_t row_end   = std::min(worker_state_.desc.height, row_start + worker_state_.rows_per_chunk);
    core::navigation::step_influence_map_diffusion_decay_range(
        worker_state_.src, worker_state_.dst, worker_state_.desc, row_start, row_end
    );
}

void NavigationInfluenceMapResource::step_diffusion_decay(float p_dt) {
    if (desc_.width <= 0 || desc_.height <= 0 || grid_a_.empty()) {
        return;
    }
    desc_.dt = std::max(0.0f, p_dt);
    const float *src = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    float *dst       = (read_index_ == 0u) ? grid_b_.data() : grid_a_.data();

    godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
    const bool use_pool = parallel_execution_ &&
                          desc_.height >= 32 &&
                          pool != nullptr &&
                          pool->get_caller_task_id() == -1;
    if (use_pool) {
        const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
        const int32_t target_chunks = hw * 2;
        const int32_t rows_per_chunk = std::max<int32_t>(8, (desc_.height + target_chunks - 1) / target_chunks);
        const int32_t chunk_count = (desc_.height + rows_per_chunk - 1) / rows_per_chunk;
        if (chunk_count > 1) {
            worker_state_.desc           = desc_;
            worker_state_.src            = src;
            worker_state_.dst            = dst;
            worker_state_.rows_per_chunk = rows_per_chunk;
            const int64_t gid = pool->add_group_task(
                godot::Callable(this, "_dispatch_diffuse_chunk"),
                chunk_count,
                -1,
                false,
                "IdeamInfluenceDiffuse"
            );
            pool->wait_for_group_task_completion(gid);
            read_index_ ^= 1u;
            return;
        }
    }

    core::navigation::step_influence_map_diffusion_decay_range(src, dst, desc_, 0, desc_.height);
    read_index_ ^= 1u;
}

float NavigationInfluenceMapResource::sample_value(const godot::Vector3 &p_world_pos) const {
    const float *active = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    return core::sample_influence_bilinear(active, desc_, nav_detail::to_glm_vec3(p_world_pos));
}

godot::Vector3 NavigationInfluenceMapResource::sample_gradient(const godot::Vector3 &p_world_pos) const {
    const float *active = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    return nav_detail::to_gd_vec3(
        core::sample_influence_gradient(active, desc_, nav_detail::to_glm_vec3(p_world_pos))
    );
}

void NavigationInfluenceMapResource::combine_with(
    const godot::Ref<NavigationInfluenceMapResource> &p_other,
    float p_self_weight,
    float p_other_weight
) {
    if (p_other.is_null() || desc_.width <= 0 || desc_.height <= 0) {
        return;
    }
    const auto other_span = p_other->get_values_span();
    const size_t total = static_cast<size_t>(desc_.width) * static_cast<size_t>(desc_.height);
    if (other_span.size() != total) {
        return;
    }
    const float *src = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    float *dst       = (read_index_ == 0u) ? grid_b_.data() : grid_a_.data();
    core::navigation::combine_influence_maps_range(
        src, other_span.data(), p_self_weight, p_other_weight, desc_.min_value, desc_.max_value, dst, 0u, total
    );
    read_index_ ^= 1u;
}

void NavigationInfluenceMapResource::set_values(const godot::PackedFloat32Array &p_values) {
    const size_t total = static_cast<size_t>(desc_.width) * static_cast<size_t>(desc_.height);
    if (total == 0u || static_cast<size_t>(p_values.size()) != total) {
        return;
    }
    float *active = (read_index_ == 0u) ? grid_a_.data() : grid_b_.data();
    std::memcpy(active, p_values.ptr(), total * sizeof(float));
}

godot::PackedFloat32Array NavigationInfluenceMapResource::get_values() const {
    godot::PackedFloat32Array out;
    const auto span = get_values_span();
    out.resize(static_cast<int64_t>(span.size()));
    if (!span.empty()) {
        std::memcpy(out.ptrw(), span.data(), span.size() * sizeof(float));
    }
    return out;
}

} // namespace ideam::godot_ext
