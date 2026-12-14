#include "godot/navigation/navigation_sim_bridge.h"

#include "core/navigation/navigation_task_helpers.h"

#include <godot_cpp/classes/navigation_server2d.hpp>
#include <godot_cpp/classes/navigation_server3d.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

namespace ideam::godot_ext {

namespace nav_detail = ideam::core::navigation::detail;

void NavigationSimBridge::_bind_methods() {
    BIND_CONSTANT(NAV_SPACE_3D_XZ);
    BIND_CONSTANT(NAV_SPACE_2D_XY);
    BIND_CONSTANT(NAV_SPACE_3D_FULL);

    BIND_CONSTANT(STEERING_BOIDS);
    BIND_CONSTANT(STEERING_ORCA);
    BIND_CONSTANT(STEERING_HYBRID_BOIDS_ORCA);
    BIND_CONSTANT(STEERING_FLOW_ONLY);

    BIND_CONSTANT(INFLUENCE_DECAY_EXPONENTIAL);
    BIND_CONSTANT(INFLUENCE_DECAY_LINEAR);

    BIND_CONSTANT(NAV_SYNC_PULL_FROM_SERVER);
    BIND_CONSTANT(NAV_SYNC_PUSH_TO_SERVER);

    godot::ClassDB::bind_method(godot::D_METHOD("set_parallel_execution", "enabled"), &NavigationSimBridge::set_parallel_execution);
    godot::ClassDB::bind_method(godot::D_METHOD("get_parallel_execution"), &NavigationSimBridge::get_parallel_execution);
    godot::ClassDB::bind_method(godot::D_METHOD("set_parallel_min_batch_size", "min_batch"), &NavigationSimBridge::set_parallel_min_batch_size);
    godot::ClassDB::bind_method(godot::D_METHOD("get_parallel_min_batch_size"), &NavigationSimBridge::get_parallel_min_batch_size);

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "parallel_execution"), "set_parallel_execution", "get_parallel_execution");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "parallel_min_batch_size", godot::PROPERTY_HINT_RANGE, "8,4096,1"), "set_parallel_min_batch_size", "get_parallel_min_batch_size");

    godot::ClassDB::bind_method(
        godot::D_METHOD("batch_query_paths_3d", "map_rid", "starts", "targets", "optimize", "navigation_layers"),
        &NavigationSimBridge::batch_query_paths_3d,
        DEFVAL(true),
        DEFVAL(1)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("batch_query_paths_2d", "map_rid", "starts", "targets", "optimize", "navigation_layers"),
        &NavigationSimBridge::batch_query_paths_2d,
        DEFVAL(true),
        DEFVAL(1)
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("batch_snap_to_navmesh_3d", "map_rid", "positions"),
        &NavigationSimBridge::batch_snap_to_navmesh_3d
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD("sync_agents_with_nav_server_3d", "agent_rids", "positions", "velocities", "direction", "map_rid"),
        &NavigationSimBridge::sync_agents_with_nav_server_3d,
        DEFVAL(NAV_SYNC_PUSH_TO_SERVER),
        DEFVAL(godot::RID())
    );
    godot::ClassDB::bind_method(
        godot::D_METHOD(
            "step_crowd_steering_batch",
            "positions",
            "velocities",
            "preferred_velocities",
            "radii",
            "max_speeds",
            "dt",
            "steering_mode",
            "space_mode",
            "neighbor_radius",
            "separation_radius",
            "separation_weight",
            "alignment_weight",
            "cohesion_weight",
            "orca_time_horizon",
            "flow_field",
            "flow_weight",
            "influence_map",
            "influence_weight"
        ),
        &NavigationSimBridge::step_crowd_steering_batch,
        DEFVAL(STEERING_HYBRID_BOIDS_ORCA),
        DEFVAL(NAV_SPACE_3D_XZ),
        DEFVAL(4.0f),
        DEFVAL(1.25f),
        DEFVAL(1.5f),
        DEFVAL(0.6f),
        DEFVAL(0.4f),
        DEFVAL(2.0f),
        DEFVAL(godot::Ref<NavigationFlowFieldResource>()),
        DEFVAL(1.0f),
        DEFVAL(godot::Ref<NavigationInfluenceMapResource>()),
        DEFVAL(0.0f)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("get_last_batch_telemetry"), &NavigationSimBridge::get_last_batch_telemetry);
    godot::ClassDB::bind_method(godot::D_METHOD("_dispatch_worker_chunk", "chunk_index"), &NavigationSimBridge::_dispatch_worker_chunk);
}

