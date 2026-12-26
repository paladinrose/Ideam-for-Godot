#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file palette_budget_resource_inspector.h
 * @brief Custom `EditorInspectorPlugin` mounting `PaletteBudgetEditorControl` directly inside
 *        Godot's Inspector for `PaletteBudgetResource` assets (including inline slots).
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

/**
 * @brief EditorInspectorPlugin replacing raw `swatches` and `tier_clamps` dumps with
 *        `PaletteBudgetEditorControl`.
 */
class IDEAM_FOUNDATION_API PaletteBudgetResourceInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(PaletteBudgetResourceInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods() {}

public:
    PaletteBudgetResourceInspector() = default;
    ~PaletteBudgetResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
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
