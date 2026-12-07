#include "godot/animation/animation_rig_bridge.h"

#include "core/animation/animation_common.h"
#include "core/animation/animation_ops.h"
#include "core/animation/transform_logic/animation_task_helpers.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ideam::godot_ext {

namespace anim_detail = ideam::core::animation::detail;

void AnimationRigBridge::_bind_methods() {
    BIND_CONSTANT(OMNI_AXIS_NONE);
    BIND_CONSTANT(OMNI_AXIS_X);
    BIND_CONSTANT(OMNI_AXIS_Y);
    BIND_CONSTANT(OMNI_AXIS_Z);
    BIND_CONSTANT(OMNI_AXIS_ALL);

    BIND_CONSTANT(BRIDGE_MODE_IMPORT_REST);
    BIND_CONSTANT(BRIDGE_MODE_IMPORT_POSE);
    BIND_CONSTANT(BRIDGE_MODE_COMMIT_LOCAL_POSE);
    BIND_CONSTANT(BRIDGE_MODE_COMMIT_GLOBAL_OVERRIDE);

    godot::ClassDB::bind_static_method(
        "AnimationRigBridge",
        godot::D_METHOD(
            "solve_two_bone_ik",
            "root_pos",
            "mid_pos",
            "tip_pos",
            "target_pos",
            "pole_pos",
            "upper_len",
            "lower_len",
            "soft_reach_ratio",
            "ik_weight",
            "twist_angle_rad"
        ),
        &AnimationRigBridge::solve_two_bone_ik,
        DEFVAL(0.0f),
        DEFVAL(0.0f),
        DEFVAL(0.95f),
        DEFVAL(1.0f),
        DEFVAL(0.0f)
    );

    godot::ClassDB::bind_static_method(
        "AnimationRigBridge",
        godot::D_METHOD(
            "solve_fabrik_chain",
            "joint_positions",
            "target_pos",
            "tolerance",
            "max_cone_angle_cos",
            "max_iterations",
            "lock_root"
        ),
        &AnimationRigBridge::solve_fabrik_chain,
        DEFVAL(0.001f),
        DEFVAL(-1.0f),
        DEFVAL(10),
        DEFVAL(true)
    );

    godot::ClassDB::bind_static_method(
        "AnimationRigBridge",
        godot::D_METHOD(
            "step_spring_bone",
            "tip_pos",
            "velocity",
            "rest_tip_pos",
            "parent_pos",
            "dt",
            "stiffness",
            "damping",
            "bone_length",
            "max_angle_cos",
            "tip_radius",
            "external_force",
            "has_parent"
        ),
        &AnimationRigBridge::step_spring_bone,
        DEFVAL(120.0f),
        DEFVAL(12.0f),
        DEFVAL(0.25f),
        DEFVAL(0.70710678f),
        DEFVAL(0.05f),
        DEFVAL(godot::Vector3(0.0f, -9.81f, 0.0f)),
        DEFVAL(true)
    );

    godot::ClassDB::bind_static_method(
        "AnimationRigBridge",
        godot::D_METHOD(
            "evaluate_omni_rotation_constraint",
            "source_rot",
            "target_rot",
            "angle_offset_deg",
            "axis_bind_mask",
            "axis_invert_mask",
            "blend_weight"
        ),
        &AnimationRigBridge::evaluate_omni_rotation_constraint,
        DEFVAL(7),
        DEFVAL(0),
        DEFVAL(1.0f)
    );

    godot::ClassDB::bind_static_method(
        "AnimationRigBridge",
        godot::D_METHOD(
            "evaluate_pd_synchronizer_step",
            "cur_pos",
            "target_pos",
            "lin_vel",
            "cur_rot",
            "target_rot",
            "ang_vel",
            "dt",
            "pos_spring",
            "pos_damper",
            "pos_max_force",
            "rot_spring",
            "rot_damper",
            "rot_max_torque",
            "blend_weight"
        ),
        &AnimationRigBridge::evaluate_pd_synchronizer_step,
        DEFVAL(800.0f),
        DEFVAL(45.0f),
        DEFVAL(2500.0f),
        DEFVAL(400.0f),
        DEFVAL(25.0f),
        DEFVAL(1200.0f),
        DEFVAL(1.0f)
    );

    godot::ClassDB::bind_static_method(
        "AnimationRigBridge",
        godot::D_METHOD(
            "evaluate_forward_kinematics",
            "parent_indices",
            "local_positions",
            "local_rotations",
            "local_scales",
            "root_offset"
        ),
        &AnimationRigBridge::evaluate_forward_kinematics,
        DEFVAL(godot::PackedVector3Array()),
        DEFVAL(godot::Vector3())
    );
}