void NavigationSimBridge::set_parallel_min_batch_size(int p_min_batch) {
    parallel_min_batch_size_ = std::max(8, p_min_batch);
}

void NavigationSimBridge::_dispatch_worker_chunk(int32_t p_chunk_index) {
    if (p_chunk_index < 0 || worker_state_.op == WorkerOp::NONE) {
        return;
    }
    const int64_t start = static_cast<int64_t>(p_chunk_index) * static_cast<int64_t>(worker_state_.chunk_size);
    if (start >= worker_state_.total_count) {
        return;
    }
    const int64_t count = std::min<int64_t>(worker_state_.chunk_size, worker_state_.total_count - start);

    switch (worker_state_.op) {
        case WorkerOp::PATHS_3D: {
            auto *ns3 = godot::NavigationServer3D::get_singleton();
            if (!ns3 || !worker_state_.paths_3d_out) {
                return;
            }
            for (int64_t i = start; i < start + count; ++i) {
                (*worker_state_.paths_3d_out)[static_cast<size_t>(i)] = ns3->map_get_path(
                    worker_state_.map_rid,
                    worker_state_.starts_3d[i],
                    worker_state_.targets_3d[i],
                    worker_state_.optimize_path,
                    worker_state_.navigation_layers
                );
            }
            break;
        }
        case WorkerOp::PATHS_2D: {
            auto *ns2 = godot::NavigationServer2D::get_singleton();
            if (!ns2 || !worker_state_.paths_2d_out) {
                return;
            }
            for (int64_t i = start; i < start + count; ++i) {
                (*worker_state_.paths_2d_out)[static_cast<size_t>(i)] = ns2->map_get_path(
                    worker_state_.map_rid,
                    worker_state_.starts_2d[i],
                    worker_state_.targets_2d[i],
                    worker_state_.optimize_path,
                    worker_state_.navigation_layers
                );
            }
            break;
        }
        case WorkerOp::SNAP_3D: {
            auto *ns3 = godot::NavigationServer3D::get_singleton();
            if (!ns3 || !worker_state_.snap_3d_out) {
                return;
            }
            for (int64_t i = start; i < start + count; ++i) {
                worker_state_.snap_3d_out[i] = ns3->map_get_closest_point(
                    worker_state_.map_rid, worker_state_.starts_3d[i]
                );
            }
            break;
        }
        case WorkerOp::CROWD_STEER: {
            if (!worker_state_.spatial_grid || !worker_state_.out_vel || !worker_state_.out_pos) {
                return;
            }
            core::navigation::step_crowd_steering_range(
                worker_state_.pos,
                worker_state_.vel,
                worker_state_.pref_vel,
                worker_state_.radii,
                worker_state_.max_speeds,
                nullptr,
                static_cast<uint32_t>(worker_state_.total_count),
                *worker_state_.spatial_grid,
                worker_state_.steering_params,
                worker_state_.flow_vectors,
                worker_state_.flow_desc,
                worker_state_.influence_values,
                worker_state_.influence_desc,
                worker_state_.out_vel,
                static_cast<size_t>(start),
                static_cast<size_t>(count)
            );
            core::navigation::integrate_nav_agents_range(
                worker_state_.out_pos,
                worker_state_.out_vel,
                worker_state_.steering_params.dt,
                static_cast<size_t>(start),
                static_cast<size_t>(count)
            );
            break;
        }
        default:
            break;
    }
}

