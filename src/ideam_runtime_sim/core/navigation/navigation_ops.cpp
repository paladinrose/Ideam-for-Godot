#include "core/navigation/navigation_ops.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

namespace ideam::core::navigation {

namespace {

constexpr float ORCA_EPSILON = 1e-5f;
constexpr size_t MAX_ORCA_LINES = 32u;

struct DijkstraNode {
    float cost = 0.0f;
    int32_t cell = 0;

    [[nodiscard]] bool operator>(const DijkstraNode &p_other) const noexcept {
        return cost > p_other.cost;
    }
};

struct OrcaLine2D {
    glm::vec2 point{0.0f};
    glm::vec2 direction{1.0f, 0.0f};
};

[[nodiscard]] inline float det_2d(const glm::vec2 &p_a, const glm::vec2 &p_b) noexcept {
    return p_a.x * p_b.y - p_a.y * p_b.x;
}

[[nodiscard]] inline glm::vec2 clamp_vec2_length(const glm::vec2 &p_v, float p_max_len) noexcept {
    const float len_sq = glm::dot(p_v, p_v);
    if (len_sq > p_max_len * p_max_len && len_sq > 1e-10f) {
        return p_v * (p_max_len / std::sqrt(len_sq));
    }
    return p_v;
}

[[nodiscard]] inline bool orca_linear_program_1(
    const OrcaLine2D *p_lines,
    size_t p_line_no,
    float p_radius,
    const glm::vec2 &p_opt_vel,
    bool p_direction_opt,
    glm::vec2 &r_result
) noexcept {
    const OrcaLine2D &line = p_lines[p_line_no];
    const float dot_prod = glm::dot(line.point, line.direction);
    const float discriminant = dot_prod * dot_prod + p_radius * p_radius - glm::dot(line.point, line.point);

    if (discriminant < 0.0f) {
        return false;
    }

    const float sqrt_disc = std::sqrt(discriminant);
    float t_left = -dot_prod - sqrt_disc;
    float t_right = -dot_prod + sqrt_disc;

    for (size_t i = 0; i < p_line_no; ++i) {
        const float denom = det_2d(line.direction, p_lines[i].direction);
        const float numer = det_2d(p_lines[i].direction, line.point - p_lines[i].point);

        if (std::abs(denom) <= ORCA_EPSILON) {
            if (numer < 0.0f) {
                return false;
            }
            continue;
        }

        const float t = numer / denom;
        if (denom >= 0.0f) {
            t_right = std::min(t_right, t);
        } else {
            t_left = std::max(t_left, t);
        }

        if (t_left > t_right) {
            return false;
        }
    }

    if (p_direction_opt) {
        r_result = line.point + ((glm::dot(p_opt_vel, line.direction) > 0.0f) ? t_right : t_left) * line.direction;
    } else {
        const float t = glm::dot(line.direction, p_opt_vel - line.point);
        r_result = line.point + std::clamp(t, t_left, t_right) * line.direction;
    }
    return true;
}

[[nodiscard]] inline size_t orca_linear_program_2(
    const OrcaLine2D *p_lines,
    size_t p_line_count,
    float p_radius,
    const glm::vec2 &p_opt_vel,
    bool p_direction_opt,
    glm::vec2 &r_result
) noexcept {
    if (p_direction_opt) {
        r_result = p_opt_vel * p_radius;
    } else if (glm::dot(p_opt_vel, p_opt_vel) > p_radius * p_radius) {
        const float len = std::sqrt(glm::dot(p_opt_vel, p_opt_vel));
        r_result = (len > 1e-6f) ? (p_opt_vel * (p_radius / len)) : glm::vec2(0.0f);
    } else {
        r_result = p_opt_vel;
    }

    for (size_t i = 0; i < p_line_count; ++i) {
        if (det_2d(p_lines[i].direction, p_lines[i].point - r_result) > 0.0f) {
            const glm::vec2 temp_result = r_result;
            if (!orca_linear_program_1(p_lines, i, p_radius, p_opt_vel, p_direction_opt, r_result)) {
                r_result = temp_result;
                return i;
            }
        }
    }
    return p_line_count;
}

inline void orca_linear_program_3(
    const OrcaLine2D *p_lines,
    size_t p_line_count,
    size_t p_begin_line,
    float p_radius,
    glm::vec2 &r_result
) noexcept {
    float distance = 0.0f;
    std::array<OrcaLine2D, MAX_ORCA_LINES> proj_lines{};

    for (size_t i = p_begin_line; i < p_line_count; ++i) {
        if (det_2d(p_lines[i].direction, p_lines[i].point - r_result) > distance) {
            size_t proj_count = 0u;
            for (size_t j = 0; j < i; ++j) {
                OrcaLine2D line{};
                const float determinant = det_2d(p_lines[i].direction, p_lines[j].direction);

                if (std::abs(determinant) <= ORCA_EPSILON) {
                    if (glm::dot(p_lines[i].direction, p_lines[j].direction) > 0.0f) {
                        continue;
                    }
                    line.point = 0.5f * (p_lines[i].point + p_lines[j].point);
                } else {
                    line.point = p_lines[i].point
                        + (det_2d(p_lines[j].direction, p_lines[i].point - p_lines[j].point) / determinant)
                        * p_lines[i].direction;
                }

                glm::vec2 diff = p_lines[j].direction - p_lines[i].direction;
                const float len_sq = glm::dot(diff, diff);
                if (len_sq <= 1e-10f) {
                    continue;
                }
                line.direction = diff / std::sqrt(len_sq);
                proj_lines[proj_count++] = line;
            }

            const glm::vec2 temp_result = r_result;
            const glm::vec2 dir_opt(-p_lines[i].direction.y, p_lines[i].direction.x);
            if (orca_linear_program_2(proj_lines.data(), proj_count, p_radius, dir_opt, true, r_result) < proj_count) {
                r_result = temp_result;
            }
            distance = det_2d(p_lines[i].direction, p_lines[i].point - r_result);
        }
    }
}

} // namespace

void build_flow_field_integration_and_vectors(
    const uint8_t *p_cost_grid,
    std::span<const int32_t> p_goal_cells,
    const FlowFieldGridDescPOD &p_desc,
    float *p_out_integration,
    glm::vec2 *p_out_flow_vectors
) {
    if (!p_cost_grid || !p_out_integration || !p_out_flow_vectors || p_desc.width <= 0 || p_desc.height <= 0) {
        return;
    }

    const int32_t w = p_desc.width;
    const int32_t h = p_desc.height;
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    constexpr float kInf = std::numeric_limits<float>::max();

    std::fill_n(p_out_integration, total, kInf);
    std::fill_n(p_out_flow_vectors, total, glm::vec2(0.0f));

    if (p_goal_cells.empty()) {
        return;
    }

    std::priority_queue<DijkstraNode, std::vector<DijkstraNode>, std::greater<DijkstraNode>> open_set;
    std::vector<uint8_t> is_goal(total, 0u);

    for (int32_t goal_idx : p_goal_cells) {
        if (goal_idx < 0 || static_cast<size_t>(goal_idx) >= total) {
            continue;
        }
        if (p_cost_grid[goal_idx] == FLOW_CELL_IMPASSABLE) {
            continue;
        }
        if (is_goal[goal_idx] == 0u) {
            is_goal[goal_idx] = 1u;
            p_out_integration[goal_idx] = 0.0f;
            open_set.push(DijkstraNode{0.0f, goal_idx});
        }
    }

    static constexpr int32_t kDx[8] = { 1, -1,  0,  0,  1,  1, -1, -1 };
    static constexpr int32_t kDy[8] = { 0,  0,  1, -1,  1, -1,  1, -1 };

    const float cell_size = std::max(1e-4f, p_desc.cell_size);
    const float diag_mul = std::max(1.0f, p_desc.diagonal_cost);

    while (!open_set.empty()) {
        const DijkstraNode cur = open_set.top();
        open_set.pop();

        if (cur.cost > p_out_integration[cur.cell]) {
            continue;
        }

        const int32_t cx = cur.cell % w;
        const int32_t cy = cur.cell / w;

        for (int32_t n = 0; n < 8; ++n) {
            const int32_t nx = cx + kDx[n];
            const int32_t ny = cy + kDy[n];
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                continue;
            }

            const int32_t n_idx = ny * w + nx;
            const uint8_t raw_cost = p_cost_grid[n_idx];
            if (raw_cost == FLOW_CELL_IMPASSABLE) {
                continue;
            }

            // Prevent diagonal corner cutting across impassable cardinal cells.
            if (n >= 4) {
                const int32_t card_x_idx = cy * w + nx;
                const int32_t card_y_idx = ny * w + cx;
                if (p_cost_grid[card_x_idx] == FLOW_CELL_IMPASSABLE ||
                    p_cost_grid[card_y_idx] == FLOW_CELL_IMPASSABLE) {
                    continue;
                }
            }

            const float step_mul = (n < 4) ? 1.0f : diag_mul;
            const float step_cost = static_cast<float>(std::max<uint8_t>(FLOW_CELL_MIN_COST, raw_cost)) * cell_size * step_mul;
            const float candidate = cur.cost + step_cost;

            if (candidate < p_out_integration[n_idx]) {
                p_out_integration[n_idx] = candidate;
                open_set.push(DijkstraNode{candidate, n_idx});
            }
        }
    }

