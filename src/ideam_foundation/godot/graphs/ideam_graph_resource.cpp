#include "ideam_graph_resource.h"
#ifdef TOOLS_ENABLED
#include "godot/memory/manager_swap_migration_dialog.h"
#endif
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <algorithm> // For std::max

namespace ideam::godot_ext {

void IdeamGraphResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_memory_manager", "manager"), &IdeamGraphResource::set_memory_manager);
    ClassDB::bind_method(D_METHOD("get_memory_manager"), &IdeamGraphResource::get_memory_manager);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "memory_manager", PROPERTY_HINT_RESOURCE_TYPE, "MemoryManagerResource"), "set_memory_manager", "get_memory_manager");

    ClassDB::bind_method(D_METHOD("set_nodes", "nodes"), &IdeamGraphResource::set_nodes);
    ClassDB::bind_method(D_METHOD("get_nodes"), &IdeamGraphResource::get_nodes);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "nodes", PROPERTY_HINT_ARRAY_TYPE, "IdeamGraphNodeResource"), "set_nodes", "get_nodes");
    
    ClassDB::bind_method(D_METHOD("set_edges", "edges"), &IdeamGraphResource::set_edges);
    ClassDB::bind_method(D_METHOD("get_edges"), &IdeamGraphResource::get_edges);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "edges", PROPERTY_HINT_NONE, ""), "set_edges", "get_edges");

    ClassDB::bind_method(D_METHOD("set_groups", "groups"), &IdeamGraphResource::set_groups);
    ClassDB::bind_method(D_METHOD("get_groups"), &IdeamGraphResource::get_groups);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "groups", PROPERTY_HINT_ARRAY_TYPE, "IdeamGraphGroupResource"), "set_groups", "get_groups");

    ClassDB::bind_method(D_METHOD("set_is_volatile", "is_volatile"), &IdeamGraphResource::set_is_volatile);
    ClassDB::bind_method(D_METHOD("get_is_volatile"), &IdeamGraphResource::get_is_volatile);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_volatile_at_runtime"), "set_is_volatile", "get_is_volatile");

    ClassDB::bind_method(D_METHOD("set_volatile_node_capacity", "cap"), &IdeamGraphResource::set_volatile_node_capacity);
    ClassDB::bind_method(D_METHOD("get_volatile_node_capacity"), &IdeamGraphResource::get_volatile_node_capacity);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "volatile_node_capacity"), "set_volatile_node_capacity", "get_volatile_node_capacity");

    ClassDB::bind_method(D_METHOD("set_volatile_edge_capacity", "cap"), &IdeamGraphResource::set_volatile_edge_capacity);
    ClassDB::bind_method(D_METHOD("get_volatile_edge_capacity"), &IdeamGraphResource::get_volatile_edge_capacity);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "volatile_edge_capacity"), "set_volatile_edge_capacity", "get_volatile_edge_capacity");

    ClassDB::bind_method(godot::D_METHOD("_get_node_dependencies", "node"), &IdeamGraphResource::_get_node_dependencies);
    ClassDB::bind_method(godot::D_METHOD("get_execution_waves"), &IdeamGraphResource::get_execution_waves);

    ClassDB::bind_method(D_METHOD("set_consumer_key", "key"), &IdeamGraphResource::set_consumer_key);
    ClassDB::bind_method(D_METHOD("get_consumer_key"), &IdeamGraphResource::get_consumer_key);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "consumer_key"), "set_consumer_key", "get_consumer_key");
    
    ClassDB::bind_method(D_METHOD("set_node_buffer", "profile"), &IdeamGraphResource::set_node_buffer);
    ClassDB::bind_method(D_METHOD("get_node_buffer"), &IdeamGraphResource::get_node_buffer);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "node_buffer", PROPERTY_HINT_RESOURCE_TYPE, "ManagedBufferResource"), "set_node_buffer", "get_node_buffer");

    ClassDB::bind_method(D_METHOD("set_edge_buffer", "profile"), &IdeamGraphResource::set_edge_buffer);
    ClassDB::bind_method(D_METHOD("get_edge_buffer"), &IdeamGraphResource::get_edge_buffer);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "edge_buffer", PROPERTY_HINT_RESOURCE_TYPE, "ManagedBufferResource"), "set_edge_buffer", "get_edge_buffer");

    ClassDB::bind_method(D_METHOD("queue_update_managed_buffers"), &IdeamGraphResource::queue_update_managed_buffers);
    ClassDB::bind_method(D_METHOD("update_managed_buffers"), &IdeamGraphResource::update_managed_buffers);
    ClassDB::bind_method(D_METHOD("_persist_to_disk_deferred"), &IdeamGraphResource::_persist_to_disk_deferred);
    ClassDB::bind_method(D_METHOD("_on_manager_swap_confirmed", "actions"), &IdeamGraphResource::_on_manager_swap_confirmed);
    ClassDB::bind_method(D_METHOD("_on_manager_swap_cancelled"), &IdeamGraphResource::_on_manager_swap_cancelled);

    // Execution methods
    ClassDB::bind_method(D_METHOD("_do_add_node", "node"), &IdeamGraphResource::_do_add_node);
    ClassDB::bind_method(D_METHOD("_undo_add_node", "node_name"), &IdeamGraphResource::_undo_add_node);
    ClassDB::bind_method(D_METHOD("_do_add_edge", "edge_data"), &IdeamGraphResource::_do_add_edge);
}