godot::Dictionary NavigationSimBridge::batch_query_paths_3d(
    const godot::RID &p_map_rid,
    const godot::PackedVector3Array &p_starts,
    const godot::PackedVector3Array &p_targets,
    bool p_optimize,
    int64_t p_navigation_layers
) {
    const auto t0 = std::chrono::steady_clock::now();
    const int64_t n = std::min(p_starts.size(), p_targets.size());
    godot::Dictionary out;
    godot::PackedVector3Array flat_waypoints;
    godot::PackedInt32Array offsets;
    godot::PackedInt32Array counts;
    godot::PackedVector3Array next_dirs;
    godot::PackedFloat32Array lengths;

    auto *ns3 = godot::NavigationServer3D::get_singleton();
    if (!ns3 || !p_map_rid.is_valid() || n <= 0) {
        out["waypoints"]       = flat_waypoints;
        out["offsets"]         = offsets;
        out["counts"]          = counts;
        out["next_directions"] = next_dirs;
        out["lengths"]         = lengths;
        out["used_worker_pool"] = false;
        return out;
    }

    std::vector<godot::PackedVector3Array> per_agent_paths(static_cast<size_t>(n));
    bool used_pool = false;
    int32_t chunks = 1;

    godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
    if (parallel_execution_ && n >= parallel_min_batch_size_ && pool && pool->get_caller_task_id() == -1) {
        const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
        const int32_t chunk_sz = std::max<int32_t>(8, static_cast<int32_t>((n + (hw * 2) - 1) / (hw * 2)));
        chunks = static_cast<int32_t>((n + chunk_sz - 1) / chunk_sz);
        if (chunks > 1) {
            worker_state_.op                = WorkerOp::PATHS_3D;
            worker_state_.chunk_size        = chunk_sz;
            worker_state_.total_count       = n;
            worker_state_.map_rid           = p_map_rid;
            worker_state_.optimize_path     = p_optimize;
            worker_state_.navigation_layers = static_cast<uint32_t>(p_navigation_layers);
            worker_state_.starts_3d         = p_starts.ptr();
            worker_state_.targets_3d        = p_targets.ptr();
            worker_state_.paths_3d_out      = &per_agent_paths;

            const int64_t gid = pool->add_group_task(
                godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamNavPaths3D"
            );
            pool->wait_for_group_task_completion(gid);
            worker_state_.op = WorkerOp::NONE;
            used_pool = true;
        }
    }

    if (!used_pool) {
        for (int64_t i = 0; i < n; ++i) {
            per_agent_paths[static_cast<size_t>(i)] = ns3->map_get_path(
                p_map_rid, p_starts[i], p_targets[i], p_optimize, static_cast<uint32_t>(p_navigation_layers)
            );
        }
    }

    offsets.resize(n);
    counts.resize(n);
    next_dirs.resize(n);
    lengths.resize(n);

    int64_t total_wp = 0;
    for (int64_t i = 0; i < n; ++i) {
        total_wp += per_agent_paths[static_cast<size_t>(i)].size();
    }
    flat_waypoints.resize(total_wp);

    int32_t cursor = 0;
    godot::Vector3 *wp_dst = flat_waypoints.ptrw();
    int32_t *off_w = offsets.ptrw();
    int32_t *cnt_w = counts.ptrw();
    godot::Vector3 *dir_w = next_dirs.ptrw();
    float *len_w = lengths.ptrw();

    for (int64_t i = 0; i < n; ++i) {
        const auto &path = per_agent_paths[static_cast<size_t>(i)];
        const int32_t cnt = static_cast<int32_t>(path.size());
        off_w[i] = cursor;
        cnt_w[i] = cnt;

        float total_len = 0.0f;
        godot::Vector3 dir;
        if (cnt > 0) {
            std::memcpy(wp_dst + cursor, path.ptr(), static_cast<size_t>(cnt) * sizeof(godot::Vector3));
            for (int32_t k = 1; k < cnt; ++k) {
                total_len += path[k - 1].distance_to(path[k]);
            }
            const godot::Vector3 &start_pt = p_starts[i];
            for (int32_t k = 0; k < cnt; ++k) {
                const godot::Vector3 delta = path[k] - start_pt;
                if (delta.length_squared() > 1e-4f) {
                    dir = delta.normalized();
                    break;
                }
            }
        }
        dir_w[i] = dir;
        len_w[i] = total_len;
        cursor += cnt;
    }

    const auto t1 = std::chrono::steady_clock::now();
    last_batch_ms_         = std::chrono::duration<double, std::milli>(t1 - t0).count();
    last_element_count_    = n;
    last_chunk_count_      = chunks;
    last_used_worker_pool_ = used_pool;

    out["waypoints"]        = flat_waypoints;
    out["offsets"]          = offsets;
    out["counts"]           = counts;
    out["next_directions"]  = next_dirs;
    out["lengths"]          = lengths;
    out["used_worker_pool"] = used_pool;
    return out;
}

