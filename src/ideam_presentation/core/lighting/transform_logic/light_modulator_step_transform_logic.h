#pragma once

#include "core/lighting/lighting_common.h"
#include "core/lighting/lighting_ops.h"
#include "core/lighting/lighting_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `LightModulatorStepTransformLogic<T>`
 *
 * Batch-advances `LightModulatorPOD` flicker/pulse tracks via `lighting::step_light_modulators_batch`,
 * or evaluates deterministic scalar waveform modulation directly into a `float` energy buffer.
 */
template <typename T = float>
struct alignas(64) LightModulatorStepTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::FLOAT32 | DataType::BYTE;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Light Modulator & Flicker Batch Step";
    static constexpr std::string_view ui_category  = "Lighting/Animation";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t modulator_buffer_id     = INVALID_ID; // 4B: Primary LightModulatorPOD or scalar energy buffer
    uint32_t energy_output_buffer_id = INVALID_ID; // 4B: Optional float output multiplier buffer
    uint32_t phase_buffer_id         = INVALID_ID; // 4B: Optional per-element phase float buffer (scalar mode)
    float delta_time                 = 0.0166667f; // 4B -> 16B
    float energy_min                 = 0.75f;      // 4B
    float energy_max                 = 1.15f;      // 4B
    float pulse_period               = 1.0f;       // 4B
    uint8_t pattern                  = static_cast<uint8_t>(LightFlickerPattern::PULSE); // 1B
    uint8_t reserved_padding[35]     = {0u};       // 35B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        lighting::detail::add_buffer_ui_prop(props, "modulator_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "energy_output_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "phase_buffer_id");
        lighting::detail::add_basic_ui_prop(props, "delta_time", godot::Variant::FLOAT, 0.0166667f);
        lighting::detail::add_basic_ui_prop(props, "energy_min", godot::Variant::FLOAT, 0.75f);
        lighting::detail::add_basic_ui_prop(props, "energy_max", godot::Variant::FLOAT, 1.15f);
        lighting::detail::add_basic_ui_prop(props, "pulse_period", godot::Variant::FLOAT, 1.0f);

        godot::Dictionary pat_prop;
        pat_prop["name"]        = "pattern";
        pat_prop["type"]        = godot::Variant::INT;
        pat_prop["hint"]        = godot::PROPERTY_HINT_ENUM;
        pat_prop["hint_string"] = "Steady:0,Flicker:1,Candle:2,Fluorescent:3,Pulse:4,Strobe:5,Spark:6";
        props.push_back(pat_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return modulator_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("modulator_buffer_id")) {
            modulator_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["modulator_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && modulator_buffer_id == INVALID_ID) {
            modulator_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("energy_output_buffer_id")) {
            energy_output_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["energy_output_buffer_id"]));
        }
        if (p_props.has("phase_buffer_id")) {
            phase_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["phase_buffer_id"]));
        }
        if (p_props.has("delta_time")) {
            delta_time = std::max(0.0f, static_cast<float>(p_props["delta_time"]));
        }
        if (p_props.has("energy_min")) {
            energy_min = std::max(0.0f, static_cast<float>(p_props["energy_min"]));
        }
        if (p_props.has("energy_max")) {
            energy_max = std::max(0.0f, static_cast<float>(p_props["energy_max"]));
        }
        if (p_props.has("pulse_period")) {
            pulse_period = std::max(0.01f, static_cast<float>(p_props["pulse_period"]));
        }
        if (p_props.has("pattern")) {
            pattern = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["pattern"]), 0, 6));
        }
    }

    template <typename T_View, typename T_Strategy>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            GrantPartPOD *mod_part = const_cast<GrantPartPOD *>(
                lighting::detail::resolve_primary_grant_part(p_context, modulator_buffer_id)
            );
            if (!mod_part || !mod_part->raw_base_ptr) {
                return;
            }
            GrantPartPOD *out_part = (energy_output_buffer_id != INVALID_ID)
                ? const_cast<GrantPartPOD *>(p_context.get_grant_part(energy_output_buffer_id))
                : nullptr;

            const float dt = (p_context.delta > 0.0) ? static_cast<float>(p_context.delta) : delta_time;

            if (mod_part->element_stride == sizeof(LightModulatorPOD) &&
                mod_part->capacity_bytes >= sizeof(LightModulatorPOD)) {
                const size_t n_mods = mod_part->capacity_bytes / sizeof(LightModulatorPOD);
                auto *mods = reinterpret_cast<LightModulatorPOD *>(mod_part->raw_base_ptr);
                float *out_floats = (out_part && out_part->raw_base_ptr &&
                                     out_part->capacity_bytes >= n_mods * sizeof(float))
                    ? reinterpret_cast<float *>(out_part->raw_base_ptr)
                    : nullptr;
                (void)lighting::step_light_modulators_batch(mods, n_mods, dt, out_floats);
                return;
            }

            // Scalar fallback: step per-light phase and compute deterministic modulation energy.
            const uint32_t stride = std::max<uint32_t>(sizeof(float), mod_part->element_stride);
            const int64_t n_elems = static_cast<int64_t>(mod_part->capacity_bytes / stride);
            GrantPartPOD *phase_part = (phase_buffer_id != INVALID_ID)
                ? const_cast<GrantPartPOD *>(p_context.get_grant_part(phase_buffer_id))
                : nullptr;

            const float period = std::max(0.01f, pulse_period);
            const float e_min = std::min(energy_min, energy_max);
            const float e_max = std::max(energy_min, energy_max);

            for (int64_t i = 0; i < n_elems; ++i) {
                if (!lighting::detail::is_selection_active_at(mod_part->selection, i)) {
                    continue;
                }
                float phase_sec = 0.0f;
                if (phase_part && phase_part->raw_base_ptr) {
                    if (lighting::detail::read_float_elem(*phase_part, i, phase_sec)) {
                        phase_sec += dt;
                        const uint32_t p_stride = std::max<uint32_t>(sizeof(float), phase_part->element_stride);
                        std::memcpy(phase_part->raw_base_ptr + static_cast<size_t>(i) * p_stride, &phase_sec, sizeof(float));
                    }
                } else {
                    phase_sec = static_cast<float>(i) * 0.17f + dt;
                }

                float mult = 1.0f;
                const auto pat = static_cast<LightFlickerPattern>(pattern);
                if (pat == LightFlickerPattern::PULSE) {
                    const float u = 0.5f + 0.5f * std::sin((phase_sec / period) * (2.0f * kLightingPi));
                    mult = e_min + (e_max - e_min) * u;
                } else if (pat == LightFlickerPattern::STROBE) {
                    const float half_p = period * 0.5f;
                    mult = (std::fmod(phase_sec, period) < half_p) ? e_max : e_min;
                } else if (pat != LightFlickerPattern::STEADY) {
                    const uint64_t tick = static_cast<uint64_t>(phase_sec / std::max(0.01f, period * 0.1f));
                    SeedStreamPOD rng((static_cast<uint64_t>(i) + 1ULL) * 0x9E3779B97F4A7C15ULL ^ tick);
                    mult = rng.next_float_range(e_min, e_max);
                }

                uint8_t *dst_ptr = (out_part && out_part->raw_base_ptr &&
                                    static_cast<size_t>(i) * std::max<uint32_t>(sizeof(float), out_part->element_stride) + sizeof(float) <= out_part->capacity_bytes)
                    ? (out_part->raw_base_ptr + static_cast<size_t>(i) * std::max<uint32_t>(sizeof(float), out_part->element_stride))
                    : (mod_part->raw_base_ptr + static_cast<size_t>(i) * stride);
                std::memcpy(dst_ptr, &mult, sizeof(float));
            }
        }
    }
};

static_assert(sizeof(LightModulatorStepTransformLogic<>) == 64, "LightModulatorStepTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<LightModulatorStepTransformLogic<>>, "LightModulatorStepTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
