#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/aosoa_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/vfx/vfx_common.h"
#include "core/vfx/vfx_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `ParticleLifetimeAndCurveTransformLogic<T>`
 *
 * Advances particle `age += delta`, computes normalized age `t in [0, 1]`, and evaluates
 * smooth scale and color/opacity ramps over the particle's lifetime.
 */
template <typename T = godot::Vector2>
struct alignas(64) ParticleLifetimeAndCurveTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = SoAStrategy;
    using DefaultView     = AOSOAView<T, 4, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::SOA | BufferLayoutType::TILED_SOA | BufferLayoutType::FLAT;
    static constexpr DataType required_types              = DataType::VECTOR2 | DataType::FLOAT32 | DataType::COLOR;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Particle Age Advance & Lifetime Curve Ramp";
    static constexpr std::string_view ui_category  = "VFX/Lifecycle";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t lifetime_buffer_id  = INVALID_ID; // 4B
    uint32_t scale_buffer_id     = INVALID_ID; // 4B
    uint32_t color_buffer_id     = INVALID_ID; // 4B
    float fallback_lifetime      = 2.0f;       // 4B -> 16B

    float scale_birth            = 0.25f;      // 4B
    float scale_peak             = 1.0f;       // 4B
    float scale_death            = 0.0f;       // 4B
    float peak_normalized_time   = 0.25f;      // 4B -> 32B

    godot::Color color_birth{1.0f, 0.9f, 0.5f, 1.0f};  // 16B -> 48B
    godot::Color color_death{0.8f, 0.2f, 0.05f, 0.0f}; // 16B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        vfx::detail::add_buffer_ui_prop(props, "lifetime_buffer_id");
        vfx::detail::add_buffer_ui_prop(props, "scale_buffer_id");
        vfx::detail::add_buffer_ui_prop(props, "color_buffer_id");
        vfx::detail::add_basic_ui_prop(props, "fallback_lifetime", godot::Variant::FLOAT, 2.0f);
        vfx::detail::add_basic_ui_prop(props, "scale_birth", godot::Variant::FLOAT, 0.25f);
        vfx::detail::add_basic_ui_prop(props, "scale_peak", godot::Variant::FLOAT, 1.0f);
        vfx::detail::add_basic_ui_prop(props, "scale_death", godot::Variant::FLOAT, 0.0f);
        vfx::detail::add_basic_ui_prop(props, "peak_normalized_time", godot::Variant::FLOAT, 0.25f);
        vfx::detail::add_basic_ui_prop(props, "color_birth", godot::Variant::COLOR, godot::Color(1.0f, 0.9f, 0.5f, 1.0f));
        vfx::detail::add_basic_ui_prop(props, "color_death", godot::Variant::COLOR, godot::Color(0.8f, 0.2f, 0.05f, 0.0f));
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (lifetime_buffer_id != INVALID_ID) ? lifetime_buffer_id : scale_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("lifetime_buffer_id")) {
            lifetime_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["lifetime_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && lifetime_buffer_id == INVALID_ID) {
            lifetime_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("buffer_id") && lifetime_buffer_id == INVALID_ID) {
            lifetime_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }

        if (p_props.has("scale_buffer_id")) scale_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["scale_buffer_id"]));
        if (p_props.has("color_buffer_id")) color_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["color_buffer_id"]));
        if (p_props.has("fallback_lifetime")) fallback_lifetime = std::max(1e-3f, static_cast<float>(p_props["fallback_lifetime"]));
        if (p_props.has("scale_birth")) scale_birth = static_cast<float>(p_props["scale_birth"]);
        if (p_props.has("scale_peak")) scale_peak = static_cast<float>(p_props["scale_peak"]);
        if (p_props.has("scale_death")) scale_death = static_cast<float>(p_props["scale_death"]);
        if (p_props.has("peak_normalized_time")) peak_normalized_time = std::clamp(static_cast<float>(p_props["peak_normalized_time"]), 0.01f, 0.99f);
        if (p_props.has("color_birth")) color_birth = static_cast<godot::Color>(p_props["color_birth"]);
        if (p_props.has("color_death")) color_death = static_cast<godot::Color>(p_props["color_death"]);
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, godot::Vector2> || std::is_same_v<T, float> || std::is_same_v<T, godot::Color>) {
            const GrantPartPOD *life_part = vfx::detail::resolve_primary_grant_part(p_context, lifetime_buffer_id);
            if (!life_part || !life_part->raw_base_ptr) return;

            const GrantPartPOD *scale_part = (scale_buffer_id != INVALID_ID) ? p_context.get_grant_part(scale_buffer_id) : nullptr;
            const GrantPartPOD *color_part = (color_buffer_id != INVALID_ID) ? p_context.get_grant_part(color_buffer_id) : nullptr;

            const bool is_packed_v2 = (life_part->element_stride >= sizeof(godot::Vector2));
            const uint32_t l_stride = std::max<uint32_t>(is_packed_v2 ? sizeof(godot::Vector2) : sizeof(float), life_part->element_stride);
            const int64_t max_life = static_cast<int64_t>(life_part->capacity_bytes / l_stride);
            const int64_t n_particles = (life_part->selection.element_count > 0)
                ? std::min<int64_t>(life_part->selection.element_count, max_life)
                : max_life;

            const float dt = (p_context.delta > 0.0) ? static_cast<float>(p_context.delta) : (1.0f / 60.0f);

            for (int64_t i = 0; i < n_particles; ++i) {
                float age = 0.0f;
                float lifetime = fallback_lifetime;

                if (is_packed_v2) {
                    godot::Vector2 &al = *reinterpret_cast<godot::Vector2 *>(life_part->raw_base_ptr + static_cast<size_t>(i) * l_stride);
                    al.x += dt;
                    age = al.x;
                    lifetime = std::max(1e-4f, al.y);
                } else {
                    float &a = *reinterpret_cast<float *>(life_part->raw_base_ptr + static_cast<size_t>(i) * l_stride);
                    a += dt;
                    age = a;
                }

                const float t = std::clamp(age / lifetime, 0.0f, 1.0f);

                if (scale_part && scale_part->raw_base_ptr && static_cast<size_t>(i + 1) * sizeof(float) <= scale_part->capacity_bytes) {
                    reinterpret_cast<float *>(scale_part->raw_base_ptr)[i] =
                        vfx::eval_particle_scale_ramp(t, scale_birth, scale_peak, scale_death, peak_normalized_time);
                }
                if (color_part && color_part->raw_base_ptr && static_cast<size_t>(i + 1) * sizeof(godot::Color) <= color_part->capacity_bytes) {
                    reinterpret_cast<godot::Color *>(color_part->raw_base_ptr)[i] = color_birth.lerp(color_death, t);
                }
            }
        }
    }
};

static_assert(sizeof(ParticleLifetimeAndCurveTransformLogic<>) == 64, "ParticleLifetimeAndCurveTransformLogic must be exactly 64 bytes!");
static_assert(alignof(ParticleLifetimeAndCurveTransformLogic<>) == 64, "ParticleLifetimeAndCurveTransformLogic must be 64-byte aligned!");
static_assert(IsTransformLogic<ParticleLifetimeAndCurveTransformLogic<>>, "ParticleLifetimeAndCurveTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