    // Derive unit 2D flow vectors pointing toward lowest reachable integration neighbor.
    for (int32_t cy = 0; cy < h; ++cy) {
        for (int32_t cx = 0; cx < w; ++cx) {
            const int32_t idx = cy * w + cx;
            if (is_goal[idx] != 0u || p_cost_grid[idx] == FLOW_CELL_IMPASSABLE) {
                p_out_flow_vectors[idx] = glm::vec2(0.0f);
                continue;
            }
            const float self_val = p_out_integration[idx];
            if (self_val >= kInf * 0.5f) {
                p_out_flow_vectors[idx] = glm::vec2(0.0f);
                continue;
            }

            float best_val = self_val;
            int32_t best_dx = 0;
            int32_t best_dy = 0;

            for (int32_t n = 0; n < 8; ++n) {
                const int32_t nx = cx + kDx[n];
                const int32_t ny = cy + kDy[n];
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                    continue;
                }
                const int32_t n_idx = ny * w + nx;
                if (p_cost_grid[n_idx] == FLOW_CELL_IMPASSABLE) {
                    continue;
                }
                if (n >= 4) {
                    if (p_cost_grid[cy * w + nx] == FLOW_CELL_IMPASSABLE ||
                        p_cost_grid[ny * w + cx] == FLOW_CELL_IMPASSABLE) {
                        continue;
                    }
                }
                const float n_val = p_out_integration[n_idx];
                if (n_val < best_val) {
                    best_val = n_val;
                    best_dx = kDx[n];
                    best_dy = kDy[n];
                }
            }

            if (best_dx != 0 || best_dy != 0) {
                const glm::vec2 dir(static_cast<float>(best_dx), static_cast<float>(best_dy));
                p_out_flow_vectors[idx] = glm::normalize(dir);
            } else {
                p_out_flow_vectors[idx] = glm::vec2(0.0f);
            }
        }
    }
}

