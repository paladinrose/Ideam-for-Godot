#pragma once

/**
 * @file streaming_target.h
 * @brief Generalized focus `Node` binding spatial transforms or arbitrary Godot properties
 *        into `StreamingTargetPOD` (`ideam_worldgen`).
 */

#include "export.h"
#include "core/streaming/streaming_contract_types.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector4.hpp>

namespace ideam::godot_ext {

/**
 * @brief SceneTree target node feeding spatial, graph, or property-driven coordinates to `WorldStreamingNode`.
 */
class IDEAM_WORLDGEN_API StreamingTarget : public godot::Node {
    GDCLASS(StreamingTarget, godot::Node)

private:
    godot::NodePath target_node_path_;
    godot::String target_property_path_;
    float load_radius_     = 0.0f;
    float weight_          = 1.0f;
    int64_t graph_node_id_ = 0;
    float scalar_value_    = 0.0f;
    bool enabled_          = true;

    godot::Vector4 prev_value_{0.0f, 0.0f, 0.0f, 0.0f};
    bool has_prev_value_ = false;

protected:
    static void _bind_methods();

public:
    StreamingTarget() = default;
    ~StreamingTarget() override = default;

    void set_target_node_path(const godot::NodePath &p_path) { target_node_path_ = p_path; }
    [[nodiscard]] godot::NodePath get_target_node_path() const { return target_node_path_; }

    void set_target_property_path(const godot::String &p_prop) { target_property_path_ = p_prop; }
    [[nodiscard]] godot::String get_target_property_path() const { return target_property_path_; }

    void set_load_radius(float p_radius);
    [[nodiscard]] float get_load_radius() const noexcept { return load_radius_; }

    void set_weight(float p_weight);
    [[nodiscard]] float get_weight() const noexcept { return weight_; }

    void set_graph_node_id(int64_t p_id) { graph_node_id_ = p_id; }
    [[nodiscard]] int64_t get_graph_node_id() const noexcept { return graph_node_id_; }

    void set_scalar_value(float p_value) { scalar_value_ = p_value; }
    [[nodiscard]] float get_scalar_value() const noexcept { return scalar_value_; }

    void set_enabled(bool p_enabled) { enabled_ = p_enabled; }
    [[nodiscard]] bool get_enabled() const noexcept { return enabled_; }

    /** @brief Samples the bound node/property and returns an updated `StreamingTargetPOD`. */
    [[nodiscard]] core::StreamingTargetPOD build_target_pod(uint32_t p_target_id, float p_dt);
};

} // namespace ideam::godot_ext
