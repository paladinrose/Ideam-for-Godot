#pragma once

#include "core/animation/animation_common.h"
#include "core/animation/transform_logic/animation_task_helpers.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief `OmniRotationConstraintTransformLogic<T, T_Strategy, T_View>`
 *
 * Evaluates selective per-axis `(bindX/Y/Z, invertX/Y/Z, angleOffsetDeg, blend_weight)`
 * Euler rotation constraints over skeleton bone rotation buffers (`Vector4` quaternions `(x, y, z, w)`)
 * and optional `OmniRotationConstraintPod` per-bone descriptor tables hoisted into `animation_common.h`.
 */
template <
    typename T = godot::Vector4,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) OmniRotationConstraintTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::VECTOR4 | DataType::VECTOR4D | DataType::VECTOR3 | DataType::VECTOR3D | DataType::BYTE | DataType::INT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Omni Rotation Euler Bone Constraint";
    static constexpr std::string_view ui_category  = "Animation";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_rotation_buffer_id = INVALID_ID;    ///< Target bone rotations (Vector4 quaternion)
    uint32_t source_rotation_buffer_id = INVALID_ID;    ///< Source bone rotations (Vector4 quaternion)
    uint32_t constraint_pod_buffer_id  = INVALID_ID;    ///< Optional `OmniRotationConstraintPod` table
    uint32_t parent_rotation_buffer_id = INVALID_ID;    ///< Optional parent bone rotation buffer when `is_local_space == 0`
    godot::Vector3 angle_offset_deg{0.0f, 0.0f, 0.0f};  ///< 12B: Default `(X, Y, Z)` Euler offset in degrees
    float blend_weight                 = 1.0f;          ///< 4B: Constraint blend factor `[0, 1]`
    uint8_t axis_bind_mask             = OMNI_AXIS_ALL; ///< 1B: Bit 0 = X, Bit 1 = Y, Bit 2 = Z
    uint8_t axis_invert_mask           = OMNI_AXIS_NONE;///< 1B: Bit 0 = X, Bit 1 = Y, Bit 2 = Z
    uint8_t is_local_space             = 1u;            ///< 1B: `1` = local space, `0` = world/component space
    uint8_t reserved_padding[29]       = {0};           ///< Pad to 64 bytes

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, godot::Variant p_def) {
            godot::Dictionary d;
            d["name"]    = p_name;
            d["type"]    = static_cast<int>(p_type);
            d["default"] = p_def;
            props.push_back(d);
        };
        add_prop("target_rotation_buffer_id", godot::Variant::INT,     static_cast<int64_t>(INVALID_ID));
        add_prop("source_rotation_buffer_id", godot::Variant::INT,     static_cast<int64_t>(INVALID_ID));
        add_prop("constraint_pod_buffer_id",  godot::Variant::INT,     static_cast<int64_t>(INVALID_ID));
        add_prop("parent_rotation_buffer_id", godot::Variant::INT,     static_cast<int64_t>(INVALID_ID));
        add_prop("angle_offset_deg",          godot::Variant::VECTOR3, godot::Vector3(0.0f, 0.0f, 0.0f));
        add_prop("blend_weight",              godot::Variant::FLOAT,   1.0);
        add_prop("axis_bind_mask",            godot::Variant::INT,     static_cast<int64_t>(OMNI_AXIS_ALL));
        add_prop("axis_invert_mask",          godot::Variant::INT,     static_cast<int64_t>(OMNI_AXIS_NONE));
        add_prop("is_local_space",            godot::Variant::BOOL,    true);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_rotation_buffer_id != INVALID_ID) ? target_rotation_buffer_id : constraint_pod_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_rotation_buffer_id")) {
            target_rotation_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_rotation_buffer_id"]));
        } else if (p_props.has("target_buffer_id")) {
            target_rotation_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("source_rotation_buffer_id")) {
            source_rotation_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["source_rotation_buffer_id"]));
        }
        if (p_props.has("constraint_pod_buffer_id")) {
            constraint_pod_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["constraint_pod_buffer_id"]));
        }
        if (p_props.has("parent_rotation_buffer_id")) {
            parent_rotation_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["parent_rotation_buffer_id"]));
        }
        if (p_props.has("angle_offset_deg")) {
            angle_offset_deg = static_cast<godot::Vector3>(p_props["angle_offset_deg"]);
        }
        if (p_props.has("blend_weight")) {
            blend_weight = std::clamp(static_cast<float>(static_cast<double>(p_props["blend_weight"])), 0.0f, 1.0f);
        }
        if (p_props.has("axis_bind_mask")) {
            axis_bind_mask = static_cast<uint8_t>(static_cast<int64_t>(p_props["axis_bind_mask"]) & 0x07);
        }
        if (p_props.has("axis_invert_mask")) {
            axis_invert_mask = static_cast<uint8_t>(static_cast<int64_t>(p_props["axis_invert_mask"]) & 0x07);
        }
        if (p_props.has("is_local_space")) {
            is_local_space = static_cast<bool>(p_props["is_local_space"]) ? 1u : 0u;
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t dst_cap = 0u, src_cap = 0u, pod_cap = 0u;
        auto *dst_q             = animation::detail::resolve_buffer_ptr<godot::Vector4>(p_ctx, target_rotation_buffer_id, dst_cap);
        const uint32_t src_id   = (source_rotation_buffer_id != INVALID_ID) ? source_rotation_buffer_id : target_rotation_buffer_id;
        const auto *src_q       = animation::detail::resolve_buffer_ptr<godot::Vector4>(p_ctx, src_id, src_cap);
        const auto *constraints = animation::detail::resolve_buffer_ptr<OmniRotationConstraintPod>(p_ctx, constraint_pod_buffer_id, pod_cap);

        if (!dst_q || dst_cap == 0u || !src_q || src_cap == 0u) {
            return;
        }

        auto eval_pair = [&](uint32_t p_src_idx, uint32_t p_dst_idx, const glm::vec3 &p_off_deg, uint8_t p_bind, uint8_t p_inv, float p_w) noexcept {
            if (p_src_idx >= src_cap || p_dst_idx >= dst_cap) {
                return;
            }
            const glm::quat sq = animation::detail::to_glm_quat(src_q[p_src_idx]);
            const glm::quat dq = animation::detail::to_glm_quat(dst_q[p_dst_idx]);

            const glm::vec3 constrained_euler = evaluate_omni_euler_rad(
                quat_to_euler_yxz_rad(sq),
                quat_to_euler_yxz_rad(dq),
                p_off_deg,
                p_bind,
                p_inv,
                p_w
            );

            const glm::quat out_q = quat_from_euler_yxz_rad(constrained_euler);
            dst_q[p_dst_idx] = godot::Vector4(out_q.x, out_q.y, out_q.z, out_q.w);
        };

        if (constraints && pod_cap > 0u) {
            for (size_t i = 0u; i < pod_cap; ++i) {
                const OmniRotationConstraintPod &c = constraints[i];
                eval_pair(
                    c.source_bone_index,
                    c.target_bone_index,
                    c.angle_offset_deg,
                    c.axis_bind_mask,
                    c.axis_invert_mask,
                    c.blend_weight * blend_weight
                );
            }
        } else {
            const glm::vec3 default_off = animation::detail::to_glm_vec3(angle_offset_deg);
            const size_t n = std::min<size_t>(dst_cap, src_cap);
            for (size_t i = 0u; i < n; ++i) {
                eval_pair(
                    static_cast<uint32_t>(i),
                    static_cast<uint32_t>(i),
                    default_off,
                    axis_bind_mask,
                    axis_invert_mask,
                    blend_weight
                );
            }
        }
    }
};

static_assert(sizeof(OmniRotationConstraintTransformLogic<>) == 64, "OmniRotationConstraintTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<OmniRotationConstraintTransformLogic<>>, "OmniRotationConstraintTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