void sample_flow_field_range(
    const glm::vec3 *p_positions,
    const glm::vec2 *p_flow_vectors,
    const FlowFieldGridDescPOD &p_desc,
    float p_desired_speed,
    float p_blend_weight,
    glm::vec3 *p_inout_velocities,
    size_t p_start,
    size_t p_count
) noexcept {
    if (!p_positions || !p_flow_vectors || !p_inout_velocities || p_count == 0u) {
        return;
    }

    const float blend = std::clamp(p_blend_weight, 0.0f, 1.0f);
    const size_t end = p_start + p_count;
    for (size_t i = p_start; i < end; ++i) {
        const glm::vec3 flow_dir = sample_flow_field_bilinear(p_flow_vectors, p_desc, p_positions[i]);
        const glm::vec3 desired = flow_dir * p_desired_speed;
        p_inout_velocities[i] = glm::mix(p_inout_velocities[i], desired, blend);
    }
}

void stamp_influence_batch(
    float *p_grid,
    const InfluenceMapDescPOD &p_desc,
    std::span<const InfluenceStampPOD> p_stamps
) noexcept {
    if (!p_grid || p_desc.width <= 0 || p_desc.height <= 0 || p_stamps.empty()) {
        return;
    }

    const float cs = std::max(1e-4f, p_desc.cell_size);
    const float inv_cs = 1.0f / cs;

    for (const InfluenceStampPOD &stamp : p_stamps) {
        if (stamp.radius <= 1e-4f || stamp.magnitude == 0.0f) {
            continue;
        }
        const glm::vec2 center_2d = project_to_nav_plane(stamp.position - p_desc.origin, p_desc.space_mode);
        const int32_t min_x = std::max<int32_t>(0, static_cast<int32_t>(std::floor((center_2d.x - stamp.radius) * inv_cs)));
        const int32_t max_x = std::min<int32_t>(p_desc.width - 1, static_cast<int32_t>(std::floor((center_2d.x + stamp.radius) * inv_cs)));
        const int32_t min_y = std::max<int32_t>(0, static_cast<int32_t>(std::floor((center_2d.y - stamp.radius) * inv_cs)));
        const int32_t max_y = std::min<int32_t>(p_desc.height - 1, static_cast<int32_t>(std::floor((center_2d.y + stamp.radius) * inv_cs)));

        const float inv_r = 1.0f / stamp.radius;
        const float power = std::max(0.05f, stamp.falloff_power);

        for (int32_t y = min_y; y <= max_y; ++y) {
            const float cy_world = (static_cast<float>(y) + 0.5f) * cs;
            const float dy = cy_world - center_2d.y;
            float *row = p_grid + static_cast<size_t>(y) * static_cast<size_t>(p_desc.width);

            for (int32_t x = min_x; x <= max_x; ++x) {
                const float cx_world = (static_cast<float>(x) + 0.5f) * cs;
                const float dx = cx_world - center_2d.x;
                const float dist = std::sqrt(dx * dx + dy * dy);
                if (dist >= stamp.radius) {
                    continue;
                }
                const float t = 1.0f - (dist * inv_r);
                const float falloff = (power == 1.0f) ? t : std::pow(t, power);
                row[x] = std::clamp(row[x] + stamp.magnitude * falloff, p_desc.min_value, p_desc.max_value);
            }
        }
    }
}