godot::Dictionary NavigationSimBridge::batch_query_paths_2d(
    const godot::RID &p_map_rid,
    const godot::PackedVector2Array &p_starts,
    const godot::PackedVector2Array &p_targets,
    bool p_optimize,
    int64_t p_navigation_layers
) {
    const auto t0 = std::chrono::steady_clock::now();
    const int64_t n = std::min(p_starts.size(), p_targets.size());
    godot::Dictionary out;
    godot::PackedVector2Array flat_waypoints;
    godot::PackedInt32Array offsets;
    godot::PackedInt32Array counts;
    godot::PackedVector2Array next_dirs;
    godot::PackedFloat32Array lengths;

    auto *ns2 = godot::NavigationServer2D::get_singleton();
    if (!ns2 || !p_map_rid.is_valid() || n <= 0) {
        out["waypoints"]        = flat_waypoints;
        out["offsets"]          = offsets;
        out["counts"]           = counts;
        out["next_directions"]  = next_dirs;
        out["lengths"]          = lengths;
        out["used_worker_pool"] = false;
        return out;
    }

    std::vector<godot::PackedVector2Array> per_agent_paths(static_cast<size_t>(n));
    bool used_pool = false;
    int32_t chunks = 1;

    godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
    if (parallel_execution_ && n >= parallel_min_batch_size_ && pool && pool->get_caller_task_id() == -1) {
        const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
        const int32_t chunk_sz = std::max<int32_t>(8, static_cast<int32_t>((n + (hw * 2) - 1) / (hw * 2)));
        chunks = static_cast<int32_t>((n + chunk_sz - 1) / chunk_sz);
        if (chunks > 1) {
            worker_state_.op                = WorkerOp::PATHS_2D;
            worker_state_.chunk_size        = chunk_sz;
            worker_state_.total_count       = n;
            worker_state_.map_rid           = p_map_rid;
            worker_state_.optimize_path     = p_optimize;
            worker_state_.navigation_layers = static_cast<uint32_t>(p_navigation_layers);
            worker_state_.starts_2d         = p_starts.ptr();
            worker_state_.targets_2d        = p_targets.ptr();
            worker_state_.paths_2d_out      = &per_agent_paths;

            const int64_t gid = pool->add_group_task(
                godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamNavPaths2D"
            );
            pool->wait_for_group_task_completion(gid);
            worker_state_.op = WorkerOp::NONE;
            used_pool = true;
        }
    }

    if (!used_pool) {
        for (int64_t i = 0; i < n; ++i) {
            per_agent_paths[static_cast<size_t>(i)] = ns2->map_get_path(
                p_map_rid, p_starts[i], p_targets[i], p_optimize, static_cast<uint32_t>(p_navigation_layers)
            );
        }
    }

    offsets.resize(n);
    counts.resize(n);
    next_dirs.resize(n);
    lengths.resize(n);

    int64_t total_wp = 0;
    for (int64_t i = 0; i < n; ++i) {
        total_wp += per_agent_paths[static_cast<size_t>(i)].size();
    }
    flat_waypoints.resize(total_wp);

    int32_t cursor = 0;
    godot::Vector2 *wp_dst = flat_waypoints.ptrw();
    int32_t *off_w = offsets.ptrw();
    int32_t *cnt_w = counts.ptrw();
    godot::Vector2 *dir_w = next_dirs.ptrw();
    float *len_w = lengths.ptrw();

    for (int64_t i = 0; i < n; ++i) {
        const auto &path = per_agent_paths[static_cast<size_t>(i)];
        const int32_t cnt = static_cast<int32_t>(path.size());
        off_w[i] = cursor;
        cnt_w[i] = cnt;

        float total_len = 0.0f;
        godot::Vector2 dir;
        if (cnt > 0) {
            std::memcpy(wp_dst + cursor, path.ptr(), static_cast<size_t>(cnt) * sizeof(godot::Vector2));
            for (int32_t k = 1; k < cnt; ++k) {
                total_len += path[k - 1].distance_to(path[k]);
            }
            const godot::Vector2 &start_pt = p_starts[i];
            for (int32_t k = 0; k < cnt; ++k) {
                const godot::Vector2 delta = path[k] - start_pt;
                if (delta.length_squared() > 1e-4f) {
                    dir = delta.normalized();
                    break;
                }
            }
        }
        dir_w[i] = dir;
        len_w[i] = total_len;
        cursor += cnt;
    }

    const auto t1 = std::chrono::steady_clock::now();
    last_batch_ms_         = std::chrono::duration<double, std::milli>(t1 - t0).count();
    last_element_count_    = n;
    last_chunk_count_      = chunks;
    last_used_worker_pool_ = used_pool;

    out["waypoints"]        = flat_waypoints;
    out["offsets"]          = offsets;
    out["counts"]           = counts;
    out["next_directions"]  = next_dirs;
    out["lengths"]          = lengths;
    out["used_worker_pool"] = used_pool;
    return out;
}

