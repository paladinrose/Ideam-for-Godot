#pragma once

#include "core/animation/animation_common.h"
#include "core/animation/animation_ops.h"
#include "core/animation/transform_logic/animation_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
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
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `SpringBoneChainTransformLogic<T>`
 *
 * SIMD-aligned secondary motion spring-bone integrator with semi-implicit Euler spring/damping,
 * spherical body collider pushout, inextensible bone length enforcement, and conical angle limiting.
 */
template <typename T = godot::Vector3>
struct alignas(64) SpringBoneChainTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR3D;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Spring Bone Chain";
    static constexpr std::string_view ui_category  = "Animation";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t tip_pos_buffer_id         = INVALID_ID;
    uint32_t target_rest_buffer_id     = INVALID_ID;
    uint32_t parent_pos_buffer_id      = INVALID_ID;
    uint32_t velocity_buffer_id        = INVALID_ID;
    uint32_t collider_sphere_buffer_id = INVALID_ID;
    uint32_t bone_length_buffer_id     = INVALID_ID;

    float stiffness      = 120.0f;
    float damping        = 12.0f;
    float bone_length    = 0.25f;
    float max_angle_cos  = 0.70710678f;
    float tip_radius     = 0.05f;
    godot::Vector3 external_force{0.0f, -9.81f, 0.0f};
    uint8_t reserved_padding[8] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("tip_pos_buffer_id");
        add_buf("target_rest_buffer_id");
        add_buf("parent_pos_buffer_id");
        add_buf("velocity_buffer_id");
        add_buf("collider_sphere_buffer_id");
        add_buf("bone_length_buffer_id");

        godot::Dictionary stiff_prop;
        stiff_prop["name"]        = "stiffness";
        stiff_prop["type"]        = godot::Variant::FLOAT;
        stiff_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        stiff_prop["hint_string"] = "1.0,1000.0,1.0";
        props.push_back(stiff_prop);

        godot::Dictionary damp_prop;
        damp_prop["name"]        = "damping";
        damp_prop["type"]        = godot::Variant::FLOAT;
        damp_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        damp_prop["hint_string"] = "0.1,100.0,0.1";
        props.push_back(damp_prop);

        godot::Dictionary len_prop;
        len_prop["name"]        = "bone_length";
        len_prop["type"]        = godot::Variant::FLOAT;
        len_prop["hint_string"] = "suffix:m";
        props.push_back(len_prop);

        godot::Dictionary cone_prop;
        cone_prop["name"]        = "max_angle_cos";
        cone_prop["type"]        = godot::Variant::FLOAT;
        cone_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        cone_prop["hint_string"] = "-1.0,1.0,0.01";
        props.push_back(cone_prop);

        godot::Dictionary rad_prop;
        rad_prop["name"]        = "tip_radius";
        rad_prop["type"]        = godot::Variant::FLOAT;
        rad_prop["hint"]        = godot::PROPERTY_HINT_RANGE;
        rad_prop["hint_string"] = "0.0,2.0,0.005,suffix:m";
        props.push_back(rad_prop);

        godot::Dictionary force_prop;
        force_prop["name"] = "external_force";
        force_prop["type"] = godot::Variant::VECTOR3;
        props.push_back(force_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return tip_pos_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("tip_pos_buffer_id"))         tip_pos_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["tip_pos_buffer_id"]));
        if (p_props.has("target_rest_buffer_id"))     target_rest_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_rest_buffer_id"]));
        if (p_props.has("parent_pos_buffer_id"))      parent_pos_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["parent_pos_buffer_id"]));
        if (p_props.has("velocity_buffer_id"))        velocity_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["velocity_buffer_id"]));
        if (p_props.has("collider_sphere_buffer_id")) collider_sphere_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["collider_sphere_buffer_id"]));
        if (p_props.has("bone_length_buffer_id"))     bone_length_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["bone_length_buffer_id"]));
        if (p_props.has("stiffness"))                 stiffness                 = static_cast<float>(p_props["stiffness"]);
        if (p_props.has("damping"))                   damping                   = static_cast<float>(p_props["damping"]);
        if (p_props.has("bone_length"))               bone_length               = std::max(1e-4f, static_cast<float>(p_props["bone_length"]));
        if (p_props.has("max_angle_cos"))             max_angle_cos             = std::clamp(static_cast<float>(p_props["max_angle_cos"]), -1.0f, 1.0f);
        if (p_props.has("tip_radius"))                tip_radius                = std::max(0.0f, static_cast<float>(p_props["tip_radius"]));
        if (p_props.has("external_force"))            external_force            = static_cast<godot::Vector3>(p_props["external_force"]);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_tip_view) const {
        if constexpr (std::is_same_v<T, godot::Vector3>) {
            const GrantPartPOD *tip_part    = p_context.get_grant_part(tip_pos_buffer_id);
            const GrantPartPOD *rest_part   = p_context.get_grant_part(target_rest_buffer_id);
            const GrantPartPOD *parent_part = (parent_pos_buffer_id != INVALID_ID) ? p_context.get_grant_part(parent_pos_buffer_id) : nullptr;
            const GrantPartPOD *vel_part    = p_context.get_grant_part(velocity_buffer_id);
            if (!tip_part || !rest_part || !vel_part || !rest_part->raw_base_ptr || !vel_part->raw_base_ptr) {
                return;
            }

            const T *__restrict rest_targets = reinterpret_cast<const T *>(rest_part->raw_base_ptr);
            const T *__restrict parents      = (parent_part && parent_part->raw_base_ptr) ? reinterpret_cast<const T *>(parent_part->raw_base_ptr) : nullptr;
            T *__restrict velocities         = reinterpret_cast<T *>(vel_part->raw_base_ptr);

            const GrantPartPOD *blen_part = (bone_length_buffer_id != INVALID_ID) ? p_context.get_grant_part(bone_length_buffer_id) : nullptr;
            const float *__restrict bone_lengths = (blen_part && blen_part->raw_base_ptr)
                ? reinterpret_cast<const float *>(blen_part->raw_base_ptr)
                : nullptr;
            const int64_t blen_cap = blen_part ? static_cast<int64_t>(blen_part->capacity_bytes / sizeof(float)) : 0;

            const GrantPartPOD *col_part = (collider_sphere_buffer_id != INVALID_ID) ? p_context.get_grant_part(collider_sphere_buffer_id) : nullptr;
            const glm::vec4 *__restrict colliders = (col_part && col_part->raw_base_ptr)
                ? reinterpret_cast<const glm::vec4 *>(col_part->raw_base_ptr)
                : nullptr;
            const int32_t col_count = col_part
                ? static_cast<int32_t>(col_part->selection.element_count > 0
                    ? col_part->selection.element_count
                    : static_cast<int64_t>(col_part->capacity_bytes / sizeof(glm::vec4)))
                : 0;

            const float dt = static_cast<float>(p_context.delta);
            if (dt <= 1e-7f) {
                return;
            }

            const glm::vec3 glm_force = animation::detail::to_glm_vec3(external_force);
            const int64_t cap = std::min<int64_t>(
                tip_part->selection.capacity,
                std::min<int64_t>(
                    static_cast<int64_t>(rest_part->capacity_bytes / sizeof(T)),
                    static_cast<int64_t>(vel_part->capacity_bytes / sizeof(T))
                )
            );

            auto eval_spring = [&](int64_t p_i) noexcept {
                glm::vec3 tip = animation::detail::to_glm_vec3(animation::detail::read_view_1d<T>(p_tip_view, p_i));
                glm::vec3 vel = animation::detail::to_glm_vec3(velocities[p_i]);
                const glm::vec3 rest_tip   = animation::detail::to_glm_vec3(rest_targets[p_i]);
                const glm::vec3 parent_pos = parents ? animation::detail::to_glm_vec3(parents[p_i]) : glm::vec3(0.0f);

                SpringBoneParamsPOD params{};
                params.external_force = glm_force;
                params.stiffness      = stiffness;
                params.damping        = damping;
                params.bone_length    = (bone_lengths && p_i < blen_cap && bone_lengths[p_i] > 1e-4f)
                    ? bone_lengths[p_i]
                    : bone_length;
                params.max_angle_cos  = max_angle_cos;
                params.tip_radius     = tip_radius;
                params.dt             = dt;
                params.has_parent     = parents ? 1u : 0u;

                animation::step_spring_bone(
                    tip,
                    vel,
                    rest_tip,
                    parent_pos,
                    params,
                    colliders,
                    col_count
                );

                velocities[p_i] = animation::detail::to_gd_vec3(vel);
                animation::detail::write_view_1d<T>(p_tip_view, p_i, animation::detail::to_gd_vec3(tip));
            };

            tip_part->selection.for_each_selected(
                cap,
                [&](int64_t p_start, int64_t p_count) noexcept {
                    const int64_t end = p_start + p_count;
                    for (int64_t i = p_start; i < end; ++i) {
                        eval_spring(i);
                    }
                },
                [&](int64_t p_index) noexcept {
                    eval_spring(p_index);
                }
            );
        }
    }
};

static_assert(sizeof(SpringBoneChainTransformLogic<godot::Vector3>) == 64, "SpringBoneChainTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<SpringBoneChainTransformLogic<godot::Vector3>>, "SpringBoneChainTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