godot::Dictionary AnimationRigBridge::solve_two_bone_ik(
    const godot::Vector3 &p_root_pos,
    const godot::Vector3 &p_mid_pos,
    const godot::Vector3 &p_tip_pos,
    const godot::Vector3 &p_target_pos,
    const godot::Vector3 &p_pole_pos,
    float p_upper_len,
    float p_lower_len,
    float p_soft_reach_ratio,
    float p_ik_weight,
    float p_twist_angle_rad
) {
    const core::TwoBoneIKResultPOD res = core::animation::solve_two_bone_ik(
        anim_detail::to_glm_vec3(p_root_pos),
        anim_detail::to_glm_vec3(p_mid_pos),
        anim_detail::to_glm_vec3(p_tip_pos),
        anim_detail::to_glm_vec3(p_target_pos),
        anim_detail::to_glm_vec3(p_pole_pos),
        p_upper_len,
        p_lower_len,
        p_soft_reach_ratio,
        p_ik_weight,
        p_twist_angle_rad
    );

    godot::Dictionary out;
    out["mid_pos"]         = anim_detail::to_gd_vec3(res.mid_pos);
    out["tip_pos"]         = anim_detail::to_gd_vec3(res.tip_pos);
    out["root_rot"]        = godot::Quaternion(res.root_rot_xyzw.x, res.root_rot_xyzw.y, res.root_rot_xyzw.z, res.root_rot_xyzw.w);
    out["mid_rot"]         = godot::Quaternion(res.mid_rot_xyzw.x, res.mid_rot_xyzw.y, res.mid_rot_xyzw.z, res.mid_rot_xyzw.w);
    out["solved_distance"] = res.solved_distance;
    return out;
}

godot::PackedVector3Array AnimationRigBridge::solve_fabrik_chain(
    const godot::PackedVector3Array &p_joint_positions,
    const godot::Vector3 &p_target_pos,
    float p_tolerance,
    float p_max_cone_angle_cos,
    int64_t p_max_iterations,
    bool p_lock_root
) {
    const int64_t count = p_joint_positions.size();
    godot::PackedVector3Array out = p_joint_positions;
    if (count < 2) {
        return out;
    }

    std::vector<glm::vec3> positions(static_cast<size_t>(count));
    std::vector<float> lengths(static_cast<size_t>(count - 1));
    for (int64_t i = 0; i < count; ++i) {
        positions[static_cast<size_t>(i)] = anim_detail::to_glm_vec3(p_joint_positions[i]);
    }
    for (int64_t i = 0; i < count - 1; ++i) {
        lengths[static_cast<size_t>(i)] = std::max(
            1e-5f,
            glm::length(positions[static_cast<size_t>(i + 1)] - positions[static_cast<size_t>(i)])
        );
    }

    core::animation::solve_fabrik_chain(
        positions.data(),
        lengths.data(),
        static_cast<int32_t>(count),
        anim_detail::to_glm_vec3(p_target_pos),
        std::max(1e-6f, p_tolerance),
        std::clamp(p_max_cone_angle_cos, -1.0f, 1.0f),
        static_cast<uint16_t>(std::clamp<int64_t>(p_max_iterations, 1, 256)),
        p_lock_root
    );

    godot::Vector3 *dst = out.ptrw();
    for (int64_t i = 0; i < count; ++i) {
        dst[i] = anim_detail::to_gd_vec3(positions[static_cast<size_t>(i)]);
    }
    return out;
}