void step_influence_map_diffusion_decay_range(
    const float *p_src_grid,
    float *p_dst_grid,
    const InfluenceMapDescPOD &p_desc,
    int32_t p_row_start,
    int32_t p_row_end
) noexcept {
    if (!p_src_grid || !p_dst_grid || p_desc.width <= 0 || p_desc.height <= 0) {
        return;
    }

    const int32_t w = p_desc.width;
    const int32_t h = p_desc.height;
    const int32_t r_start = std::clamp(p_row_start, 0, h);
    const int32_t r_end = std::clamp(p_row_end, r_start, h);
    if (r_start >= r_end) {
        return;
    }

    const float diff = std::clamp(p_desc.diffusion_rate, 0.0f, 1.0f);
    const float dt = std::max(0.0f, p_desc.dt);
    const float rate = std::max(0.0f, p_desc.decay_rate);
    const float exp_factor = std::exp(-rate * dt);
    const float lin_step = rate * dt;

    for (int32_t y = r_start; y < r_end; ++y) {
        const int32_t ym = std::max(0, y - 1);
        const int32_t yp = std::min(h - 1, y + 1);
        const float *row_c = p_src_grid + static_cast<size_t>(y) * static_cast<size_t>(w);
        const float *row_u = p_src_grid + static_cast<size_t>(ym) * static_cast<size_t>(w);
        const float *row_d = p_src_grid + static_cast<size_t>(yp) * static_cast<size_t>(w);
        float *dst = p_dst_grid + static_cast<size_t>(y) * static_cast<size_t>(w);

        for (int32_t x = 0; x < w; ++x) {
            const int32_t xm = std::max(0, x - 1);
            const int32_t xp = std::min(w - 1, x + 1);

            const float center = row_c[x];
            const float avg_neighbors = 0.25f * (row_c[xm] + row_c[xp] + row_u[x] + row_d[x]);
            float val = center + diff * (avg_neighbors - center);

            if (p_desc.decay_mode == InfluenceDecayMode::INFLUENCE_DECAY_EXPONENTIAL) {
                val *= exp_factor;
            } else {
                if (val > 0.0f) {
                    val = std::max(0.0f, val - lin_step);
                } else if (val < 0.0f) {
                    val = std::min(0.0f, val + lin_step);
                }
            }
            dst[x] = std::clamp(val, p_desc.min_value, p_desc.max_value);
        }
    }
}

