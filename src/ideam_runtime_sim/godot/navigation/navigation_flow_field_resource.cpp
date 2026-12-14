#include "godot/navigation/navigation_flow_field_resource.h"

#include "core/navigation/navigation_ops.h"
#include "core/navigation/navigation_task_helpers.h"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

namespace nav_detail = ideam::core::navigation::detail;

void NavigationFlowFieldResource::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_origin", "origin"), &NavigationFlowFieldResource::set_origin);
    godot::ClassDB::bind_method(godot::D_METHOD("get_origin"), &NavigationFlowFieldResource::get_origin);
    godot::ClassDB::bind_method(godot::D_METHOD("set_cell_size", "cell_size"), &NavigationFlowFieldResource::set_cell_size);
    godot::ClassDB::bind_method(godot::D_METHOD("get_cell_size"), &NavigationFlowFieldResource::get_cell_size);
    godot::ClassDB::bind_method(godot::D_METHOD("set_width", "width"), &NavigationFlowFieldResource::set_width);
    godot::ClassDB::bind_method(godot::D_METHOD("get_width"), &NavigationFlowFieldResource::get_width);
    godot::ClassDB::bind_method(godot::D_METHOD("set_height", "height"), &NavigationFlowFieldResource::set_height);
    godot::ClassDB::bind_method(godot::D_METHOD("get_height"), &NavigationFlowFieldResource::get_height);
    godot::ClassDB::bind_method(godot::D_METHOD("set_space_mode", "mode"), &NavigationFlowFieldResource::set_space_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_space_mode"), &NavigationFlowFieldResource::get_space_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_diagonal_cost", "cost"), &NavigationFlowFieldResource::set_diagonal_cost);
    godot::ClassDB::bind_method(godot::D_METHOD("get_diagonal_cost"), &NavigationFlowFieldResource::get_diagonal_cost);

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::VECTOR3, "origin"), "set_origin", "get_origin");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "cell_size", godot::PROPERTY_HINT_RANGE, "0.05,100.0,0.05"), "set_cell_size", "get_cell_size");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "width", godot::PROPERTY_HINT_RANGE, "0,4096,1"), "set_width", "get_width");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "height", godot::PROPERTY_HINT_RANGE, "0,4096,1"), "set_height", "get_height");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "space_mode", godot::PROPERTY_HINT_ENUM, "3D XZ Plane,2D XY Plane,3D Full"), "set_space_mode", "get_space_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "diagonal_cost", godot::PROPERTY_HINT_RANGE, "1.0,4.0,0.01"), "set_diagonal_cost", "get_diagonal_cost");

    godot::ClassDB::bind_method(godot::D_METHOD("resize", "width", "height", "default_cost"), &NavigationFlowFieldResource::resize, DEFVAL(1));
    godot::ClassDB::bind_method(godot::D_METHOD("clear_costs", "default_cost"), &NavigationFlowFieldResource::clear_costs, DEFVAL(1));
    godot::ClassDB::bind_method(godot::D_METHOD("set_cell_cost", "x", "y", "cost"), &NavigationFlowFieldResource::set_cell_cost);
    godot::ClassDB::bind_method(godot::D_METHOD("get_cell_cost", "x", "y"), &NavigationFlowFieldResource::get_cell_cost);
    godot::ClassDB::bind_method(godot::D_METHOD("set_cost_grid", "costs"), &NavigationFlowFieldResource::set_cost_grid);
    godot::ClassDB::bind_method(godot::D_METHOD("get_cost_grid"), &NavigationFlowFieldResource::get_cost_grid);
    godot::ClassDB::bind_method(godot::D_METHOD("bake_from_world_goals", "goals"), &NavigationFlowFieldResource::bake_from_world_goals);
    godot::ClassDB::bind_method(godot::D_METHOD("bake_from_goal_cells", "goal_cell_indices"), &NavigationFlowFieldResource::bake_from_goal_cells);
    godot::ClassDB::bind_method(godot::D_METHOD("sample_direction", "world_pos"), &NavigationFlowFieldResource::sample_direction);
    godot::ClassDB::bind_method(godot::D_METHOD("sample_cost", "world_pos"), &NavigationFlowFieldResource::sample_cost);
    godot::ClassDB::bind_method(godot::D_METHOD("get_integration_field"), &NavigationFlowFieldResource::get_integration_field);
    godot::ClassDB::bind_method(godot::D_METHOD("get_flow_vectors"), &NavigationFlowFieldResource::get_flow_vectors);
    godot::ClassDB::bind_method(godot::D_METHOD("get_generation"), &NavigationFlowFieldResource::get_generation);
}