godot::Dictionary AnimationRigBridge::step_spring_bone(
    const godot::Vector3 &p_tip_pos,
    const godot::Vector3 &p_velocity,
    const godot::Vector3 &p_rest_tip_pos,
    const godot::Vector3 &p_parent_pos,
    float p_dt,
    float p_stiffness,
    float p_damping,
    float p_bone_length,
    float p_max_angle_cos,
    float p_tip_radius,
    const godot::Vector3 &p_external_force,
    bool p_has_parent
) {
    glm::vec3 tip = anim_detail::to_glm_vec3(p_tip_pos);
    glm::vec3 vel = anim_detail::to_glm_vec3(p_velocity);

    core::SpringBoneParamsPOD params{};
    params.external_force = anim_detail::to_glm_vec3(p_external_force);
    params.stiffness      = p_stiffness;
    params.damping        = p_damping;
    params.bone_length    = std::max(1e-4f, p_bone_length);
    params.max_angle_cos  = std::clamp(p_max_angle_cos, -1.0f, 1.0f);
    params.tip_radius     = std::max(0.0f, p_tip_radius);
    params.dt             = p_dt;
    params.has_parent     = p_has_parent ? 1u : 0u;

    core::animation::step_spring_bone(
        tip,
        vel,
        anim_detail::to_glm_vec3(p_rest_tip_pos),
        anim_detail::to_glm_vec3(p_parent_pos),
        params,
        nullptr,
        0
    );

    godot::Dictionary out;
    out["tip_pos"]  = anim_detail::to_gd_vec3(tip);
    out["velocity"] = anim_detail::to_gd_vec3(vel);
    return out;
}

godot::Quaternion AnimationRigBridge::evaluate_omni_rotation_constraint(
    const godot::Quaternion &p_source_rot,
    const godot::Quaternion &p_target_rot,
    const godot::Vector3 &p_angle_offset_deg,
    int64_t p_axis_bind_mask,
    int64_t p_axis_invert_mask,
    float p_blend_weight
) {
    const glm::quat sq = anim_detail::to_glm_quat(p_source_rot);
    const glm::quat dq = anim_detail::to_glm_quat(p_target_rot);

    const glm::vec3 constrained = core::evaluate_omni_euler_rad(
        core::quat_to_euler_yxz_rad(sq),
        core::quat_to_euler_yxz_rad(dq),
        anim_detail::to_glm_vec3(p_angle_offset_deg),
        static_cast<uint8_t>(p_axis_bind_mask & 0x07),
        static_cast<uint8_t>(p_axis_invert_mask & 0x07),
        p_blend_weight
    );
    return anim_detail::to_gd_quat(core::quat_from_euler_yxz_rad(constrained));
}

godot::Dictionary AnimationRigBridge::evaluate_pd_synchronizer_step(
    const godot::Vector3 &p_cur_pos,
    const godot::Vector3 &p_target_pos,
    const godot::Vector3 &p_lin_vel,
    const godot::Quaternion &p_cur_rot,
    const godot::Quaternion &p_target_rot,
    const godot::Vector3 &p_ang_vel,
    float p_dt,
    float p_pos_spring,
    float p_pos_damper,
    float p_pos_max_force,
    float p_rot_spring,
    float p_rot_damper,
    float p_rot_max_torque,
    float p_blend_weight
) {
    glm::vec3 pos   = anim_detail::to_glm_vec3(p_cur_pos);
    glm::vec3 tp    = anim_detail::to_glm_vec3(p_target_pos);
    glm::vec3 lv    = anim_detail::to_glm_vec3(p_lin_vel);
    glm::quat rot   = anim_detail::to_glm_quat(p_cur_rot);
    glm::quat tr    = anim_detail::to_glm_quat(p_target_rot);
    glm::vec3 av    = anim_detail::to_glm_vec3(p_ang_vel);
    glm::vec3 force{0.0f};
    glm::vec3 torque{0.0f};

    core::PhysicalAnimatorSyncPod cfg{};
    cfg.position_spring     = std::max(0.0f, p_pos_spring);
    cfg.position_damper     = std::max(0.0f, p_pos_damper);
    cfg.position_max_force  = std::max(0.0f, p_pos_max_force);
    cfg.rotation_spring     = std::max(0.0f, p_rot_spring);
    cfg.rotation_damper     = std::max(0.0f, p_rot_damper);
    cfg.rotation_max_torque = std::max(0.0f, p_rot_max_torque);
    cfg.blend_weight        = std::clamp(p_blend_weight, 0.0f, 1.0f);
    cfg.is_active           = 1u;

    core::animation::evaluate_pd_synchronizer_step(
        &pos,
        &tp,
        &lv,
        &rot,
        &tr,
        &av,
        cfg,
        p_dt,
        &force,
        &torque
    );

    godot::Dictionary out;
    out["pos"]            = anim_detail::to_gd_vec3(pos);
    out["lin_vel"]        = anim_detail::to_gd_vec3(lv);
    out["rot"]            = anim_detail::to_gd_quat(rot);
    out["ang_vel"]        = anim_detail::to_gd_vec3(av);
    out["linear_force"]   = anim_detail::to_gd_vec3(force);
    out["angular_torque"] = anim_detail::to_gd_vec3(torque);
    return out;
}

