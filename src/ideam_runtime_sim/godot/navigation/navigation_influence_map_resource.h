#pragma once

/**
 * @file navigation_influence_map_resource.h
 * @brief Godot `Resource` managing a double-buffered 2D scalar influence map with
 *        radial batch stamping, gradient queries, and `WorkerThreadPool`-parallel diffusion/decay.
 */

#include "export.h"
#include "core/navigation/navigation_common.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Contiguous 2D scalar influence map resource with ping-pong diffusion/decay (`Resource`).
 */
class IDEAM_RUNTIME_SIM_API NavigationInfluenceMapResource : public godot::Resource {
    GDCLASS(NavigationInfluenceMapResource, godot::Resource)

private:
    core::InfluenceMapDescPOD desc_{};
    std::vector<float> grid_a_;
    std::vector<float> grid_b_;
    uint8_t read_index_      = 0u;
    bool parallel_execution_ = true;

    struct DiffuseWorkerState {
        core::InfluenceMapDescPOD desc{};
        const float *src = nullptr;
        float *dst       = nullptr;
        int32_t rows_per_chunk = 16;
    };
    DiffuseWorkerState worker_state_{};

    void _dispatch_diffuse_chunk(int32_t p_chunk_index);

protected:
    static void _bind_methods();

public:
    NavigationInfluenceMapResource() = default;
    ~NavigationInfluenceMapResource() override = default;

    // --- Inspector Properties ---
    void set_origin(const godot::Vector3 &p_origin);
    [[nodiscard]] godot::Vector3 get_origin() const;

    void set_cell_size(float p_cell_size);
    [[nodiscard]] float get_cell_size() const { return desc_.cell_size; }

    void set_width(int p_width);
    [[nodiscard]] int get_width() const { return desc_.width; }

    void set_height(int p_height);
    [[nodiscard]] int get_height() const { return desc_.height; }

    void set_space_mode(int p_mode);
    [[nodiscard]] int get_space_mode() const { return static_cast<int>(desc_.space_mode); }

    void set_decay_rate(float p_rate);
    [[nodiscard]] float get_decay_rate() const { return desc_.decay_rate; }

    void set_diffusion_rate(float p_rate);
    [[nodiscard]] float get_diffusion_rate() const { return desc_.diffusion_rate; }

    void set_decay_mode(int p_mode);
    [[nodiscard]] int get_decay_mode() const { return static_cast<int>(desc_.decay_mode); }

    void set_min_value(float p_val);
    [[nodiscard]] float get_min_value() const { return desc_.min_value; }

    void set_max_value(float p_val);
    [[nodiscard]] float get_max_value() const { return desc_.max_value; }

    void set_parallel_execution(bool p_enabled) { parallel_execution_ = p_enabled; }
    [[nodiscard]] bool get_parallel_execution() const { return parallel_execution_; }

    // --- Grid Editing, Stamping & Simulation ---
    void resize(int p_width, int p_height, float p_initial_value = 0.0f);
    void clear(float p_value = 0.0f);

    void stamp_point(
        const godot::Vector3 &p_world_pos,
        float p_radius,
        float p_magnitude,
        float p_falloff_power = 1.0f
    );
    void stamp_batch(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedFloat32Array &p_radii,
        const godot::PackedFloat32Array &p_magnitudes,
        float p_falloff_power = 1.0f
    );

    void step_diffusion_decay(float p_dt);
    [[nodiscard]] float sample_value(const godot::Vector3 &p_world_pos) const;
    [[nodiscard]] godot::Vector3 sample_gradient(const godot::Vector3 &p_world_pos) const;

    void combine_with(
        const godot::Ref<NavigationInfluenceMapResource> &p_other,
        float p_self_weight = 1.0f,
        float p_other_weight = 1.0f
    );

    void set_values(const godot::PackedFloat32Array &p_values);
    [[nodiscard]] godot::PackedFloat32Array get_values() const;

    // --- C++ Fast Span Accessors ---
    [[nodiscard]] const core::InfluenceMapDescPOD &get_desc() const noexcept { return desc_; }
    [[nodiscard]] std::span<const float> get_values_span() const noexcept {
        return (read_index_ == 0u) ? grid_a_ : grid_b_;
    }
};

} // namespace ideam::godot_ext
