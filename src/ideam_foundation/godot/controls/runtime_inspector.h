#pragma once

/**
 * @file runtime_inspector.h
 * @brief Trans-environment property inspector supporting DOD logic schemas and live Godot Objects.
 *
 * Builds editable controls from `get_ui_properties()` schema arrays or `Object::get_property_list()`,
 * supports nested struct/array paths, routes mutations through `IdeamUndoRedo` when provided, and
 * dispatches resource selection between `EditorFileDialog` (`#ifdef TOOLS_ENABLED`) and
 * `RuntimeResourcePicker`.
 *
 * @note Thread-safety: Scene-tree Control; must be mutated on the Godot main thread.
 */

#include "export.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace godot {
class Button;
class Object;
class VBoxContainer;
} // namespace godot

namespace ideam::godot_ext {

/**
 * @brief Dynamic property-grid inspector usable in both the Godot editor and exported runtimes.
 */
class IDEAM_FOUNDATION_API RuntimeInspector : public godot::ScrollContainer {
    GDCLASS(RuntimeInspector, godot::ScrollContainer)

private:
    godot::VBoxContainer *content = nullptr;
    // Cached resolved type for properties requesting the dynamic "T" type
    godot::Variant::Type current_t_type = godot::Variant::NIL;

    // Internal state cache to handle deep mutations (like Arrays of Structs)
    godot::Dictionary cached_state;
    godot::ObjectID inspected_object_id_;
    godot::Ref<IdeamUndoRedo> undo_redo_;

    [[nodiscard]] godot::Variant _get_cached_or_fallback(const godot::StringName &p_prop_name, const godot::Variant &p_fallback) const;

protected:
    static void _bind_methods();

    // UI Generation Routers
    godot::Control *_create_control_for_property(const godot::Dictionary &p_prop, const godot::Variant &p_current_value);

    godot::Control *_create_bool_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_spinbox(const godot::Dictionary &p_prop, const godot::Variant &p_value, bool p_is_float);
    godot::Control *_create_enum_dropdown(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_bitfield_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_vector_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value, int p_dimensions, bool p_is_integer);
    godot::Control *_create_color_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_packed_color_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_array_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_resource_picker(const godot::Dictionary &p_prop, const godot::Variant &p_value);
    godot::Control *_create_struct_edit(const godot::Dictionary &p_prop, const godot::Variant &p_value);

    // Array Struct Mutators
    void _on_array_element_added(const godot::StringName &p_array_name, const godot::Array &p_schema);
    void _on_array_element_removed(const godot::StringName &p_array_name, int p_index);

    // Bound Callbacks for specific Godot UI components
    void _on_bool_toggled(bool p_pressed, const godot::StringName &p_prop_name);
    void _on_spinbox_value_changed(double p_value, const godot::StringName &p_prop_name);
    void _on_hex_text_submitted(const godot::String &p_text, const godot::StringName &p_prop_name);
    void _on_option_item_selected(int p_index, const godot::StringName &p_prop_name, godot::Object *p_btn);
    void _on_bitfield_toggled(bool p_pressed, const godot::StringName &p_prop_name, int p_bit_index, int p_current_mask);
    void _on_vector_component_changed(double p_value, const godot::StringName &p_prop_name, int p_component, godot::Variant p_current_vector);
    void _on_color_changed(const godot::Color &p_color, const godot::StringName &p_prop_name);
    void _on_packed_color_changed(const godot::Color &p_color, const godot::StringName &p_prop_name);

    // Resource picker handlers
    void _on_resource_picker_pressed(const godot::StringName &p_prop_name, const godot::String &p_hint_string, godot::Button *p_button);
    void _on_resource_file_selected(const godot::String &p_path, const godot::StringName &p_prop_name, const godot::String &p_hint_string, godot::Button *p_button);

    // Editor vs Runtime modal dispatchers
    void _show_editor_resource_dialog(const godot::StringName &p_prop_name, const godot::String &p_hint_string, godot::Button *p_button);
    void _show_runtime_resource_dialog(const godot::StringName &p_prop_name, const godot::String &p_hint_string, godot::Button *p_button);

    // The universal exit funnel, capable of resolving deep struct paths
    void _emit_property_changed(const godot::StringName &p_prop_name, const godot::Variant &p_value);

public:
    RuntimeInspector() = default;
    ~RuntimeInspector() override = default;

    /** @brief Removes all generated property rows from the inspector container. */
    void clear_inspector();

    /**
     * @brief Parses DOD logic property descriptors and builds the inspector UI.
     * @param p_properties Array of property descriptor dictionaries returned by `get_ui_properties()`.
     * @param p_state Dictionary of current parameter values used to populate controls.
     * @param p_resolved_t Concrete `Variant::Type` substituted for properties typed as `"T"`.
     */
    void build_inspector(const godot::Array &p_properties, const godot::Dictionary &p_state, godot::Variant::Type p_resolved_t);

    /**
     * @brief Introspects any Godot Object/Node via `get_property_list()` and builds an editable inspector.
     * @param p_target Target object to inspect (may be `nullptr` to clear).
     * @param p_undo_redo Optional `IdeamUndoRedo` facade used to record property edits.
     */
    void inspect_object(godot::Object *p_target, const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>());
};

} // namespace ideam::godot_ext
