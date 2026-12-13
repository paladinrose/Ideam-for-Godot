#include "godot/physics/physics_sim_bridge.h"

#include "core/physics/physics_common.h"
#include "core/physics/physics_ops.h"
#include "core/physics/physics_task_helpers.h"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

namespace phys_detail = ideam::core::physics::detail;

void PhysicsSimBridge::_bind_methods() {
    BIND_CONSTANT(BOUNDARY_CLAMP);
    BIND_CONSTANT(BOUNDARY_WRAP);
    BIND_CONSTANT(BOUNDARY_BOUNCE);

    BIND_CONSTANT(SHAPE_SYNC_CONCAVE_TRIMESH);
    BIND_CONSTANT(SHAPE_SYNC_CONVEX_POINT_CLOUD);
    BIND_CONSTANT(SHAPE_SYNC_HEIGHTMAP_GRID);

    BIND_CONSTANT(JOLT_SHAPE_CONVEX_HULL);
    BIND_CONSTANT(JOLT_SHAPE_HEIGHT_FIELD);
    BIND_CONSTANT(JOLT_SHAPE_STATIC_MESH);

    BIND_CONSTANT(JOLT_JOINT_HINGE);
    BIND_CONSTANT(JOLT_JOINT_SLIDER);
    BIND_CONSTANT(JOLT_JOINT_GENERIC_6DOF_ANGULAR);

    BIND_CONSTANT(BODY_SYNC_IMPORT_JOLT_TO_DOD);
    BIND_CONSTANT(BODY_SYNC_EXPORT_DOD_TO_JOLT);

    BIND_CONSTANT(FORCE_CENTRAL_IMPULSE);
    BIND_CONSTANT(FORCE_CONTINUOUS_FORCE);
    BIND_CONSTANT(FORCE_TORQUE_IMPULSE);
    BIND_CONSTANT(FORCE_POSITIONED_IMPULSE);
    BIND_CONSTANT(FORCE_RADIAL_BLAST_WAVE);

    BIND_CONSTANT(JOINT_FLAG_NONE);
    BIND_CONSTANT(JOINT_FLAG_MOTOR_ENABLED);
    BIND_CONSTANT(JOINT_FLAG_LIMIT_ENABLED);
    BIND_CONSTANT(JOINT_FLAG_BREAKABLE);
    BIND_CONSTANT(JOINT_FLAG_BROKEN);
    BIND_CONSTANT(JOINT_FLAG_SPRING_ENABLED);

    godot::ClassDB::bind_static_method(
        "PhysicsSimBridge",
        godot::D_METHOD(
            "step_xpbd_soft_body",
            "positions",
            "velocities",
            "rest_positions",
            "triangle_indices",
            "dt",
            "gravity",
            "edge_compliance",
            "shape_matching_stiffness",
            "volume_pressure",
            "velocity_damping",
            "solver_iterations"
        ),
        &PhysicsSimBridge::step_xpbd_soft_body,
        DEFVAL(godot::Vector3(0.0f, -9.81f, 0.0f)),
        DEFVAL(0.0001f),
        DEFVAL(0.15f),
        DEFVAL(0.0f),
        DEFVAL(0.02f),
        DEFVAL(4)
    );

    godot::ClassDB::bind_static_method(
        "PhysicsSimBridge",
        godot::D_METHOD(
            "step_rope_chain_xpbd",
            "positions",
            "velocities",
            "rest_lengths",
            "dt",
            "gravity",
            "compliance",
            "damping",
            "solver_iterations",
            "pin_start",
            "pin_end"
        ),
        &PhysicsSimBridge::step_rope_chain_xpbd,
        DEFVAL(godot::Vector3(0.0f, -9.81f, 0.0f)),
        DEFVAL(0.0f),
        DEFVAL(0.02f),
        DEFVAL(4),
        DEFVAL(true),
        DEFVAL(false)
    );

    godot::ClassDB::bind_static_method(
        "PhysicsSimBridge",
        godot::D_METHOD(
            "evaluate_boundary_constraints",
            "positions",
            "velocities",
            "bounds_min",
            "bounds_max",
            "mode",
            "bounce_dampening"
        ),
        &PhysicsSimBridge::evaluate_boundary_constraints,
        DEFVAL(BOUNDARY_CLAMP),
        DEFVAL(0.8f)
    );

    godot::ClassDB::bind_static_method(
        "PhysicsSimBridge",
        godot::D_METHOD(
            "compute_radial_blast_impulse",
            "body_pos",
            "blast_origin",
            "blast_radius",
            "peak_impulse",
            "upward_bias"
        ),
        &PhysicsSimBridge::compute_radial_blast_impulse,
        DEFVAL(0.25f)
    );

    godot::ClassDB::bind_static_method(
        "PhysicsSimBridge",
        godot::D_METHOD(
            "compute_kinetic_energy",
            "linear_velocity",
            "angular_velocity",
            "mass",
            "inertia"
        ),
        &PhysicsSimBridge::compute_kinetic_energy,
        DEFVAL(1.0f),
        DEFVAL(0.4f)
    );

    godot::ClassDB::bind_static_method(
        "PhysicsSimBridge",
        godot::D_METHOD(
            "hash_spatial_island_cell",
            "position",
            "cell_size"
        ),
        &PhysicsSimBridge::hash_spatial_island_cell,
        DEFVAL(16.0f)
    );
}