// --- Property Setters ---
// Every structural change immediately synchronizes the memory footprint.

void IdeamGraphResource::set_memory_manager(const godot::Ref<MemoryManagerResource>& p_manager) { 
    if (memory_manager == p_manager) return;

    // Swapping from one valid manager to another valid manager: prompt for per-buffer migration in editor.
    if (memory_manager.is_valid() && p_manager.is_valid() && !is_applying_migration_) {
        godot::TypedArray<ManagedBufferResource> existing;
        _gather_managed_buffers(existing);

#ifdef TOOLS_ENABLED
        if (!existing.is_empty() && godot::Engine::get_singleton()->is_editor_hint()) {
            pending_migration_target_ = p_manager;
            ManagerSwapMigrationDialog::show_for_swap(
                    get_consumer_key(),
                    memory_manager,
                    p_manager,
                    existing,
                    godot::Callable(this, "_on_manager_swap_confirmed"),
                    godot::Callable(this, "_on_manager_swap_cancelled"));
            return;
        }
#endif

        if (!consumer_key.is_empty()) {
            memory_manager->clear_consumer_buffers(godot::StringName(consumer_key));
        }
        memory_manager = p_manager;
        queue_update_managed_buffers();
        emit_changed();
        return;
    }

    if (memory_manager.is_valid() && p_manager.is_null() && !consumer_key.is_empty()) {
        memory_manager->clear_consumer_buffers(godot::StringName(consumer_key));
    }

    memory_manager = p_manager; 
    if (memory_manager.is_valid()) {
        queue_update_managed_buffers();
    } else {
        _queue_persist_to_disk();
    }
    emit_changed(); 
}

void IdeamGraphResource::set_nodes(const godot::TypedArray<godot::Ref<IdeamGraphNodeResource>>& p_nodes) { 
    if (nodes == p_nodes) return;
    nodes = p_nodes; 
    queue_update_managed_buffers();
    emit_changed(); 
}

void IdeamGraphResource::set_edges(const godot::TypedArray<godot::Dictionary>& p_edges) { 
    if (edges == p_edges) return;
    edges = p_edges; 
    queue_update_managed_buffers();
    emit_changed(); 
}

void IdeamGraphResource::set_groups(const godot::TypedArray<godot::Ref<IdeamGraphGroupResource>>& p_groups) {
    if (groups == p_groups) return;
    groups = p_groups;
    emit_changed();
}

