#pragma once

/**
 * @file navigation_flow_field_resource.h
 * @brief Godot `Resource` encapsulating a contiguous 2D Dijkstra/Eikonal flow field for crowd navigation.
 */

#include "export.h"
#include "core/navigation/navigation_common.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Contiguous 2D flow-field navigation grid resource (`Resource`).
 */
class IDEAM_RUNTIME_SIM_API NavigationFlowFieldResource : public godot::Resource {
    GDCLASS(NavigationFlowFieldResource, godot::Resource)

private:
    core::FlowFieldGridDescPOD desc_{};
    std::vector<uint8_t> cost_grid_;
    std::vector<float> integration_field_;
    std::vector<glm::vec2> flow_vectors_;

protected:
    static void _bind_methods();

public:
    NavigationFlowFieldResource() = default;
    ~NavigationFlowFieldResource() override = default;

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

    void set_diagonal_cost(float p_cost);
    [[nodiscard]] float get_diagonal_cost() const { return desc_.diagonal_cost; }

    // --- Grid Editing & Baking API ---
    void resize(int p_width, int p_height, int p_default_cost = 1);
    void clear_costs(int p_default_cost = 1);
    void set_cell_cost(int p_x, int p_y, int p_cost);
    [[nodiscard]] int get_cell_cost(int p_x, int p_y) const;

    void set_cost_grid(const godot::PackedByteArray &p_costs);
    [[nodiscard]] godot::PackedByteArray get_cost_grid() const;

    bool bake_from_world_goals(const godot::PackedVector3Array &p_goals);
    bool bake_from_goal_cells(const godot::PackedInt32Array &p_goal_cell_indices);

    [[nodiscard]] godot::Vector3 sample_direction(const godot::Vector3 &p_world_pos) const;
    [[nodiscard]] float sample_cost(const godot::Vector3 &p_world_pos) const;

    [[nodiscard]] godot::PackedFloat32Array get_integration_field() const;
    [[nodiscard]] godot::PackedVector2Array get_flow_vectors() const;
    [[nodiscard]] int64_t get_generation() const { return static_cast<int64_t>(desc_.generation); }

    // --- C++ Fast Span Accessors ---
    [[nodiscard]] const core::FlowFieldGridDescPOD &get_desc() const noexcept { return desc_; }
    [[nodiscard]] std::span<const glm::vec2> get_flow_vector_span() const noexcept { return flow_vectors_; }
    [[nodiscard]] std::span<const uint8_t> get_cost_span() const noexcept { return cost_grid_; }
    [[nodiscard]] std::span<const float> get_integration_span() const noexcept { return integration_field_; }
};

} // namespace ideam::godot_ext