godot::Dictionary PhysicsSimBridge::step_xpbd_soft_body(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedVector3Array &p_velocities,
    const godot::PackedVector3Array &p_rest_positions,
    const godot::PackedInt32Array &p_triangle_indices,
    float p_dt,
    const godot::Vector3 &p_gravity,
    float p_edge_compliance,
    float p_shape_matching_stiffness,
    float p_volume_pressure,
    float p_velocity_damping,
    int64_t p_solver_iterations
) {
    godot::Dictionary out;
    const int64_t n = p_positions.size();
    if (n <= 0) {
        out["positions"]  = godot::PackedVector3Array();
        out["velocities"] = godot::PackedVector3Array();
        return out;
    }

    std::vector<glm::vec3> pos(static_cast<size_t>(n));
    std::vector<glm::vec3> vel(static_cast<size_t>(n), glm::vec3(0.0f));
    std::vector<glm::vec3> scratch(static_cast<size_t>(n));

    const int64_t vel_n = std::min(n, p_velocities.size());
    for (int64_t i = 0; i < n; ++i) {
        pos[static_cast<size_t>(i)] = phys_detail::to_glm_vec3(p_positions[i]);
        if (i < vel_n) {
            vel[static_cast<size_t>(i)] = phys_detail::to_glm_vec3(p_velocities[i]);
        }
    }

    std::vector<glm::vec3> rest;
    const glm::vec3 *rest_ptr = nullptr;
    if (p_rest_positions.size() >= n) {
        rest.resize(static_cast<size_t>(n));
        for (int64_t i = 0; i < n; ++i) {
            rest[static_cast<size_t>(i)] = phys_detail::to_glm_vec3(p_rest_positions[i]);
        }
        rest_ptr = rest.data();
    }

    const int32_t tri_count = static_cast<int32_t>(p_triangle_indices.size() / 3);
    const int32_t *idx_ptr = (tri_count > 0) ? p_triangle_indices.ptr() : nullptr;

    core::XPBDSoftBodyParamsPOD params{};
    params.gravity                  = phys_detail::to_glm_vec3(p_gravity);
    params.edge_compliance          = std::max(0.0f, p_edge_compliance);
    params.shape_matching_stiffness = std::clamp(p_shape_matching_stiffness, 0.0f, 1.0f);
    params.volume_pressure          = p_volume_pressure;
    params.velocity_damping         = std::clamp(p_velocity_damping, 0.0f, 1.0f);
    params.dt                       = p_dt;
    params.solver_iterations        = static_cast<int32_t>(std::clamp<int64_t>(p_solver_iterations, 1, 32));

    core::physics::step_xpbd_soft_body(
        pos.data(),
        vel.data(),
        rest_ptr,
        idx_ptr,
        static_cast<int32_t>(n),
        tri_count,
        scratch.data(),
        params
    );

    godot::PackedVector3Array out_pos;
    godot::PackedVector3Array out_vel;
    out_pos.resize(n);
    out_vel.resize(n);
    godot::Vector3 *pos_w = out_pos.ptrw();
    godot::Vector3 *vel_w = out_vel.ptrw();
    for (int64_t i = 0; i < n; ++i) {
        pos_w[i] = phys_detail::to_gd_vec3(pos[static_cast<size_t>(i)]);
        vel_w[i] = phys_detail::to_gd_vec3(vel[static_cast<size_t>(i)]);
    }

    out["positions"]  = out_pos;
    out["velocities"] = out_vel;
    return out;
}

