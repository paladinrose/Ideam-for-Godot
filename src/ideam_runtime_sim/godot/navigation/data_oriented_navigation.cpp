#include "godot/navigation/data_oriented_navigation.h"

#include "core/navigation/navigation_task_helpers.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/navigation_server3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <chrono>
#include <thread>

namespace ideam::godot_ext {

namespace nav_detail = ideam::core::navigation::detail;

void DataOrientedNavigation::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("set_memory_manager_resource", "resource"), &DataOrientedNavigation::set_memory_manager_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("get_memory_manager_resource"), &DataOrientedNavigation::get_memory_manager_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("set_task_graph_resource", "resource"), &DataOrientedNavigation::set_task_graph_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("get_task_graph_resource"), &DataOrientedNavigation::get_task_graph_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("set_flow_field", "flow_field"), &DataOrientedNavigation::set_flow_field);
    godot::ClassDB::bind_method(godot::D_METHOD("get_flow_field"), &DataOrientedNavigation::get_flow_field);
    godot::ClassDB::bind_method(godot::D_METHOD("set_influence_map", "influence_map"), &DataOrientedNavigation::set_influence_map);
    godot::ClassDB::bind_method(godot::D_METHOD("get_influence_map"), &DataOrientedNavigation::get_influence_map);
    godot::ClassDB::bind_method(godot::D_METHOD("set_navigation_map_rid", "map_rid"), &DataOrientedNavigation::set_navigation_map_rid);
    godot::ClassDB::bind_method(godot::D_METHOD("get_navigation_map_rid"), &DataOrientedNavigation::get_navigation_map_rid);
    godot::ClassDB::bind_method(godot::D_METHOD("set_max_agents", "max_agents"), &DataOrientedNavigation::set_max_agents);
    godot::ClassDB::bind_method(godot::D_METHOD("get_max_agents"), &DataOrientedNavigation::get_max_agents);
    godot::ClassDB::bind_method(godot::D_METHOD("set_steering_mode", "mode"), &DataOrientedNavigation::set_steering_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_steering_mode"), &DataOrientedNavigation::get_steering_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_space_mode", "mode"), &DataOrientedNavigation::set_space_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("get_space_mode"), &DataOrientedNavigation::get_space_mode);
    godot::ClassDB::bind_method(godot::D_METHOD("set_neighbor_radius", "radius"), &DataOrientedNavigation::set_neighbor_radius);
    godot::ClassDB::bind_method(godot::D_METHOD("get_neighbor_radius"), &DataOrientedNavigation::get_neighbor_radius);
    godot::ClassDB::bind_method(godot::D_METHOD("set_separation_radius", "radius"), &DataOrientedNavigation::set_separation_radius);
    godot::ClassDB::bind_method(godot::D_METHOD("get_separation_radius"), &DataOrientedNavigation::get_separation_radius);
    godot::ClassDB::bind_method(godot::D_METHOD("set_separation_weight", "weight"), &DataOrientedNavigation::set_separation_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("get_separation_weight"), &DataOrientedNavigation::get_separation_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("set_alignment_weight", "weight"), &DataOrientedNavigation::set_alignment_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("get_alignment_weight"), &DataOrientedNavigation::get_alignment_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("set_cohesion_weight", "weight"), &DataOrientedNavigation::set_cohesion_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("get_cohesion_weight"), &DataOrientedNavigation::get_cohesion_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("set_flow_weight", "weight"), &DataOrientedNavigation::set_flow_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("get_flow_weight"), &DataOrientedNavigation::get_flow_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("set_influence_weight", "weight"), &DataOrientedNavigation::set_influence_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("get_influence_weight"), &DataOrientedNavigation::get_influence_weight);
    godot::ClassDB::bind_method(godot::D_METHOD("set_orca_time_horizon", "horizon"), &DataOrientedNavigation::set_orca_time_horizon);
    godot::ClassDB::bind_method(godot::D_METHOD("get_orca_time_horizon"), &DataOrientedNavigation::get_orca_time_horizon);
    godot::ClassDB::bind_method(godot::D_METHOD("set_auto_step_physics", "enabled"), &DataOrientedNavigation::set_auto_step_physics);
    godot::ClassDB::bind_method(godot::D_METHOD("get_auto_step_physics"), &DataOrientedNavigation::get_auto_step_physics);
    godot::ClassDB::bind_method(godot::D_METHOD("set_parallel_execution", "enabled"), &DataOrientedNavigation::set_parallel_execution);
    godot::ClassDB::bind_method(godot::D_METHOD("get_parallel_execution"), &DataOrientedNavigation::get_parallel_execution);
    godot::ClassDB::bind_method(godot::D_METHOD("set_parallel_min_batch_size", "min_batch"), &DataOrientedNavigation::set_parallel_min_batch_size);
    godot::ClassDB::bind_method(godot::D_METHOD("get_parallel_min_batch_size"), &DataOrientedNavigation::get_parallel_min_batch_size);

    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "memory_manager_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "MemoryManagerResource"), "set_memory_manager_resource", "get_memory_manager_resource");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "task_graph_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "TaskGraphResource"), "set_task_graph_resource", "get_task_graph_resource");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "flow_field", godot::PROPERTY_HINT_RESOURCE_TYPE, "NavigationFlowFieldResource"), "set_flow_field", "get_flow_field");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::OBJECT, "influence_map", godot::PROPERTY_HINT_RESOURCE_TYPE, "NavigationInfluenceMapResource"), "set_influence_map", "get_influence_map");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::RID, "navigation_map_rid"), "set_navigation_map_rid", "get_navigation_map_rid");

    ADD_GROUP("Crowd & Steering", "");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "max_agents", godot::PROPERTY_HINT_RANGE, "16,262144,1"), "set_max_agents", "get_max_agents");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "steering_mode", godot::PROPERTY_HINT_ENUM, "Boids,ORCA,Hybrid Boids+ORCA,Flow Only"), "set_steering_mode", "get_steering_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "space_mode", godot::PROPERTY_HINT_ENUM, "3D XZ Plane,2D XY Plane,3D Full"), "set_space_mode", "get_space_mode");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "neighbor_radius", godot::PROPERTY_HINT_RANGE, "0.1,50.0,0.05"), "set_neighbor_radius", "get_neighbor_radius");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "separation_radius", godot::PROPERTY_HINT_RANGE, "0.05,25.0,0.05"), "set_separation_radius", "get_separation_radius");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "separation_weight"), "set_separation_weight", "get_separation_weight");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "alignment_weight"), "set_alignment_weight", "get_alignment_weight");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "cohesion_weight"), "set_cohesion_weight", "get_cohesion_weight");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "flow_weight"), "set_flow_weight", "get_flow_weight");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "influence_weight"), "set_influence_weight", "get_influence_weight");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::FLOAT, "orca_time_horizon", godot::PROPERTY_HINT_RANGE, "0.05,10.0,0.05"), "set_orca_time_horizon", "get_orca_time_horizon");

    ADD_GROUP("Execution", "");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "auto_step_physics"), "set_auto_step_physics", "get_auto_step_physics");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::BOOL, "parallel_execution"), "set_parallel_execution", "get_parallel_execution");
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "parallel_min_batch_size", godot::PROPERTY_HINT_RANGE, "8,4096,1"), "set_parallel_min_batch_size", "get_parallel_min_batch_size");

    godot::ClassDB::bind_method(godot::D_METHOD("initialize_navigation"), &DataOrientedNavigation::initialize_navigation);
    godot::ClassDB::bind_method(godot::D_METHOD("resolve_default_navigation_map"), &DataOrientedNavigation::resolve_default_navigation_map);
    godot::ClassDB::bind_method(
        godot::D_METHOD("register_agent", "pos", "vel", "radius", "max_speed", "navigation_layers"),
        &DataOrientedNavigation::register_agent,
        DEFVAL(godot::Vector3()),
        DEFVAL(0.5f),
        DEFVAL(5.0f),
        DEFVAL(1)
    );
    godot::ClassDB::bind_method(godot::D_METHOD("unregister_agent", "slot"), &DataOrientedNavigation::unregister_agent);
    godot::ClassDB::bind_method(godot::D_METHOD("clear_agents"), &DataOrientedNavigation::clear_agents);
    godot::ClassDB::bind_method(godot::D_METHOD("set_agent_goal", "slot", "goal"), &DataOrientedNavigation::set_agent_goal);
    godot::ClassDB::bind_method(godot::D_METHOD("set_agent_preferred_velocity", "slot", "pref_vel"), &DataOrientedNavigation::set_agent_preferred_velocity);
    godot::ClassDB::bind_method(godot::D_METHOD("set_agent_position", "slot", "pos"), &DataOrientedNavigation::set_agent_position);
    godot::ClassDB::bind_method(godot::D_METHOD("get_agent_position", "slot"), &DataOrientedNavigation::get_agent_position);
    godot::ClassDB::bind_method(godot::D_METHOD("get_agent_velocity", "slot"), &DataOrientedNavigation::get_agent_velocity);
    godot::ClassDB::bind_method(godot::D_METHOD("get_active_agent_count"), &DataOrientedNavigation::get_active_agent_count);
    godot::ClassDB::bind_method(godot::D_METHOD("get_all_agent_positions"), &DataOrientedNavigation::get_all_agent_positions);
    godot::ClassDB::bind_method(godot::D_METHOD("get_all_agent_velocities"), &DataOrientedNavigation::get_all_agent_velocities);
    godot::ClassDB::bind_method(godot::D_METHOD("refresh_dirty_paths", "optimize"), &DataOrientedNavigation::refresh_dirty_paths, DEFVAL(true));
    godot::ClassDB::bind_method(godot::D_METHOD("step_navigation", "dt"), &DataOrientedNavigation::step_navigation);
    godot::ClassDB::bind_method(godot::D_METHOD("get_buffer_manifest"), &DataOrientedNavigation::get_buffer_manifest);
    godot::ClassDB::bind_method(godot::D_METHOD("get_last_tick_telemetry"), &DataOrientedNavigation::get_last_tick_telemetry);
    godot::ClassDB::bind_method(godot::D_METHOD("_dispatch_worker_chunk", "chunk_index"), &DataOrientedNavigation::_dispatch_worker_chunk);

    ADD_SIGNAL(godot::MethodInfo(
        "navigation_stepped",
        godot::PropertyInfo(godot::Variant::FLOAT, "delta"),
        godot::PropertyInfo(godot::Variant::INT, "active_agents"),
        godot::PropertyInfo(godot::Variant::BOOL, "used_worker_pool")
    ));
    ADD_SIGNAL(godot::MethodInfo(
        "paths_refreshed",
        godot::PropertyInfo(godot::Variant::INT, "path_count")
    ));
}

