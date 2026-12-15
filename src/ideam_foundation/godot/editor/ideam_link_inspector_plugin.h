#pragma once

/**
 * @file ideam_link_inspector_plugin.h
 * @brief Universal EditorInspectorPlugin rendering `IdeamResourceLink` and `Array[IdeamResourceLink]`
 *        properties using `IdeamResourceLinkControl` across all Ideam packs.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/controls/ideam_resource_link_control.h"
#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/classes/editor_inspector_plugin.hpp>
#include <godot_cpp/classes/editor_property.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext {

/**
 * @brief `EditorProperty` wrapper hosting an `IdeamResourceLinkControl` for single link fields.
 */
class IDEAM_FOUNDATION_API IdeamLinkEditorProperty : public godot::EditorProperty {
    GDCLASS(IdeamLinkEditorProperty, godot::EditorProperty)

private:
    IdeamResourceLinkControl *control_ = nullptr;
    godot::StringName expected_class_;
    bool updating_ = false;

    void _on_control_link_changed(const godot::Ref<IdeamResourceLink> &p_link);

protected:
    static void _bind_methods();

public:
    IdeamLinkEditorProperty() = default;
    ~IdeamLinkEditorProperty() override = default;

    void setup(const godot::StringName &p_expected_class);
    void _update_property() override;
};

/**
 * @brief `EditorProperty` wrapper hosting a typed array of `IdeamResourceLinkControl` rows with drop-to-append.
 */
class IDEAM_FOUNDATION_API IdeamLinkArrayEditorProperty : public godot::EditorProperty {
    GDCLASS(IdeamLinkArrayEditorProperty, godot::EditorProperty)

private:
    godot::VBoxContainer *container_     = nullptr;
    godot::VBoxContainer *rows_box_      = nullptr;
    godot::Label *header_label_          = nullptr;
    godot::StringName expected_class_;
    bool updating_ = false;

    void _rebuild_rows(const godot::TypedArray<IdeamResourceLink> &p_links);
    godot::TypedArray<IdeamResourceLink> _read_edited_array();
    void _commit_array(const godot::TypedArray<IdeamResourceLink> &p_links);

    void _on_add_pressed();
    void _on_row_link_changed(const godot::Ref<IdeamResourceLink> &p_link, int p_index);
    void _on_row_remove_pressed(int p_index);
    bool _on_header_can_drop(const godot::Vector2 &p_at_position, const godot::Variant &p_data) const;
    void _on_header_drop(const godot::Vector2 &p_at_position, const godot::Variant &p_data);

protected:
    static void _bind_methods();

public:
    IdeamLinkArrayEditorProperty() = default;
    ~IdeamLinkArrayEditorProperty() override = default;

    void setup(const godot::StringName &p_expected_class);
    void _update_property() override;
};

/**
 * @brief Universal inspector plugin replacing raw `IdeamResourceLink` sub-resource pickers with link cards.
 */
class IDEAM_FOUNDATION_API IdeamLinkInspectorPlugin : public godot::EditorInspectorPlugin {
    GDCLASS(IdeamLinkInspectorPlugin, godot::EditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    IdeamLinkInspectorPlugin() = default;
    ~IdeamLinkInspectorPlugin() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;

    bool _parse_property(
            godot::Object *p_object,
            godot::Variant::Type p_type,
            const godot::String &p_name,
            godot::PropertyHint p_hint_type,
            const godot::String &p_hint_string,
            godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
            bool p_wide) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
