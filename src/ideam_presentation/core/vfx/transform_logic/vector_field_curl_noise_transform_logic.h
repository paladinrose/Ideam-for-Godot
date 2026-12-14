#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/static_stencil_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/vfx/vfx_common.h"
#include "core/vfx/vfx_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `VectorFieldCurlNoiseTransformLogic<T, T_Strategy, KernelSize>`
 *
 * Computes a divergence-free 3D curl velocity field (`v = curl(psi)`) across a 3D spatial grid
 * either via central differences of an input 3D vector potential buffer or analytically from
 * a procedural 3D trigonometric potential field.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = Spatial3DStrategy,
    size_t KernelSize = 6
>
struct alignas(64) VectorFieldCurlNoiseTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = StaticStencilView<T, DefaultStrategy, KernelSize>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::STENCIL_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_SPATIAL;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR3D;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = T_Strategy::dimensions;
    static constexpr bool requires_static_kernel = true;
    static constexpr size_t kernel_size          = KernelSize;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "3D Divergence-Free Curl Noise Velocity Field";
    static constexpr std::string_view ui_category  = "VFX/Fields";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t potential_buffer_id       = INVALID_ID; // 4B
    uint32_t velocity_field_buffer_id  = INVALID_ID; // 4B
    int32_t grid_x                     = 32;         // 4B
    int32_t grid_y                     = 32;         // 4B
    int32_t grid_z                     = 32;         // 4B
    float cell_size                    = 1.0f;       // 4B
    float noise_frequency              = 0.15f;      // 4B
    float curl_amplitude               = 4.0f;       // 4B
    float time_offset                  = 0.0f;       // 4B -> 36B
    bool use_input_potential_buffer    = true;       // 1B
    uint8_t reserved_padding[27]       = {0};        // 27B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        vfx::detail::add_buffer_ui_prop(props, "potential_buffer_id");
        vfx::detail::add_buffer_ui_prop(props, "velocity_field_buffer_id");
        vfx::detail::add_basic_ui_prop(props, "grid_x", godot::Variant::INT, 32);
        vfx::detail::add_basic_ui_prop(props, "grid_y", godot::Variant::INT, 32);
        vfx::detail::add_basic_ui_prop(props, "grid_z", godot::Variant::INT, 32);
        vfx::detail::add_basic_ui_prop(props, "cell_size", godot::Variant::FLOAT, 1.0f);
        vfx::detail::add_basic_ui_prop(props, "noise_frequency", godot::Variant::FLOAT, 0.15f);
        vfx::detail::add_basic_ui_prop(props, "curl_amplitude", godot::Variant::FLOAT, 4.0f);
        vfx::detail::add_basic_ui_prop(props, "time_offset", godot::Variant::FLOAT, 0.0f);
        vfx::detail::add_basic_ui_prop(props, "use_input_potential_buffer", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (velocity_field_buffer_id != INVALID_ID) ? velocity_field_buffer_id : potential_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("potential_buffer_id")) potential_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["potential_buffer_id"]));
        if (p_props.has("velocity_field_buffer_id")) velocity_field_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["velocity_field_buffer_id"]));
        if (p_props.has("grid_x")) grid_x = std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(p_props["grid_x"])), 2, 512);
        if (p_props.has("grid_y")) grid_y = std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(p_props["grid_y"])), 2, 512);
        if (p_props.has("grid_z")) grid_z = std::clamp<int32_t>(static_cast<int32_t>(static_cast<int64_t>(p_props["grid_z"])), 2, 512);
        if (p_props.has("cell_size")) cell_size = std::max(1e-4f, static_cast<float>(p_props["cell_size"]));
        if (p_props.has("noise_frequency")) noise_frequency = static_cast<float>(p_props["noise_frequency"]);
        if (p_props.has("curl_amplitude")) curl_amplitude = static_cast<float>(p_props["curl_amplitude"]);
        if (p_props.has("time_offset")) time_offset = static_cast<float>(p_props["time_offset"]);
        if (p_props.has("use_input_potential_buffer")) use_input_potential_buffer = static_cast<bool>(p_props["use_input_potential_buffer"]);
    }

    template <typename T_View>
    inline void configure_view(T_View &r_view, const TaskContextPOD &, const GrantPartPOD *p_part) const noexcept {
        if constexpr (requires { r_view.baked_offsets; }) {
            const size_t stride = (p_part && p_part->element_stride > 0) ? p_part->element_stride : sizeof(T);
            const int32_t nx = std::max<int32_t>(2, grid_x);
            const int32_t ny = std::max<int32_t>(2, grid_y);
            const intptr_t sx = static_cast<intptr_t>(stride);
            const intptr_t sy = static_cast<intptr_t>(nx) * sx;
            const intptr_t sz = static_cast<intptr_t>(ny) * sy;
            r_view.baked_offsets[0] = -sx;
            r_view.baked_offsets[1] =  sx;
            r_view.baked_offsets[2] = -sy;
            r_view.baked_offsets[3] =  sy;
            r_view.baked_offsets[4] = -sz;
            r_view.baked_offsets[5] =  sz;
        }
    }

    template <typename T_View, typename T_Strat>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, godot::Vector3>) {
            const uint32_t dst_id = (velocity_field_buffer_id != INVALID_ID) ? velocity_field_buffer_id : potential_buffer_id;
            const GrantPartPOD *dst_part = p_context.get_grant_part(dst_id);
            if (!dst_part || !dst_part->raw_base_ptr) return;

            const GrantPartPOD *src_part = (use_input_potential_buffer && potential_buffer_id != INVALID_ID && potential_buffer_id != dst_id)
                ? p_context.get_grant_part(potential_buffer_id)
                : nullptr;

            const int32_t nx = std::max<int32_t>(2, grid_x);
            const int32_t ny = std::max<int32_t>(2, grid_y);
            const int32_t nz = std::max<int32_t>(2, grid_z);
            const size_t total = static_cast<size_t>(nx) * static_cast<size_t>(ny) * static_cast<size_t>(nz);

            if (dst_part->capacity_bytes / sizeof(godot::Vector3) < total) return;
            godot::Vector3 *IDEAM_RESTRICT out_vel = reinterpret_cast<godot::Vector3 *>(dst_part->raw_base_ptr);

            const godot::Vector3 *IDEAM_RESTRICT psi_grid =
                (src_part && src_part->raw_base_ptr && src_part->capacity_bytes / sizeof(godot::Vector3) >= total)
                    ? reinterpret_cast<const godot::Vector3 *>(src_part->raw_base_ptr)
                    : nullptr;

            const float scale = curl_amplitude / (2.0f * cell_size);

            if (psi_grid) {
                const bool aligned = is_aligned_to<SIMD_ALIGNMENT>(out_vel) && is_aligned_to<SIMD_ALIGNMENT>(psi_grid);
                if (aligned) {
                    _execute_buffered_curl(
                        std::assume_aligned<SIMD_ALIGNMENT>(out_vel),
                        std::assume_aligned<SIMD_ALIGNMENT>(psi_grid),
                        nx, ny, nz, scale
                    );
                } else {
                    _execute_buffered_curl(out_vel, psi_grid, nx, ny, nz, scale);
                }
                return;
            }

            auto sample_procedural = [&](int32_t x, int32_t y, int32_t z) noexcept -> godot::Vector3 {
                const int32_t cx = std::clamp(x, 0, nx - 1);
                const int32_t cy = std::clamp(y, 0, ny - 1);
                const int32_t cz = std::clamp(z, 0, nz - 1);
                float psi[3];
                vfx::eval_procedural_curl_potential(
                    static_cast<float>(cx) * cell_size,
                    static_cast<float>(cy) * cell_size,
                    static_cast<float>(cz) * cell_size,
                    noise_frequency,
                    time_offset,
                    psi
                );
                return godot::Vector3(psi[0], psi[1], psi[2]);
            };

            for (int32_t z = 0; z < nz; ++z) {
                for (int32_t y = 0; y < ny; ++y) {
                    godot::Vector3 *IDEAM_RESTRICT out_row = out_vel + (static_cast<size_t>(z) * static_cast<size_t>(ny) + static_cast<size_t>(y)) * static_cast<size_t>(nx);
                    for (int32_t x = 0; x < nx; ++x) {
                        const godot::Vector3 px1 = sample_procedural(x + 1, y, z);
                        const godot::Vector3 px0 = sample_procedural(x - 1, y, z);
                        const godot::Vector3 py1 = sample_procedural(x, y + 1, z);
                        const godot::Vector3 py0 = sample_procedural(x, y - 1, z);
                        const godot::Vector3 pz1 = sample_procedural(x, y, z + 1);
                        const godot::Vector3 pz0 = sample_procedural(x, y, z - 1);

                        out_row[x] = godot::Vector3(
                            ((py1.z - py0.z) - (pz1.y - pz0.y)) * scale,
                            ((pz1.x - pz0.x) - (px1.z - px0.z)) * scale,
                            ((px1.y - px0.y) - (py1.x - py0.x)) * scale
                        );
                    }
                }
            }
        }
    }

