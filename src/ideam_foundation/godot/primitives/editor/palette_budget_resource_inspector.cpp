#ifdef TOOLS_ENABLED

#include "godot/primitives/editor/palette_budget_resource_inspector.h"

#include "godot/primitives/palette_budget_resource.h"
#include "godot/primitives/ui/palette_budget_editor_control.h"

namespace ideam::godot_ext {

bool PaletteBudgetResourceInspector::_can_handle(godot::Object *p_object) const {
    return p_object != nullptr && godot::Object::cast_to<PaletteBudgetResource>(p_object) != nullptr;
}

void PaletteBudgetResourceInspector::_parse_begin(godot::Object *p_object) {
    auto *palette = godot::Object::cast_to<PaletteBudgetResource>(p_object);
    if (!palette) {
        return;
    }
    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    auto *ctrl = memnew(PaletteBudgetEditorControl);
    ctrl->set_custom_minimum_size(godot::Vector2(0.0f, 380.0f));
    ctrl->bind_domain_asset(godot::Ref<PaletteBudgetResource>(palette), get_tool_context());
    add_custom_control(ctrl);
}

bool PaletteBudgetResourceInspector::_parse_property(
        godot::Object *p_object,
        godot::Variant::Type p_type,
        const godot::String &p_name,
        godot::PropertyHint p_hint_type,
        const godot::String &p_hint_string,
        godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
        bool p_wide) {
    (void)p_type;
    (void)p_hint_type;
    (void)p_hint_string;
    (void)p_usage_flags;
    (void)p_wide;

    if (p_object && godot::Object::cast_to<PaletteBudgetResource>(p_object) != nullptr) {
        if (p_name == "swatches" || p_name == "tier_clamps") {
            return true;
        }
    }
    return false;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