godot::Dictionary PhysicsSimBridge::step_rope_chain_xpbd(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedVector3Array &p_velocities,
    const godot::PackedFloat32Array &p_rest_lengths,
    float p_dt,
    const godot::Vector3 &p_gravity,
    float p_compliance,
    float p_damping,
    int64_t p_solver_iterations,
    bool p_pin_start,
    bool p_pin_end
) {
    godot::Dictionary out;
    const int64_t n = p_positions.size();
    if (n < 2) {
        out["positions"]  = p_positions;
        out["velocities"] = p_velocities;
        return out;
    }

    std::vector<core::PhysicsRopeConstraintPOD> links(static_cast<size_t>(n));
    const int64_t vel_n = std::min(n, p_velocities.size());
    const int64_t len_n = p_rest_lengths.size();

    for (int64_t i = 0; i < n; ++i) {
        core::PhysicsRopeConstraintPOD &lnk = links[static_cast<size_t>(i)];
        lnk.position    = phys_detail::to_glm_vec3(p_positions[i]);
        lnk.velocity    = (i < vel_n) ? phys_detail::to_glm_vec3(p_velocities[i]) : glm::vec3(0.0f);
        lnk.rest_length = (i < len_n) ? std::max(1e-4f, p_rest_lengths[i]) : 0.25f;
        lnk.inv_mass    = 1.0f;
        lnk.compliance  = std::max(0.0f, p_compliance);
        lnk.damping     = std::clamp(p_damping, 0.0f, 1.0f);
        lnk.link_index  = static_cast<uint32_t>(i);
    }

    core::physics::solve_rope_chain_xpbd(
        links.data(),
        static_cast<int32_t>(n),
        phys_detail::to_glm_vec3(p_gravity),
        p_dt,
        static_cast<int32_t>(std::clamp<int64_t>(p_solver_iterations, 1, 64)),
        p_pin_start,
        p_pin_end
    );

    godot::PackedVector3Array out_pos;
    godot::PackedVector3Array out_vel;
    out_pos.resize(n);
    out_vel.resize(n);
    godot::Vector3 *pos_w = out_pos.ptrw();
    godot::Vector3 *vel_w = out_vel.ptrw();
    for (int64_t i = 0; i < n; ++i) {
        pos_w[i] = phys_detail::to_gd_vec3(links[static_cast<size_t>(i)].position);
        vel_w[i] = phys_detail::to_gd_vec3(links[static_cast<size_t>(i)].velocity);
    }

    out["positions"]  = out_pos;
    out["velocities"] = out_vel;
    return out;
}

godot::Dictionary PhysicsSimBridge::evaluate_boundary_constraints(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedVector3Array &p_velocities,
    const godot::Vector3 &p_bounds_min,
    const godot::Vector3 &p_bounds_max,
    int64_t p_mode,
    float p_bounce_dampening
) {
    godot::Dictionary out;
    const int64_t n = p_positions.size();
    if (n <= 0) {
        out["positions"]  = godot::PackedVector3Array();
        out["velocities"] = godot::PackedVector3Array();
        return out;
    }

    std::vector<glm::vec3> pos(static_cast<size_t>(n));
    for (int64_t i = 0; i < n; ++i) {
        pos[static_cast<size_t>(i)] = phys_detail::to_glm_vec3(p_positions[i]);
    }

    const bool has_vel = (p_velocities.size() >= n);
    std::vector<glm::vec3> vel;
    if (has_vel) {
        vel.resize(static_cast<size_t>(n));
        for (int64_t i = 0; i < n; ++i) {
            vel[static_cast<size_t>(i)] = phys_detail::to_glm_vec3(p_velocities[i]);
        }
    }

    const auto mode = static_cast<core::BoundaryMode>(std::clamp<int64_t>(p_mode, 0, 2));
    core::physics::evaluate_boundary_constraints_batch(
        pos.data(),
        has_vel ? vel.data() : nullptr,
        n,
        phys_detail::to_glm_vec3(p_bounds_min),
        phys_detail::to_glm_vec3(p_bounds_max),
        mode,
        p_bounce_dampening
    );

    godot::PackedVector3Array out_pos;
    out_pos.resize(n);
    godot::Vector3 *pos_w = out_pos.ptrw();
    for (int64_t i = 0; i < n; ++i) {
        pos_w[i] = phys_detail::to_gd_vec3(pos[static_cast<size_t>(i)]);
    }
    out["positions"] = out_pos;

    if (has_vel) {
        godot::PackedVector3Array out_vel;
        out_vel.resize(n);
        godot::Vector3 *vel_w = out_vel.ptrw();
        for (int64_t i = 0; i < n; ++i) {
            vel_w[i] = phys_detail::to_gd_vec3(vel[static_cast<size_t>(i)]);
        }
        out["velocities"] = out_vel;
    } else {
        out["velocities"] = p_velocities;
    }

    return out;
}

godot::Vector3 PhysicsSimBridge::compute_radial_blast_impulse(
    const godot::Vector3 &p_body_pos,
    const godot::Vector3 &p_blast_origin,
    float p_blast_radius,
    float p_peak_impulse,
    float p_upward_bias
) {
    return phys_detail::to_gd_vec3(
        core::compute_radial_blast_impulse(
            phys_detail::to_glm_vec3(p_body_pos),
            phys_detail::to_glm_vec3(p_blast_origin),
            p_blast_radius,
            p_peak_impulse,
            p_upward_bias
        )
    );
}

float PhysicsSimBridge::compute_kinetic_energy(
    const godot::Vector3 &p_linear_velocity,
    const godot::Vector3 &p_angular_velocity,
    float p_mass,
    float p_inertia
) {
    return core::compute_rigid_body_kinetic_energy(
        phys_detail::to_glm_vec3(p_linear_velocity),
        phys_detail::to_glm_vec3(p_angular_velocity),
        p_mass,
        p_inertia
    );
}

int64_t PhysicsSimBridge::hash_spatial_island_cell(
    const godot::Vector3 &p_position,
    float p_cell_size
) {
    return core::hash_spatial_island_cell(phys_detail::to_glm_vec3(p_position), p_cell_size);
}

} // namespace ideam::godot_ext
