#include "core/characters/loomis_ideal_male_builder.h"

#include <algorithm>
#include <cmath>

namespace ideam::core {

FormScaffoldCore LoomisIdealMaleBuilder::create_ideal_male_8h_scaffold(float p_head_height_m) {
    const float H = std::clamp(p_head_height_m, 0.16f, 0.30f);

    FormScaffoldCore sc;
    sc.set_scaffold_name("Loomis_Ideal_Male_8H");
    sc.set_total_mass_kg(78.0f);
    sc.set_bilateral_symmetry_enabled(true);
    sc.set_symmetry_axis(SymmetryAxis::SYM_AXIS_X);

    ProportionRulerGraph rg = ProportionRulerGraph::create_loomis_biped_canon(LoomisBipedCanon::IDEALISTIC_8H, H);
    rg.evaluate();
    sc.set_ruler_graph(rg);

    const uint32_t r_head       = rg.find_node_id("head_height");
    const uint32_t r_shoulder_w = rg.find_node_id("shoulder_width");
    const uint32_t r_pelvis_w   = rg.find_node_id("pelvis_width");
    const uint32_t r_chest_d    = rg.find_node_id("chest_depth");

    ScaffoldNodeEntry pelvis{};
    pelvis.name                        = "Pelvis";
    pelvis.parent_id                   = 0xFFFFFFFFu;
    pelvis.type                        = ScaffoldPrimitiveType::PRIMITIVE_WEDGE_BOX;
    pelvis.local_offset                = glm::vec3(0.0f, 4.15f * H, 0.0f);
    pelvis.half_extents                = glm::vec3(0.72f * H, 0.42f * H, 0.44f * H);
    pelvis.top_taper_x                 = 0.92f;
    pelvis.top_taper_z                 = 0.90f;
    pelvis.mass_weight                 = 14.5f;
    pelvis.contrapposto_tilt_weight    = -1.0f;
    pelvis.contrapposto_twist_weight   = -0.6f;
    pelvis.ruler_scale_x_id            = r_pelvis_w;
    pelvis.ruler_mult_x                = 0.50f;
    pelvis.ruler_scale_y_id            = r_head;
    pelvis.ruler_mult_y                = 0.42f;
    pelvis.ruler_offset_scale_id       = r_head;
    pelvis.ruler_offset_ref_value      = H;
    pelvis.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_GENERIC_6DOF_JOINT_3D;
    pelvis.socket.joint_axis_index     = 1u;
    pelvis.socket.joint_limit_lower    = -25.0f;
    pelvis.socket.joint_limit_upper    = 25.0f;
    const uint32_t id_pelvis = sc.add_node(pelvis);

    ScaffoldNodeEntry abdomen{};
    abdomen.name                        = "Abdomen";
    abdomen.parent_id                   = id_pelvis;
    abdomen.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
    abdomen.container_role              = ScaffoldContainerRole::CONTAINER_ROLE_CHAIN;
    abdomen.local_offset                = glm::vec3(0.0f, 0.72f * H, 0.01f * H);
    abdomen.half_extents                = glm::vec3(0.56f * H, 0.42f * H, 0.39f * H);
    abdomen.top_taper_x                 = 1.12f;
    abdomen.top_taper_z                 = 1.06f;
    abdomen.mass_weight                 = 9.0f;
    abdomen.contrapposto_tilt_weight    = 0.35f;
    abdomen.contrapposto_twist_weight   = 0.40f;
    abdomen.ruler_offset_scale_id       = r_head;
    abdomen.ruler_offset_ref_value      = H;
    abdomen.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
    abdomen.socket.joint_axis_index     = 0u;
    abdomen.socket.joint_limit_lower    = -30.0f;
    abdomen.socket.joint_limit_upper    = 35.0f;
    const uint32_t id_abdomen = sc.add_node(abdomen);

    ScaffoldNodeEntry thorax{};
    thorax.name                        = "Thorax";
    thorax.parent_id                   = id_abdomen;
    thorax.type                        = ScaffoldPrimitiveType::PRIMITIVE_EGG_ELLIPSOID;
    thorax.local_offset                = glm::vec3(0.0f, 0.92f * H, 0.02f * H);
    thorax.half_extents                = glm::vec3(0.84f * H, 0.72f * H, 0.50f * H);
    thorax.egg_taper                   = 0.28f;
    thorax.mass_weight                 = 21.0f;
    thorax.contrapposto_tilt_weight    = 1.0f;
    thorax.contrapposto_twist_weight   = 0.75f;
    thorax.ruler_scale_x_id            = r_shoulder_w;
    thorax.ruler_mult_x                = 0.42f;
    thorax.ruler_scale_y_id            = r_head;
    thorax.ruler_mult_y                = 0.72f;
    thorax.ruler_scale_z_id            = r_chest_d;
    thorax.ruler_mult_z                = 0.50f;
    thorax.ruler_offset_scale_id       = r_head;
    thorax.ruler_offset_ref_value      = H;
    thorax.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
    thorax.socket.joint_axis_index     = 0u;
    thorax.socket.joint_limit_lower    = -25.0f;
    thorax.socket.joint_limit_upper    = 30.0f;
    const uint32_t id_thorax = sc.add_node(thorax);

    ScaffoldNodeEntry neck{};
    neck.name                        = "Neck";
    neck.parent_id                   = id_thorax;
    neck.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
    neck.local_offset                = glm::vec3(0.0f, 0.86f * H, 0.02f * H);
    neck.local_rotation_deg          = glm::vec3(6.0f, 0.0f, 0.0f);
    neck.half_extents                = glm::vec3(0.24f * H, 0.28f * H, 0.24f * H);
    neck.top_taper_x                 = 0.90f;
    neck.top_taper_z                 = 0.90f;
    neck.mass_weight                 = 2.5f;
    neck.ruler_offset_scale_id       = r_head;
    neck.ruler_offset_ref_value      = H;
    neck.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
    neck.socket.joint_axis_index     = 0u;
    neck.socket.joint_limit_lower    = -40.0f;
    neck.socket.joint_limit_upper    = 45.0f;
    const uint32_t id_neck = sc.add_node(neck);

    ScaffoldNodeEntry head{};
    head.name                        = "Head";
    head.parent_id                   = id_neck;
    head.type                        = ScaffoldPrimitiveType::PRIMITIVE_SLICED_SPHERE;
    head.local_offset                = glm::vec3(0.0f, 0.56f * H, 0.04f * H);
    head.half_extents                = glm::vec3(0.35f * H, 0.50f * H, 0.42f * H);
    head.side_shave_ratio            = 0.70f;
    head.jaw_drop_ratio              = 0.48f;
    head.jaw_width_ratio             = 0.66f;
    head.mass_weight                 = 5.2f;
    head.ruler_scale_y_id            = r_head;
    head.ruler_mult_y                = 0.50f;
    head.ruler_offset_scale_id       = r_head;
    head.ruler_offset_ref_value      = H;
    head.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
    head.socket.joint_axis_index     = 1u;
    head.socket.joint_limit_lower    = -70.0f;
    head.socket.joint_limit_upper    = 70.0f;
    sc.add_node(head);

    uint32_t id_uarm_l = 0xFFFFFFFFu;
    uint32_t id_thigh_l = 0xFFFFFFFFu;

    for (int side = 0; side < 2; ++side) {
        const float sgn = (side == 0) ? 1.0f : -1.0f;
        const std::string sfx = (side == 0) ? "_L" : "_R";

        ScaffoldNodeEntry clav{};
        clav.name                        = "Clavicle" + sfx;
        clav.parent_id                   = id_thorax;
        clav.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
        clav.local_offset                = glm::vec3(sgn * 0.52f * H, 0.58f * H, 0.04f * H);
        clav.local_rotation_deg          = glm::vec3(0.0f, 0.0f, sgn * -82.0f);
        clav.half_extents                = glm::vec3(0.16f * H, 0.46f * H, 0.16f * H);
        clav.mass_weight                 = 1.8f;
        clav.ruler_offset_scale_id       = r_head;
        clav.ruler_offset_ref_value      = H;
        clav.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_HINGE_JOINT_3D;
        clav.socket.joint_axis_index     = 2u;
        clav.socket.joint_limit_lower    = -18.0f;
        clav.socket.joint_limit_upper    = 28.0f;
        const uint32_t id_clav = sc.add_node(clav);

        ScaffoldNodeEntry uarm{};
        uarm.name                        = "UpperArm" + sfx;
        uarm.parent_id                   = id_clav;
        uarm.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
        uarm.local_offset                = glm::vec3(sgn * 0.50f * H, -0.58f * H, -0.02f * H);
        uarm.local_rotation_deg          = glm::vec3(0.0f, 0.0f, sgn * 8.0f);
        uarm.half_extents                = glm::vec3(0.24f * H, 0.68f * H, 0.24f * H);
        uarm.top_taper_x                 = 0.80f;
        uarm.top_taper_z                 = 0.80f;
        uarm.asymmetry_high_u            = 0.78f;
        uarm.asymmetry_high_amp          = 0.18f;
        uarm.asymmetry_low_u             = 0.42f;
        uarm.asymmetry_low_amp           = 0.10f;
        uarm.mass_weight                 = 3.4f;
        uarm.ruler_offset_scale_id       = r_head;
        uarm.ruler_offset_ref_value      = H;
        uarm.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
        uarm.socket.joint_axis_index     = 0u;
        uarm.socket.joint_limit_lower    = -50.0f;
        uarm.socket.joint_limit_upper    = 145.0f;
        const uint32_t id_uarm = sc.add_node(uarm);
        if (side == 0) id_uarm_l = id_uarm;

        ScaffoldNodeEntry farm{};
        farm.name                        = "Forearm" + sfx;
        farm.parent_id                   = id_uarm;
        farm.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
        farm.local_offset                = glm::vec3(sgn * 0.06f * H, -1.24f * H, 0.04f * H);
        farm.half_extents                = glm::vec3(0.19f * H, 0.60f * H, 0.18f * H);
        farm.top_taper_x                 = 0.65f;
        farm.top_taper_z                 = 0.62f;
        farm.asymmetry_high_u            = 0.74f;
        farm.asymmetry_high_amp          = 0.14f;
        farm.asymmetry_low_u             = 0.52f;
        farm.asymmetry_low_amp           = 0.08f;
        farm.mass_weight                 = 2.1f;
        farm.ruler_offset_scale_id       = r_head;
        farm.ruler_offset_ref_value      = H;
        farm.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_HINGE_JOINT_3D;
        farm.socket.joint_axis_index     = 0u;
        farm.socket.joint_limit_lower    = 0.0f;
        farm.socket.joint_limit_upper    = 140.0f;
        const uint32_t id_farm = sc.add_node(farm);

        ScaffoldNodeEntry hand{};
        hand.name                        = "Hand" + sfx;
        hand.parent_id                   = id_farm;
        hand.type                        = ScaffoldPrimitiveType::PRIMITIVE_WEDGE_BOX;
        hand.container_role              = ScaffoldContainerRole::CONTAINER_ROLE_RADIAL;
        hand.radial_radius               = 0.048f;
        hand.radial_arc_deg              = 105.0f;
        hand.radial_start_deg            = 15.0f;
        hand.local_offset                = glm::vec3(sgn * 0.02f * H, -0.78f * H, 0.02f * H);
        hand.half_extents                = glm::vec3(0.15f * H, 0.34f * H, 0.07f * H);
        hand.top_taper_x                 = 0.85f;
        hand.top_taper_z                 = 0.70f;
        hand.mass_weight                 = 0.65f;
        hand.ruler_offset_scale_id       = r_head;
        hand.ruler_offset_ref_value      = H;
        hand.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
        hand.socket.joint_axis_index     = 0u;
        hand.socket.joint_limit_lower    = -65.0f;
        hand.socket.joint_limit_upper    = 70.0f;
        sc.add_node(hand);

        ScaffoldNodeEntry thigh{};
        thigh.name                        = "Thigh" + sfx;
        thigh.parent_id                   = id_pelvis;
        thigh.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
        thigh.local_offset                = glm::vec3(sgn * 0.44f * H, -1.06f * H, 0.02f * H);
        thigh.half_extents                = glm::vec3(0.32f * H, 0.96f * H, 0.33f * H);
        thigh.top_taper_x                 = 0.72f;
        thigh.top_taper_z                 = 0.72f;
        thigh.asymmetry_high_u            = 0.66f;
        thigh.asymmetry_high_amp          = 0.14f;
        thigh.asymmetry_low_u             = 0.36f;
        thigh.asymmetry_low_amp           = 0.10f;
        thigh.mass_weight                 = 9.2f;
        thigh.ruler_offset_scale_id       = r_head;
        thigh.ruler_offset_ref_value      = H;
        thigh.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_CONE_TWIST_JOINT_3D;
        thigh.socket.joint_axis_index     = 0u;
        thigh.socket.joint_limit_lower    = -30.0f;
        thigh.socket.joint_limit_upper    = 120.0f;
        const uint32_t id_thigh = sc.add_node(thigh);
        if (side == 0) id_thigh_l = id_thigh;

        ScaffoldNodeEntry shin{};
        shin.name                        = "Shin" + sfx;
        shin.parent_id                   = id_thigh;
        shin.type                        = ScaffoldPrimitiveType::PRIMITIVE_TAPERED_CAPSULE;
        shin.local_offset                = glm::vec3(sgn * -0.02f * H, -1.86f * H, -0.02f * H);
        shin.half_extents                = glm::vec3(0.22f * H, 0.92f * H, 0.23f * H);
        shin.top_taper_x                 = 0.58f;
        shin.top_taper_z                 = 0.60f;
        shin.asymmetry_high_u            = 0.72f;
        shin.asymmetry_high_amp          = 0.16f;
        shin.asymmetry_low_u             = 0.56f;
        shin.asymmetry_low_amp           = 0.12f;
        shin.mass_weight                 = 4.6f;
        shin.ruler_offset_scale_id       = r_head;
        shin.ruler_offset_ref_value      = H;
        shin.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_HINGE_JOINT_3D;
        shin.socket.joint_axis_index     = 0u;
        shin.socket.joint_limit_lower    = -135.0f;
        shin.socket.joint_limit_upper    = 0.0f;
        const uint32_t id_shin = sc.add_node(shin);

        ScaffoldNodeEntry foot{};
        foot.name                        = "Foot" + sfx;
        foot.parent_id                   = id_shin;
        foot.type                        = ScaffoldPrimitiveType::PRIMITIVE_WEDGE_BOX;
        foot.local_offset                = glm::vec3(0.0f, -1.04f * H, 0.22f * H);
        foot.half_extents                = glm::vec3(0.22f * H, 0.17f * H, 0.48f * H);
        foot.top_taper_x                 = 0.88f;
        foot.top_taper_z                 = 0.92f;
        foot.mass_weight                 = 1.4f;
        foot.is_ground_support           = true;
        foot.ruler_offset_scale_id       = r_head;
        foot.ruler_offset_ref_value      = H;
        foot.socket.physics_binding_mode = SocketPhysicsBindingMode::PHYSICS_BIND_HINGE_JOINT_3D;
        foot.socket.joint_axis_index     = 0u;
        foot.socket.joint_limit_lower    = -45.0f;
        foot.socket.joint_limit_upper    = 25.0f;
        sc.add_node(foot);
    }

    sc.auto_detect_symmetry_pairs();
    sc.evaluate();

    sc.convert_node_to_spline_cage(id_thorax, 6u, 3u);
    if (id_uarm_l != 0xFFFFFFFFu) {
        sc.convert_node_to_spline_cage(id_uarm_l, 4u, 2u);
        sc.mirror_spline_cage_to_partner(id_uarm_l);
    }
    if (id_thigh_l != 0xFFFFFFFFu) {
        sc.convert_node_to_spline_cage(id_thigh_l, 4u, 2u);
        sc.mirror_spline_cage_to_partner(id_thigh_l);
    }

    sc.evaluate();
    return sc;
}

BodyPlanCore LoomisIdealMaleBuilder::create_ideal_male_8h_body_plan(float p_head_height_m) {
    BodyPlanCore plan;
    plan.set_species_name("Loomis_Ideal_Male_8H");

    FormScaffoldCore sc = create_ideal_male_8h_scaffold(p_head_height_m);
    plan.set_base_scaffold(sc);

    const uint32_t pelvis_id = sc.find_node_id("Pelvis");
    const uint32_t abd_id    = sc.find_node_id("Abdomen");
    const uint32_t thorax_id = sc.find_node_id("Thorax");
    const uint32_t head_id   = sc.find_node_id("Head");
    const uint32_t uarm_l    = sc.find_node_id("UpperArm_L");
    const uint32_t hand_l    = sc.find_node_id("Hand_L");
    const uint32_t thigh_l   = sc.find_node_id("Thigh_L");
    const uint32_t shin_l    = sc.find_node_id("Shin_L");

    plan.add_parameter_bound({"head_height",    BodyPlanParamCategory::PARAM_RULER_UNIT,      "head_height",     0.19f, p_head_height_m, 0.27f, LayerSymmetryPolicy::SYM_NONE});
    plan.add_parameter_bound({"shoulder_width", BodyPlanParamCategory::PARAM_RULER_RATIO,     "shoulder_width",  1.70f, 2.15f, 2.65f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"pelvis_width",   BodyPlanParamCategory::PARAM_RULER_RATIO,     "pelvis_width",    1.20f, 1.48f, 1.80f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"contrapposto",   BodyPlanParamCategory::PARAM_CONTRAPPOSTO,    "",               -1.00f, 0.00f, 1.00f, LayerSymmetryPolicy::SYM_NONE});
    plan.add_parameter_bound({"brow_ridge",     BodyPlanParamCategory::PARAM_TOPOLOGY_OFFSET, "BrowKeystone",   -0.012f, 0.011f, 0.026f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"jaw_chisel",     BodyPlanParamCategory::PARAM_TOPOLOGY_OFFSET, "JawAngle",       -0.010f, 0.009f, 0.024f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"pectoral_depth", BodyPlanParamCategory::PARAM_TOPOLOGY_OFFSET, "PectoralRidge",  -0.015f, 0.014f, 0.038f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"deltoid_bulk",   BodyPlanParamCategory::PARAM_BRIDGE_METRIC,   "ArmpitBridge",    0.20f, 0.48f, 1.10f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"hip_bulk",       BodyPlanParamCategory::PARAM_BRIDGE_METRIC,   "HipCreaseBridge", 0.15f, 0.36f, 0.95f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"knee_crease",    BodyPlanParamCategory::PARAM_BRIDGE_METRIC,   "KneeCreaseBridge",0.15f, 0.34f, 0.90f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"eye_scale",      BodyPlanParamCategory::PARAM_FEATURE_SCALE,   "Eye",             0.75f, 1.00f, 1.35f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"ear_scale",      BodyPlanParamCategory::PARAM_FEATURE_SCALE,   "Ear",             0.70f, 1.00f, 1.45f, LayerSymmetryPolicy::SYM_BILATERAL});
    plan.add_parameter_bound({"nose_scale",     BodyPlanParamCategory::PARAM_FEATURE_SCALE,   "Nose",            0.75f, 1.05f, 1.45f, LayerSymmetryPolicy::SYM_NONE});
    plan.add_parameter_bound({"mouth_scale",    BodyPlanParamCategory::PARAM_FEATURE_SCALE,   "Mouth",           0.75f, 1.00f, 1.35f, LayerSymmetryPolicy::SYM_NONE});

    plan.add_coupling_rule({"shoulder_width", "deltoid_bulk", 0.45f});
    plan.add_coupling_rule({"shoulder_width", "pectoral_depth", 0.30f});
    plan.add_coupling_rule({"pelvis_width",   "hip_bulk", 0.35f});

    plan.add_topology_landmark({0u, "BrowKeystone",  {head_id,   0.18f, 0.62f, 0.011f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.06f, 0.55f});
    plan.add_topology_landmark({0u, "ZygomaArch",    {head_id,   0.26f, 0.46f, 0.008f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.05f, 0.45f});
    plan.add_topology_landmark({0u, "JawAngle",      {head_id,   0.30f, 0.24f, 0.009f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.05f, 0.65f});
    plan.add_topology_landmark({0u, "PectoralRidge", {thorax_id, 0.16f, 0.62f, 0.014f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.12f, 0.35f});
    plan.add_topology_landmark({0u, "IliacCrest",    {pelvis_id, 0.24f, 0.72f, 0.010f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.09f, 0.45f});

    const uint32_t lm_orbit = plan.add_topology_landmark({0u, "OrbitCenter", {head_id, 0.14f, 0.54f, 0.005f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.04f, 0.25f});
    const uint32_t lm_nose  = plan.add_topology_landmark({0u, "NasalBridge", {head_id, 0.00f, 0.46f, 0.012f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_NONE,      1u, 0.04f, 0.55f});
    const uint32_t lm_mouth = plan.add_topology_landmark({0u, "MouthCenter", {head_id, 0.00f, 0.30f, 0.006f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_NONE,      1u, 0.04f, 0.35f});
    const uint32_t lm_ear   = plan.add_topology_landmark({0u, "EarRoot",     {head_id, 0.48f, 0.48f, 0.006f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.04f, 0.30f});
    const uint32_t lm_hand  = plan.add_topology_landmark({0u, "KnuckleFan",  {hand_l,  0.00f, 0.10f, 0.004f, 0.0f, 0.0f}, LayerSymmetryPolicy::SYM_BILATERAL, 1u, 0.04f, 0.20f});

    plan.add_bridge_rule({0u, "ArmpitBridge",     thorax_id, uarm_l,  "deltoid_bulk", 0.48f, 0.58f, 0.86f, 0.036f, 0.55f});
    plan.add_bridge_rule({0u, "WaistPinchBridge", thorax_id, abd_id,  "contrapposto", 0.30f, 0.55f, 0.85f, 0.025f, 0.50f});
    plan.add_bridge_rule({0u, "HipCreaseBridge",  pelvis_id, thigh_l, "hip_bulk",     0.36f, 0.54f, 0.84f, 0.030f, 0.45f});
    plan.add_bridge_rule({0u, "KneeCreaseBridge", thigh_l,   shin_l,  "knee_crease",  0.34f, 0.52f, 0.82f, 0.024f, 0.45f});

    plan.add_feature({0u, "Eye",   ParametricFeatureKind::FEATURE_EYE,   lm_orbit, LayerSymmetryPolicy::SYM_BILATERAL, glm::vec3(0.005f, 0.0f, 0.0f), glm::vec3(0.017f, 0.011f, 0.015f), 0.12f, 0.20f});
    plan.add_feature({0u, "Nose",  ParametricFeatureKind::FEATURE_NOSE,  lm_nose,  LayerSymmetryPolicy::SYM_NONE,      glm::vec3(0.006f, 0.0f, 0.0f), glm::vec3(0.016f, 0.030f, 0.024f), 0.18f, 0.60f});
    plan.add_feature({0u, "Mouth", ParametricFeatureKind::FEATURE_MOUTH, lm_mouth, LayerSymmetryPolicy::SYM_NONE,      glm::vec3(0.004f, 0.0f, 0.0f), glm::vec3(0.027f, 0.009f, 0.010f), 0.08f, 0.40f});
    plan.add_feature({0u, "Ear",   ParametricFeatureKind::FEATURE_EAR,   lm_ear,   LayerSymmetryPolicy::SYM_BILATERAL, glm::vec3(0.008f, 0.0f, 0.0f), glm::vec3(0.014f, 0.032f, 0.012f), 0.08f, 0.30f});

    static constexpr const char *kDigitNames[5] = {"Thumb", "IndexFinger", "MiddleFinger", "RingFinger", "PinkyFinger"};
    static constexpr float kDigitU[5]           = {-0.032f, -0.018f,  0.000f,  0.016f,  0.030f};
    static constexpr float kDigitLen[5]         = { 0.030f,  0.042f,  0.046f,  0.042f,  0.034f};
    for (int d = 0; d < 5; ++d) {
        plan.add_feature({
            0u,
            kDigitNames[d],
            ParametricFeatureKind::FEATURE_FINGER,
            lm_hand,
            LayerSymmetryPolicy::SYM_BILATERAL,
            glm::vec3(0.002f, kDigitU[d], -0.015f),
            glm::vec3(0.008f, kDigitLen[d], 0.008f),
            0.15f,
            0.25f
        });
    }

    return plan;
}

MetamorphicCore LoomisIdealMaleBuilder::create_resident_evil_g_stage_mutation_preset() {
    MetamorphicCore mc;
    mc.set_profile_name("Resident Evil G-Stage (Ideal Male 8H)");
    mc.set_global_seed(1998u);

    MetamorphicRule r_clav{};
    r_clav.rule_name            = "Stage1_Clavicle_R_Surge";
    r_clav.target_name          = "Clavicle_R";
    r_clav.op                   = MetamorphicOp::META_OP_BREAK_SYMMETRY;
    r_clav.phase_start          = 0.00f;
    r_clav.phase_end            = 0.38f;
    r_clav.offset_delta         = glm::vec3(-0.04f, 0.06f, 0.03f);
    r_clav.rotation_delta_deg   = glm::vec3(8.0f, -12.0f, 16.0f);
    r_clav.scale_multiplier     = glm::vec3(1.55f, 1.30f, 1.55f);
    r_clav.force_break_symmetry = true;
    mc.add_rule(r_clav);

    MetamorphicRule r_thorax{};
    r_thorax.rule_name            = "Stage1_Thorax_Asymmetric_Twist";
    r_thorax.target_name          = "Thorax";
    r_thorax.op                   = MetamorphicOp::META_OP_CSG_BIOMASS_GRAFT;
    r_thorax.phase_start          = 0.05f;
    r_thorax.phase_end            = 0.60f;
    r_thorax.offset_delta         = glm::vec3(-0.03f, -0.02f, 0.05f);
    r_thorax.rotation_delta_deg   = glm::vec3(14.0f, -10.0f, -12.0f);
    r_thorax.scale_multiplier     = glm::vec3(1.22f, 1.10f, 1.28f);
    r_thorax.csg_smooth_k         = 0.20f;
    r_thorax.force_break_symmetry = true;
    mc.add_rule(r_thorax);

    MetamorphicRule r_uarm{};
    r_uarm.rule_name            = "Stage2_UpperArm_R_G_Mass";
    r_uarm.target_name          = "UpperArm_R";
    r_uarm.op                   = MetamorphicOp::META_OP_HYPERTROPHY;
    r_uarm.phase_start          = 0.20f;
    r_uarm.phase_end            = 0.80f;
    r_uarm.offset_delta         = glm::vec3(-0.08f, 0.05f, 0.04f);
    r_uarm.rotation_delta_deg   = glm::vec3(0.0f, 0.0f, -18.0f);
    r_uarm.scale_multiplier     = glm::vec3(2.25f, 1.38f, 2.25f);
    r_uarm.csg_smooth_k         = 0.22f;
    r_uarm.force_break_symmetry = true;
    mc.add_rule(r_uarm);

    MetamorphicRule r_farm{};
    r_farm.rule_name            = "Stage2_Forearm_R_Elongation";
    r_farm.target_name          = "Forearm_R";
    r_farm.op                   = MetamorphicOp::META_OP_HYPERTROPHY;
    r_farm.phase_start          = 0.30f;
    r_farm.phase_end            = 0.90f;
    r_farm.offset_delta         = glm::vec3(-0.05f, -0.07f, 0.06f);
    r_farm.scale_multiplier     = glm::vec3(1.90f, 1.48f, 1.90f);
    r_farm.force_break_symmetry = true;
    mc.add_rule(r_farm);

    MetamorphicRule r_hand{};
    r_hand.rule_name            = "Stage2_Hand_R_Radial_Claws";
    r_hand.target_name          = "Hand_R";
    r_hand.op                   = MetamorphicOp::META_OP_RADIAL_PROLIFERATION;
    r_hand.phase_start          = 0.40f;
    r_hand.phase_end            = 1.00f;
    r_hand.scale_multiplier     = glm::vec3(2.10f, 1.85f, 2.10f);
    r_hand.radial_arc_delta_deg = 165.0f;
    r_hand.radial_radius_delta  = 0.09f;
    r_hand.force_break_symmetry = true;
    mc.add_rule(r_hand);

    MetamorphicRule r_branch{};
    r_branch.rule_name            = "Stage3_Thorax_Rib_Spur_Branching";
    r_branch.target_name          = "Thorax";
    r_branch.op                   = MetamorphicOp::META_OP_BRANCH_ERUPTION;
    r_branch.phase_start          = 0.65f;
    r_branch.phase_end            = 1.00f;
    r_branch.branch_generations   = 3u;
    r_branch.force_break_symmetry = true;
    mc.add_rule(r_branch);

    MetamorphicRule r_cage{};
    r_cage.rule_name            = "Stage3_Global_SplineCage_Distortion";
    r_cage.target_name          = "*";
    r_cage.op                   = MetamorphicOp::META_OP_SPLINE_CAGE_DISTORTION;
    r_cage.phase_start          = 0.45f;
    r_cage.phase_end            = 1.00f;
    r_cage.intensity            = 0.80f;
    r_cage.seed                 = 9981u;
    mc.add_rule(r_cage);

    return mc;
}

void register_character_metamorphic_presets() {
    MetamorphicCore::register_preset_factory(
        "resident_evil_g_stage",
        []() -> MetamorphicCore {
            return LoomisIdealMaleBuilder::create_resident_evil_g_stage_mutation_preset();
        }
    );
}

void unregister_character_metamorphic_presets() {
    MetamorphicCore::unregister_preset_factory("resident_evil_g_stage");
}

} // namespace ideam::core