void IdeamGraphResource::set_is_volatile(bool p_volatile) { 
    if (is_volatile_at_runtime == p_volatile) return;
    is_volatile_at_runtime = p_volatile; 
    if (is_volatile_at_runtime) queue_update_managed_buffers();
    emit_changed(); 
}

void IdeamGraphResource::set_volatile_node_capacity(int p_cap) {
    if (volatile_node_capacity == p_cap) return;
    volatile_node_capacity = p_cap;
    if (is_volatile_at_runtime) queue_update_managed_buffers();
    emit_changed();
}

void IdeamGraphResource::set_volatile_edge_capacity(int p_cap) {
    if (volatile_edge_capacity == p_cap) return;
    volatile_edge_capacity = p_cap;
    if (is_volatile_at_runtime) queue_update_managed_buffers();
    emit_changed();
}

// --- Managed Buffers Handshake ---
void IdeamGraphResource::queue_update_managed_buffers() {
    // This prevents the update from running 10 times if 10 properties are loaded at once.
    if (!is_update_queued) {
        is_update_queued = true;
        call_deferred("update_managed_buffers"); 
    }
}

void IdeamGraphResource::_queue_persist_to_disk() {
    if (!godot::Engine::get_singleton()->is_editor_hint() || persist_graph_queued_) {
        return;
    }
    const godot::String current_path = get_path();
    if (current_path.is_empty() || !current_path.begins_with("res://") || current_path.contains("::")) {
        return;
    }
    persist_graph_queued_ = true;
    call_deferred("_persist_to_disk_deferred");
}

