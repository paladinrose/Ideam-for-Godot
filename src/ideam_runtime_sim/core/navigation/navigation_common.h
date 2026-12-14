#pragma once

/**
 * @file navigation_common.h
 * @brief Pure C++26 DOD navigation PODs, enums, grid coordinate transforms, and inline
 *        bilinear sampling helpers for `ideam_runtime_sim/core/navigation/`.
 *
 * Strictly isolated from `godot_cpp` so `core/navigation/` compiles cleanly under `pure_core_env`.
 *
 * @note Memory & ABI:
 *       - All hot 64-byte POD structs enforce `alignas(64)` and are verified with
 *         `static_assert(std::is_trivially_copyable_v<...>)` and `sizeof(...) == 64`.
 *       - `InfluenceStampPOD` enforces `alignas(16)` and `sizeof(...) == 32`.
 */

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

// ============================================================================
// Navigation, Flow Field, Crowd Steering & Influence Enums
// ============================================================================

/**
 * @brief Coordinate plane projection mode for flow fields, influence maps, and crowd steering.
 */
enum class NavigationSpaceMode : uint8_t {
    NAV_SPACE_3D_XZ   = 0, ///< 3D ground navigation mapped onto `(X, Z)` with `Y` elevation.
    NAV_SPACE_2D_XY   = 1, ///< 2D navigation mapped onto `(X, Y)` with `Z` ignored/orthogonal.
    NAV_SPACE_3D_FULL = 2  ///< Full 3D distance queries and steering (2D grids still project XZ).
};

/**
 * @brief Crowd steering and local collision avoidance solver mode.
 */
enum class CrowdSteeringMode : uint8_t {
    STEERING_BOIDS             = 0, ///< Reynolds separation, alignment, and cohesion + goal/flow seek.
    STEERING_ORCA              = 1, ///< 2D Optimal Reciprocal Collision Avoidance (linear program).
    STEERING_HYBRID_BOIDS_ORCA = 2, ///< Boids + flow/influence desired velocity refined by 2D ORCA.
    STEERING_FLOW_ONLY         = 3  ///< Follow preferred velocity, flow field, and influence gradient only.
};

/**
 * @brief Reserved cost values for contiguous 8-bit flow-field traversal cost grids.
 */
enum FlowFieldCostConstants : uint8_t {
    FLOW_CELL_MIN_COST   = 1,   ///< Minimum walkable traversal cost.
    FLOW_CELL_IMPASSABLE = 255  ///< Blocked cell cost (never traversed during integration).
};

/**
 * @brief Bitmask flags for `NavAgentStatePOD` and SoA agent flags column.
 */
enum NavAgentFlags : uint32_t {
    NAV_AGENT_NONE           = 0u,
    NAV_AGENT_ACTIVE         = 1u << 0, ///< Agent participates in steering and integration.
    NAV_AGENT_ARRIVED        = 1u << 1, ///< Agent is within arrival stop distance of its goal.
    NAV_AGENT_USE_FLOW_FIELD = 1u << 2, ///< Agent samples the attached flow field during steering.
    NAV_AGENT_USE_AVOIDANCE  = 1u << 3, ///< Agent participates in neighbor separation / ORCA.
    NAV_AGENT_PATH_DIRTY     = 1u << 4, ///< Agent goal changed; needs NavigationServer path refresh.
    NAV_AGENT_ON_NAVMESH     = 1u << 5  ///< Agent has been snapped/validated against navmesh.
};

/**
 * @brief Temporal decay model for `InfluenceMapDescPOD`.
 */
enum class InfluenceDecayMode : uint8_t {
    INFLUENCE_DECAY_EXPONENTIAL = 0, ///< `val * exp(-decay_rate * dt)`.
    INFLUENCE_DECAY_LINEAR      = 1  ///< Moves toward zero by `decay_rate * dt`.
};

/**
 * @brief Synchronization direction between DOD buffers and Godot NavigationServer.
 */