void combine_influence_maps_range(
    const float *p_a,
    const float *p_b,
    float p_weight_a,
    float p_weight_b,
    float p_min_val,
    float p_max_val,
    float *p_out,
    size_t p_start,
    size_t p_count
) noexcept {
    if (!p_a || !p_b || !p_out || p_count == 0u) {
        return;
    }
    const size_t end = p_start + p_count;
    for (size_t i = p_start; i < end; ++i) {
        p_out[i] = std::clamp(p_a[i] * p_weight_a + p_b[i] * p_weight_b, p_min_val, p_max_val);
    }
}

void build_crowd_spatial_grid(
    const glm::vec3 *p_positions,
    uint32_t p_count,
    float p_cell_size,
    NavigationSpaceMode p_mode,
    CrowdSpatialGrid &r_grid
) {
    r_grid.cell_size = std::max(0.1f, p_cell_size);
    r_grid.inv_cell_size = 1.0f / r_grid.cell_size;
    r_grid.space_mode = p_mode;

    if (!p_positions || p_count == 0u) {
        std::fill(r_grid.cell_counts.begin(), r_grid.cell_counts.end(), 0u);
        std::fill(r_grid.cell_starts.begin(), r_grid.cell_starts.end(), 0u);
        r_grid.sorted_indices.clear();
        return;
    }

    uint32_t target_table = 256u;
    const uint32_t min_needed = p_count * 2u;
    while (target_table < min_needed && target_table < (1u << 20)) {
        target_table <<= 1u;
    }

    r_grid.table_size = target_table;
    r_grid.table_mask = target_table - 1u;
    r_grid.cell_counts.assign(target_table, 0u);
    r_grid.cell_starts.resize(target_table);
    r_grid.cell_cursors.resize(target_table);
    r_grid.sorted_indices.resize(p_count);

    for (uint32_t i = 0u; i < p_count; ++i) {
        const glm::vec2 p2 = project_to_nav_plane(p_positions[i], p_mode) * r_grid.inv_cell_size;
        const int32_t cx = static_cast<int32_t>(std::floor(p2.x));
        const int32_t cy = static_cast<int32_t>(std::floor(p2.y));
        const uint32_t h = hash_crowd_cell_2d(cx, cy, r_grid.table_mask);
        r_grid.cell_counts[h]++;
    }

    uint32_t running = 0u;
    for (uint32_t b = 0u; b < target_table; ++b) {
        r_grid.cell_starts[b] = running;
        r_grid.cell_cursors[b] = running;
        running += r_grid.cell_counts[b];
    }

    for (uint32_t i = 0u; i < p_count; ++i) {
        const glm::vec2 p2 = project_to_nav_plane(p_positions[i], p_mode) * r_grid.inv_cell_size;
        const int32_t cx = static_cast<int32_t>(std::floor(p2.x));
        const int32_t cy = static_cast<int32_t>(std::floor(p2.y));
        const uint32_t h = hash_crowd_cell_2d(cx, cy, r_grid.table_mask);
        r_grid.sorted_indices[r_grid.cell_cursors[h]++] = i;
    }
}

