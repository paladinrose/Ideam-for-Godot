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
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `LightProbeSHBakeTransformLogic<T>`
 *
 * Dual-mode L2 Spherical Harmonics GI task logic:
 * - `BAKE_PROBES`: projects active `LightInstancePOD` lights onto `LightProbeSHPOD` probes.
 * - `SAMPLE_IRRADIANCE`: evaluates directional L2 SH irradiance at query world positions/normals.
 */
template <typename T = godot::Vector4>
struct alignas(64) LightProbeSHBakeTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::VECTOR4 | DataType::VECTOR3 | DataType::COLOR | DataType::BYTE;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Light Probe L2 SH GI Bake / Sample";
    static constexpr std::string_view ui_category  = "Lighting/GI";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t probe_buffer_id          = INVALID_ID; // 4B: LightProbeSHPOD array buffer
    uint32_t light_instance_buffer_id = INVALID_ID; // 4B: LightInstancePOD array buffer
    uint32_t query_pos_buffer_id      = INVALID_ID; // 4B: Query world positions (Vector3)
    uint32_t query_normal_buffer_id   = INVALID_ID; // 4B: Query world normals (Vector3) -> 16B
    uint32_t irradiance_out_buffer_id = INVALID_ID; // 4B: Output Vector3/Vector4/Color irradiance
    float ambient_r                   = 0.06f;      // 4B
    float ambient_g                   = 0.06f;      // 4B
    float ambient_b                   = 0.08f;      // 4B -> 32B
    uint8_t probe_mode                = static_cast<uint8_t>(LightingProbeMode::BAKE_PROBES); // 1B
    uint8_t reserved_padding[31]      = {0u};       // 31B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        lighting::detail::add_buffer_ui_prop(props, "probe_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "light_instance_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "query_pos_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "query_normal_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "irradiance_out_buffer_id");
        lighting::detail::add_basic_ui_prop(props, "ambient_r", godot::Variant::FLOAT, 0.06f);
        lighting::detail::add_basic_ui_prop(props, "ambient_g", godot::Variant::FLOAT, 0.06f);
        lighting::detail::add_basic_ui_prop(props, "ambient_b", godot::Variant::FLOAT, 0.08f);

        godot::Dictionary mode_prop;
        mode_prop["name"]        = "probe_mode";
        mode_prop["type"]        = godot::Variant::INT;
        mode_prop["hint"]        = godot::PROPERTY_HINT_ENUM;
        mode_prop["hint_string"] = "Bake Probes:0,Sample Irradiance:1";
        props.push_back(mode_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        if (probe_mode == static_cast<uint8_t>(LightingProbeMode::SAMPLE_IRRADIANCE) &&
            irradiance_out_buffer_id != INVALID_ID) {
            return irradiance_out_buffer_id;
        }
        return probe_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("probe_buffer_id")) {
            probe_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["probe_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && probe_buffer_id == INVALID_ID) {
            probe_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("light_instance_buffer_id")) {
            light_instance_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["light_instance_buffer_id"]));
        }
        if (p_props.has("query_pos_buffer_id")) {
            query_pos_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["query_pos_buffer_id"]));
        }
        if (p_props.has("query_normal_buffer_id")) {
            query_normal_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["query_normal_buffer_id"]));
        }
        if (p_props.has("irradiance_out_buffer_id")) {
            irradiance_out_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["irradiance_out_buffer_id"]));
        }
        if (p_props.has("ambient_r")) ambient_r = std::max(0.0f, static_cast<float>(p_props["ambient_r"]));
        if (p_props.has("ambient_g")) ambient_g = std::max(0.0f, static_cast<float>(p_props["ambient_g"]));
        if (p_props.has("ambient_b")) ambient_b = std::max(0.0f, static_cast<float>(p_props["ambient_b"]));
        if (p_props.has("probe_mode")) {
            probe_mode = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["probe_mode"]), 0, 1));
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
            GrantPartPOD *probe_part = const_cast<GrantPartPOD *>(
                lighting::detail::resolve_primary_grant_part(p_context, probe_buffer_id)
            );
            if (!probe_part || !probe_part->raw_base_ptr || probe_part->capacity_bytes < sizeof(LightProbeSHPOD)) {
                return;
            }
            const size_t n_probes = probe_part->capacity_bytes / sizeof(LightProbeSHPOD);
            auto *probes = reinterpret_cast<LightProbeSHPOD *>(probe_part->raw_base_ptr);

            if (probe_mode == static_cast<uint8_t>(LightingProbeMode::BAKE_PROBES)) {
                const GrantPartPOD *light_part = (light_instance_buffer_id != INVALID_ID)
                    ? p_context.get_grant_part(light_instance_buffer_id)
                    : nullptr;
                const LightInstancePOD *lights = nullptr;
                size_t n_lights = 0u;
                if (light_part && light_part->raw_base_ptr && light_part->capacity_bytes >= sizeof(LightInstancePOD)) {
                    lights = reinterpret_cast<const LightInstancePOD *>(light_part->raw_base_ptr);
                    n_lights = light_part->capacity_bytes / sizeof(LightInstancePOD);
                }
                const float amb[3] = {ambient_r, ambient_g, ambient_b};
                lighting::project_lights_to_sh_probes_batch(lights, nullptr, n_lights, probes, n_probes, amb);
            } else {
                const GrantPartPOD *qpos_part = (query_pos_buffer_id != INVALID_ID) ? p_context.get_grant_part(query_pos_buffer_id) : nullptr;
                const GrantPartPOD *qnrm_part = (query_normal_buffer_id != INVALID_ID) ? p_context.get_grant_part(query_normal_buffer_id) : nullptr;
                GrantPartPOD *out_part        = (irradiance_out_buffer_id != INVALID_ID)
                    ? const_cast<GrantPartPOD *>(p_context.get_grant_part(irradiance_out_buffer_id))
                    : nullptr;
                if (!qpos_part || !qpos_part->raw_base_ptr || !out_part || !out_part->raw_base_ptr) {
                    return;
                }

                const uint32_t pos_stride = std::max<uint32_t>(sizeof(godot::Vector3), qpos_part->element_stride);
                const uint32_t out_stride = std::max<uint32_t>(sizeof(godot::Vector3), out_part->element_stride);
                const int64_t n_queries = std::min<int64_t>(
                    static_cast<int64_t>(qpos_part->capacity_bytes / pos_stride),
                    static_cast<int64_t>(out_part->capacity_bytes / out_stride)
                );

                for (int64_t i = 0; i < n_queries; ++i) {
                    godot::Vector3 pos;
                    if (!lighting::detail::read_vec3_elem(*qpos_part, i, pos)) {
                        continue;
                    }
                    godot::Vector3 nrm(0.0f, 1.0f, 0.0f);
                    if (qnrm_part) {
                        (void)lighting::detail::read_vec3_elem(*qnrm_part, i, nrm);
                    }
                    const float qpos[3] = {pos.x, pos.y, pos.z};
                    const float qnrm[3] = {nrm.x, nrm.y, nrm.z};
                    float rgb[3] = {0.0f, 0.0f, 0.0f};
                    lighting::sample_sh_probes_irradiance_batch(probes, n_probes, qpos, qnrm, 1u, rgb);

                    uint8_t *dst = out_part->raw_base_ptr + static_cast<size_t>(i) * out_stride;
                    if (out_stride >= sizeof(godot::Vector4)) {
                        const godot::Vector4 v4(rgb[0], rgb[1], rgb[2], 1.0f);
                        std::memcpy(dst, &v4, sizeof(v4));
                    } else {
                        const godot::Vector3 v3(rgb[0], rgb[1], rgb[2]);
                        std::memcpy(dst, &v3, sizeof(v3));
                    }
                }
            }
        }
    }
};

static_assert(sizeof(LightProbeSHBakeTransformLogic<>) == 64, "LightProbeSHBakeTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<LightProbeSHBakeTransformLogic<>>, "LightProbeSHBakeTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