godot::Dictionary AnimationRigBridge::evaluate_forward_kinematics(
    const godot::PackedInt32Array &p_parent_indices,
    const godot::PackedVector3Array &p_local_positions,
    const godot::Array &p_local_rotations,
    const godot::PackedVector3Array &p_local_scales,
    const godot::Vector3 &p_root_offset
) {
    const int64_t bone_count = std::min<int64_t>(
        p_local_positions.size(),
        static_cast<int64_t>(p_local_rotations.size())
    );

    godot::PackedVector3Array global_positions;
    godot::Array global_rotations;
    godot::PackedVector3Array global_scales;

    godot::Dictionary out;
    if (bone_count <= 0) {
        out["positions"] = global_positions;
        out["rotations"] = global_rotations;
        out["scales"]    = global_scales;
        return out;
    }

    global_positions.resize(bone_count);
    global_scales.resize(bone_count);
    global_rotations.resize(bone_count);

    std::vector<godot::Transform3D> global_xfms(static_cast<size_t>(bone_count));
    const int32_t *parents      = p_parent_indices.ptr();
    const int64_t parent_count  = p_parent_indices.size();
    const godot::Vector3 *lpos  = p_local_positions.ptr();
    const godot::Vector3 *lscl  = p_local_scales.ptr();
    const int64_t scale_count   = p_local_scales.size();
    godot::Vector3 *gpos_dst    = global_positions.ptrw();
    godot::Vector3 *gscl_dst    = global_scales.ptrw();

    for (int64_t i = 0; i < bone_count; ++i) {
        const godot::Variant &rot_v = p_local_rotations[static_cast<int32_t>(i)];
        const godot::Quaternion lq = (rot_v.get_type() == godot::Variant::QUATERNION)
            ? static_cast<godot::Quaternion>(rot_v).normalized()
            : godot::Quaternion();

        godot::Basis local_basis(lq);
        if (lscl && i < scale_count) {
            local_basis.scale(lscl[i]);
        }
        const godot::Transform3D local_xf(local_basis, lpos[i]);

        const int32_t parent_idx = (parents && i < parent_count)
            ? parents[i]
            : static_cast<int32_t>(i - 1);

        godot::Transform3D global_xf;
        if (parent_idx >= 0 && parent_idx < static_cast<int32_t>(i)) {
            global_xf = global_xfms[static_cast<size_t>(parent_idx)] * local_xf;
        } else {
            global_xf = local_xf;
            global_xf.origin += p_root_offset;
        }

        global_xfms[static_cast<size_t>(i)] = global_xf;
        gpos_dst[i]                         = global_xf.origin;
        global_rotations[static_cast<int32_t>(i)] = global_xf.basis.get_rotation_quaternion().normalized();
        gscl_dst[i]                         = global_xf.basis.get_scale();
    }

    out["positions"] = global_positions;
    out["rotations"] = global_rotations;
    out["scales"]    = global_scales;
    return out;
}

} // namespace ideam::godot_ext
