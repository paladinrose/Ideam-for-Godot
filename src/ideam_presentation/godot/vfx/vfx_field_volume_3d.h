#pragma once

/**
 * @file vfx_field_volume_3d.h
 * @brief 3D volumetric velocity & P2G scalar density field (`VfxFieldVolume3D`)
 *        supporting divergence-free curl noise, vortex swirls, radial attractors,
 *        and directional wind for `VfxParticleEmitter3D` advection.
 *
 * @note Thread-safety: Scene-tree Node; all mutations and `rebuild_field()` calls must
 *       run on the Godot main thread.
 */

#include "export.h"
#include "core/vfx/vfx_common.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief 3D voxel field grid driving curl noise, vortex, and P2G density splat VFX.
 */
class IDEAM_PRESENTATION_API VfxFieldVolume3D : public godot::Node3D {
    GDCLASS(VfxFieldVolume3D, godot::Node3D)

public:
    enum FieldKind : int32_t {
        FIELD_CURL_NOISE       = static_cast<int32_t>(core::VfxFieldKind::CURL_NOISE),
        FIELD_VORTEX_SWIRL     = static_cast<int32_t>(core::VfxFieldKind::VORTEX_SWIRL),
        FIELD_RADIAL_ATTRACTOR = static_cast<int32_t>(core::VfxFieldKind::RADIAL_ATTRACTOR),
        FIELD_DIRECTIONAL_WIND = static_cast<int32_t>(core::VfxFieldKind::DIRECTIONAL_WIND)
    };

private:
    bool enabled_                 = true;
    bool auto_animate_            = true;
    int32_t field_kind_           = FIELD_CURL_NOISE;
    godot::Vector3i grid_dimensions_ = godot::Vector3i(16, 16, 16);
    godot::Vector3 voxel_size_    = godot::Vector3(1.0f, 1.0f, 1.0f);
    float noise_frequency_        = 0.15f;
    float curl_amplitude_         = 4.0f;
    float time_scale_             = 0.5f;
    float advection_strength_     = 1.0f;
    float density_decay_          = 0.9f;

    float time_accum_             = 0.0f;
    bool coordinator_managed_     = false;
    bool field_dirty_             = true;

    std::vector<float> velocity_grid_xyz3_;
    std::vector<float> density_grid_;

    void _update_process_flag();

protected:
    static void _bind_methods();

public:
    VfxFieldVolume3D() = default;
    ~VfxFieldVolume3D() override = default;

    void _enter_tree() override;
    void _exit_tree() override;
    void _ready() override;
    void _process(double p_delta) override;

    void set_enabled(bool p_enabled);
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

    void set_auto_animate(bool p_animate);
    [[nodiscard]] bool get_auto_animate() const noexcept { return auto_animate_; }

    void set_field_kind(int32_t p_kind);
    [[nodiscard]] int32_t get_field_kind() const noexcept { return field_kind_; }

    void set_grid_dimensions(const godot::Vector3i &p_dims);
    [[nodiscard]] godot::Vector3i get_grid_dimensions() const noexcept { return grid_dimensions_; }

    void set_voxel_size(const godot::Vector3 &p_size);
    [[nodiscard]] godot::Vector3 get_voxel_size() const noexcept { return voxel_size_; }

    void set_noise_frequency(float p_freq);
    [[nodiscard]] float get_noise_frequency() const noexcept { return noise_frequency_; }

    void set_curl_amplitude(float p_amp);
    [[nodiscard]] float get_curl_amplitude() const noexcept { return curl_amplitude_; }

    void set_time_scale(float p_scale);
    [[nodiscard]] float get_time_scale() const noexcept { return time_scale_; }

    void set_advection_strength(float p_strength);
    [[nodiscard]] float get_advection_strength() const noexcept { return advection_strength_; }

    void set_density_decay(float p_decay);
    [[nodiscard]] float get_density_decay() const noexcept { return density_decay_; }

    /** @brief Advances field time by `p_delta` seconds and regenerates the 3D velocity grid. */
    void rebuild_field(float p_delta = 0.0f);

    /** @brief Trilinearly samples the 3D velocity field at `p_world_pos`. */
    [[nodiscard]] godot::Vector3 sample_velocity(const godot::Vector3 &p_world_pos) const;

    /** @brief Scatters `p_positions` into the 3D scalar density grid via trilinear P2G splatting. */
    void splat_positions(const godot::PackedVector3Array &p_positions, float p_weight = 1.0f);

    /** @brief Zeroes all voxels in the scalar density grid. */
    void clear_density();

    /** @brief Returns total voxel count (`nx * ny * nz`). */
    [[nodiscard]] int32_t get_voxel_count() const noexcept;

    /** @brief Builds the pure-core `VfxFieldGridDescPOD` centered on this volume's global origin. */
    [[nodiscard]] core::VfxFieldGridDescPOD build_grid_desc_pod() const;

    [[nodiscard]] const std::vector<float> &get_velocity_grid_data() const noexcept { return velocity_grid_xyz3_; }
    [[nodiscard]] const std::vector<float> &get_density_grid_data() const noexcept { return density_grid_; }

    void set_coordinator_managed(bool p_managed);
    [[nodiscard]] bool is_coordinator_managed() const noexcept { return coordinator_managed_; }
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::VfxFieldVolume3D::FieldKind);
