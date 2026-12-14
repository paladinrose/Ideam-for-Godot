#pragma once

/**
 * @file light_probe_grid_3d.h
 * @brief Contiguous DOD L2 Spherical Harmonics irradiance probe grid (`LightProbeGrid3D`).
 *
 * Stores a uniform 3D lattice of `LightProbeSHPOD` probes, projects dynamic/scene lights
 * into L0/L1/L2 Spherical Harmonics via `lighting_ops`, and exposes single/batch irradiance
 * queries plus GPU buffer packing (`27` floats per probe).
 *
 * @note Thread-safety: Scene-tree node owning `LightProbeSHPOD` storage; grid rebuilds,
 *       bakes, and queries must occur on the Godot main thread.
 */

#include "export.h"
#include "core/lighting/lighting_common.h"
#include "godot/lighting/lighting_dod.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief 3D L2 Spherical Harmonics GI probe volume with DOD batch projection and sampling.
 */
class IDEAM_PRESENTATION_API LightProbeGrid3D : public godot::Node3D {
    GDCLASS(LightProbeGrid3D, godot::Node3D)

private:
    godot::Vector3 grid_extents_     = godot::Vector3(16.0f, 8.0f, 16.0f);
    godot::Vector3i grid_resolution_ = godot::Vector3i(4, 2, 4);
    float probe_radius_              = 8.0f;
    godot::Color ambient_color_      = godot::Color(0.06f, 0.06f, 0.08f, 1.0f);
    float ambient_energy_            = 1.0f;
    bool auto_rebuild_on_ready_      = true;

    std::vector<core::LightProbeSHPOD> probes_;
    bool is_ready_                   = false;

    void _sync_probe_world_positions();

protected:
    static void _bind_methods();

public:
    LightProbeGrid3D() = default;
    ~LightProbeGrid3D() override = default;

    void _ready() override;

    void set_grid_extents(const godot::Vector3 &p_extents);
    [[nodiscard]] godot::Vector3 get_grid_extents() const noexcept { return grid_extents_; }

    void set_grid_resolution(const godot::Vector3i &p_res);
    [[nodiscard]] godot::Vector3i get_grid_resolution() const noexcept { return grid_resolution_; }

    void set_probe_radius(float p_radius);
    [[nodiscard]] float get_probe_radius() const noexcept { return probe_radius_; }

    void set_ambient_color(const godot::Color &p_color);
    [[nodiscard]] godot::Color get_ambient_color() const noexcept { return ambient_color_; }

    void set_ambient_energy(float p_energy);
    [[nodiscard]] float get_ambient_energy() const noexcept { return ambient_energy_; }

    void set_auto_rebuild_on_ready(bool p_enabled);
    [[nodiscard]] bool get_auto_rebuild_on_ready() const noexcept { return auto_rebuild_on_ready_; }

    /** @brief Allocates/recomputes world positions for all `grid_resolution` probes. */
    void rebuild_grid();

    /** @brief Returns the number of probes in the grid. */
    [[nodiscard]] int32_t get_probe_count() const noexcept { return static_cast<int32_t>(probes_.size()); }

    /** @brief Returns the world position of probe `p_index`. */
    [[nodiscard]] godot::Vector3 get_probe_world_position(int32_t p_index) const;

    /** @brief Projects active lights from a `DataOrientedLighting` coordinator node into this probe grid. */
    bool bake_from_lighting_coordinator(godot::Node *p_coordinator);

    /** @brief Direct C++ helper projecting `LightingDOD` lights into this probe grid. */
    void bake_from_dod(const LightingDOD &p_dod);

    /** @brief Clears probe SH bands to the configured `ambient_color * ambient_energy`. */
    void bake_ambient_only();

    /** @brief Samples radius-weighted L2 SH irradiance at `p_world_pos` along `p_normal`. */
    [[nodiscard]] godot::Color sample_irradiance(const godot::Vector3 &p_world_pos, const godot::Vector3 &p_normal) const;

    /** @brief Batch-samples irradiance for paired `p_positions` and `p_normals` arrays. */
    [[nodiscard]] godot::PackedColorArray sample_irradiance_batch(
        const godot::PackedVector3Array &p_positions,
        const godot::PackedVector3Array &p_normals
    ) const;

    /** @brief Packs `27` floats per probe (`sh_r[9], sh_g[9], sh_b[9]`) for GPU SSBO/shader upload. */
    [[nodiscard]] godot::PackedFloat32Array pack_sh_buffer() const;

    /** @brief Direct read access to underlying DOD `LightProbeSHPOD` array. */
    [[nodiscard]] const std::vector<core::LightProbeSHPOD> &probes() const noexcept { return probes_; }
};

} // namespace ideam::godot_ext
