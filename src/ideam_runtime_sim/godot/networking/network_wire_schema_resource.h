#pragma once

/**
 * @file network_wire_schema_resource.h
 * @brief Self-evident Godot `Resource` defining a hardware-agnostic quantized wire schema,
 *        built-in presets, `SceneReplicationConfig` bridge, and live wire-budget introspection.
 */

#include "export.h"
#include "core/networking/networking_ops.h"
#include "godot/networking/network_wire_field_resource.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/scene_replication_config.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Declarative, Inspector-authored wire schema compiled into `WireSchemaCompiled`.
 */
class IDEAM_RUNTIME_SIM_API NetworkWireSchemaResource : public godot::Resource {
    GDCLASS(NetworkWireSchemaResource, godot::Resource)

private:
    godot::String schema_name_ = "DefaultEntitySchema";
    bool deterministic_channel_ = false;
    godot::TypedArray<NetworkWireFieldResource> fields_;

    mutable core::networking::WireSchemaCompiled compiled_cache_{};
    mutable bool dirty_ = true;

    void _mark_dirty();

protected:
    static void _bind_methods();

public:
    NetworkWireSchemaResource() = default;
    ~NetworkWireSchemaResource() override = default;

    void set_schema_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_schema_name() const { return schema_name_; }

    void set_deterministic_channel(bool p_enabled);
    [[nodiscard]] bool get_deterministic_channel() const { return deterministic_channel_; }

    void set_fields(const godot::TypedArray<NetworkWireFieldResource> &p_fields);
    [[nodiscard]] godot::TypedArray<NetworkWireFieldResource> get_fields() const { return fields_; }

    godot::Ref<NetworkWireFieldResource> add_field(
        const godot::String &p_name,
        int p_field_type,
        int p_quantization_mode = NetworkWireFieldResource::QUANT_U16,
        float p_min_value = -1024.0f,
        float p_max_value = 1024.0f,
        float p_epsilon = 0.001f,
        const godot::NodePath &p_node_path = godot::NodePath()
    );
    void clear_fields();
    [[nodiscard]] int get_field_count() const;
    [[nodiscard]] godot::Ref<NetworkWireFieldResource> get_field(int p_index) const;

    bool compile() const;
    [[nodiscard]] const core::networking::WireSchemaCompiled &get_compiled() const;
    [[nodiscard]] int64_t get_schema_hash() const;
    [[nodiscard]] int get_raw_entity_bytes() const;
    [[nodiscard]] int get_max_wire_bytes_per_entity() const;
    [[nodiscard]] bool is_deterministic_safe() const;
    [[nodiscard]] godot::String describe_wire_layout() const;

    // --- One-Click Presets & SceneReplicationConfig Bridge ---
    static godot::Ref<NetworkWireSchemaResource> create_transform_3d_schema();
    static godot::Ref<NetworkWireSchemaResource> create_transform_2d_schema();
    static godot::Ref<NetworkWireSchemaResource> create_rigidbody_state_schema();
    static godot::Ref<NetworkWireSchemaResource> create_character_state_schema();
    static godot::Ref<NetworkWireSchemaResource> create_deterministic_input_schema();
    static godot::Ref<NetworkWireSchemaResource> from_scene_replication_config(
        const godot::Ref<godot::SceneReplicationConfig> &p_config,
        int p_default_quantization = NetworkWireFieldResource::QUANT_U16
    );
};

} // namespace ideam::godot_ext
