#pragma once

/**
 * @file cymatic_chladni_modal_field_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic task struct (`CYM2`) for `IdeamCymatics`.
 *        Evaluates superposed Chladni plate & circular Bessel eigenmodes driven by FFT peaks.
 */

#include "core/cymatics/cymatics_solver_core.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = float,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) CymaticChladniModalFieldTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types = DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "CYM2 Chladni & Bessel Modal Field";
    static constexpr std::string_view ui_category  = "Cymatics";

    uint32_t target_buffer_id    = INVALID_ID; ///< Primary output modal field buffer.
    uint32_t fft_peaks_buffer_id = INVALID_ID;
    uint32_t grid_width          = 32;
    uint32_t grid_height         = 32;
    float chladni_m              = 3.0f;
    float chladni_n              = 5.0f;
    float chladni_a              = 1.0f;
    float chladni_b              = -1.0f;
    float bessel_order           = 2.0f;
    float bessel_root            = 5.1356f;
    float time_sec               = 0.0f;
    uint8_t wave_mode            = static_cast<uint8_t>(CymaticWaveMode::MODE_HYBRID);
    uint8_t reserved_padding[19] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "fft_peaks_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "grid_width",   godot::Variant::INT,   static_cast<int64_t>(32));
        worldgen::detail::append_worldgen_ui_prop(props, "grid_height",  godot::Variant::INT,   static_cast<int64_t>(32));
        worldgen::detail::append_worldgen_ui_prop(props, "chladni_m",    godot::Variant::FLOAT, 3.0);
        worldgen::detail::append_worldgen_ui_prop(props, "chladni_n",    godot::Variant::FLOAT, 5.0);
        worldgen::detail::append_worldgen_ui_prop(props, "chladni_a",    godot::Variant::FLOAT, 1.0);
        worldgen::detail::append_worldgen_ui_prop(props, "chladni_b",    godot::Variant::FLOAT, -1.0);
        worldgen::detail::append_worldgen_ui_prop(props, "bessel_order", godot::Variant::FLOAT, 2.0);
        worldgen::detail::append_worldgen_ui_prop(props, "bessel_root",  godot::Variant::FLOAT, 5.1356);
        worldgen::detail::append_worldgen_ui_prop(props, "time_sec",     godot::Variant::FLOAT, 0.0);
        worldgen::detail::append_worldgen_ui_prop(props, "wave_mode",    godot::Variant::INT,   static_cast<int64_t>(CymaticWaveMode::MODE_HYBRID));
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("out_field_buffer_id") && target_buffer_id == INVALID_ID) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["out_field_buffer_id"]));
        }
        if (p_props.has("fft_peaks_buffer_id")) fft_peaks_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["fft_peaks_buffer_id"]));
        if (p_props.has("grid_width"))          grid_width          = static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_width"]));
        if (p_props.has("grid_height"))         grid_height         = static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_height"]));
        if (p_props.has("chladni_m"))           chladni_m           = static_cast<float>(static_cast<double>(p_props["chladni_m"]));
        if (p_props.has("chladni_n"))           chladni_n           = static_cast<float>(static_cast<double>(p_props["chladni_n"]));
        if (p_props.has("chladni_a"))           chladni_a           = static_cast<float>(static_cast<double>(p_props["chladni_a"]));
        if (p_props.has("chladni_b"))           chladni_b           = static_cast<float>(static_cast<double>(p_props["chladni_b"]));
        if (p_props.has("bessel_order"))        bessel_order        = static_cast<float>(static_cast<double>(p_props["bessel_order"]));
        if (p_props.has("bessel_root"))         bessel_root         = static_cast<float>(static_cast<double>(p_props["bessel_root"]));
        if (p_props.has("time_sec"))            time_sec            = static_cast<float>(static_cast<double>(p_props["time_sec"]));
        if (p_props.has("wave_mode"))           wave_mode           = static_cast<uint8_t>(static_cast<int64_t>(p_props["wave_mode"]));
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t out_cap = 0;
        float *out_ptr = worldgen::detail::resolve_worldgen_buffer_ptr<float>(p_ctx, target_buffer_id, out_cap);
        const size_t needed = static_cast<size_t>(grid_width) * grid_height;
        if (!out_ptr || out_cap < needed) {
            return;
        }

        size_t fft_cap       = 0;
        const float *fft_ptr = worldgen::detail::resolve_worldgen_buffer_ptr<const float>(p_ctx, fft_peaks_buffer_id, fft_cap);
        const uint32_t fft_count = fft_ptr ? static_cast<uint32_t>(fft_cap) : 0u;

        CymaticGridConfigPOD cfg;
        cfg.width        = grid_width;
        cfg.height       = grid_height;
        cfg.chladni_m    = chladni_m;
        cfg.chladni_n    = chladni_n;
        cfg.chladni_a    = chladni_a;
        cfg.chladni_b    = chladni_b;
        cfg.bessel_order = bessel_order;
        cfg.bessel_root  = bessel_root;
        cfg.wave_mode    = wave_mode;

        CymaticsSolverCore::evaluate_chladni_modal_field(
            out_ptr, cfg, fft_ptr, fft_count, time_sec
        );
    }
};

static_assert(sizeof(CymaticChladniModalFieldTransformLogic<>) == 64, "CYM2 must be 64 bytes!");
static_assert(IsTransformLogic<CymaticChladniModalFieldTransformLogic<>>, "CYM2 must satisfy IsTransformLogic!");

} // namespace ideam::core
