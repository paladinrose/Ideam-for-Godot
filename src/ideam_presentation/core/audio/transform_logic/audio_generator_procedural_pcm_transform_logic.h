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

#include <godot_cpp/classes/audio_stream_generator_playback.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `AudioGeneratorProceduralPCMTransformLogic<T>`
 *
 * Pushes procedural stereo (`Vector2`) or mono (`float`) PCM audio frames from a DOD
 * `Ring` or linear buffer into an `AudioStreamGeneratorPlayback` with constant-power
 * stereo panning and soft-clip limiting.
 */
template <typename T = godot::Vector2>
struct alignas(64) AudioGeneratorProceduralPCMTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::RING | BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR2 | DataType::FLOAT32;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "AudioStreamGenerator Procedural PCM Push";
    static constexpr std::string_view ui_category  = "Audio/Synthesis";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    godot::Ref<godot::AudioStreamGeneratorPlayback> generator_playback; // 8B
    uint32_t target_buffer_id       = INVALID_ID;                       // 4B: PCM sample buffer (Vector2 or float)
    float master_gain               = 1.0f;                             // 4B -> 16B
    float stereo_pan                = 0.0f;                             // 4B: -1 = Left, 0 = Center, +1 = Right
    bool apply_soft_clip_limiter    = true;                             // 1B -> 21B
    uint8_t reserved_padding[51 - sizeof(godot::Ref<godot::AudioStreamGeneratorPlayback>)] = {0}; // 43B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        audio::detail::add_buffer_ui_prop(props, "target_buffer_id");
        audio::detail::add_basic_ui_prop(props, "generator_playback", godot::Variant::OBJECT, godot::Variant());
        audio::detail::add_basic_ui_prop(props, "master_gain", godot::Variant::FLOAT, 1.0f);
        audio::detail::add_basic_ui_prop(props, "stereo_pan", godot::Variant::FLOAT, 0.0f);
        audio::detail::add_basic_ui_prop(props, "apply_soft_clip_limiter", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("generator_playback")) generator_playback = p_props["generator_playback"];
        if (p_props.has("master_gain")) master_gain = std::max(0.0f, static_cast<float>(p_props["master_gain"]));
        if (p_props.has("stereo_pan")) stereo_pan = std::clamp(static_cast<float>(p_props["stereo_pan"]), -1.0f, 1.0f);
        if (p_props.has("apply_soft_clip_limiter")) apply_soft_clip_limiter = static_cast<bool>(p_props["apply_soft_clip_limiter"]);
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
            if (generator_playback.is_null()) return;

            const GrantPartPOD *pcm_part = audio::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pcm_part || !pcm_part->raw_base_ptr) return;

            godot::AudioStreamGeneratorPlayback *pb = generator_playback.ptr();
            const int32_t avail_frames = pb->get_frames_available();
            if (avail_frames <= 0) return;

            const bool is_stereo = (pcm_part->element_stride >= sizeof(godot::Vector2));
            const uint32_t stride = std::max<uint32_t>(is_stereo ? sizeof(godot::Vector2) : sizeof(float), pcm_part->element_stride);
            const int32_t cap_frames = static_cast<int32_t>(pcm_part->capacity_bytes / stride);
            const int32_t src_frames = (pcm_part->selection.element_count > 0)
                ? std::min<int32_t>(static_cast<int32_t>(pcm_part->selection.element_count), cap_frames)
                : cap_frames;
            const int32_t frames_to_push = std::min(avail_frames, src_frames);
            if (frames_to_push <= 0) return;

            float pan_l = 1.0f;
            float pan_r = 1.0f;
            audio_constant_power_pan(stereo_pan, pan_l, pan_r);
            const float gain_l = pan_l * master_gain;
            const float gain_r = pan_r * master_gain;

            godot::PackedVector2Array out_frames;
            out_frames.resize(frames_to_push);
            godot::Vector2 *dst = out_frames.ptrw();

            for (int32_t i = 0; i < frames_to_push; ++i) {
                godot::Vector2 sample;
                if (is_stereo) {
                    sample = *reinterpret_cast<const godot::Vector2 *>(pcm_part->raw_base_ptr + static_cast<size_t>(i) * stride) * master_gain;
                } else {
                    const float m = *reinterpret_cast<const float *>(pcm_part->raw_base_ptr + static_cast<size_t>(i) * stride);
                    sample = godot::Vector2(m * gain_l, m * gain_r);
                }

                sample.x = audio_soft_clip_sample(sample.x, apply_soft_clip_limiter);
                sample.y = audio_soft_clip_sample(sample.y, apply_soft_clip_limiter);
                dst[i] = sample;
            }

            pb->push_buffer(out_frames);
        }
    }
};

static_assert(sizeof(AudioGeneratorProceduralPCMTransformLogic<>) == 64, "AudioGeneratorProceduralPCMTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<AudioGeneratorProceduralPCMTransformLogic<>>, "AudioGeneratorProceduralPCMTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