enum class NavServerSyncDirection : uint8_t {
    NAV_SYNC_PULL_FROM_SERVER = 0, ///< Snap/project DOD positions onto NavigationServer map surface.
    NAV_SYNC_PUSH_TO_SERVER   = 1  ///< Push DOD agent transforms/velocities/radii to NavigationServer.
};

/**
 * @brief Status codes for batched `NavPathRequestPOD` queries.
 */
enum NavPathStatus : uint32_t {
    NAV_PATH_PENDING     = 0u, ///< Request queued / not yet solved.
    NAV_PATH_VALID       = 1u, ///< Path resolved with at least one waypoint.
    NAV_PATH_UNREACHABLE = 2u  ///< Path failed or returned empty from NavigationServer.
};

// ============================================================================
// Cache-Aligned Navigation PODs
// ============================================================================

/**
 * @brief Contiguous navigation agent state snapshot (`alignas(64)`, 64 bytes).
 */
struct alignas(64) NavAgentStatePOD {
    glm::vec3 position{0.0f};            ///< World-space agent position (m).
    float radius = 0.5f;                 ///< Collision avoidance radius (m).
    glm::vec3 velocity{0.0f};            ///< Current world-space velocity (m/s).
    float max_speed = 5.0f;              ///< Maximum linear speed (m/s).
    glm::vec3 preferred_velocity{0.0f};  ///< Desired velocity toward current waypoint/goal (m/s).
    float max_accel = 12.0f;             ///< Maximum steering acceleration (m/s^2).
    uint32_t flags = NAV_AGENT_ACTIVE | NAV_AGENT_USE_AVOIDANCE; ///< Bitmask of `NavAgentFlags`.
    uint32_t navigation_layers = 1u;     ///< Godot NavigationServer layer bitmask.
    int32_t flow_field_id = 0;           ///< Logical flow-field ID (`0` = default).
    uint32_t crowd_group = 0u;           ///< Crowd group / team identifier.
};
static_assert(sizeof(NavAgentStatePOD) == 64, "NavAgentStatePOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<NavAgentStatePOD>, "NavAgentStatePOD must be trivially copyable.");

/**
 * @brief Contiguous 2D flow-field grid descriptor (`alignas(64)`, 64 bytes).
 */
struct alignas(64) FlowFieldGridDescPOD {
    glm::vec3 origin{0.0f};                 ///< World-space corner of cell `(0, 0)`.
    float cell_size = 1.0f;                 ///< Side length of each square cell (m).
    int32_t width = 0;                      ///< Grid columns along local X.
    int32_t height = 0;                     ///< Grid rows along local Z (or Y in 2D XY mode).
    float diagonal_cost = 1.41421356f;      ///< Multiplier for diagonal neighbor transitions.
    float slope_penalty = 0.0f;             ///< Optional slope cost multiplier.
    uint32_t goal_cell_count = 0u;          ///< Number of active goal cells in last bake.
    uint32_t generation = 0u;               ///< Monotonic bake generation counter.
    NavigationSpaceMode space_mode = NavigationSpaceMode::NAV_SPACE_3D_XZ; ///< Plane mapping.
    uint8_t reserved[23] = {0};             ///< Explicit zeroed padding to 64 bytes.
};
static_assert(sizeof(FlowFieldGridDescPOD) == 64, "FlowFieldGridDescPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<FlowFieldGridDescPOD>, "FlowFieldGridDescPOD must be trivially copyable.");

/**
 * @brief Parameter block for Boids / ORCA / Hybrid crowd steering (`alignas(64)`, 64 bytes).
 */
struct alignas(64) CrowdSteeringParamsPOD {
    float neighbor_radius = 4.0f;       ///< Spatial search radius for flock alignment/cohesion & ORCA (m).
    float separation_radius = 1.25f;    ///< Personal space separation radius (m).
    float separation_weight = 1.5f;     ///< Boids separation force multiplier.
    float alignment_weight = 0.6f;      ///< Boids neighbor velocity alignment weight.
    float cohesion_weight = 0.4f;       ///< Boids neighbor center-of-mass cohesion weight.
    float flow_weight = 1.0f;           ///< Flow-field sample contribution weight.
    float influence_weight = 0.0f;      ///< Influence-map gradient contribution weight.
    float orca_time_horizon = 2.0f;     ///< ORCA agent-agent lookahead horizon (seconds).
    float orca_obstacle_horizon = 1.5f; ///< ORCA obstacle lookahead horizon (seconds).
    float arrival_slow_radius = 2.0f;   ///< Distance within which preferred speed ramps down (m).
    float arrival_stop_radius = 0.25f;  ///< Distance within which agent is considered arrived (m).
    float dt = 1.0f / 60.0f;            ///< Simulation timestep (seconds).
    int32_t max_neighbors = 16;         ///< Maximum neighbors processed per agent per step.
    CrowdSteeringMode mode = CrowdSteeringMode::STEERING_HYBRID_BOIDS_ORCA; ///< Active steering solver.
    NavigationSpaceMode space_mode = NavigationSpaceMode::NAV_SPACE_3D_XZ;   ///< Plane mapping.
    uint8_t reserved[10] = {0};         ///< Explicit zeroed padding to 64 bytes.
};
static_assert(sizeof(CrowdSteeringParamsPOD) == 64, "CrowdSteeringParamsPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<CrowdSteeringParamsPOD>, "CrowdSteeringParamsPOD must be trivially copyable.");

/**
 * @brief Contiguous 2D scalar influence map descriptor (`alignas(64)`, 64 bytes).
 */
struct alignas(64) InfluenceMapDescPOD {
    glm::vec3 origin{0.0f};            ///< World-space corner of cell `(0, 0)`.
    float cell_size = 1.0f;            ///< Side length of each square cell (m).
    int32_t width = 0;                 ///< Grid columns.
    int32_t height = 0;                ///< Grid rows.
    float decay_rate = 0.5f;           ///< Decay rate (1/s exponential, or units/s linear).
    float diffusion_rate = 0.2f;       ///< Blend factor toward 4-neighbor average `[0, 1]`.
    float min_value = -10.0f;          ///< Minimum clamped cell scalar value.
    float max_value = 10.0f;           ///< Maximum clamped cell scalar value.
    float dt = 1.0f / 60.0f;           ///< Step delta time (seconds).
    InfluenceDecayMode decay_mode = InfluenceDecayMode::INFLUENCE_DECAY_EXPONENTIAL; ///< Decay formula.
    NavigationSpaceMode space_mode = NavigationSpaceMode::NAV_SPACE_3D_XZ;           ///< Plane mapping.
    uint8_t reserved[18] = {0};        ///< Explicit zeroed padding to 64 bytes.
};
static_assert(sizeof(InfluenceMapDescPOD) == 64, "InfluenceMapDescPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<InfluenceMapDescPOD>, "InfluenceMapDescPOD must be trivially copyable.");

/**
 * @brief Contiguous batched NavigationServer path query descriptor (`alignas(64)`, 64 bytes).
 */
struct alignas(64) NavPathRequestPOD {
    glm::vec3 start_pos{0.0f};           ///< World-space start point.
    uint32_t agent_slot = 0u;            ///< Owning agent slot index.
    glm::vec3 target_pos{0.0f};          ///< World-space target point.
    uint32_t navigation_layers = 1u;     ///< Godot navigation layer mask.
    uint64_t map_rid = 0ULL;             ///< Packed `NavigationServer` map RID.
    uint32_t optimize_path = 1u;         ///< Non-zero enables funnel path optimization.
    uint32_t request_flags = 0u;         ///< Optional request flags.
    uint32_t result_waypoint_offset = 0u;///< Start offset in flattened waypoint arena.
    uint32_t result_waypoint_count = 0u; ///< Number of waypoints returned.
    float path_length = 0.0f;            ///< Total polyline length (m).
    uint32_t status = NAV_PATH_PENDING;  ///< `NavPathStatus` result code.
};
static_assert(sizeof(NavPathRequestPOD) == 64, "NavPathRequestPOD must be 64 bytes.");
static_assert(std::is_trivially_copyable_v<NavPathRequestPOD>, "NavPathRequestPOD must be trivially copyable.");

/**
 * @brief Radial influence stamp descriptor for batch influence painting (`alignas(16)`, 32 bytes).
 */
struct alignas(16) InfluenceStampPOD {
    glm::vec3 position{0.0f};   ///< World-space center of stamp.
    float radius = 2.0f;        ///< Falloff radius (m).
    float magnitude = 1.0f;     ///< Signed peak impulse added at center.
    float falloff_power = 1.0f; ///< Exponent `p` in `(1 - d/r)^p`.
    uint32_t channel_mask = 1u; ///< Optional layer/channel bitmask.
    uint32_t flags = 0u;        ///< Reserved stamp flags.
};
static_assert(sizeof(InfluenceStampPOD) == 32, "InfluenceStampPOD must be 32 bytes.");
static_assert(std::is_trivially_copyable_v<InfluenceStampPOD>, "InfluenceStampPOD must be trivially copyable.");

// ============================================================================
// Pure C++26 Inline Projection, Hashing & Bilinear Grid Helpers
// ============================================================================

/**
 * @brief Projects a 3D world vector onto the 2D navigation plane (`(x, y)` for 2D XY, `(x, z)` otherwise).
 */
[[nodiscard]] inline glm::vec2 project_to_nav_plane(
    const glm::vec3 &p_v,
    NavigationSpaceMode p_mode
) noexcept {
    return (p_mode == NavigationSpaceMode::NAV_SPACE_2D_XY)
        ? glm::vec2(p_v.x, p_v.y)
        : glm::vec2(p_v.x, p_v.z);
}

/**
 * @brief Lifts a 2D navigation-plane vector back into 3D space with orthogonal component `p_ortho`.
 */
[[nodiscard]] inline glm::vec3 unproject_from_nav_plane(
    const glm::vec2 &p_v,
    NavigationSpaceMode p_mode,
    float p_ortho = 0.0f
) noexcept {
    return (p_mode == NavigationSpaceMode::NAV_SPACE_2D_XY)
        ? glm::vec3(p_v.x, p_v.y, p_ortho)
        : glm::vec3(p_v.x, p_ortho, p_v.y);
}

/**
 * @brief Converts a world position into continuous fractional grid coordinates relative to `p_origin`.
 */
[[nodiscard]] inline glm::vec2 world_to_grid_continuous(
    const glm::vec3 &p_pos,
    const glm::vec3 &p_origin,
    float p_cell_size,
    NavigationSpaceMode p_mode
) noexcept {
    const float inv_cell = 1.0f / std::max(1e-4f, p_cell_size);
    const glm::vec2 rel = project_to_nav_plane(p_pos - p_origin, p_mode);
    return rel * inv_cell;
}

/**
 * @brief Converts a world position into integer 2D grid cell coordinates `(col, row)`.
 */
[[nodiscard]] inline glm::ivec2 world_to_grid_2d(
    const glm::vec3 &p_pos,
    const glm::vec3 &p_origin,
    float p_cell_size,
    NavigationSpaceMode p_mode
) noexcept {
    const glm::vec2 c = world_to_grid_continuous(p_pos, p_origin, p_cell_size, p_mode);
    return glm::ivec2(
        static_cast<int32_t>(std::floor(c.x)),
        static_cast<int32_t>(std::floor(c.y))
    );
}

/**
 * @brief Computes the world-space center of grid cell `(p_cx, p_cy)`.
 */
[[nodiscard]] inline glm::vec3 grid_to_world_center(
    int32_t p_cx,
    int32_t p_cy,
    const glm::vec3 &p_origin,
    float p_cell_size,
    NavigationSpaceMode p_mode
) noexcept {
    const float cs = std::max(1e-4f, p_cell_size);
    const glm::vec2 local((static_cast<float>(p_cx) + 0.5f) * cs, (static_cast<float>(p_cy) + 0.5f) * cs);
    return p_origin + unproject_from_nav_plane(local, p_mode, 0.0f);
}

/**
 * @brief Quantizes a world position into a deterministic 64-bit spatial partition hash.
 */
[[nodiscard]] inline int64_t hash_nav_spatial_cell(
    const glm::vec3 &p_pos,
    float p_cell_size,
    NavigationSpaceMode p_mode
) noexcept {
    const float inv_cell = 1.0f / std::max(1e-3f, p_cell_size);
    const int64_t cx = static_cast<int64_t>(std::floor(p_pos.x * inv_cell));
    if (p_mode == NavigationSpaceMode::NAV_SPACE_3D_FULL) {
        const int64_t cy = static_cast<int64_t>(std::floor(p_pos.y * inv_cell));
        const int64_t cz = static_cast<int64_t>(std::floor(p_pos.z * inv_cell));
        return (cx * 73856093LL) ^ (cy * 19349663LL) ^ (cz * 83492791LL);
    }
    const float second = (p_mode == NavigationSpaceMode::NAV_SPACE_2D_XY) ? p_pos.y : p_pos.z;
    const int64_t cy = static_cast<int64_t>(std::floor(second * inv_cell));
    return (cx * 73856093LL) ^ (cy * 83492791LL);
}

/**
 * @brief Hashes 2D crowd grid coordinates into `[0, p_table_mask]` for power-of-2 flat hash tables.
 */
[[nodiscard]] inline uint32_t hash_crowd_cell_2d(
    int32_t p_cx,
    int32_t p_cy,
    uint32_t p_table_mask
) noexcept {
    const uint32_t h = (static_cast<uint32_t>(p_cx) * 73856093u)
                     ^ (static_cast<uint32_t>(p_cy) * 83492791u);
    return h & p_table_mask;
}

/**
 * @brief Bilinearly samples a 2D contiguous flow-vector grid and unprojects to a unit 3D direction.
 *
 * @return Unit 3D steering direction (or zero vector if grid is uninitialized or vectors are zero).
 */
[[nodiscard]] inline glm::vec3 sample_flow_field_bilinear(
    const glm::vec2 *p_flow_vectors,
    const FlowFieldGridDescPOD &p_desc,
    const glm::vec3 &p_world_pos
) noexcept {
    if (!p_flow_vectors || p_desc.width <= 0 || p_desc.height <= 0) {
        return glm::vec3(0.0f);
    }

    const glm::vec2 g = world_to_grid_continuous(p_world_pos, p_desc.origin, p_desc.cell_size, p_desc.space_mode)
                      - glm::vec2(0.5f, 0.5f);
    const float fx_clamped = std::clamp(g.x, 0.0f, static_cast<float>(p_desc.width - 1));
    const float fy_clamped = std::clamp(g.y, 0.0f, static_cast<float>(p_desc.height - 1));

    const int32_t x0 = static_cast<int32_t>(std::floor(fx_clamped));
    const int32_t y0 = static_cast<int32_t>(std::floor(fy_clamped));
    const int32_t x1 = std::min(x0 + 1, p_desc.width - 1);
    const int32_t y1 = std::min(y0 + 1, p_desc.height - 1);
    const float tx = fx_clamped - static_cast<float>(x0);
    const float ty = fy_clamped - static_cast<float>(y0);

    const size_t w = static_cast<size_t>(p_desc.width);
    const glm::vec2 v00 = p_flow_vectors[static_cast<size_t>(y0) * w + static_cast<size_t>(x0)];
    const glm::vec2 v10 = p_flow_vectors[static_cast<size_t>(y0) * w + static_cast<size_t>(x1)];
    const glm::vec2 v01 = p_flow_vectors[static_cast<size_t>(y1) * w + static_cast<size_t>(x0)];
    const glm::vec2 v11 = p_flow_vectors[static_cast<size_t>(y1) * w + static_cast<size_t>(x1)];

    const glm::vec2 vx0 = glm::mix(v00, v10, tx);
    const glm::vec2 vx1 = glm::mix(v01, v11, tx);
    glm::vec2 blended = glm::mix(vx0, vx1, ty);

    const float len_sq = glm::dot(blended, blended);
    if (len_sq > 1e-8f) {
        blended /= std::sqrt(len_sq);
    } else {
        blended = glm::vec2(0.0f);
    }
    return unproject_from_nav_plane(blended, p_desc.space_mode, 0.0f);
}

/**
 * @brief Bilinearly samples a contiguous 2D scalar influence map at `p_world_pos`.
 */
[[nodiscard]] inline float sample_influence_bilinear(
    const float *p_values,
    const InfluenceMapDescPOD &p_desc,
    const glm::vec3 &p_world_pos
) noexcept {
    if (!p_values || p_desc.width <= 0 || p_desc.height <= 0) {
        return 0.0f;
    }

    const glm::vec2 g = world_to_grid_continuous(p_world_pos, p_desc.origin, p_desc.cell_size, p_desc.space_mode)
                      - glm::vec2(0.5f, 0.5f);
    const float fx_clamped = std::clamp(g.x, 0.0f, static_cast<float>(p_desc.width - 1));
    const float fy_clamped = std::clamp(g.y, 0.0f, static_cast<float>(p_desc.height - 1));

    const int32_t x0 = static_cast<int32_t>(std::floor(fx_clamped));
    const int32_t y0 = static_cast<int32_t>(std::floor(fy_clamped));
    const int32_t x1 = std::min(x0 + 1, p_desc.width - 1);
    const int32_t y1 = std::min(y0 + 1, p_desc.height - 1);
    const float tx = fx_clamped - static_cast<float>(x0);
    const float ty = fy_clamped - static_cast<float>(y0);

    const size_t w = static_cast<size_t>(p_desc.width);
    const float s00 = p_values[static_cast<size_t>(y0) * w + static_cast<size_t>(x0)];
    const float s10 = p_values[static_cast<size_t>(y0) * w + static_cast<size_t>(x1)];
    const float s01 = p_values[static_cast<size_t>(y1) * w + static_cast<size_t>(x0)];
    const float s11 = p_values[static_cast<size_t>(y1) * w + static_cast<size_t>(x1)];

    const float sx0 = s00 + (s10 - s00) * tx;
    const float sx1 = s01 + (s11 - s01) * tx;
    return sx0 + (sx1 - sx0) * ty;
}

/**
 * @brief Evaluates the central-difference spatial gradient of an influence map in 3D navigation space.
 */
[[nodiscard]] inline glm::vec3 sample_influence_gradient(
    const float *p_values,
    const InfluenceMapDescPOD &p_desc,
    const glm::vec3 &p_world_pos
) noexcept {
    if (!p_values || p_desc.width <= 1 || p_desc.height <= 1) {
        return glm::vec3(0.0f);
    }

    const float cs = std::max(1e-4f, p_desc.cell_size);
    const float h = 0.5f * cs;
    const glm::vec3 dx = unproject_from_nav_plane(glm::vec2(h, 0.0f), p_desc.space_mode, 0.0f);
    const glm::vec3 dy = unproject_from_nav_plane(glm::vec2(0.0f, h), p_desc.space_mode, 0.0f);

    const float inv_2h = 1.0f / (2.0f * h);
    const float gx = (sample_influence_bilinear(p_values, p_desc, p_world_pos + dx)
                    - sample_influence_bilinear(p_values, p_desc, p_world_pos - dx)) * inv_2h;
    const float gy = (sample_influence_bilinear(p_values, p_desc, p_world_pos + dy)
                    - sample_influence_bilinear(p_values, p_desc, p_world_pos - dy)) * inv_2h;
    return unproject_from_nav_plane(glm::vec2(gx, gy), p_desc.space_mode, 0.0f);
}

} // namespace ideam::core
