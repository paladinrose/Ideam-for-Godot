#include "godot/navigation/navigation_dod.h"

#include "core/tasks/task_graph_dod.h"

#include <algorithm>
#include <cstring>

namespace ideam::core {

namespace {

constexpr size_t DEFAULT_NAV_MASTER_BLOCK_BYTES    = 16ULL * 1024ULL * 1024ULL; // 16 MB
constexpr size_t DEFAULT_NAV_TRANSIENT_BLOCK_BYTES = 2ULL * 1024ULL * 1024ULL;  // 2 MB

template <typename T>
uint32_t alloc_nav_column(
    MemoryManagerDOD &r_mgr,
    uint32_t p_max_elements,
    BufferLayoutType p_layout = BufferLayoutType::FLAT
) {
    const size_t count = std::max<size_t>(1u, p_max_elements);
    const size_t bytes = count * sizeof(T);
    const uint32_t id = r_mgr.create_shadowed_buffer(p_layout, bytes, static_cast<int64_t>(count), SelectionMode::RANGE);
    if (MemoryBufferPOD *buf = r_mgr.get_buffer(id)) {
        buf->element_stride = sizeof(T);
        buf->current_count  = 0;
        buf->used_bytes     = 0;
        if (buf->master_block_ptr) {
            std::memset(buf->master_block_ptr + buf->memory_offset, 0, bytes);
        }
    }
    return id;
}

} // namespace

// ============================================================================
// NavSlotAllocator
// ============================================================================

void NavSlotAllocator::initialize(uint32_t p_capacity) {
    capacity_ = p_capacity;
    free_list_.clear();
    active_bitmap_.assign(p_capacity, 0u);
    high_water_mark_ = 0u;
    active_count_    = 0u;
}

void NavSlotAllocator::clear() noexcept {
    free_list_.clear();
    std::fill(active_bitmap_.begin(), active_bitmap_.end(), 0u);
    high_water_mark_ = 0u;
    active_count_    = 0u;
}

uint32_t NavSlotAllocator::allocate() {
    if (!free_list_.empty()) {
        const uint32_t slot = free_list_.back();
        free_list_.pop_back();
        active_bitmap_[slot] = 1u;
        ++active_count_;
        return slot;
    }
    if (high_water_mark_ < capacity_) {
        const uint32_t slot = high_water_mark_++;
        active_bitmap_[slot] = 1u;
        ++active_count_;
        return slot;
    }
    return INVALID_ID;
}

bool NavSlotAllocator::release(uint32_t p_slot) noexcept {
    if (p_slot >= high_water_mark_ || p_slot >= active_bitmap_.size() || active_bitmap_[p_slot] == 0u) {
        return false;
    }
    active_bitmap_[p_slot] = 0u;
    free_list_.push_back(p_slot);
    if (active_count_ > 0u) {
        --active_count_;
    }
    return true;
}

// ============================================================================
// NavigationDOD
// ============================================================================

NavigationDOD::NavigationDOD(
    std::shared_ptr<MemoryManagerDOD> p_memory_manager,
    const NavigationBufferCapacities &p_capacities
)
    : memory_manager_(std::move(p_memory_manager)),
      capacities_(p_capacities) {
    if (!memory_manager_) {
        memory_manager_ = std::make_shared<MemoryManagerDOD>(
            DEFAULT_NAV_MASTER_BLOCK_BYTES,
            DEFAULT_NAV_TRANSIENT_BLOCK_BYTES
        );
    }
    default_task_graph_ = std::make_shared<TaskGraphDOD>(memory_manager_.get());
    default_task_graph_->configure_command_arenas(64u * 1024u, 64u * 1024u);
    initialize_buffers(capacities_);
}

void NavigationDOD::_sync_buffer_count(uint32_t p_buffer_id, uint32_t p_count) noexcept {
    if (!memory_manager_ || p_buffer_id == INVALID_ID) {
        return;
    }
    if (MemoryBufferPOD *buf = memory_manager_->get_buffer(p_buffer_id)) {
        const int64_t clamped = std::min<int64_t>(static_cast<int64_t>(p_count), buf->max_elements);
        buf->current_count = clamped;
        buf->used_bytes    = static_cast<size_t>(clamped) * buf->element_stride;
    }
}

bool NavigationDOD::initialize_buffers(const NavigationBufferCapacities &p_capacities) {
    capacities_ = p_capacities;
    if (!memory_manager_) {
        memory_manager_ = std::make_shared<MemoryManagerDOD>(
            DEFAULT_NAV_MASTER_BLOCK_BYTES,
            DEFAULT_NAV_TRANSIENT_BLOCK_BYTES
        );
    }

    agent_allocator_.initialize(capacities_.max_agents);
    MemoryManagerDOD &mgr = *memory_manager_;

    manifest_.agent_state_pod_buffer_id          = alloc_nav_column<NavAgentStatePOD>(mgr, capacities_.max_agents, BufferLayoutType::AOS);
    manifest_.agent_position_buffer_id           = alloc_nav_column<glm::vec3>(mgr, capacities_.max_agents);
    manifest_.agent_velocity_buffer_id           = alloc_nav_column<glm::vec3>(mgr, capacities_.max_agents);
    manifest_.agent_preferred_velocity_buffer_id = alloc_nav_column<glm::vec3>(mgr, capacities_.max_agents);
    manifest_.agent_output_velocity_buffer_id    = alloc_nav_column<glm::vec3>(mgr, capacities_.max_agents);
    manifest_.agent_goal_buffer_id               = alloc_nav_column<glm::vec3>(mgr, capacities_.max_agents);
    manifest_.agent_radius_buffer_id             = alloc_nav_column<float>(mgr, capacities_.max_agents);
    manifest_.agent_max_speed_buffer_id          = alloc_nav_column<float>(mgr, capacities_.max_agents);
    manifest_.agent_flags_buffer_id              = alloc_nav_column<uint32_t>(mgr, capacities_.max_agents);
    manifest_.agent_layers_buffer_id             = alloc_nav_column<uint32_t>(mgr, capacities_.max_agents);

    manifest_.flow_cost_buffer_id        = alloc_nav_column<uint8_t>(mgr, capacities_.max_flow_cells);
    manifest_.flow_integration_buffer_id = alloc_nav_column<float>(mgr, capacities_.max_flow_cells);
    manifest_.flow_vector_buffer_id      = alloc_nav_column<glm::vec2>(mgr, capacities_.max_flow_cells);

    manifest_.influence_a_buffer_id = alloc_nav_column<float>(mgr, capacities_.max_influence_cells);
    manifest_.influence_b_buffer_id = alloc_nav_column<float>(mgr, capacities_.max_influence_cells);
    influence_read_index_ = 0u;

    sync_selection_ranges();
    return manifest_.is_initialized();
}

void NavigationDOD::reset_agents() noexcept {
    agent_allocator_.clear();
    if (uint32_t *flags = get_flags_ptr()) {
        std::memset(flags, 0, capacities_.max_agents * sizeof(uint32_t));
    }
    sync_selection_ranges();
}

void NavigationDOD::sync_selection_ranges() noexcept {
    const uint32_t hwm = agent_allocator_.get_high_water_mark();
    _sync_buffer_count(manifest_.agent_state_pod_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_position_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_velocity_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_preferred_velocity_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_output_velocity_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_goal_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_radius_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_max_speed_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_flags_buffer_id, hwm);
    _sync_buffer_count(manifest_.agent_layers_buffer_id, hwm);
}

void NavigationDOD::populate_task_buffer_dictionary(godot::Dictionary &r_props, bool p_overwrite_existing) const {
    auto set_id = [&](const char *p_key, uint32_t p_id) {
        if (p_id == INVALID_ID) {
            return;
        }
        if (p_overwrite_existing || !r_props.has(p_key)) {
            r_props[p_key] = static_cast<int64_t>(p_id);
        }
    };

    set_id("position_buffer_id", manifest_.agent_position_buffer_id);
    set_id("velocity_buffer_id", manifest_.agent_velocity_buffer_id);
    set_id("preferred_velocity_buffer_id", manifest_.agent_preferred_velocity_buffer_id);
    set_id("output_direction_buffer_id", manifest_.agent_preferred_velocity_buffer_id);
    set_id("goal_buffer_id", manifest_.agent_goal_buffer_id);
    set_id("layer_buffer_id", manifest_.agent_layers_buffer_id);
    set_id("cost_grid_buffer_id", manifest_.flow_cost_buffer_id);
    set_id("integration_buffer_id", manifest_.flow_integration_buffer_id);
    set_id("flow_vector_buffer_id", manifest_.flow_vector_buffer_id);
    set_id("influence_grid_buffer_id",
           influence_read_index_ == 0u ? manifest_.influence_a_buffer_id : manifest_.influence_b_buffer_id);
}

uint32_t NavigationDOD::allocate_agent(const NavAgentStatePOD &p_initial) {
    if (!manifest_.is_initialized()) {
        return INVALID_ID;
    }
    const uint32_t slot = agent_allocator_.allocate();
    if (slot == INVALID_ID) {
        return INVALID_ID;
    }

    if (NavAgentStatePOD *states = get_agent_states_ptr()) {
        states[slot] = p_initial;
    }
    if (glm::vec3 *pos = get_positions_ptr()) {
        pos[slot] = p_initial.position;
    }
    if (glm::vec3 *vel = get_velocities_ptr()) {
        vel[slot] = p_initial.velocity;
    }
    if (glm::vec3 *pref = get_preferred_velocities_ptr()) {
        pref[slot] = p_initial.preferred_velocity;
    }
    if (glm::vec3 *out_v = get_output_velocities_ptr()) {
        out_v[slot] = p_initial.velocity;
    }
    if (glm::vec3 *goals = get_goals_ptr()) {
        goals[slot] = p_initial.position;
    }
    if (float *radii = get_radii_ptr()) {
        radii[slot] = std::max(0.05f, p_initial.radius);
    }
    if (float *speeds = get_max_speeds_ptr()) {
        speeds[slot] = std::max(0.05f, p_initial.max_speed);
    }
    if (uint32_t *flags = get_flags_ptr()) {
        flags[slot] = p_initial.flags | NAV_AGENT_ACTIVE;
    }
    if (uint32_t *layers = get_layers_ptr()) {
        layers[slot] = p_initial.navigation_layers;
    }

    sync_selection_ranges();
    return slot;
}

bool NavigationDOD::free_agent(uint32_t p_slot) noexcept {
    if (!agent_allocator_.release(p_slot)) {
        return false;
    }
    if (uint32_t *flags = get_flags_ptr()) {
        flags[p_slot] = NAV_AGENT_NONE;
    }
    if (glm::vec3 *vel = get_velocities_ptr()) {
        vel[p_slot] = glm::vec3(0.0f);
    }
    if (glm::vec3 *pref = get_preferred_velocities_ptr()) {
        pref[p_slot] = glm::vec3(0.0f);
    }
    sync_selection_ranges();
    return true;
}

bool NavigationDOD::configure_flow_field(const FlowFieldGridDescPOD &p_desc, uint8_t p_default_cost) {
    if (p_desc.width <= 0 || p_desc.height <= 0) {
        return false;
    }
    const size_t total = static_cast<size_t>(p_desc.width) * static_cast<size_t>(p_desc.height);
    if (total > capacities_.max_flow_cells) {
        return false;
    }
    flow_desc_ = p_desc;
    if (uint8_t *costs = get_flow_costs_ptr()) {
        std::fill_n(costs, total, p_default_cost);
    }
    _sync_buffer_count(manifest_.flow_cost_buffer_id, static_cast<uint32_t>(total));
    _sync_buffer_count(manifest_.flow_integration_buffer_id, static_cast<uint32_t>(total));
    _sync_buffer_count(manifest_.flow_vector_buffer_id, static_cast<uint32_t>(total));
    return true;
}

bool NavigationDOD::bake_flow_field(std::span<const int32_t> p_goal_cells) {
    const uint8_t *costs = get_flow_costs_ptr();
    float *integ         = get_flow_integration_ptr();
    glm::vec2 *vectors   = get_flow_vectors_ptr();
    if (!costs || !integ || !vectors || flow_desc_.width <= 0 || flow_desc_.height <= 0) {
        return false;
    }
    const size_t total = static_cast<size_t>(flow_desc_.width) * static_cast<size_t>(flow_desc_.height);
    if (total > capacities_.max_flow_cells) {
        return false;
    }
    navigation::build_flow_field_integration_and_vectors(costs, p_goal_cells, flow_desc_, integ, vectors);
    flow_desc_.goal_cell_count = static_cast<uint32_t>(p_goal_cells.size());
    ++flow_desc_.generation;
    return true;
}

bool NavigationDOD::configure_influence_map(const InfluenceMapDescPOD &p_desc, float p_initial_value) {
    if (p_desc.width <= 0 || p_desc.height <= 0) {
        return false;
    }
    const size_t total = static_cast<size_t>(p_desc.width) * static_cast<size_t>(p_desc.height);
    if (total > capacities_.max_influence_cells) {
        return false;
    }
    influence_desc_ = p_desc;
    if (float *a = _get_column_ptr<float>(manifest_.influence_a_buffer_id)) {
        std::fill_n(a, total, p_initial_value);
    }
    if (float *b = _get_column_ptr<float>(manifest_.influence_b_buffer_id)) {
        std::fill_n(b, total, p_initial_value);
    }
    _sync_buffer_count(manifest_.influence_a_buffer_id, static_cast<uint32_t>(total));
    _sync_buffer_count(manifest_.influence_b_buffer_id, static_cast<uint32_t>(total));
    return true;
}

void NavigationDOD::stamp_influence(std::span<const InfluenceStampPOD> p_stamps) noexcept {
    float *grid = get_influence_read_ptr();
    if (!grid || influence_desc_.width <= 0 || influence_desc_.height <= 0) {
        return;
    }
    navigation::stamp_influence_batch(grid, influence_desc_, p_stamps);
}

void NavigationDOD::rebuild_crowd_spatial_grid() {
    const uint32_t hwm = agent_allocator_.get_high_water_mark();
    navigation::build_crowd_spatial_grid(
        get_positions_ptr(),
        hwm,
        steering_params_.neighbor_radius,
        steering_params_.space_mode,
        spatial_grid_
    );
}

void NavigationDOD::step_crowd_steering_chunk(
    size_t p_start,
    size_t p_count,
    const CrowdSteeringParamsPOD &p_params,
    const glm::vec2 *p_ext_flow,
    const FlowFieldGridDescPOD *p_ext_flow_desc,
    const float *p_ext_influence,
    const InfluenceMapDescPOD *p_ext_influence_desc
) const noexcept {
    const uint32_t hwm = agent_allocator_.get_high_water_mark();
    const glm::vec2 *flow_ptr = p_ext_flow ? p_ext_flow : (flow_desc_.generation > 0u ? get_flow_vectors_ptr() : nullptr);
    const FlowFieldGridDescPOD *flow_d = p_ext_flow_desc ? p_ext_flow_desc : (flow_ptr ? &flow_desc_ : nullptr);
    const float *inf_ptr = p_ext_influence ? p_ext_influence : (influence_desc_.width > 0 ? get_influence_read_ptr() : nullptr);
    const InfluenceMapDescPOD *inf_d = p_ext_influence_desc ? p_ext_influence_desc : (inf_ptr ? &influence_desc_ : nullptr);

    navigation::step_crowd_steering_range(
        get_positions_ptr(),
        get_velocities_ptr(),
        get_preferred_velocities_ptr(),
        get_radii_ptr(),
        get_max_speeds_ptr(),
        get_flags_ptr(),
        hwm,
        spatial_grid_,
        p_params,
        flow_ptr,
        flow_d,
        inf_ptr,
        inf_d,
        get_output_velocities_ptr(),
        p_start,
        p_count
    );
}

void NavigationDOD::commit_velocity_outputs_and_integrate(float p_dt) noexcept {
    const uint32_t hwm = agent_allocator_.get_high_water_mark();
    if (hwm == 0u) {
        return;
    }
    glm::vec3 *vel_dst       = get_velocities_ptr();
    const glm::vec3 *vel_src = get_output_velocities_ptr();
    glm::vec3 *pos           = get_positions_ptr();
    if (vel_dst && vel_src) {
        std::memcpy(vel_dst, vel_src, static_cast<size_t>(hwm) * sizeof(glm::vec3));
    }
    if (pos && vel_dst) {
        navigation::integrate_nav_agents_range(pos, vel_dst, p_dt, 0u, hwm);
    }
}

void NavigationDOD::integrate_agents_chunk(size_t p_start, size_t p_count, float p_dt) noexcept {
    glm::vec3 *vel_dst       = get_velocities_ptr();
    const glm::vec3 *vel_src = get_output_velocities_ptr();
    glm::vec3 *pos           = get_positions_ptr();
    const uint32_t hwm       = agent_allocator_.get_high_water_mark();
    if (!pos || !vel_dst || !vel_src || p_start >= hwm) {
        return;
    }
    const size_t safe_count = std::min<size_t>(p_count, static_cast<size_t>(hwm) - p_start);
    std::memcpy(vel_dst + p_start, vel_src + p_start, safe_count * sizeof(glm::vec3));
    navigation::integrate_nav_agents_range(pos, vel_dst, p_dt, p_start, safe_count);
}

void NavigationDOD::step_influence_rows_chunk(int32_t p_row_start, int32_t p_row_end, float p_dt) noexcept {
    InfluenceMapDescPOD desc = influence_desc_;
    desc.dt = p_dt;
    navigation::step_influence_map_diffusion_decay_range(
        get_influence_read_ptr(),
        get_influence_write_ptr(),
        desc,
        p_row_start,
        p_row_end
    );
}

} // namespace ideam::core