void IdeamGraphResource::_persist_to_disk_deferred() {
    persist_graph_queued_ = false;
    if (!godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    const godot::String current_path = get_path();
    if (current_path.is_empty() || !current_path.begins_with("res://") || current_path.contains("::")) {
        return;
    }
    godot::ResourceSaver::get_singleton()->save(godot::Ref<IdeamGraphResource>(this), current_path);
}

void IdeamGraphResource::update_managed_buffers() {
    // 1. Ensure internal explicit profiles exist and have the latest footprint data.
    const bool refs_changed = _ensure_managed_buffers();

    if (memory_manager.is_null()) {
        is_update_queued = false;
        return;
    }

    // 2. Pack the explicit members into a transport array via the virtual hook.
    godot::TypedArray<ManagedBufferResource> profiles_to_send;
    _gather_managed_buffers(profiles_to_send);

    // 3. Send the packaged array to the manager (no-op on clean reload)
    memory_manager->register_consumer_buffers(get_consumer_key(), profiles_to_send);

    if (refs_changed) {
        _queue_persist_to_disk();
    }
    
    is_update_queued = false; // Reset the flag after the update is complete
}

void IdeamGraphResource::set_consumer_key(const godot::String& p_key) {
    if (consumer_key == p_key) return;
    if (memory_manager.is_valid() && !consumer_key.is_empty()) {
        memory_manager->clear_consumer_buffers(consumer_key);
    }

    consumer_key = p_key;
    if (memory_manager.is_valid()) {
        queue_update_managed_buffers();
    }
    emit_changed();
}

godot::String IdeamGraphResource::get_consumer_key() {
    if (!consumer_key.is_empty() && consumer_key != "IdeamGraph_Anonymous") return consumer_key;
    
    // Use the Resource's path if available, otherwise fallback to its name.
    consumer_key = get_path().is_empty() ? get_name() : get_path();
    if (consumer_key.is_empty()) consumer_key = "IdeamGraph_Anonymous";

    return consumer_key;
}

bool IdeamGraphResource::_ensure_managed_buffers() {
    godot::Ref<MemoryManagerResource> mgr = get_memory_manager();
    if (mgr.is_null()) {
        return false;
    }

    // 1. Calculate required bounds
    int node_cap = is_volatile_at_runtime ? std::max(static_cast<int>(nodes.size()), volatile_node_capacity) : static_cast<int>(nodes.size());
    int edge_cap = is_volatile_at_runtime ? std::max(static_cast<int>(edges.size()), volatile_edge_capacity) : static_cast<int>(edges.size());

    constexpr int ALIGNMENT = 64;
    constexpr int PAGE_SIZE = 4096;

    // IdeamGraphDOD allocates 2 PAGED buffers for nodes/waves (wave_node_id + wave_meta_id)
    int node_bytes = std::max(node_cap * 12, PAGE_SIZE * 2);
    int padded_node_bytes = ((node_bytes + (PAGE_SIZE - 1)) / PAGE_SIZE) * PAGE_SIZE;

    const godot::Ref<ManagedBufferResource> prev_node_buf = node_buffer;
    node_buffer = mgr->request_managed_buffer(
        get_consumer_key(),
        godot::StringName("Topology Nodes SoA"),
        static_cast<int>(core::BufferLayoutType::PAGED),
        padded_node_bytes,
        ALIGNMENT,
        node_buffer
    );

    // IdeamGraphDOD allocates 2 PAGED buffers for edge adjacency (input_registry_id + output_registry_id)
    int edge_bytes = std::max(static_cast<int>(edge_cap * sizeof(core::GraphEdgeData)), PAGE_SIZE * 2);
    int padded_edge_bytes = ((edge_bytes + (PAGE_SIZE - 1)) / PAGE_SIZE) * PAGE_SIZE;

    const godot::Ref<ManagedBufferResource> prev_edge_buf = edge_buffer;
    edge_buffer = mgr->request_managed_buffer(
        get_consumer_key(),
        godot::StringName("Topology Edges AoS"),
        static_cast<int>(core::BufferLayoutType::PAGED),
        padded_edge_bytes,
        ALIGNMENT,
        edge_buffer
    );

    return (prev_node_buf != node_buffer) || (prev_edge_buf != edge_buffer);
}

void IdeamGraphResource::_gather_managed_buffers(godot::TypedArray<ManagedBufferResource>& r_buffers) const {
    if (node_buffer.is_valid()) r_buffers.append(node_buffer);
    if (edge_buffer.is_valid()) r_buffers.append(edge_buffer);
}

void IdeamGraphResource::_apply_migrated_buffers(const godot::Dictionary& p_by_purpose) {
    if (p_by_purpose.has("Topology Nodes SoA")) {
        node_buffer = p_by_purpose["Topology Nodes SoA"];
    }
    if (p_by_purpose.has("Topology Edges AoS")) {
        edge_buffer = p_by_purpose["Topology Edges AoS"];
    }
}

void IdeamGraphResource::_on_manager_swap_confirmed(const godot::Dictionary& p_actions) {
    const godot::Ref<MemoryManagerResource> old_mgr = memory_manager;
    const godot::Ref<MemoryManagerResource> new_mgr = pending_migration_target_;
    pending_migration_target_.unref();

    if (new_mgr.is_null() || old_mgr == new_mgr) {
        return;
    }

    is_applying_migration_ = true;

    godot::TypedArray<ManagedBufferResource> existing;
    _gather_managed_buffers(existing);

    const godot::StringName consumer(get_consumer_key());
    godot::Dictionary migrated_by_purpose;

    for (int i = 0; i < existing.size(); ++i) {
        godot::Ref<ManagedBufferResource> buf = existing[i];
        if (buf.is_null()) {
            continue;
        }
        const godot::String purpose_key(buf->get_purpose());
        const int action = p_actions.has(purpose_key) ? static_cast<int>(p_actions[purpose_key]) : 0;

        if (action == 0) { // ACTION_MOVE
            migrated_by_purpose[purpose_key] = new_mgr->adopt_managed_buffer(buf, old_mgr);
        } else if (action == 1) { // ACTION_DUPLICATE
            migrated_by_purpose[purpose_key] = new_mgr->duplicate_managed_buffer_from(buf, consumer);
        } else { // ACTION_CREATE_DEFAULT
            if (old_mgr.is_valid()) {
                old_mgr->remove_managed_buffer_instance(buf);
            }
            migrated_by_purpose[purpose_key] = godot::Variant();
        }
    }

    memory_manager = new_mgr;
    _apply_migrated_buffers(migrated_by_purpose);
    update_managed_buffers();
    _queue_persist_to_disk();
    emit_changed();
    notify_property_list_changed();

    is_applying_migration_ = false;
}

void IdeamGraphResource::_on_manager_swap_cancelled() {
    pending_migration_target_.unref();
    notify_property_list_changed();
}

godot::TypedArray<godot::StringName> IdeamGraphResource::_get_node_dependencies(const godot::StringName& p_node) const {
    godot::TypedArray<godot::StringName> dependencies;
    
    // Base implementation: Any incoming edge is a blocking dependency.
    for (int i = 0; i < edges.size(); ++i) {
        godot::Dictionary e = edges[i];
        if (e.has("to") && e.has("from")) {
            if (e["to"] == godot::Variant(p_node)) {
                dependencies.push_back(e["from"]);
            }
        }
    }
    return dependencies;
}

// Update this signature in both ideam_graph_resource.h and ideam_graph_resource.cpp
godot::Array IdeamGraphResource::get_execution_waves() const {
    godot::Array execution_waves; // Changed from TypedArray<TypedArray<StringName>>
    
    if (nodes.is_empty()) return execution_waves;

    // 1. Build rapid-access structures
    godot::HashMap<godot::StringName, godot::Ref<IdeamGraphNodeResource>> node_map;
    godot::HashMap<godot::StringName, int> in_degree;
    godot::HashMap<godot::StringName, std::vector<godot::StringName>> adj_list;

    for (int i = 0; i < nodes.size(); ++i) {
        godot::Ref<IdeamGraphNodeResource> n = nodes[i];
        if (n.is_valid() && !n->get_node_name().is_empty()) {
            godot::StringName name = n->get_node_name();
            node_map[name] = n;
            in_degree[name] = 0; 
            adj_list[name] = std::vector<godot::StringName>();
        }
    }

    // 2. Populate dependencies via the virtual hook
    for (const auto& kv : node_map) {
        godot::StringName target_node = kv.key;
        godot::TypedArray<godot::StringName> deps = _get_node_dependencies(target_node);
        
        for (int i = 0; i < deps.size(); ++i) {
            godot::StringName dep_node = deps[i];
            if (node_map.has(dep_node)) {
                adj_list[dep_node].push_back(target_node);
                in_degree[target_node]++;
            }
        }
    }

    // 3. Collect the Entry Wave (In-degree == 0)
    std::vector<godot::StringName> current_wave;
    for (const auto& kv : in_degree) {
        if (kv.value == 0) {
            current_wave.push_back(kv.key);
        }
    }

    // 4. Kahn Wave Processing & Priority Sorting
    while (!current_wave.empty()) {
        
        // --- DOD Mirror: Intra-Wave Priority Sort ---
        std::sort(current_wave.begin(), current_wave.end(), [&node_map](const godot::StringName& a, const godot::StringName& b) {
            int32_t priority_a = node_map[a]->get_execution_priority();
            int32_t priority_b = node_map[b]->get_execution_priority();
            return priority_a > priority_b; // Descending order
        });

        // Pack the sorted C++ vector into a TypedArray boundary for safety on the inside
        godot::TypedArray<godot::StringName> wave_array;
        for (const auto& node_name : current_wave) {
            wave_array.push_back(node_name);
        }
        // Implicitly casts TypedArray<StringName> to Variant/Array element
        execution_waves.push_back(wave_array);

        // Advance the topological front
        std::vector<godot::StringName> next_wave;
        for (const auto& u : current_wave) {
            for (const auto& v : adj_list[u]) {
                in_degree[v]--;
                if (in_degree[v] == 0) {
                    next_wave.push_back(v);
                }
            }
        }
        
        current_wave = std::move(next_wave);
    }

    return execution_waves;
}

// --- Tier 1: Action Routers (Called by UI) ---

void IdeamGraphResource::action_add_node(const godot::Ref<IdeamGraphNodeResource>& p_node) {
    _do_add_node(p_node);
}

void IdeamGraphResource::action_remove_node(const godot::StringName& p_node_name) {
    _undo_add_node(p_node_name);
}

void IdeamGraphResource::action_add_edge(const godot::Dictionary& p_edge_data) {
    _do_add_edge(p_edge_data);
}

void IdeamGraphResource::action_remove_edge(const godot::StringName& p_from, int p_from_port, const godot::StringName& p_to, int p_to_port) {
    for (int i = 0; i < edges.size(); ++i) {
        godot::Dictionary e = edges[i];
        if (e["from"] == godot::Variant(p_from) && static_cast<int>(e["from_port"]) == p_from_port &&
            e["to"] == godot::Variant(p_to) && static_cast<int>(e["to_port"]) == p_to_port) {
            edges.remove_at(i);
            update_managed_buffers();
            emit_changed();
            break;
        }
    }
}

void IdeamGraphResource::action_create_group(const godot::Ref<IdeamGraphGroupResource>& p_group) {
    if (p_group.is_valid()) {
        groups.append(p_group);
        emit_changed();
    }
}

void IdeamGraphResource::action_remove_group(const godot::StringName& p_group_name) {
    for (int i = 0; i < groups.size(); ++i) {
        godot::Ref<IdeamGraphGroupResource> g = groups[i];
        if (g.is_valid() && g->get_group_name() == p_group_name) {
            groups.remove_at(i);
            emit_changed();
            break;
        }
    }
}

void IdeamGraphResource::action_attach_to_group(const godot::StringName& p_group_name, const godot::StringName& p_node_name) {
    for (int i = 0; i < groups.size(); ++i) {
        godot::Ref<IdeamGraphGroupResource> g = groups[i];
        if (g.is_valid() && g->get_group_name() == p_group_name) {
            godot::TypedArray<godot::StringName> g_nodes = g->get_nodes();
            if (!g_nodes.has(p_node_name)) {
                g_nodes.append(p_node_name);
                g->set_nodes(g_nodes);
                emit_changed();
            }
            break;
        }
    }
}

void IdeamGraphResource::action_detach_from_group(const godot::StringName& p_group_name, const godot::StringName& p_node_name) {
    for (int i = 0; i < groups.size(); ++i) {
        godot::Ref<IdeamGraphGroupResource> g = groups[i];
        if (g.is_valid() && g->get_group_name() == p_group_name) {
            godot::TypedArray<godot::StringName> g_nodes = g->get_nodes();
            int idx = g_nodes.find(p_node_name);
            if (idx != -1) {
                g_nodes.remove_at(idx);
                g->set_nodes(g_nodes);
                emit_changed();
            }
            break;
        }
    }
}

// --- Tier 2: Direct Execution (The "Do" / "Undo" Targets) ---

void IdeamGraphResource::_do_add_node(const godot::Ref<IdeamGraphNodeResource>& p_node) {
    if (p_node.is_valid()) {
        nodes.append(p_node);
        p_node->set_local_to_scene(true); // Ensures the node gets saved with the scene if it's not already a sub-resource
        update_managed_buffers(); // Ensures memory UI updates instantly
        emit_changed();
    }
}

void IdeamGraphResource::_undo_add_node(const godot::StringName& p_node_name) {
    for (int i = 0; i < nodes.size(); ++i) {
        godot::Ref<IdeamGraphNodeResource> n = nodes[i];
        if (n.is_valid() && n->get_node_name() == p_node_name) {
            nodes.remove_at(i);
            update_managed_buffers(); // Ensures memory UI updates instantly
            emit_changed();
            break;
        }
    }
}

void IdeamGraphResource::_do_add_edge(const godot::Dictionary& p_edge_data) {
    edges.append(p_edge_data);
    update_managed_buffers(); // Ensures memory UI updates instantly
    emit_changed();
}

} // namespace ideam::godot_ext