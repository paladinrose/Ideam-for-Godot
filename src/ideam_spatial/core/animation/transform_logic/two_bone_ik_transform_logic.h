#pragma once

#include "core/animation/animation_common.h"
#include "core/animation/animation_ops.h"
#include "core/animation/transform_logic/animation_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/strategies.h"
#include "core/memory/views/swap_view.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `TwoBoneIKTransformLogic<T>`
 *
 * Analytical Law-of-Cosines 2-bone Inverse Kinematics solver with pole-vector bend-plane
 * alignment, axial twist, exponential soft-reach damping near full extension, and optional
 * batched limb triplet table (`Vector3i(root, mid, tip)`).
 */
template <typename T = godot::Vector3>
struct alignas(64) TwoBoneIKTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SwapView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::VECTOR3 | DataType::VECTOR3D | DataType::VECTOR4 | DataType::VECTOR4D;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Two-Bone IK";
    static constexpr std::string_view ui_category  = "Animation";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t joint_pos_buffer_id     = INVALID_ID;
    uint32_t joint_rot_buffer_id     = INVALID_ID;
    uint32_t target_pos_buffer_id    = INVALID_ID;
    uint32_t pole_pos_buffer_id      = INVALID_ID;
    uint32_t chain_indices_buffer_id = INVALID_ID;

    int32_t root_bone_index          = 0;
    int32_t mid_bone_index           = 1;
    int32_t tip_bone_index           = 2;

    godot::Vector3 default_pole_offset{0.0f, 0.0f, 1.0f};

    float upper_length               = 0.0f;
    float lower_length               = 0.0f;
    float soft_reach_ratio           = 0.95f;
    float ik_weight                  = 1.0f;
    float twist_angle_rad            = 0.0f;

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("joint_pos_buffer_id");
        add_buf("joint_rot_buffer_id");
        add_buf("target_pos_buffer_id");
        add_buf("pole_pos_buffer_id");
        add_buf("chain_indices_buffer_id");

        auto add_idx = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint"]        = godot::PROPERTY_HINT_RANGE;
            d["hint_string"] = "0,1024,1";
            props.push_back(d);
        };
        add_idx("root_bone_index");
        add_idx("mid_bone_index");
        add_idx("tip_bone_index");

        godot::Dictionary pole_prop;
        pole_prop["name"]        = "default_pole_offset";
        pole_prop["type"]        = godot::Variant::VECTOR3;
        pole_prop["hint_string"] = "suffix:m";
        props.push_back(pole_prop);

        godot::Dictionary l1_prop;
        l1_prop["name"]        = "upper_length";
        l1_prop["type"]        = godot::Variant::FLOAT;
        l1_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        l1_prop["hint_string"] = "0.0,20.0,0.001,suffix:m";
        props.push_back(l1_prop);

        godot::Dictionary l2_prop;
        l2_prop["name"]        = "lower_length";
        l2_prop["type"]        = godot::Variant::FLOAT;
        l2_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        l2_prop["hint_string"] = "0.0,20.0,0.001,suffix:m";
        props.push_back(l2_prop);

        godot::Dictionary soft_prop;
        soft_prop["name"]        = "soft_reach_ratio";
        soft_prop["type"]        = godot::Variant::FLOAT;
        soft_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        soft_prop["hint_string"] = "0.5,1.0,0.01";
        props.push_back(soft_prop);

        godot::Dictionary w_prop;
        w_prop["name"]        = "ik_weight";
        w_prop["type"]        = godot::Variant::FLOAT;
        w_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        w_prop["hint_string"] = "0.0,1.0,0.01";
        props.push_back(w_prop);

        godot::Dictionary tw_prop;
        tw_prop["name"]        = "twist_angle_rad";
        tw_prop["type"]        = godot::Variant::FLOAT;
        tw_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        tw_prop["hint_string"] = "-3.14159,3.14159,0.01,suffix:rad";
        props.push_back(tw_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return (joint_pos_buffer_id != INVALID_ID) ? joint_pos_buffer_id : joint_rot_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("joint_pos_buffer_id")) {
            joint_pos_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["joint_pos_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && joint_pos_buffer_id == INVALID_ID) {
            joint_pos_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("joint_rot_buffer_id")) {
            joint_rot_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["joint_rot_buffer_id"]));
        }
        if (p_props.has("target_pos_buffer_id")) {
            target_pos_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_pos_buffer_id"]));
        }
        if (p_props.has("pole_pos_buffer_id")) {
            pole_pos_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["pole_pos_buffer_id"]));
        }
        if (p_props.has("chain_indices_buffer_id")) {
            chain_indices_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["chain_indices_buffer_id"]));
        }
        if (p_props.has("root_bone_index")) {
            root_bone_index = static_cast<int32_t>(static_cast<int64_t>(p_props["root_bone_index"]));
        }
        if (p_props.has("mid_bone_index")) {
            mid_bone_index = static_cast<int32_t>(static_cast<int64_t>(p_props["mid_bone_index"]));
        }
        if (p_props.has("tip_bone_index")) {
            tip_bone_index = static_cast<int32_t>(static_cast<int64_t>(p_props["tip_bone_index"]));
        }
        if (p_props.has("default_pole_offset")) {
            default_pole_offset = static_cast<godot::Vector3>(p_props["default_pole_offset"]);
        }
        if (p_props.has("upper_length")) {
            upper_length = std::max(0.0f, static_cast<float>(p_props["upper_length"]));
        }
        if (p_props.has("lower_length")) {
            lower_length = std::max(0.0f, static_cast<float>(p_props["lower_length"]));
        }
        if (p_props.has("soft_reach_ratio")) {
            soft_reach_ratio = std::clamp(static_cast<float>(p_props["soft_reach_ratio"]), 0.5f, 1.0f);
        }
        if (p_props.has("ik_weight")) {
            ik_weight = std::clamp(static_cast<float>(p_props["ik_weight"]), 0.0f, 1.0f);
        }
        if (p_props.has("twist_angle_rad")) {
            twist_angle_rad = static_cast<float>(p_props["twist_angle_rad"]);
        }
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        if constexpr (std::is_same_v<T, godot::Vector3> || std::is_same_v<T, godot::Vector4>) {
            const GrantPartPOD *jpos_part = p_context.get_grant_part(joint_pos_buffer_id);
            const GrantPartPOD *tpos_part = p_context.get_grant_part(target_pos_buffer_id);
            if (!jpos_part || !jpos_part->raw_base_ptr || !tpos_part || !tpos_part->raw_base_ptr) {
                return;
            }

            const int64_t joint_cap  = static_cast<int64_t>(jpos_part->capacity_bytes / sizeof(godot::Vector3));
            const int64_t target_cap = static_cast<int64_t>(tpos_part->capacity_bytes / sizeof(godot::Vector3));
            if (joint_cap < 3 || target_cap <= 0) {
                return;
            }

            godot::Vector3 *__restrict raw_joints    = reinterpret_cast<godot::Vector3 *>(jpos_part->raw_base_ptr);
            const godot::Vector3 *__restrict targets = reinterpret_cast<const godot::Vector3 *>(tpos_part->raw_base_ptr);

            const GrantPartPOD *pole_part = (pole_pos_buffer_id != INVALID_ID) ? p_context.get_grant_part(pole_pos_buffer_id) : nullptr;
            const godot::Vector3 *__restrict poles = (pole_part && pole_part->raw_base_ptr)
                ? reinterpret_cast<const godot::Vector3 *>(pole_part->raw_base_ptr)
                : nullptr;
            const int64_t pole_cap = pole_part ? static_cast<int64_t>(pole_part->capacity_bytes / sizeof(godot::Vector3)) : 0;

            const GrantPartPOD *cidx_part = (chain_indices_buffer_id != INVALID_ID) ? p_context.get_grant_part(chain_indices_buffer_id) : nullptr;
            const godot::Vector3i *__restrict chain_triplets = (cidx_part && cidx_part->raw_base_ptr)
                ? reinterpret_cast<const godot::Vector3i *>(cidx_part->raw_base_ptr)
                : nullptr;
            const int64_t chain_cap = cidx_part ? static_cast<int64_t>(cidx_part->capacity_bytes / sizeof(godot::Vector3i)) : 0;

            const GrantPartPOD *jrot_part = (joint_rot_buffer_id != INVALID_ID) ? p_context.get_grant_part(joint_rot_buffer_id) : nullptr;
            godot::Vector4 *__restrict joint_rots = (jrot_part && jrot_part->raw_base_ptr)
                ? reinterpret_cast<godot::Vector4 *>(jrot_part->raw_base_ptr)
                : nullptr;
            const int64_t rot_cap = jrot_part ? static_cast<int64_t>(jrot_part->capacity_bytes / sizeof(godot::Vector4)) : 0;

            auto read_joint = [&](int64_t p_idx) noexcept -> godot::Vector3 {
                if constexpr (std::is_same_v<T, godot::Vector3>) {
                    return animation::detail::read_view_1d<T>(p_view, p_idx);
                } else {
                    return raw_joints[p_idx];
                }
            };

            auto write_joint = [&](int64_t p_idx, const godot::Vector3 &p_val) noexcept {
                if constexpr (std::is_same_v<T, godot::Vector3>) {
                    animation::detail::write_view_1d<T>(p_view, p_idx, p_val);
                } else {
                    raw_joints[p_idx] = p_val;
                }
            };

            const int64_t num_chains = chain_triplets
                ? std::min(chain_cap, target_cap)
                : std::min<int64_t>(target_cap, std::max<int64_t>(1, joint_cap / 3));

            for (int64_t c = 0; c < num_chains; ++c) {
                int32_t i_root = root_bone_index;
                int32_t i_mid  = mid_bone_index;
                int32_t i_tip  = tip_bone_index;

                if (chain_triplets) {
                    const godot::Vector3i &trip = chain_triplets[c];
                    i_root = trip.x;
                    i_mid  = trip.y;
                    i_tip  = trip.z;
                } else if (num_chains > 1) {
                    i_root = static_cast<int32_t>(c * 3);
                    i_mid  = static_cast<int32_t>(c * 3 + 1);
                    i_tip  = static_cast<int32_t>(c * 3 + 2);
                }

                if (i_root < 0 || i_mid < 0 || i_tip < 0 ||
                    i_root >= joint_cap || i_mid >= joint_cap || i_tip >= joint_cap) {
                    continue;
                }

                const godot::Vector3 p0   = read_joint(i_root);
                const godot::Vector3 p1   = read_joint(i_mid);
                const godot::Vector3 p2   = read_joint(i_tip);
                const godot::Vector3 tgt  = targets[c];
                const godot::Vector3 pole = (poles && c < pole_cap) ? poles[c] : (p0 + default_pole_offset);

                const TwoBoneIKResultPOD res = animation::solve_two_bone_ik(
                    animation::detail::to_glm_vec3(p0),
                    animation::detail::to_glm_vec3(p1),
                    animation::detail::to_glm_vec3(p2),
                    animation::detail::to_glm_vec3(tgt),
                    animation::detail::to_glm_vec3(pole),
                    upper_length,
                    lower_length,
                    soft_reach_ratio,
                    ik_weight,
                    twist_angle_rad
                );

                write_joint(i_root, p0);
                write_joint(i_mid, animation::detail::to_gd_vec3(res.mid_pos));
                write_joint(i_tip, animation::detail::to_gd_vec3(res.tip_pos));

                if (joint_rots && i_root < rot_cap && i_mid < rot_cap) {
                    joint_rots[i_root] = animation::detail::to_gd_vec4(res.root_rot_xyzw);
                    joint_rots[i_mid]  = animation::detail::to_gd_vec4(res.mid_rot_xyzw);
                }
            }
        }
    }
};

static_assert(sizeof(TwoBoneIKTransformLogic<>) == 64, "TwoBoneIKTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<TwoBoneIKTransformLogic<>>, "TwoBoneIKTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