void DataOrientedNavigation::_ready() {
    if (godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    initialize_navigation();
    set_physics_process(auto_step_physics_);
}

void DataOrientedNavigation::_physics_process(double p_delta) {
    if (!auto_step_physics_ || godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    step_navigation(static_cast<float>(p_delta));
}

void DataOrientedNavigation::set_memory_manager_resource(const godot::Ref<MemoryManagerResource> &p_mem) {
    memory_manager_resource_ = p_mem;
}

void DataOrientedNavigation::set_task_graph_resource(const godot::Ref<TaskGraphResource> &p_graph) {
    task_graph_resource_ = p_graph;
}

void DataOrientedNavigation::set_flow_field(const godot::Ref<NavigationFlowFieldResource> &p_flow) {
    flow_field_ = p_flow;
}

void DataOrientedNavigation::set_influence_map(const godot::Ref<NavigationInfluenceMapResource> &p_inf) {
    influence_map_ = p_inf;
}

void DataOrientedNavigation::set_max_agents(int p_max) {
    max_agents_ = std::max(16, p_max);
}

void DataOrientedNavigation::set_steering_mode(int p_mode) {
    steering_mode_ = std::clamp(p_mode, 0, 3);
}

void DataOrientedNavigation::set_space_mode(int p_mode) {
    space_mode_ = std::clamp(p_mode, 0, 2);
}

void DataOrientedNavigation::set_neighbor_radius(float p_radius) {
    neighbor_radius_ = std::max(0.1f, p_radius);
}

void DataOrientedNavigation::set_separation_radius(float p_radius) {
    separation_radius_ = std::max(0.05f, p_radius);
}

void DataOrientedNavigation::set_orca_time_horizon(float p_horizon) {
    orca_time_horizon_ = std::max(0.05f, p_horizon);
}

void DataOrientedNavigation::set_auto_step_physics(bool p_enabled) {
    auto_step_physics_ = p_enabled;
    if (is_inside_tree() && !godot::Engine::get_singleton()->is_editor_hint()) {
        set_physics_process(auto_step_physics_);
    }
}

void DataOrientedNavigation::set_parallel_min_batch_size(int p_min_batch) {
    parallel_min_batch_size_ = std::max(8, p_min_batch);
}

core::CrowdSteeringParamsPOD DataOrientedNavigation::_build_steering_params(float p_dt) const noexcept {
    core::CrowdSteeringParamsPOD params{};
    params.neighbor_radius   = neighbor_radius_;
    params.separation_radius = separation_radius_;
    params.separation_weight = separation_weight_;
    params.alignment_weight  = alignment_weight_;
    params.cohesion_weight   = cohesion_weight_;
    params.flow_weight       = flow_weight_;
    params.influence_weight  = influence_weight_;
    params.orca_time_horizon = orca_time_horizon_;
    params.dt                = std::max(1e-4f, p_dt);
    params.mode              = static_cast<core::CrowdSteeringMode>(steering_mode_);
    params.space_mode        = static_cast<core::NavigationSpaceMode>(space_mode_);
    return params;
}

bool DataOrientedNavigation::initialize_navigation() {
    std::shared_ptr<core::MemoryManagerDOD> shared_mem;
    if (memory_manager_resource_.is_valid()) {
        shared_mem = memory_manager_resource_->get_backend();
        if (!shared_mem) {
            memory_manager_resource_->initialize_backend();
            shared_mem = memory_manager_resource_->get_backend();
        }
    }

    core::NavigationBufferCapacities caps{};
    caps.max_agents = static_cast<uint32_t>(max_agents_);

    if (!nav_dod_) {
        nav_dod_ = std::make_unique<core::NavigationDOD>(shared_mem, caps);
    } else {
        nav_dod_->initialize_buffers(caps);
    }
    return nav_dod_->get_buffer_manifest().is_initialized();
}

godot::RID DataOrientedNavigation::resolve_default_navigation_map() {
    if (navigation_map_rid_.is_valid()) {
        return navigation_map_rid_;
    }
    if (godot::Viewport *vp = get_viewport()) {
        godot::Ref<godot::World3D> w3 = vp->find_world_3d();
        if (w3.is_valid()) {
            navigation_map_rid_ = w3->get_navigation_map();
        }
    }
    return navigation_map_rid_;
}

int DataOrientedNavigation::register_agent(
    const godot::Vector3 &p_pos,
    const godot::Vector3 &p_vel,
    float p_radius,
    float p_max_speed,
    int64_t p_navigation_layers
) {
    if (!nav_dod_ && !initialize_navigation()) {
        return -1;
    }
    core::NavAgentStatePOD state{};
    state.position          = nav_detail::to_glm_vec3(p_pos);
    state.velocity          = nav_detail::to_glm_vec3(p_vel);
    state.radius            = std::max(0.05f, p_radius);
    state.max_speed         = std::max(0.05f, p_max_speed);
    state.navigation_layers = static_cast<uint32_t>(p_navigation_layers);
    state.flags             = core::NAV_AGENT_ACTIVE | core::NAV_AGENT_USE_AVOIDANCE;
    if (flow_field_.is_valid()) {
        state.flags |= core::NAV_AGENT_USE_FLOW_FIELD;
    }

    const uint32_t slot = nav_dod_->allocate_agent(state);
    return (slot == core::INVALID_ID) ? -1 : static_cast<int>(slot);
}

bool DataOrientedNavigation::unregister_agent(int p_slot) {
    if (!nav_dod_ || p_slot < 0) {
        return false;
    }
    return nav_dod_->free_agent(static_cast<uint32_t>(p_slot));
}

void DataOrientedNavigation::clear_agents() {
    if (nav_dod_) {
        nav_dod_->reset_agents();
    }
}

void DataOrientedNavigation::set_agent_goal(int p_slot, const godot::Vector3 &p_goal) {
    if (!nav_dod_ || p_slot < 0 || !nav_dod_->is_agent_valid(static_cast<uint32_t>(p_slot))) {
        return;
    }
    const uint32_t slot = static_cast<uint32_t>(p_slot);
    if (glm::vec3 *goals = nav_dod_->get_goals_ptr()) {
        goals[slot] = nav_detail::to_glm_vec3(p_goal);
    }
    if (uint32_t *flags = nav_dod_->get_flags_ptr()) {
        flags[slot] |= core::NAV_AGENT_PATH_DIRTY;
        flags[slot] &= ~core::NAV_AGENT_ARRIVED;
    }
}

void DataOrientedNavigation::set_agent_preferred_velocity(int p_slot, const godot::Vector3 &p_pref_vel) {
    if (!nav_dod_ || p_slot < 0 || !nav_dod_->is_agent_valid(static_cast<uint32_t>(p_slot))) {
        return;
    }
    if (glm::vec3 *pref = nav_dod_->get_preferred_velocities_ptr()) {
        pref[static_cast<uint32_t>(p_slot)] = nav_detail::to_glm_vec3(p_pref_vel);
    }
}

void DataOrientedNavigation::set_agent_position(int p_slot, const godot::Vector3 &p_pos) {
    if (!nav_dod_ || p_slot < 0 || !nav_dod_->is_agent_valid(static_cast<uint32_t>(p_slot))) {
        return;
    }
    if (glm::vec3 *pos = nav_dod_->get_positions_ptr()) {
        pos[static_cast<uint32_t>(p_slot)] = nav_detail::to_glm_vec3(p_pos);
    }
}

godot::Vector3 DataOrientedNavigation::get_agent_position(int p_slot) const {
    if (!nav_dod_ || p_slot < 0 || !nav_dod_->is_agent_valid(static_cast<uint32_t>(p_slot))) {
        return godot::Vector3();
    }
    const glm::vec3 *pos = nav_dod_->get_positions_ptr();
    return pos ? nav_detail::to_gd_vec3(pos[static_cast<uint32_t>(p_slot)]) : godot::Vector3();
}

godot::Vector3 DataOrientedNavigation::get_agent_velocity(int p_slot) const {
    if (!nav_dod_ || p_slot < 0 || !nav_dod_->is_agent_valid(static_cast<uint32_t>(p_slot))) {
        return godot::Vector3();
    }
    const glm::vec3 *vel = nav_dod_->get_velocities_ptr();
    return vel ? nav_detail::to_gd_vec3(vel[static_cast<uint32_t>(p_slot)]) : godot::Vector3();
}

int DataOrientedNavigation::get_active_agent_count() const {
    return nav_dod_ ? static_cast<int>(nav_dod_->get_active_agent_count()) : 0;
}

godot::PackedVector3Array DataOrientedNavigation::get_all_agent_positions() const {
    godot::PackedVector3Array out;
    if (!nav_dod_) {
        return out;
    }
    const uint32_t hwm = nav_dod_->get_agent_high_water_mark();
    const glm::vec3 *pos = nav_dod_->get_positions_ptr();
    if (hwm == 0u || !pos) {
        return out;
    }
    out.resize(static_cast<int64_t>(hwm));
    godot::Vector3 *dst = out.ptrw();
    for (uint32_t i = 0u; i < hwm; ++i) {
        dst[i] = nav_detail::to_gd_vec3(pos[i]);
    }
    return out;
}

godot::PackedVector3Array DataOrientedNavigation::get_all_agent_velocities() const {
    godot::PackedVector3Array out;
    if (!nav_dod_) {
        return out;
    }
    const uint32_t hwm = nav_dod_->get_agent_high_water_mark();
    const glm::vec3 *vel = nav_dod_->get_velocities_ptr();
    if (hwm == 0u || !vel) {
        return out;
    }
    out.resize(static_cast<int64_t>(hwm));
    godot::Vector3 *dst = out.ptrw();
    for (uint32_t i = 0u; i < hwm; ++i) {
        dst[i] = nav_detail::to_gd_vec3(vel[i]);
    }
    return out;
}

void DataOrientedNavigation::_dispatch_worker_chunk(int32_t p_chunk_index) {
    if (!nav_dod_ || p_chunk_index < 0 || worker_state_.phase == WorkerPhase::NONE) {
        return;
    }
    const uint32_t start = static_cast<uint32_t>(p_chunk_index) * static_cast<uint32_t>(worker_state_.chunk_size);

    switch (worker_state_.phase) {
        case WorkerPhase::STEER_CHUNK: {
            if (start >= worker_state_.high_water_mark) {
                return;
            }
            const size_t count = std::min<size_t>(
                static_cast<size_t>(worker_state_.chunk_size),
                static_cast<size_t>(worker_state_.high_water_mark - start)
            );
            nav_dod_->step_crowd_steering_chunk(
                start,
                count,
                worker_state_.params,
                worker_state_.flow_vectors,
                worker_state_.flow_desc,
                worker_state_.influence_values,
                worker_state_.influence_desc
            );
            break;
        }
        case WorkerPhase::INTEGRATE_CHUNK: {
            if (start >= worker_state_.high_water_mark) {
                return;
            }
            const size_t count = std::min<size_t>(
                static_cast<size_t>(worker_state_.chunk_size),
                static_cast<size_t>(worker_state_.high_water_mark - start)
            );
            nav_dod_->integrate_agents_chunk(start, count, worker_state_.dt);
            break;
        }
        case WorkerPhase::PATH_REFRESH_CHUNK: {
            auto *ns3 = godot::NavigationServer3D::get_singleton();
            if (!ns3 || !worker_state_.dirty_slots || !worker_state_.dirty_paths_out) {
                return;
            }
            const size_t total = worker_state_.dirty_slots->size();
            if (start >= total) {
                return;
            }
            const size_t end = std::min<size_t>(total, static_cast<size_t>(start) + static_cast<size_t>(worker_state_.chunk_size));
            const glm::vec3 *positions = nav_dod_->get_positions_ptr();
            const glm::vec3 *goals     = nav_dod_->get_goals_ptr();
            const uint32_t *layers     = nav_dod_->get_layers_ptr();
            if (!positions || !goals) {
                return;
            }
            for (size_t i = start; i < end; ++i) {
                const uint32_t slot = (*worker_state_.dirty_slots)[i];
                const uint32_t mask = layers ? layers[slot] : 1u;
                (*worker_state_.dirty_paths_out)[i] = ns3->map_get_path(
                    worker_state_.map_rid,
                    nav_detail::to_gd_vec3(positions[slot]),
                    nav_detail::to_gd_vec3(goals[slot]),
                    worker_state_.optimize_path,
                    mask
                );
            }
            break;
        }
        default:
            break;
    }
}

int DataOrientedNavigation::refresh_dirty_paths(bool p_optimize) {
    if (!nav_dod_) {
        return 0;
    }
    const godot::RID map_rid = resolve_default_navigation_map();
    auto *ns3 = godot::NavigationServer3D::get_singleton();
    if (!map_rid.is_valid() || !ns3) {
        return 0;
    }

    const uint32_t hwm   = nav_dod_->get_agent_high_water_mark();
    uint32_t *flags      = nav_dod_->get_flags_ptr();
    const glm::vec3 *pos = nav_dod_->get_positions_ptr();
    const glm::vec3 *goals = nav_dod_->get_goals_ptr();
    glm::vec3 *prefs     = nav_dod_->get_preferred_velocities_ptr();
    const float *speeds  = nav_dod_->get_max_speeds_ptr();
    const uint32_t *layers = nav_dod_->get_layers_ptr();
    if (!flags || !pos || !goals || !prefs) {
        return 0;
    }

    std::vector<uint32_t> dirty_slots;
    for (uint32_t i = 0u; i < hwm; ++i) {
        if ((flags[i] & core::NAV_AGENT_ACTIVE) != 0u &&
            (flags[i] & core::NAV_AGENT_PATH_DIRTY) != 0u) {
            dirty_slots.push_back(i);
        }
    }
    if (dirty_slots.empty()) {
        return 0;
    }

    const size_t total = dirty_slots.size();
    std::vector<godot::PackedVector3Array> paths(total);

    godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
    bool used_pool = false;
    if (parallel_execution_ &&
        static_cast<int>(total) >= parallel_min_batch_size_ &&
        pool &&
        pool->get_caller_task_id() == -1) {
        const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
        const int32_t chunk_sz = std::max<int32_t>(8, static_cast<int32_t>((total + (hw * 2) - 1) / (hw * 2)));
        const int32_t chunks = static_cast<int32_t>((total + chunk_sz - 1) / chunk_sz);
        if (chunks > 1) {
            worker_state_.phase           = WorkerPhase::PATH_REFRESH_CHUNK;
            worker_state_.chunk_size      = chunk_sz;
            worker_state_.map_rid         = map_rid;
            worker_state_.optimize_path   = p_optimize;
            worker_state_.dirty_slots     = &dirty_slots;
            worker_state_.dirty_paths_out = &paths;
            const int64_t gid = pool->add_group_task(
                godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamNavRefreshPaths"
            );
            pool->wait_for_group_task_completion(gid);
            worker_state_.phase = WorkerPhase::NONE;
            used_pool = true;
        }
    }

    if (!used_pool) {
        for (size_t i = 0; i < total; ++i) {
            const uint32_t slot = dirty_slots[i];
            const uint32_t mask = layers ? layers[slot] : 1u;
            paths[i] = ns3->map_get_path(
                map_rid,
                nav_detail::to_gd_vec3(pos[slot]),
                nav_detail::to_gd_vec3(goals[slot]),
                p_optimize,
                mask
            );
        }
    }

    for (size_t i = 0; i < total; ++i) {
        const uint32_t slot = dirty_slots[i];
        const auto &path = paths[i];
        const float max_spd = speeds ? speeds[slot] : 5.0f;
        glm::vec3 desired(0.0f);
        for (int64_t wp = 0; wp < path.size(); ++wp) {
            const glm::vec3 wp_glm = nav_detail::to_glm_vec3(path[wp]);
            const glm::vec3 delta = wp_glm - pos[slot];
            const float len_sq = glm::dot(delta, delta);
            if (len_sq > 0.04f) {
                desired = (delta / std::sqrt(len_sq)) * max_spd;
                break;
            }
        }
        prefs[slot] = desired;
        flags[slot] &= ~core::NAV_AGENT_PATH_DIRTY;
    }

    emit_signal("paths_refreshed", static_cast<int>(total));
    return static_cast<int>(total);
}

void DataOrientedNavigation::step_navigation(float p_dt) {
    if (!nav_dod_ && !initialize_navigation()) {
        return;
    }
    const auto t0 = std::chrono::steady_clock::now();

    if (influence_map_.is_valid()) {
        influence_map_->step_diffusion_decay(p_dt);
    }

    const uint32_t hwm = nav_dod_->get_agent_high_water_mark();
    const core::CrowdSteeringParamsPOD params = _build_steering_params(p_dt);
    nav_dod_->set_steering_params(params);

    bool used_pool = false;
    int32_t chunks = 1;

    if (hwm > 0u) {
        nav_dod_->rebuild_crowd_spatial_grid();

        const glm::vec2 *flow_vecs = nullptr;
        const core::FlowFieldGridDescPOD *flow_desc = nullptr;
        if (flow_field_.is_valid() && !flow_field_->get_flow_vector_span().empty()) {
            flow_vecs = flow_field_->get_flow_vector_span().data();
            flow_desc = &flow_field_->get_desc();
        }

        const float *inf_vals = nullptr;
        const core::InfluenceMapDescPOD *inf_desc = nullptr;
        if (influence_map_.is_valid() && !influence_map_->get_values_span().empty()) {
            inf_vals = influence_map_->get_values_span().data();
            inf_desc = &influence_map_->get_desc();
        }

        godot::WorkerThreadPool *pool = godot::WorkerThreadPool::get_singleton();
        if (parallel_execution_ &&
            static_cast<int>(hwm) >= parallel_min_batch_size_ &&
            pool &&
            pool->get_caller_task_id() == -1) {
            const int32_t hw = std::max<int32_t>(2, static_cast<int32_t>(std::thread::hardware_concurrency()));
            const int32_t chunk_sz = std::max<int32_t>(32, static_cast<int32_t>((hwm + (hw * 2) - 1) / (hw * 2)));
            chunks = static_cast<int32_t>((hwm + chunk_sz - 1) / chunk_sz);
            if (chunks > 1) {
                worker_state_.chunk_size       = chunk_sz;
                worker_state_.high_water_mark  = hwm;
                worker_state_.dt               = params.dt;
                worker_state_.params           = params;
                worker_state_.flow_vectors     = flow_vecs;
                worker_state_.flow_desc        = flow_desc;
                worker_state_.influence_values = inf_vals;
                worker_state_.influence_desc   = inf_desc;

                worker_state_.phase = WorkerPhase::STEER_CHUNK;
                const int64_t steer_gid = pool->add_group_task(
                    godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamNavSteer"
                );
                pool->wait_for_group_task_completion(steer_gid);

                worker_state_.phase = WorkerPhase::INTEGRATE_CHUNK;
                const int64_t integ_gid = pool->add_group_task(
                    godot::Callable(this, "_dispatch_worker_chunk"), chunks, -1, true, "IdeamNavIntegrate"
                );
                pool->wait_for_group_task_completion(integ_gid);

                worker_state_.phase = WorkerPhase::NONE;
                used_pool = true;
            }
        }

        if (!used_pool) {
            nav_dod_->step_crowd_steering_chunk(
                0u, hwm, params, flow_vecs, flow_desc, inf_vals, inf_desc
            );
            nav_dod_->commit_velocity_outputs_and_integrate(params.dt);
        }
    }

    const auto t1 = std::chrono::steady_clock::now();
    last_tick_ms_          = std::chrono::duration<double, std::milli>(t1 - t0).count();
    last_active_agents_    = static_cast<int64_t>(nav_dod_->get_active_agent_count());
    last_chunk_count_      = chunks;
    last_used_worker_pool_ = used_pool;

    emit_signal("navigation_stepped", p_dt, static_cast<int>(last_active_agents_), used_pool);
}

godot::Dictionary DataOrientedNavigation::get_buffer_manifest() const {
    godot::Dictionary d;
    if (nav_dod_) {
        nav_dod_->populate_task_buffer_dictionary(d, true);
    }
    return d;
}

godot::Dictionary DataOrientedNavigation::get_last_tick_telemetry() const {
    godot::Dictionary d;
    d["duration_ms"]      = last_tick_ms_;
    d["active_agents"]    = last_active_agents_;
    d["chunk_count"]      = last_chunk_count_;
    d["used_worker_pool"] = last_used_worker_pool_;
    return d;
}

} // namespace ideam::godot_ext
