#pragma once

#include "core/animation/animation_common.h"
#include "core/animation/animation_ops.h"
#include "core/animation/transform_logic/animation_task_helpers.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/classes/physics_server3d.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/quaternion.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ideam::core {

/**
 * @brief `PhysicalAnimatorPDSynchronizerTransformLogic<T, T_Strategy, T_View>`
 *
 * Computes Proportional-Derivative (PD) linear forces and angular torques driving
 * active-ragdoll physics bones toward animated target bone poses, with optional
 * live `PhysicsServer3D` central/torque impulse dispatch when `body_rid_buffer_id` is bound.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) PhysicalAnimatorPDSynchronizerTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              =
        DataType::VECTOR3 | DataType::VECTOR3D | DataType::VECTOR4 | DataType::BYTE | DataType::FLOAT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Physical Animator Active-Ragdoll PD Synchronizer";
    static constexpr std::string_view ui_category  = "Animation";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t current_position_buffer_id = INVALID_ID; ///< Active ragdoll bone positions (`Vector3`)
    uint32_t target_position_buffer_id  = INVALID_ID; ///< Animated target bone positions (`Vector3`)
    uint32_t current_rotation_buffer_id = INVALID_ID; ///< Active ragdoll bone rotations (`Vector4` Quaternion)
    uint32_t target_rotation_buffer_id  = INVALID_ID; ///< Animated target bone rotations (`Vector4` Quaternion)
    uint32_t linear_velocity_buffer_id  = INVALID_ID; ///< Linear velocities (`Vector3`)
    uint32_t angular_velocity_buffer_id = INVALID_ID; ///< Angular velocities (`Vector3`)
    uint32_t body_rid_buffer_id         = INVALID_ID; ///< Optional `uint64_t` rigid body RID table
    uint32_t sync_pod_buffer_id         = INVALID_ID; ///< Optional per-bone `PhysicalAnimatorSyncPod` buffer

    float position_spring     = 800.0f;
    float position_damper     = 45.0f;
    float position_min_force  = 0.0f;
    float position_max_force  = 2500.0f;
    float rotation_spring     = 400.0f;
    float rotation_damper     = 25.0f;
    float rotation_min_torque = 0.0f;
    float rotation_max_torque = 1200.0f;

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, godot::Variant p_def) {
            godot::Dictionary d;
            d["name"]    = p_name;
            d["type"]    = static_cast<int>(p_type);
            d["default"] = p_def;
            props.push_back(d);
        };
        add_prop("current_position_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("target_position_buffer_id",  godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("current_rotation_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("target_rotation_buffer_id",  godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("linear_velocity_buffer_id",  godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("angular_velocity_buffer_id", godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("body_rid_buffer_id",         godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("sync_pod_buffer_id",         godot::Variant::INT,   static_cast<int64_t>(INVALID_ID));
        add_prop("position_spring",            godot::Variant::FLOAT, 800.0);
        add_prop("position_damper",            godot::Variant::FLOAT, 45.0);
        add_prop("position_min_force",         godot::Variant::FLOAT, 0.0);
        add_prop("position_max_force",         godot::Variant::FLOAT, 2500.0);
        add_prop("rotation_spring",            godot::Variant::FLOAT, 400.0);
        add_prop("rotation_damper",            godot::Variant::FLOAT, 25.0);
        add_prop("rotation_min_torque",        godot::Variant::FLOAT, 0.0);
        add_prop("rotation_max_torque",        godot::Variant::FLOAT, 1200.0);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        if (current_position_buffer_id != INVALID_ID) return current_position_buffer_id;
        if (linear_velocity_buffer_id != INVALID_ID) return linear_velocity_buffer_id;
        return current_rotation_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("current_position_buffer_id"))      current_position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["current_position_buffer_id"]));
        else if (p_props.has("target_buffer_id"))           current_position_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("target_position_buffer_id"))       target_position_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_position_buffer_id"]));
        if (p_props.has("current_rotation_buffer_id"))      current_rotation_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["current_rotation_buffer_id"]));
        if (p_props.has("target_rotation_buffer_id"))       target_rotation_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_rotation_buffer_id"]));
        if (p_props.has("linear_velocity_buffer_id"))       linear_velocity_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["linear_velocity_buffer_id"]));
        if (p_props.has("angular_velocity_buffer_id"))      angular_velocity_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["angular_velocity_buffer_id"]));
        if (p_props.has("body_rid_buffer_id"))              body_rid_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["body_rid_buffer_id"]));
        if (p_props.has("sync_pod_buffer_id"))              sync_pod_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["sync_pod_buffer_id"]));
        if (p_props.has("position_spring"))                 position_spring            = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["position_spring"])));
        if (p_props.has("position_damper"))                 position_damper            = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["position_damper"])));
        if (p_props.has("position_min_force"))              position_min_force         = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["position_min_force"])));
        if (p_props.has("position_max_force"))              position_max_force         = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["position_max_force"])));
        if (p_props.has("rotation_spring"))                 rotation_spring            = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["rotation_spring"])));
        if (p_props.has("rotation_damper"))                 rotation_damper            = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["rotation_damper"])));
        if (p_props.has("rotation_min_torque"))             rotation_min_torque        = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["rotation_min_torque"])));
        if (p_props.has("rotation_max_torque"))             rotation_max_torque        = std::max(0.0f, static_cast<float>(static_cast<double>(p_props["rotation_max_torque"])));
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t cpos_cap = 0u, tpos_cap = 0u, crot_cap = 0u, trot_cap = 0u;
        size_t lvel_cap = 0u, avel_cap = 0u, rid_cap = 0u, pod_cap = 0u;

        auto *cur_pos        = animation::detail::resolve_buffer_ptr<godot::Vector3>(p_ctx, current_position_buffer_id, cpos_cap);
        const auto *tgt_pos  = animation::detail::resolve_buffer_ptr<godot::Vector3>(p_ctx, target_position_buffer_id, tpos_cap);
        auto *cur_rot        = animation::detail::resolve_buffer_ptr<godot::Vector4>(p_ctx, current_rotation_buffer_id, crot_cap);
        const auto *tgt_rot  = animation::detail::resolve_buffer_ptr<godot::Vector4>(p_ctx, target_rotation_buffer_id, trot_cap);
        auto *lin_vel        = animation::detail::resolve_buffer_ptr<godot::Vector3>(p_ctx, linear_velocity_buffer_id, lvel_cap);
        auto *ang_vel        = animation::detail::resolve_buffer_ptr<godot::Vector3>(p_ctx, angular_velocity_buffer_id, avel_cap);
        const auto *rids     = animation::detail::resolve_buffer_ptr<uint64_t>(p_ctx, body_rid_buffer_id, rid_cap);
        const auto *sync_cfg = animation::detail::resolve_buffer_ptr<PhysicalAnimatorSyncPod>(p_ctx, sync_pod_buffer_id, pod_cap);

        const size_t n_bones = std::max(
            std::min<size_t>(cpos_cap, tpos_cap),
            std::min<size_t>(crot_cap, trot_cap)
        );
        if (n_bones == 0u) {
            return;
        }

        const float dt = (p_ctx.delta > 1e-5) ? std::min(0.05f, static_cast<float>(p_ctx.delta)) : (1.0f / 60.0f);
        godot::PhysicsServer3D *ps = godot::PhysicsServer3D::get_singleton();

        for (size_t i = 0u; i < n_bones; ++i) {
            PhysicalAnimatorSyncPod cfg{};
            cfg.position_spring     = position_spring;
            cfg.position_damper     = position_damper;
            cfg.position_min_force  = position_min_force;
            cfg.position_max_force  = position_max_force;
            cfg.rotation_spring     = rotation_spring;
            cfg.rotation_damper     = rotation_damper;
            cfg.rotation_min_torque = rotation_min_torque;
            cfg.rotation_max_torque = rotation_max_torque;
            cfg.blend_weight        = 1.0f;
            cfg.is_active           = 1u;

            if (sync_cfg && i < pod_cap) {
                cfg = sync_cfg[i];
                if (cfg.is_active == 0u) {
                    continue;
                }
            }

            const bool has_pos = cur_pos && tgt_pos && i < cpos_cap && i < tpos_cap;
            const bool has_rot = cur_rot && tgt_rot && i < crot_cap && i < trot_cap;
            const bool has_lv  = lin_vel && i < lvel_cap;
            const bool has_av  = ang_vel && i < avel_cap;

            glm::vec3 glm_pos = has_pos ? animation::detail::to_glm_vec3(cur_pos[i]) : glm::vec3(0.0f);
            glm::vec3 glm_tp  = has_pos ? animation::detail::to_glm_vec3(tgt_pos[i]) : glm::vec3(0.0f);
            glm::vec3 glm_lv  = has_lv ? animation::detail::to_glm_vec3(lin_vel[i]) : glm::vec3(0.0f);

            glm::quat glm_rot = has_rot ? animation::detail::to_glm_quat(cur_rot[i]) : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
            glm::quat glm_tr  = has_rot ? animation::detail::to_glm_quat(tgt_rot[i]) : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
            glm::vec3 glm_av  = has_av ? animation::detail::to_glm_vec3(ang_vel[i]) : glm::vec3(0.0f);

            glm::vec3 linear_force{0.0f};
            glm::vec3 angular_torque{0.0f};
            animation::evaluate_pd_synchronizer_step(
                has_pos ? &glm_pos : nullptr,
                has_pos ? &glm_tp : nullptr,
                has_lv ? &glm_lv : nullptr,
                has_rot ? &glm_rot : nullptr,
                has_rot ? &glm_tr : nullptr,
                has_av ? &glm_av : nullptr,
                cfg,
                dt,
                &linear_force,
                &angular_torque
            );

            if (has_pos) cur_pos[i] = animation::detail::to_gd_vec3(glm_pos);
            if (has_lv) lin_vel[i]  = animation::detail::to_gd_vec3(glm_lv);
            if (has_rot) cur_rot[i] = godot::Vector4(glm_rot.x, glm_rot.y, glm_rot.z, glm_rot.w);
            if (has_av) ang_vel[i]  = animation::detail::to_gd_vec3(glm_av);

            if (rids && ps && i < rid_cap && rids[i] != 0ULL) {
                godot::RID body_rid;
                std::memcpy(&body_rid, &rids[i], sizeof(uint64_t));
                if (body_rid.is_valid()) {
                    ps->body_apply_central_impulse(body_rid, animation::detail::to_gd_vec3(linear_force * dt));
                    ps->body_apply_torque_impulse(body_rid, animation::detail::to_gd_vec3(angular_torque * dt));
                }
            }
        }
    }
};

static_assert(sizeof(PhysicalAnimatorPDSynchronizerTransformLogic<>) == 64, "PhysicalAnimatorPDSynchronizerTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<PhysicalAnimatorPDSynchronizerTransformLogic<>>, "PhysicalAnimatorPDSynchronizerTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