void NavigationFlowFieldResource::set_origin(const godot::Vector3 &p_origin) {
    desc_.origin = nav_detail::to_glm_vec3(p_origin);
}

godot::Vector3 NavigationFlowFieldResource::get_origin() const {
    return nav_detail::to_gd_vec3(desc_.origin);
}

void NavigationFlowFieldResource::set_cell_size(float p_cell_size) {
    desc_.cell_size = std::max(0.05f, p_cell_size);
}

void NavigationFlowFieldResource::set_width(int p_width) {
    const int clamped = std::max(0, p_width);
    if (clamped != desc_.width) {
        resize(clamped, desc_.height, core::FLOW_CELL_MIN_COST);
    }
}

void NavigationFlowFieldResource::set_height(int p_height) {
    const int clamped = std::max(0, p_height);
    if (clamped != desc_.height) {
        resize(desc_.width, clamped, core::FLOW_CELL_MIN_COST);
    }
}

void NavigationFlowFieldResource::set_space_mode(int p_mode) {
    desc_.space_mode = static_cast<core::NavigationSpaceMode>(std::clamp(p_mode, 0, 2));
}

void NavigationFlowFieldResource::set_diagonal_cost(float p_cost) {
    desc_.diagonal_cost = std::max(1.0f, p_cost);
}

void NavigationFlowFieldResource::resize(int p_width, int p_height, int p_default_cost) {
    desc_.width  = std::max(0, p_width);
    desc_.height = std::max(0, p_height);
    const size_t total = static_cast<size_t>(desc_.width) * static_cast<size_t>(desc_.height);
    const uint8_t fill = static_cast<uint8_t>(std::clamp(p_default_cost, 1, 255));
    cost_grid_.assign(total, fill);
    integration_field_.assign(total, 0.0f);
    flow_vectors_.assign(total, glm::vec2(0.0f));
}

void NavigationFlowFieldResource::clear_costs(int p_default_cost) {
    const uint8_t fill = static_cast<uint8_t>(std::clamp(p_default_cost, 1, 255));
    std::fill(cost_grid_.begin(), cost_grid_.end(), fill);
}

void NavigationFlowFieldResource::set_cell_cost(int p_x, int p_y, int p_cost) {
    if (p_x < 0 || p_x >= desc_.width || p_y < 0 || p_y >= desc_.height) {
        return;
    }
    const size_t idx = static_cast<size_t>(p_y) * static_cast<size_t>(desc_.width) + static_cast<size_t>(p_x);
    cost_grid_[idx] = static_cast<uint8_t>(std::clamp(p_cost, 1, 255));
}

int NavigationFlowFieldResource::get_cell_cost(int p_x, int p_y) const {
    if (p_x < 0 || p_x >= desc_.width || p_y < 0 || p_y >= desc_.height) {
        return core::FLOW_CELL_IMPASSABLE;
    }
    const size_t idx = static_cast<size_t>(p_y) * static_cast<size_t>(desc_.width) + static_cast<size_t>(p_x);
    return static_cast<int>(cost_grid_[idx]);
}

void NavigationFlowFieldResource::set_cost_grid(const godot::PackedByteArray &p_costs) {
    const size_t total = static_cast<size_t>(desc_.width) * static_cast<size_t>(desc_.height);
    if (total == 0u || static_cast<size_t>(p_costs.size()) != total) {
        return;
    }
    cost_grid_.resize(total);
    std::memcpy(cost_grid_.data(), p_costs.ptr(), total);
}

