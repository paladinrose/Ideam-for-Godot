#pragma once

/**
 * @file ideam_graph_node.h
 * @brief Visual GraphNode presentation layer backed by an `IdeamGraphNodeResource`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/graphs/ideam_graph_node_resource.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/graph_node.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/style_box.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <map>

namespace ideam::godot_ext {

/**
 * @brief Visual View component representing a node in the Ideam DOD authoring graph.
 */
class IDEAM_FOUNDATION_API IdeamGraphNode : public godot::GraphNode {
    GDCLASS(IdeamGraphNode, godot::GraphNode)

public:
    enum NodeFrameState {
        FRAME_DEFAULT,
        FRAME_SELECTED,
        FRAME_CONTEXT_HOVER,
        FRAME_LOCKED,
        FRAME_ERROR
    };

    enum PortState {
        PORT_EMPTY,
        PORT_CONNECTED,
        PORT_LOCKED,
        PORT_ERROR
    };

protected:
    godot::Ref<IdeamGraphNodeResource> node_resource;

    bool is_locked_state = false;
    bool is_error_state = false;
    bool is_context_hovered = false;
    bool is_updating_theme = false;
    bool ui_built = false;

    std::map<int, PortState> left_port_states;
    std::map<int, PortState> right_port_states;

    godot::HBoxContainer* badge_container = nullptr;
    godot::Button* lock_btn = nullptr;

    void _on_lock_toggled();
    void _set_controls_disabled(godot::Node* p_node, bool p_disabled);
    [[nodiscard]] godot::Color _get_color_for_port_state(PortState p_state) const;

    static void _bind_methods();

    void _emit_context_request();

    virtual void _build_ui();
    virtual void _update_theme_properties();

    void _notification(int p_what);

    /** @brief Notifies the parent `IdeamGraphEdit` that a user edited a resource property. */
    void emit_property_changed(const godot::StringName& p_property_name, const godot::Variant& p_new_value);

public:
    IdeamGraphNode() = default;
    ~IdeamGraphNode() override = default;

    void _ready() override;
    void _gui_input(const godot::Ref<godot::InputEvent>& p_event) override;

    /** @brief Binds the authoring resource and constructs child UI/ports. */
    void initialize(const godot::Ref<IdeamGraphNodeResource>& p_node_res);

    /** @brief Synchronizes mutable data-driven visual state from `p_node_res` without rebuilding children. */
    virtual void update_from_resource(const godot::Ref<IdeamGraphNodeResource>& p_node_res);

    /** @brief Returns the backing `IdeamGraphNodeResource`. */
    [[nodiscard]] godot::Ref<IdeamGraphNodeResource> get_node_resource() const { return node_resource; }

    /** @brief Returns the canonical node identifier stored in the authoring resource. */
    [[nodiscard]] godot::StringName get_blueprint_id() const;

    /** @brief Locks or unlocks node editing and visually styles the locked frame. */
    void set_locked(bool p_locked);
    /** @brief Returns `true` when this node is locked against user edits. */
    [[nodiscard]] bool get_locked() const { return is_locked_state; }

    /** @brief Toggles visual error highlighting on this node. */
    void set_error_state(bool p_error);
    /** @brief Returns `true` when the node is in an error state. */
    [[nodiscard]] bool get_error_state() const { return is_error_state; }

    /** @brief Sets context-menu hover highlighting on this node. */
    void set_context_hover(bool p_hovered);
    /** @brief Returns `true` while hovered by an active context menu. */
    [[nodiscard]] bool get_context_hover() const { return is_context_hovered; }

    /** @brief Attaches a badge control to the node titlebar container. */
    void add_badge(godot::Control* badge);
    /** @brief Detaches a badge control from the node titlebar container. */
    void remove_badge(godot::Control* badge);
    /** @brief Removes and queues for deletion all badge controls. */
    void clear_badges();

    /** @brief Applies theme color feedback to a specific slot side based on `PortState`. */
    void update_port_state(int p_slot_index, bool p_is_left, PortState p_state);

    /** @brief Receives edge connection metadata sent by the parent `IdeamGraphEdit`. */
    virtual void receive_connection_info(const godot::Dictionary& p_info);
    /** @brief Emits `connections_requested` so the parent `IdeamGraphEdit` sends connection info. */
    void request_connections();

    /** @brief Returns context-menu option labels shown when right-clicking this node. */
    virtual godot::TypedArray<godot::String> get_context_menu_options() const;
    /** @brief Handles selection of a node context-menu option by index. */
    virtual void select_context_menu_option(int p_option_id);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
