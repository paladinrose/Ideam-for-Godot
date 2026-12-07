#pragma once

/**
 * @file memory_graph_edit.h
 * @brief Memory-aware GraphEdit canvas enforcing DOD write-collision and fork-grant rules.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/graphs/ideam_graph_edit.h"
#include "godot/memory/grant_request_window.h"
#include "godot/memory/memory_graph_node.h"
#include "godot/memory/memory_graph_node_resource.h"
#include "godot/memory/memory_graph_resource.h"
#include "godot/memory/memory_inspectors.h"

#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <unordered_map>

namespace ideam::godot_ext {

/**
 * @brief Specialized `IdeamGraphEdit` validating memory access modes and drawing custom edge telemetry.
 */
class IDEAM_FOUNDATION_API MemoryGraphEdit : public IdeamGraphEdit {
    GDCLASS(MemoryGraphEdit, IdeamGraphEdit)

private:
    std::unordered_map<uint32_t, godot::StringName> dod_to_ui_map;

    godot::PopupMenu* filtered_popup = nullptr;
    godot::Vector2 memory_popup_position;
    GrantRequestWindow* grant_request_window = nullptr;

    struct EdgeMetadata {
        core::BufferAccessMode access_mode = core::BufferAccessMode::READ;
        bool is_error = false;
        bool is_atomic = false;
    };

    std::unordered_map<uint64_t, EdgeMetadata> edge_meta_cache;

    [[nodiscard]] uint64_t _hash_edge(const godot::StringName& p_from, int p_from_port, const godot::StringName& p_to, int p_to_port) const;
    [[nodiscard]] godot::Vector2 _evaluate_bezier(
            const godot::Vector2& p0,
            const godot::Vector2& p1,
            const godot::Vector2& p2,
            const godot::Vector2& p3,
            float t) const;

protected:
    static void _bind_methods();

    void _notification(int p_what);
    void _update_theme_properties() override;

    void _on_connection_to_empty(const godot::StringName& p_from_node, int p_from_port, const godot::Vector2& p_release_position);
    void _pre_connect_edges() override;

    godot::StringName drag_source_node;
    int drag_source_port = -1;

    void _spawn_node_by_type(int p_type_id) override;

    void _memory_request_connect(const godot::StringName& p_from_node, int p_from_port, const godot::StringName& p_to_node, int p_to_port);
    void _on_grant_window_payload_submitted(const godot::StringName& p_node_name, const godot::PackedInt32Array& p_buffer_ids);
    void _on_node_memory_grant_requested(godot::Object* p_node);
    void _on_buffer_names_requested(godot::Object* p_node, const godot::Array& p_buffer_ids);
    void _on_active_grants_requested(godot::Object* p_node);

    [[nodiscard]] bool _validate_write_collision(const godot::StringName& p_to_node, int p_to_port, core::BufferAccessMode p_incoming_mode);
    [[nodiscard]] bool _validate_fork_grant(const godot::StringName& p_from_node, int p_from_port, const godot::StringName& p_to_node, int p_to_port);

    void _draw_custom_edges();
    void _refresh_edge_cache();

public:
    MemoryGraphEdit() = default;
    ~MemoryGraphEdit() override = default;

    void _ready() override;

    /** @brief Sets the Core `NodeID -> UI StringName` lookup map used for live telemetry routing. */
    void set_telemetry_mapping(const godot::Dictionary& p_map);
    /** @brief Pushes a `MemoryGrantInspector` telemetry snapshot onto the UI node matching `p_core_id`. */
    void push_telemetry(int p_core_id, const godot::Ref<MemoryGrantInspector>& p_inspector);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