godot::PackedByteArray NavigationFlowFieldResource::get_cost_grid() const {
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(cost_grid_.size()));
    if (!cost_grid_.empty()) {
        std::memcpy(out.ptrw(), cost_grid_.data(), cost_grid_.size());
    }
    return out;
}

bool NavigationFlowFieldResource::bake_from_world_goals(const godot::PackedVector3Array &p_goals) {
    if (desc_.width <= 0 || desc_.height <= 0 || p_goals.is_empty()) {
        return false;
    }
    std::vector<int32_t> cells;
    cells.reserve(static_cast<size_t>(p_goals.size()));
    for (int64_t i = 0; i < p_goals.size(); ++i) {
        const glm::ivec2 c = core::world_to_grid_2d(
            nav_detail::to_glm_vec3(p_goals[i]), desc_.origin, desc_.cell_size, desc_.space_mode
        );
        if (c.x >= 0 && c.x < desc_.width && c.y >= 0 && c.y < desc_.height) {
            cells.push_back(c.y * desc_.width + c.x);
        }
    }
    if (cells.empty()) {
        return false;
    }
    core::navigation::build_flow_field_integration_and_vectors(
        cost_grid_.data(), cells, desc_, integration_field_.data(), flow_vectors_.data()
    );
    desc_.goal_cell_count = static_cast<uint32_t>(cells.size());
    ++desc_.generation;
    return true;
}

bool NavigationFlowFieldResource::bake_from_goal_cells(const godot::PackedInt32Array &p_goal_cell_indices) {
    if (desc_.width <= 0 || desc_.height <= 0 || p_goal_cell_indices.is_empty()) {
        return false;
    }
    std::vector<int32_t> cells(
        p_goal_cell_indices.ptr(),
        p_goal_cell_indices.ptr() + p_goal_cell_indices.size()
    );
    core::navigation::build_flow_field_integration_and_vectors(
        cost_grid_.data(), cells, desc_, integration_field_.data(), flow_vectors_.data()
    );
    desc_.goal_cell_count = static_cast<uint32_t>(cells.size());
    ++desc_.generation;
    return true;
}

godot::Vector3 NavigationFlowFieldResource::sample_direction(const godot::Vector3 &p_world_pos) const {
    const glm::vec3 dir = core::sample_flow_field_bilinear(
        flow_vectors_.data(), desc_, nav_detail::to_glm_vec3(p_world_pos)
    );
    return nav_detail::to_gd_vec3(dir);
}

float NavigationFlowFieldResource::sample_cost(const godot::Vector3 &p_world_pos) const {
    if (desc_.width <= 0 || desc_.height <= 0 || integration_field_.empty()) {
        return 0.0f;
    }
    const glm::ivec2 c = core::world_to_grid_2d(
        nav_detail::to_glm_vec3(p_world_pos), desc_.origin, desc_.cell_size, desc_.space_mode
    );
    if (c.x < 0 || c.x >= desc_.width || c.y < 0 || c.y >= desc_.height) {
        return -1.0f;
    }
    return integration_field_[static_cast<size_t>(c.y) * static_cast<size_t>(desc_.width) + static_cast<size_t>(c.x)];
}

godot::PackedFloat32Array NavigationFlowFieldResource::get_integration_field() const {
    godot::PackedFloat32Array out;
    out.resize(static_cast<int64_t>(integration_field_.size()));
    if (!integration_field_.empty()) {
        std::memcpy(out.ptrw(), integration_field_.data(), integration_field_.size() * sizeof(float));
    }
    return out;
}

godot::PackedVector2Array NavigationFlowFieldResource::get_flow_vectors() const {
    godot::PackedVector2Array out;
    out.resize(static_cast<int64_t>(flow_vectors_.size()));
    godot::Vector2 *dst = out.ptrw();
    for (size_t i = 0; i < flow_vectors_.size(); ++i) {
        dst[i] = nav_detail::to_gd_vec2(flow_vectors_[i]);
    }
    return out;
}

} // namespace ideam::godot_ext
