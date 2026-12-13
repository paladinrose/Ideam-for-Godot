#pragma once

/**
 * @file instance_pool_resource.h
 * @brief Configurable MultiMesh + HLOD pool specification `Resource` for `IdeamWorldStreaming` (`ideam_worldgen`).
 */

#include "export.h"
#include "core/world_streaming/world_streaming_render_common.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Configures up to 4 LOD `Mesh` tiers, an HLOD proxy `Mesh`, material override,
 *        culling margins, and instance capacity for a runtime `RenderingServer` MultiMesh pool.
 */
class IDEAM_WORLDGEN_API InstancePoolResource : public godot::Resource {
    GDCLASS(InstancePoolResource, godot::Resource)

private:
    godot::String pool_name_ = "DefaultInstancePool";
    godot::TypedArray<godot::Mesh> lod_meshes_;
    godot::Ref<godot::Mesh> hlod_proxy_mesh_;
    godot::Ref<godot::Material> material_override_;
    int cast_shadows_           = 1; ///< RenderingServer::SHADOW_CASTING_SETTING_ON
    float visibility_range_end_ = 0.0f;
    float cull_margin_          = 0.0f;
    int capacity_               = 1024;

protected:
    static void _bind_methods();

public:
    InstancePoolResource() = default;
    ~InstancePoolResource() override = default;

    void set_pool_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_pool_name() const { return pool_name_; }

    void set_lod_meshes(const godot::TypedArray<godot::Mesh> &p_meshes);
    [[nodiscard]] godot::TypedArray<godot::Mesh> get_lod_meshes() const { return lod_meshes_; }

    void set_hlod_proxy_mesh(const godot::Ref<godot::Mesh> &p_mesh);
    [[nodiscard]] godot::Ref<godot::Mesh> get_hlod_proxy_mesh() const { return hlod_proxy_mesh_; }

    void set_material_override(const godot::Ref<godot::Material> &p_material);
    [[nodiscard]] godot::Ref<godot::Material> get_material_override() const { return material_override_; }

    void set_cast_shadows(int p_mode);
    [[nodiscard]] int get_cast_shadows() const noexcept { return cast_shadows_; }

    void set_visibility_range_end(float p_end);
    [[nodiscard]] float get_visibility_range_end() const noexcept { return visibility_range_end_; }

    void set_cull_margin(float p_margin);
    [[nodiscard]] float get_cull_margin() const noexcept { return cull_margin_; }

    void set_capacity(int p_capacity);
    [[nodiscard]] int get_capacity() const noexcept { return capacity_; }

    /** @brief Converts inspector settings into a 64-byte `InstancePoolPOD`. */
    [[nodiscard]] core::InstancePoolPOD to_pool_pod(uint16_t p_pool_id) const noexcept;
};

} // namespace ideam::godot_ext
