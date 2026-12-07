#include "godot/animation/animation_task_registration.h"

#include "core/animation/metadata_logic/bone_influence_group_mask_metadata_logic.h"
#include "core/animation/transform_logic/blend_shape_evaluate_transform_logic.h"
#include "core/animation/transform_logic/cpu_linear_blend_skinning_transform_logic.h"
#include "core/animation/transform_logic/fabrik_chain_ik_transform_logic.h"
#include "core/animation/transform_logic/forward_kinematics_chain_transform_logic.h"
#include "core/animation/transform_logic/omni_rotation_constraint_transform_logic.h"
#include "core/animation/transform_logic/physical_animator_pd_synchronizer_transform_logic.h"
#include "core/animation/transform_logic/skeleton_pose_bridge_transform_logic.h"
#include "core/animation/transform_logic/spring_bone_chain_transform_logic.h"
#include "core/animation/transform_logic/two_bone_ik_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_animation_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<BlendShapeEvaluateTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::BLEND_SHAPE_EVALUATE)
    );
    detail::populate_logic_ui_entry<CPULinearBlendSkinningTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::CPU_LINEAR_BLEND_SKINNING)
    );
    detail::populate_logic_ui_entry<FabrikChainIKTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::FABRIK_CHAIN_IK)
    );
    detail::populate_logic_ui_entry<ForwardKinematicsChainTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::FORWARD_KINEMATICS_CHAIN)
    );
    detail::populate_logic_ui_entry<OmniRotationConstraintTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::OMNI_ROTATION_CONSTRAINT)
    );
    detail::populate_logic_ui_entry<PhysicalAnimatorPDSynchronizerTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::PHYSICAL_ANIMATOR_PD_SYNCHRONIZER)
    );
    detail::populate_logic_ui_entry<SkeletonPoseBridgeTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::SKELETON_POSE_BRIDGE)
    );
    detail::populate_logic_ui_entry<SpringBoneChainTransformLogic<godot::Vector3>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::SPRING_BONE_CHAIN)
    );
    detail::populate_logic_ui_entry<TwoBoneIKTransformLogic<>>(
        r_out, static_cast<uint32_t>(AnimationTransformLogicId::TWO_BONE_IK)
    );
}

void generate_animation_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<BoneInfluenceGroupMaskMetadataLogic<>>(
        r_out, static_cast<uint32_t>(AnimationMetadataLogicId::BONE_INFLUENCE_GROUP_MASK)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_animation_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<AnimationTransformLogicId>(p_logic_id)) {
        case AnimationTransformLogicId::BLEND_SHAPE_EVALUATE:
            return detail::make_transform_task<BlendShapeEvaluateTransformLogic<>>();
        case AnimationTransformLogicId::CPU_LINEAR_BLEND_SKINNING:
            return detail::make_transform_task<CPULinearBlendSkinningTransformLogic<>>();
        case AnimationTransformLogicId::FABRIK_CHAIN_IK:
            return detail::make_transform_task<FabrikChainIKTransformLogic<>>();
        case AnimationTransformLogicId::FORWARD_KINEMATICS_CHAIN:
            return detail::make_transform_task<ForwardKinematicsChainTransformLogic<>>();
        case AnimationTransformLogicId::OMNI_ROTATION_CONSTRAINT:
            return detail::make_transform_task<OmniRotationConstraintTransformLogic<>>();
        case AnimationTransformLogicId::PHYSICAL_ANIMATOR_PD_SYNCHRONIZER:
            return detail::make_transform_task<PhysicalAnimatorPDSynchronizerTransformLogic<>>();
        case AnimationTransformLogicId::SKELETON_POSE_BRIDGE:
            return detail::make_transform_task<SkeletonPoseBridgeTransformLogic<>>();
        case AnimationTransformLogicId::SPRING_BONE_CHAIN:
            return detail::make_transform_task<SpringBoneChainTransformLogic<godot::Vector3>>();
        case AnimationTransformLogicId::TWO_BONE_IK:
            return detail::make_transform_task<TwoBoneIKTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_animation_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_op_id;
    (void)p_logic_id;
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;
    return nullptr;
}

[[nodiscard]] std::unique_ptr<INativeTask> create_animation_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<AnimationMetadataLogicId>(p_logic_id)) {
        case AnimationMetadataLogicId::BONE_INFLUENCE_GROUP_MASK:
            return detail::make_metadata_task<BoneInfluenceGroupMaskMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_animation_task_domain() {
    detail::register_spatial_task_domain(
        ANIMATION_TASK_DOMAIN_NAME,
        "Animation",
        ANIMATION_TASK_MANIFEST_PATH,
        ANIMATION_TASK_MANIFEST_VERSION,
        nullptr,
        &generate_animation_transform_ui,
        &generate_animation_metadata_ui,
        &create_animation_transform_task,
        &create_animation_query_task,
        &create_animation_metadata_task
    );
}

void unregister_animation_task_domain() {
    detail::unregister_spatial_task_domain(ANIMATION_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
