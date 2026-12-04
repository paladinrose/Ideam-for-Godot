#include "task_graph_host.h"
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace ideam::godot_ext {

TaskGraphHost::~TaskGraphHost() {
    if (active_graph) {
        active_graph->set_worker_dispatch_callable(godot::Callable());
    }
}

void TaskGraphHost::_bind_methods() {
    // Methods
    godot::ClassDB::bind_method(godot::D_METHOD("setup"), &TaskGraphHost::setup);
    godot::ClassDB::bind_method(godot::D_METHOD("execute_graph", "delta"), &TaskGraphHost::execute_graph);
    godot::ClassDB::bind_method(godot::D_METHOD("is_ready"), &TaskGraphHost::is_ready);
    godot::ClassDB::bind_method(godot::D_METHOD("get_wave_telemetry"), &TaskGraphHost::get_wave_telemetry);
    godot::ClassDB::bind_method(godot::D_METHOD("get_last_tick_telemetry"), &TaskGraphHost::get_last_tick_telemetry);
    godot::ClassDB::bind_method(godot::D_METHOD("_dispatch_wave_element", "element_index"), &TaskGraphHost::_dispatch_wave_element);

    // Property Setters / Getters
    godot::ClassDB::bind_method(godot::D_METHOD("set_graph_resource", "resource"), &TaskGraphHost::set_graph_resource);
    godot::ClassDB::bind_method(godot::D_METHOD("get_graph_resource"), &TaskGraphHost::get_graph_resource);
    
    godot::ClassDB::bind_method(godot::D_METHOD("set_is_shared", "is_shared"), &TaskGraphHost::set_is_shared);
    godot::ClassDB::bind_method(godot::D_METHOD("get_is_shared"), &TaskGraphHost::get_is_shared);
    
    godot::ClassDB::bind_method(godot::D_METHOD("set_shared_host_path", "path"), &TaskGraphHost::set_shared_host_path);
    godot::ClassDB::bind_method(godot::D_METHOD("get_shared_host_path"), &TaskGraphHost::get_shared_host_path);

    godot::ClassDB::bind_method(godot::D_METHOD("set_parallel_execution", "enabled"), &TaskGraphHost::set_parallel_execution);
    godot::ClassDB::bind_method(godot::D_METHOD("get_parallel_execution"), &TaskGraphHost::get_parallel_execution);

    // Inspector Properties
    godot::ClassDB::add_property("TaskGraphHost", godot::PropertyInfo(godot::Variant::OBJECT, "graph_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "TaskGraphResource"), "set_graph_resource", "get_graph_resource");
    godot::ClassDB::add_property("TaskGraphHost", godot::PropertyInfo(godot::Variant::BOOL, "is_shared"), "set_is_shared", "get_is_shared");
    godot::ClassDB::add_property("TaskGraphHost", godot::PropertyInfo(godot::Variant::NODE_PATH, "shared_host_path", godot::PROPERTY_HINT_NODE_PATH_VALID_TYPES, "TaskGraphHost"), "set_shared_host_path", "get_shared_host_path");
    godot::ClassDB::add_property("TaskGraphHost", godot::PropertyInfo(godot::Variant::BOOL, "parallel_execution"), "set_parallel_execution", "get_parallel_execution");
}

void TaskGraphHost::set_graph_resource(const godot::Ref<TaskGraphResource>& p_resource) {
    graph_resource = p_resource;
}

godot::Ref<TaskGraphResource> TaskGraphHost::get_graph_resource() const {
    return graph_resource;
}

void TaskGraphHost::set_is_shared(bool p_shared) {
    is_shared = p_shared;
    notify_property_list_changed(); // Encourages Godot editor to refresh inspector visuals
}

bool TaskGraphHost::get_is_shared() const {
    return is_shared;
}

void TaskGraphHost::set_shared_host_path(const godot::NodePath& p_path) {
    shared_host_path = p_path;
}

godot::NodePath TaskGraphHost::get_shared_host_path() const {
    return shared_host_path;
}

void TaskGraphHost::set_parallel_execution(bool p_enabled) {
    parallel_execution = p_enabled;
    if (active_graph) {
        active_graph->set_parallel_execution_enabled(p_enabled);
    }
}

bool TaskGraphHost::get_parallel_execution() const {
    return parallel_execution;
}

void TaskGraphHost::_bind_worker_dispatch() {
    if (!active_graph) return;
    active_graph->set_parallel_execution_enabled(parallel_execution);
    active_graph->set_worker_dispatch_callable(godot::Callable(this, "_dispatch_wave_element"));
}

void TaskGraphHost::_dispatch_wave_element(int32_t p_element_index) {
    if (active_graph) {
        active_graph->dispatch_wave_element(p_element_index);
    }
}

bool TaskGraphHost::is_ready() const {
    // Strict pointer validation. 
    return active_manager != nullptr && active_graph != nullptr;
}

void TaskGraphHost::setup() {
    ERR_FAIL_COND_MSG(graph_resource.is_null(), "TaskGraphHost: Cannot setup. Graph resource is not assigned.");

    if (is_shared) {
        _setup_shared();
    } else {
        _setup_isolated();
    }
}

void TaskGraphHost::_setup_isolated() {
    // Directly extract the target manager from the blueprint logic
    godot::Ref<MemoryManagerResource> manager = graph_resource->get_memory_manager();
    ERR_FAIL_COND_MSG(manager.is_null(), "TaskGraphHost: Isolated setup failed. The provided TaskGraphResource does not contain a valid MemoryManagerResource.");

    // 1. The Declarative Handshake
    // Re-inject the manager and force `update_managed_buffers()`, injecting all 
    // Command Arenas and SoA footprints into the Manager's mathematical sizing logic BEFORE allocation.
    graph_resource->set_memory_manager(manager);
    graph_resource->update_managed_buffers();

    // 2. Physical Allocation
    if (!manager->is_initialized()) {
        manager->initialize_backend();
    }

    // 3. Backend Fetch & Verification
    active_manager = manager->get_backend();
    ERR_FAIL_COND_MSG(active_manager == nullptr, "TaskGraphHost: MemoryManagerResource failed to provide a valid backend.");

    // 4. Graph Compilation & Defragmentation
    // Because the Manager was just perfectly sized, compiling the graph is now 100% memory-safe.
    active_graph = graph_resource->compile_to_task_graph(active_manager.get(), ui_to_dod_map);
    
    ERR_FAIL_COND_MSG(active_graph == nullptr, "TaskGraphHost: TaskGraphResource failed to compile a valid graph.");
    _bind_worker_dispatch();
}

void TaskGraphHost::_setup_shared() {
    ERR_FAIL_COND_MSG(shared_host_path.is_empty(), "TaskGraphHost: Shared setup failed. 'is_shared' is true, but no shared_host_path is assigned.");
    
    // Resolve the NodePath to the target host instance in the SceneTree
    godot::Node* target_node = get_node_or_null(shared_host_path);
    TaskGraphHost* target_host = godot::Object::cast_to<TaskGraphHost>(target_node);
    
    ERR_FAIL_NULL_MSG(target_host, "TaskGraphHost: Shared setup failed. Target Host path is invalid or the node is not a TaskGraphHost.");
    
    active_manager = target_host->get_active_manager();
    ERR_FAIL_COND_MSG(active_manager == nullptr, "TaskGraphHost: Target Host does not have an active Memory Manager to share. Ensure the Target Host is setup first.");

    // Note: In a shared environment, the target host must have already run its setup 
    // and successfully allocated a memory footprint large enough to house this node's tasks.
    active_graph = graph_resource->compile_to_task_graph(active_manager.get(), ui_to_dod_map);
    ERR_FAIL_COND_MSG(active_graph == nullptr, "TaskGraphHost: TaskGraphResource failed to compile a valid graph.");
    _bind_worker_dispatch();
}

void TaskGraphHost::execute_graph(double p_delta) {
    // Hardware-Safe Execution Guard
    if (!is_ready()) {
        return; 
    }

    active_graph->execute_graph_dod(p_delta);
    graph_resource->sync_execution_snapshots(active_graph, ui_to_dod_map);
}

godot::TypedArray<godot::Dictionary> TaskGraphHost::get_wave_telemetry() const {
    godot::TypedArray<godot::Dictionary> result;
    if (!active_graph) return result;
    for (const auto& w : active_graph->get_last_wave_telemetry()) {
        godot::Dictionary d;
        d["wave_index"] = static_cast<int64_t>(w.wave_index);
        d["cpu_node_count"] = static_cast<int64_t>(w.cpu_node_count);
        d["gpu_node_count"] = static_cast<int64_t>(w.gpu_node_count);
        d["reflection_node_count"] = static_cast<int64_t>(w.reflection_node_count);
        d["cpu_worker_ms"] = w.cpu_worker_ms;
        d["gpu_dispatch_ms"] = w.gpu_dispatch_ms;
        d["reflection_ms"] = w.reflection_ms;
        d["tier2_command_count"] = static_cast<int64_t>(w.tier2_command_count);
        d["used_worker_pool"] = w.used_worker_pool;
        result.push_back(d);
    }
    return result;
}

godot::Dictionary TaskGraphHost::get_last_tick_telemetry() const {
    godot::Dictionary d;
    if (!active_graph) return d;
    const auto& t = active_graph->get_last_tick_telemetry();
    d["total_tick_ms"] = t.total_tick_ms;
    d["wave_count"] = static_cast<int64_t>(t.wave_count);
    d["tier1_command_count"] = static_cast<int64_t>(t.tier1_command_count);
    d["tier2_command_count"] = static_cast<int64_t>(t.tier2_command_count);
    return d;
}

} // namespace ideam::godot_ext
