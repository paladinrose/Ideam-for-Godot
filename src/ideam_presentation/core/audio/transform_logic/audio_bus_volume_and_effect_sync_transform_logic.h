#pragma once

#include "core/audio/audio_common.h"
#include "core/audio/audio_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/classes/audio_effect.hpp>
#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `AudioBusVolumeAndEffectSyncTransformLogic<T>`
 *
 * Drives `AudioServer` bus `volume_db` (direct dB or linear gain -> dB conversion) and
 * `AudioEffect` resource properties (such as `cutoff_hz`, `room_size`, `wet`, `pitch_scale`)
 * from DOD scalar buffers.
 */
template <typename T = float>
struct alignas(64) AudioBusVolumeAndEffectSyncTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::FLOAT32 | DataType::FLOAT64;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "AudioServer Bus Volume & Effect Parameter Sync";
    static constexpr std::string_view ui_category  = "Audio/Mixing";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id           = INVALID_ID;                      // 4B
    int32_t target_mode                 = 0;                               // 4B: 0=Volume(dB), 1=Linear->dB, 2=Effect Property
    int32_t bus_index                   = 0;                               // 4B
    int32_t effect_index                = 0;                               // 4B -> 16B
    int32_t source_element_index        = 0;                               // 4B
    float value_scale                   = 1.0f;                            // 4B
    float value_bias                    = 0.0f;                            // 4B
    uint32_t reserved_u32               = 0;                               // 4B -> 32B
    godot::StringName effect_property   = godot::StringName("cutoff_hz");  // 8B -> 40B
    uint8_t reserved_padding[32 - sizeof(godot::StringName)] = {0};        // 24B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        audio::detail::add_buffer_ui_prop(props, "target_buffer_id");
        audio::detail::add_basic_ui_prop(
            props, "target_mode", godot::Variant::INT, 0,
            2, "Bus Volume (dB),Bus Volume (Linear -> dB),Bus Effect Property"
        );
        audio::detail::add_basic_ui_prop(props, "bus_index", godot::Variant::INT, 0);
        audio::detail::add_basic_ui_prop(props, "effect_index", godot::Variant::INT, 0);
        audio::detail::add_basic_ui_prop(props, "effect_property", godot::Variant::STRING_NAME, godot::StringName("cutoff_hz"));
        audio::detail::add_basic_ui_prop(props, "source_element_index", godot::Variant::INT, 0);
        audio::detail::add_basic_ui_prop(props, "value_scale", godot::Variant::FLOAT, 1.0f);
        audio::detail::add_basic_ui_prop(props, "value_bias", godot::Variant::FLOAT, 0.0f);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("target_mode")) target_mode = std::clamp<int32_t>(static_cast<int32_t>(p_props["target_mode"]), 0, 2);
        if (p_props.has("bus_index")) bus_index = std::max<int32_t>(0, static_cast<int32_t>(p_props["bus_index"]));
        if (p_props.has("effect_index")) effect_index = std::max<int32_t>(0, static_cast<int32_t>(p_props["effect_index"]));
        if (p_props.has("effect_property")) effect_property = p_props["effect_property"];
        if (p_props.has("source_element_index")) source_element_index = std::max<int32_t>(0, static_cast<int32_t>(p_props["source_element_index"]));
        if (p_props.has("value_scale")) value_scale = static_cast<float>(p_props["value_scale"]);
        if (p_props.has("value_bias")) value_bias = static_cast<float>(p_props["value_bias"]);
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            const GrantPartPOD *part = audio::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!part || !part->raw_base_ptr) return;

            godot::AudioServer *as = godot::AudioServer::get_singleton();
            if (!as || bus_index < 0 || bus_index >= as->get_bus_count()) return;

            const bool is_f64 = std::is_same_v<T, double> || part->element_stride >= sizeof(double);
            const uint32_t stride = std::max<uint32_t>(is_f64 ? sizeof(double) : sizeof(float), part->element_stride);
            const int64_t count = static_cast<int64_t>(part->capacity_bytes / stride);
            if (count <= 0) return;

            const int64_t idx = std::min<int64_t>(source_element_index, count - 1);
            const uint8_t *elem_ptr = part->raw_base_ptr + static_cast<size_t>(idx) * stride;
            const float raw_val = std::is_same_v<T, double>
                ? static_cast<float>(*reinterpret_cast<const double *>(elem_ptr))
                : *reinterpret_cast<const float *>(elem_ptr);
            const float mapped_val = raw_val * value_scale + value_bias;

            if (target_mode == static_cast<int32_t>(AudioBusSyncMode::VOLUME_DB)) {
                as->set_bus_volume_db(bus_index, std::clamp(mapped_val, -80.0f, 24.0f));
            } else if (target_mode == static_cast<int32_t>(AudioBusSyncMode::LINEAR_TO_DB)) {
                as->set_bus_volume_db(bus_index, audio_linear_to_db(mapped_val));
            } else if (effect_index >= 0 && effect_index < as->get_bus_effect_count(bus_index) && !effect_property.is_empty()) {
                godot::Ref<godot::AudioEffect> fx = as->get_bus_effect(bus_index, effect_index);
                if (fx.is_valid()) {
                    fx->set(effect_property, mapped_val);
                }
            }
        }
    }
};

static_assert(sizeof(AudioBusVolumeAndEffectSyncTransformLogic<>) == 64, "AudioBusVolumeAndEffectSyncTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<AudioBusVolumeAndEffectSyncTransformLogic<>>, "AudioBusVolumeAndEffectSyncTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