void step_crowd_steering_range(
    const glm::vec3 *p_positions,
    const glm::vec3 *p_velocities,
    const glm::vec3 *p_preferred_velocities,
    const float *p_radii,
    const float *p_max_speeds,
    const uint32_t *p_flags,
    uint32_t p_total_agents,
    const CrowdSpatialGrid &p_grid,
    const CrowdSteeringParamsPOD &p_params,
    const glm::vec2 *p_optional_flow_vectors,
    const FlowFieldGridDescPOD *p_optional_flow_desc,
    const float *p_optional_influence,
    const InfluenceMapDescPOD *p_optional_influence_desc,
    glm::vec3 *p_out_velocities,
    size_t p_start,
    size_t p_count
) noexcept {
    if (!p_positions || !p_velocities || !p_out_velocities || p_total_agents == 0u || p_count == 0u) {
        return;
    }

    const size_t safe_end = std::min<size_t>(p_start + p_count, static_cast<size_t>(p_total_agents));
    const float dt = std::max(1e-4f, p_params.dt);
    const float max_accel_delta = 24.0f * dt;
    const float neighbor_r = std::max(0.1f, p_params.neighbor_radius);
    const float neighbor_r_sq = neighbor_r * neighbor_r;
    const float sep_r = std::max(0.05f, p_params.separation_radius);
    const float sep_r_sq = sep_r * sep_r;
    const float inv_tau = 1.0f / std::max(0.05f, p_params.orca_time_horizon);
    const int32_t max_neighbors = std::clamp<int32_t>(p_params.max_neighbors, 1, static_cast<int32_t>(MAX_ORCA_LINES));
    const bool has_grid = (p_grid.table_size > 0u && !p_grid.cell_counts.empty() && !p_grid.sorted_indices.empty());

    std::array<OrcaLine2D, MAX_ORCA_LINES> orca_lines{};

    for (size_t idx = p_start; idx < safe_end; ++idx) {
        const uint32_t i = static_cast<uint32_t>(idx);
        const uint32_t flags_i = p_flags ? p_flags[i] : (NAV_AGENT_ACTIVE | NAV_AGENT_USE_AVOIDANCE);
        if ((flags_i & NAV_AGENT_ACTIVE) == 0u) {
            p_out_velocities[i] = glm::vec3(0.0f);
            continue;
        }

        const glm::vec3 pos_i3 = p_positions[i];
        const glm::vec3 vel_i3 = p_velocities[i];
        const glm::vec2 pos_i = project_to_nav_plane(pos_i3, p_params.space_mode);
        const glm::vec2 vel_i = project_to_nav_plane(vel_i3, p_params.space_mode);
        const float max_speed_i = p_max_speeds ? std::max(0.05f, p_max_speeds[i]) : 5.0f;
        const float radius_i = p_radii ? std::max(0.05f, p_radii[i]) : 0.5f;

        glm::vec2 pref_2d(0.0f);
        if (p_preferred_velocities) {
            pref_2d = project_to_nav_plane(p_preferred_velocities[i], p_params.space_mode);
        }

        if (p_optional_flow_vectors && p_optional_flow_desc &&
            p_params.flow_weight != 0.0f &&
            ((flags_i & NAV_AGENT_USE_FLOW_FIELD) != 0u || p_params.mode == CrowdSteeringMode::STEERING_FLOW_ONLY)) {
            const glm::vec3 flow3 = sample_flow_field_bilinear(p_optional_flow_vectors, *p_optional_flow_desc, pos_i3);
            pref_2d += project_to_nav_plane(flow3, p_params.space_mode) * (max_speed_i * p_params.flow_weight);
        }

        if (p_optional_influence && p_optional_influence_desc && p_params.influence_weight != 0.0f) {
            const glm::vec3 grad3 = sample_influence_gradient(p_optional_influence, *p_optional_influence_desc, pos_i3);
            pref_2d += project_to_nav_plane(grad3, p_params.space_mode) * p_params.influence_weight;
        }

        if (p_params.mode == CrowdSteeringMode::STEERING_FLOW_ONLY ||
            (flags_i & NAV_AGENT_USE_AVOIDANCE) == 0u ||
            !has_grid) {
            const glm::vec2 desired = clamp_vec2_length(pref_2d, max_speed_i);
            const glm::vec2 delta = clamp_vec2_length(desired - vel_i, max_accel_delta);
            const glm::vec2 next_2d = clamp_vec2_length(vel_i + delta, max_speed_i);
            const float ortho_v = (p_params.space_mode == NavigationSpaceMode::NAV_SPACE_2D_XY) ? vel_i3.z : vel_i3.y;
            p_out_velocities[i] = unproject_from_nav_plane(next_2d, p_params.space_mode, ortho_v);
            continue;
        }

        // Gather neighbors via 3x3 spatial hash cells.
        const glm::vec2 grid_f = pos_i * p_grid.inv_cell_size;
        const int32_t base_cx = static_cast<int32_t>(std::floor(grid_f.x));
        const int32_t base_cy = static_cast<int32_t>(std::floor(grid_f.y));

        glm::vec2 sep_accum(0.0f);
        glm::vec2 align_accum(0.0f);
        glm::vec2 coh_accum(0.0f);
        int32_t align_count = 0;
        size_t orca_count = 0u;

        const bool want_boids = (p_params.mode == CrowdSteeringMode::STEERING_BOIDS ||
                                 p_params.mode == CrowdSteeringMode::STEERING_HYBRID_BOIDS_ORCA);
        const bool want_orca = (p_params.mode == CrowdSteeringMode::STEERING_ORCA ||
                                p_params.mode == CrowdSteeringMode::STEERING_HYBRID_BOIDS_ORCA);

        for (int32_t dy = -1; dy <= 1; ++dy) {
            for (int32_t dx = -1; dx <= 1; ++dx) {
                const uint32_t bucket = hash_crowd_cell_2d(base_cx + dx, base_cy + dy, p_grid.table_mask);
                const uint32_t start = p_grid.cell_starts[bucket];
                const uint32_t count = p_grid.cell_counts[bucket];

                for (uint32_t k = 0u; k < count; ++k) {
                    const uint32_t j = p_grid.sorted_indices[start + k];
                    if (j == i) {
                        continue;
                    }

                    const uint32_t flags_j = p_flags ? p_flags[j] : NAV_AGENT_ACTIVE;
                    if ((flags_j & NAV_AGENT_ACTIVE) == 0u) {
                        continue;
                    }

                    const glm::vec2 pos_j = project_to_nav_plane(p_positions[j], p_params.space_mode);
                    const glm::vec2 rel_pos = pos_j - pos_i;
                    const float dist_sq = glm::dot(rel_pos, rel_pos);
                    if (dist_sq > neighbor_r_sq) {
                        continue;
                    }

                    const glm::vec2 vel_j = project_to_nav_plane(p_velocities[j], p_params.space_mode);
                    const float radius_j = p_radii ? std::max(0.05f, p_radii[j]) : 0.5f;

                    if (want_boids && align_count < max_neighbors) {
                        align_accum += vel_j;
                        coh_accum += pos_j;
                        ++align_count;

                        const float min_sep = std::max(sep_r, radius_i + radius_j);
                        if (dist_sq < min_sep * min_sep && dist_sq > 1e-8f) {
                            const float dist = std::sqrt(dist_sq);
                            const float push = (min_sep - dist) / min_sep;
                            sep_accum -= (rel_pos / dist) * push;
                        } else if (dist_sq <= 1e-8f) {
                            sep_accum += glm::vec2(1.0f, 0.0f);
                        }
                    }

                    if (want_orca && orca_count < static_cast<size_t>(max_neighbors)) {
                        const glm::vec2 rel_vel = vel_i - vel_j;
                        const float combined_r = radius_i + radius_j;
                        const float combined_r_sq = combined_r * combined_r;

                        OrcaLine2D line{};
                        glm::vec2 u(0.0f);

                        if (dist_sq > combined_r_sq) {
                            const glm::vec2 w = rel_vel - inv_tau * rel_pos;
                            const float w_len_sq = glm::dot(w, w);
                            const float dot_w = glm::dot(w, rel_pos);

                            if (dot_w < 0.0f && (dot_w * dot_w) > combined_r_sq * w_len_sq) {
                                const float w_len = std::sqrt(std::max(1e-10f, w_len_sq));
                                const glm::vec2 unit_w = w / w_len;
                                line.direction = glm::vec2(unit_w.y, -unit_w.x);
                                u = (combined_r * inv_tau - w_len) * unit_w;
                            } else {
                                const float leg = std::sqrt(std::max(0.0f, dist_sq - combined_r_sq));
                                if (det_2d(rel_pos, w) > 0.0f) {
                                    line.direction = glm::vec2(
                                        rel_pos.x * leg - rel_pos.y * combined_r,
                                        rel_pos.x * combined_r + rel_pos.y * leg
                                    ) / dist_sq;
                                } else {
                                    line.direction = -glm::vec2(
                                        rel_pos.x * leg + rel_pos.y * combined_r,
                                        -rel_pos.x * combined_r + rel_pos.y * leg
                                    ) / dist_sq;
                                }
                                const float dot_rel = glm::dot(rel_vel, line.direction);
                                u = dot_rel * line.direction - rel_vel;
                            }
                        } else {
                            const float inv_dt = 1.0f / dt;
                            const glm::vec2 w = rel_vel - inv_dt * rel_pos;
                            const float w_len = std::sqrt(glm::dot(w, w));
                            const glm::vec2 unit_w = (w_len > 1e-6f) ? (w / w_len) : glm::vec2(1.0f, 0.0f);
                            line.direction = glm::vec2(unit_w.y, -unit_w.x);
                            u = (combined_r * inv_dt - w_len) * unit_w;
                        }

                        line.point = vel_i + 0.5f * u;
                        orca_lines[orca_count++] = line;
                    }
                }
            }
        }

        glm::vec2 desired_pref = pref_2d;
        if (want_boids && align_count > 0) {
            const float inv_n = 1.0f / static_cast<float>(align_count);
            const glm::vec2 avg_vel = align_accum * inv_n;
            const glm::vec2 center = coh_accum * inv_n;
            const glm::vec2 coh_dir = center - pos_i;
            desired_pref += sep_accum * (max_speed_i * p_params.separation_weight)
                         + (avg_vel - vel_i) * p_params.alignment_weight
                         + clamp_vec2_length(coh_dir, max_speed_i) * p_params.cohesion_weight;
        }
        desired_pref = clamp_vec2_length(desired_pref, max_speed_i);

        glm::vec2 solved_2d = desired_pref;
        if (want_orca && orca_count > 0u) {
            const size_t fail_line = orca_linear_program_2(
                orca_lines.data(), orca_count, max_speed_i, desired_pref, false, solved_2d
            );
            if (fail_line < orca_count) {
                orca_linear_program_3(orca_lines.data(), orca_count, fail_line, max_speed_i, solved_2d);
            }
        }

        const glm::vec2 accel_delta = clamp_vec2_length(solved_2d - vel_i, max_accel_delta);
        const glm::vec2 final_2d = clamp_vec2_length(vel_i + accel_delta, max_speed_i);
        const float ortho_v = (p_params.space_mode == NavigationSpaceMode::NAV_SPACE_2D_XY) ? vel_i3.z : vel_i3.y;
        p_out_velocities[i] = unproject_from_nav_plane(final_2d, p_params.space_mode, ortho_v);
    }
}

void integrate_nav_agents_range(
    glm::vec3 *p_positions,
    const glm::vec3 *p_velocities,
    float p_dt,
    size_t p_start,
    size_t p_count
) noexcept {
    if (!p_positions || !p_velocities || p_count == 0u) {
        return;
    }
    const size_t end = p_start + p_count;
    for (size_t i = p_start; i < end; ++i) {
        p_positions[i] += p_velocities[i] * p_dt;
    }
}

} // namespace ideam::core::navigation