private:
    static inline void _execute_buffered_curl(
        godot::Vector3 *IDEAM_RESTRICT p_out_vel,
        const godot::Vector3 *IDEAM_RESTRICT p_psi_grid,
        int32_t p_nx,
        int32_t p_ny,
        int32_t p_nz,
        float p_scale
    ) noexcept {
        const size_t nx = static_cast<size_t>(p_nx);
        const size_t ny = static_cast<size_t>(p_ny);
        const size_t slice_stride = nx * ny;

        for (int32_t z = 1; z < p_nz - 1; ++z) {
            const size_t z_off = static_cast<size_t>(z) * slice_stride;
            for (int32_t y = 1; y < p_ny - 1; ++y) {
                const size_t row_off = z_off + static_cast<size_t>(y) * nx;

                godot::Vector3 *IDEAM_RESTRICT       out_row = p_out_vel  + row_off;
                const godot::Vector3 *IDEAM_RESTRICT row_c   = p_psi_grid + row_off;
                const godot::Vector3 *IDEAM_RESTRICT row_yp  = p_psi_grid + row_off + nx;
                const godot::Vector3 *IDEAM_RESTRICT row_ym  = p_psi_grid + row_off - nx;
                const godot::Vector3 *IDEAM_RESTRICT row_zp  = p_psi_grid + row_off + slice_stride;
                const godot::Vector3 *IDEAM_RESTRICT row_zm  = p_psi_grid + row_off - slice_stride;

                for (int32_t x = 1; x < p_nx - 1; ++x) {
                    const float dpsi_z_dy = row_yp[x].z - row_ym[x].z;
                    const float dpsi_y_dz = row_zp[x].y - row_zm[x].y;
                    const float dpsi_x_dz = row_zp[x].x - row_zm[x].x;
                    const float dpsi_z_dx = row_c[x + 1].z - row_c[x - 1].z;
                    const float dpsi_y_dx = row_c[x + 1].y - row_c[x - 1].y;
                    const float dpsi_x_dy = row_yp[x].x - row_ym[x].x;

                    out_row[x] = godot::Vector3(
                        (dpsi_z_dy - dpsi_y_dz) * p_scale,
                        (dpsi_x_dz - dpsi_z_dx) * p_scale,
                        (dpsi_y_dx - dpsi_x_dy) * p_scale
                    );
                }
            }
        }

        auto sample_clamped = [&](int32_t x, int32_t y, int32_t z) noexcept -> godot::Vector3 {
            const int32_t cx = std::clamp(x, 0, p_nx - 1);
            const int32_t cy = std::clamp(y, 0, p_ny - 1);
            const int32_t cz = std::clamp(z, 0, p_nz - 1);
            return p_psi_grid[(static_cast<size_t>(cz) * ny + static_cast<size_t>(cy)) * nx + static_cast<size_t>(cx)];
        };

        auto eval_boundary = [&](int32_t x, int32_t y, int32_t z) noexcept {
            const godot::Vector3 px1 = sample_clamped(x + 1, y, z);
            const godot::Vector3 px0 = sample_clamped(x - 1, y, z);
            const godot::Vector3 py1 = sample_clamped(x, y + 1, z);
            const godot::Vector3 py0 = sample_clamped(x, y - 1, z);
            const godot::Vector3 pz1 = sample_clamped(x, y, z + 1);
            const godot::Vector3 pz0 = sample_clamped(x, y, z - 1);

            p_out_vel[(static_cast<size_t>(z) * ny + static_cast<size_t>(y)) * nx + static_cast<size_t>(x)] = godot::Vector3(
                ((py1.z - py0.z) - (pz1.y - pz0.y)) * p_scale,
                ((pz1.x - pz0.x) - (px1.z - px0.z)) * p_scale,
                ((px1.y - px0.y) - (py1.x - py0.x)) * p_scale
            );
        };

        for (int32_t z = 0; z < p_nz; ++z) {
            const bool z_edge = (z == 0 || z == p_nz - 1);
            for (int32_t y = 0; y < p_ny; ++y) {
                const bool y_edge = (y == 0 || y == p_ny - 1);
                if (z_edge || y_edge) {
                    for (int32_t x = 0; x < p_nx; ++x) {
                        eval_boundary(x, y, z);
                    }
                } else {
                    eval_boundary(0, y, z);
                    eval_boundary(p_nx - 1, y, z);
                }
            }
        }
    }
};

static_assert(sizeof(VectorFieldCurlNoiseTransformLogic<>) == 64, "VectorFieldCurlNoiseTransformLogic must be exactly 64 bytes!");
static_assert(alignof(VectorFieldCurlNoiseTransformLogic<>) == 64, "VectorFieldCurlNoiseTransformLogic must be 64-byte aligned!");
static_assert(IsTransformLogic<VectorFieldCurlNoiseTransformLogic<>>, "VectorFieldCurlNoiseTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
