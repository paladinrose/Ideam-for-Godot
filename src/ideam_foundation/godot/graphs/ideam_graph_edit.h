#pragma once

/**
 * @file ideam_graph_edit.h
 * @brief GraphEdit canvas routing visual authoring commands into an `IdeamGraphResource` blueprint.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/graphs/ideam_graph_node.h"
#include "godot/graphs/ideam_graph_resource.h"

#include <godot_cpp/classes/graph_edit.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base canvas coordinating `IdeamGraphNode` presentation and topology mutations on `IdeamGraphResource`.
 */
class IDEAM_FOUNDATION_API IdeamGraphEdit : public godot::GraphEdit {
    GDCLASS(IdeamGraphEdit, godot::GraphEdit)

protected:
    godot::Ref<IdeamGraphResource> current_blueprint;

    godot::PopupMenu* context_popup = nullptr;
    godot::Vector2 popup_position;
    IdeamGraphNode* context_node = nullptr;

    bool is_syncing_ui = false;

    static void _bind_methods();

    void _notification(int p_what);
    virtual void _update_theme_properties();
    void _on_node_property_changed(const godot::StringName& p_node_name, const godot::StringName& p_property_name, const godot::Variant& p_new_value);
    void _on_node_connections_requested(godot::Object* p_node);

    void _request_connect(const godot::StringName& p_from_node, int p_from_port, const godot::StringName& p_to_node, int p_to_port);
    void _request_disconnect(const godot::StringName& p_from_node, int p_from_port, const godot::StringName& p_to_node, int p_to_port);
    void _on_context_click(const godot::Vector2& p_at);
    void _show_popup(const godot::Vector2& p_at, bool p_from_empty = false);
    void _popup_select(int p_id);
    void _frame_attached(const godot::StringName& p_element, const godot::StringName& p_frame);
    void _frame_detached(const godot::StringName& p_element, const godot::StringName& p_frame);

    void _on_end_node_move();

    void _on_blueprint_changed();
    virtual void _pre_connect_edges() {}

    void _create_popup();
    virtual IdeamGraphNode* _create_graph_node(const godot::Ref<IdeamGraphNodeResource>& p_node_res);

    [[nodiscard]] virtual godot::TypedArray<godot::String> _get_new_node_types() const;
    virtual void _spawn_node_by_type(int p_type_id);

public:
    IdeamGraphEdit() = default;
    ~IdeamGraphEdit() override = default;

    enum ContextMenuIDs {
        MENU_SPAWN_NODE_START = 100,
        MENU_CREATE_GROUP = 10,
        MENU_REMOVE_GROUP = 11
    };

    void _ready() override;

    /** @brief Opens the per-node context menu for `p_node`. */
    void node_context_clicked(godot::Object* p_node);

    /** @brief Attaches an `IdeamGraphResource` blueprint and synchronizes canvas nodes and edges. */
    void set_blueprint(const godot::Ref<IdeamGraphResource>& p_blueprint);
    /** @brief Returns the currently attached `IdeamGraphResource` blueprint. */
    [[nodiscard]] godot::Ref<IdeamGraphResource> get_blueprint() const { return current_blueprint; }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