godot::PackedVector3Array NavigationSimBridge::batch_snap_to_navmesh_3d(
    const godot::RID &p_map_rid,
    const godot::PackedVector3Array &p_positions
) {
    const auto t0 = std::chrono::steady_clock::now();
    godot::PackedVector3Array out = p_positions;
    const int64_t n = out.size();
    auto *ns3 = godot::NavigationServer3D::get_singleton();
    if (!ns3 || !p_map_rid.is_valid() || n <= 0) {
        return out;
    }

    bool used_pool = false;
    int32_t chunks = 1;
    godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
    if (parallel_execution_ && n >= parallel_min_batch_size_ && pool && pool->get_caller_task_id() == -1) {
        const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
        const int32_t chunk_sz = std::max<int32_t>(8, static_cast<int32_t>((n + (hw * 2) - 1) / (hw * 2)));
        chunks = static_cast<int32_t>((n + chunk_sz - 1) / chunk_sz);
        if (chunks > 1) {
            worker_state_.op          = WorkerOp::SNAP_3D;
            worker_state_.chunk_size  = chunk_sz;
            worker_state_.total_count = n;
            worker_state_.map_rid     = p_map_rid;
            worker_state_.starts_3d   = p_positions.ptr();
            worker_state_.snap_3d_out = out.ptrw();

            const int64_t gid = pool->add_group_task(
                godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamNavSnap3D"
            );
            pool->wait_for_group_task_completion(gid);
            worker_state_.op = WorkerOp::NONE;
            used_pool = true;
        }
    }

    if (!used_pool) {
        godot::Vector3 *dst = out.ptrw();
        for (int64_t i = 0; i < n; ++i) {
            dst[i] = ns3->map_get_closest_point(p_map_rid, p_positions[i]);
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    last_batch_ms_         = std::chrono::duration<double, std::milli>(t1 - t0).count();
    last_element_count_    = n;
    last_chunk_count_      = chunks;
    last_used_worker_pool_ = used_pool;
    return out;
}

godot::Dictionary NavigationSimBridge::sync_agents_with_nav_server_3d(
    const godot::TypedArray<godot::RID> &p_agent_rids,
    const godot::PackedVector3Array &p_positions,
    const godot::PackedVector3Array &p_velocities,
    int64_t p_direction,
    const godot::RID &p_map_rid
) {
    godot::Dictionary out;
    auto *ns3 = godot::NavigationServer3D::get_singleton();
    if (!ns3) {
        out["synced_count"] = 0;
        out["positions"]    = p_positions;
        out["velocities"]   = p_velocities;
        return out;
    }

    if (p_direction == NAV_SYNC_PULL_FROM_SERVER) {
        godot::PackedVector3Array snapped = p_map_rid.is_valid()
            ? batch_snap_to_navmesh_3d(p_map_rid, p_positions)
            : p_positions;
        out["synced_count"] = snapped.size();
        out["positions"]    = snapped;
        out["velocities"]   = p_velocities;
        return out;
    }

    const int64_t n = std::min({p_agent_rids.size(), p_positions.size(), p_velocities.size()});
    int64_t synced = 0;
    for (int64_t i = 0; i < n; ++i) {
        const godot::RID agent_rid = p_agent_rids[i];
        if (!agent_rid.is_valid()) {
            continue;
        }
        ns3->agent_set_position(agent_rid, p_positions[i]);
        ns3->agent_set_velocity(agent_rid, p_velocities[i]);
        ++synced;
    }

    out["synced_count"] = synced;
    out["positions"]    = p_positions;
    out["velocities"]   = p_velocities;
    return out;
}

godot::Dictionary NavigationSimBridge::step_crowd_steering_batch(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedVector3Array &p_velocities,
    const godot::PackedVector3Array &p_preferred_velocities,
    const godot::PackedFloat32Array &p_radii,
    const godot::PackedFloat32Array &p_max_speeds,
    float p_dt,
    int64_t p_steering_mode,
    int64_t p_space_mode,
    float p_neighbor_radius,
    float p_separation_radius,
    float p_separation_weight,
    float p_alignment_weight,
    float p_cohesion_weight,
    float p_orca_time_horizon,
    const godot::Ref<NavigationFlowFieldResource> &p_flow_field,
    float p_flow_weight,
    const godot::Ref<NavigationInfluenceMapResource> &p_influence_map,
    float p_influence_weight
) {
    const auto t0 = std::chrono::steady_clock::now();
    const int64_t n = std::min(p_positions.size(), p_velocities.size());
    godot::PackedVector3Array out_positions = p_positions;
    godot::PackedVector3Array out_velocities;
    out_velocities.resize(n);

    godot::Dictionary out;
    if (n <= 0) {
        out["positions"]        = out_positions;
        out["velocities"]       = out_velocities;
        out["used_worker_pool"] = false;
        return out;
    }

    static_assert(sizeof(godot::Vector3) == sizeof(glm::vec3), "Vector3 and glm::vec3 must both be 12 bytes.");

    const auto *pos_ptr  = reinterpret_cast<const glm::vec3 *>(p_positions.ptr());
    const auto *vel_ptr  = reinterpret_cast<const glm::vec3 *>(p_velocities.ptr());
    const auto *pref_ptr = (p_preferred_velocities.size() >= n)
        ? reinterpret_cast<const glm::vec3 *>(p_preferred_velocities.ptr())
        : nullptr;
    const float *rad_ptr = (p_radii.size() >= n) ? p_radii.ptr() : nullptr;
    const float *spd_ptr = (p_max_speeds.size() >= n) ? p_max_speeds.ptr() : nullptr;

    core::CrowdSteeringParamsPOD params{};
    params.neighbor_radius   = std::max(0.1f, p_neighbor_radius);
    params.separation_radius = std::max(0.05f, p_separation_radius);
    params.separation_weight = p_separation_weight;
    params.alignment_weight  = p_alignment_weight;
    params.cohesion_weight   = p_cohesion_weight;
    params.flow_weight       = p_flow_weight;
    params.influence_weight  = p_influence_weight;
    params.orca_time_horizon = std::max(0.05f, p_orca_time_horizon);
    params.dt                = std::max(1e-4f, p_dt);
    params.mode              = static_cast<core::CrowdSteeringMode>(std::clamp<int64_t>(p_steering_mode, 0, 3));
    params.space_mode        = static_cast<core::NavigationSpaceMode>(std::clamp<int64_t>(p_space_mode, 0, 2));

    core::navigation::CrowdSpatialGrid spatial_grid;
    core::navigation::build_crowd_spatial_grid(
        pos_ptr, static_cast<uint32_t>(n), params.neighbor_radius, params.space_mode, spatial_grid
    );

    const glm::vec2 *flow_vecs = nullptr;
    const core::FlowFieldGridDescPOD *flow_desc = nullptr;
    if (p_flow_field.is_valid() && !p_flow_field->get_flow_vector_span().empty()) {
        flow_vecs = p_flow_field->get_flow_vector_span().data();
        flow_desc = &p_flow_field->get_desc();
    }

    const float *inf_vals = nullptr;
    const core::InfluenceMapDescPOD *inf_desc = nullptr;
    if (p_influence_map.is_valid() && !p_influence_map->get_values_span().empty()) {
        inf_vals = p_influence_map->get_values_span().data();
        inf_desc = &p_influence_map->get_desc();
    }

    auto *out_pos_ptr = reinterpret_cast<glm::vec3 *>(out_positions.ptrw());
    auto *out_vel_ptr = reinterpret_cast<glm::vec3 *>(out_velocities.ptrw());

    bool used_pool = false;
    int32_t chunks = 1;
    godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
    if (parallel_execution_ && n >= parallel_min_batch_size_ && pool && pool->get_caller_task_id() == -1) {
        const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
        const int32_t chunk_sz = std::max<int32_t>(32, static_cast<int32_t>((n + (hw * 2) - 1) / (hw * 2)));
        chunks = static_cast<int32_t>((n + chunk_sz - 1) / chunk_sz);
        if (chunks > 1) {
            worker_state_.op               = WorkerOp::CROWD_STEER;
            worker_state_.chunk_size       = chunk_sz;
            worker_state_.total_count      = n;
            worker_state_.pos              = pos_ptr;
            worker_state_.vel              = vel_ptr;
            worker_state_.pref_vel         = pref_ptr;
            worker_state_.radii            = rad_ptr;
            worker_state_.max_speeds       = spd_ptr;
            worker_state_.spatial_grid     = &spatial_grid;
            worker_state_.steering_params  = params;
            worker_state_.flow_vectors     = flow_vecs;
            worker_state_.flow_desc        = flow_desc;
            worker_state_.influence_values = inf_vals;
            worker_state_.influence_desc   = inf_desc;
            worker_state_.out_pos          = out_pos_ptr;
            worker_state_.out_vel          = out_vel_ptr;

            const int64_t gid = pool->add_group_task(
                godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamCrowdSteering"
            );
            pool->wait_for_group_task_completion(gid);
            worker_state_.op = WorkerOp::NONE;
            used_pool = true;
        }
    }

    if (!used_pool) {
        core::navigation::step_crowd_steering_range(
            pos_ptr,
            vel_ptr,
            pref_ptr,
            rad_ptr,
            spd_ptr,
            nullptr,
            static_cast<uint32_t>(n),
            spatial_grid,
            params,
            flow_vecs,
            flow_desc,
            inf_vals,
            inf_desc,
            out_vel_ptr,
            0u,
            static_cast<size_t>(n)
        );
        core::navigation::integrate_nav_agents_range(
            out_pos_ptr, out_vel_ptr, params.dt, 0u, static_cast<size_t>(n)
        );
    }

    const auto t1 = std::chrono::steady_clock::now();
    last_batch_ms_         = std::chrono::duration<double, std::milli>(t1 - t0).count();
    last_element_count_    = n;
    last_chunk_count_      = chunks;
    last_used_worker_pool_ = used_pool;

    out["positions"]        = out_positions;
    out["velocities"]       = out_velocities;
    out["used_worker_pool"] = used_pool;
    return out;
}

godot::Dictionary NavigationSimBridge::get_last_batch_telemetry() const {
    godot::Dictionary d;
    d["duration_ms"]      = last_batch_ms_;
    d["element_count"]    = last_element_count_;
    d["chunk_count"]      = last_chunk_count_;
    d["used_worker_pool"] = last_used_worker_pool_;
    return d;
}

} // namespace ideam::godot_ext
