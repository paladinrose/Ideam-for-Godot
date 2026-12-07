#ifdef TOOLS_ENABLED

#include "godot/design/editor/design_inspector.h"

#include "godot/design/design_undo_helper.h"
#include "godot/design/ui/design_composer.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

void DesignInspector::_bind_methods() {
    using namespace godot;
    ClassDB::bind_method(
        D_METHOD("_on_open_in_design_composer", "resource"),
        &DesignInspector::_on_open_in_design_composer
    );
    ClassDB::bind_method(
        D_METHOD("_on_help_pressed", "topic_id"),
        &DesignInspector::_on_help_pressed
    );
}

void DesignInspector::_on_open_in_design_composer(const godot::Ref<godot::Resource> &p_resource) {
    if (p_resource.is_valid()) {
        DesignComposer::open_design_resource(p_resource);
    }
}

void DesignInspector::_on_help_pressed(const godot::StringName &p_topic_id) {
    godot::Dictionary ctx;
    ctx["plugin"] = "IdeamDesign";
    ToolRegistry::get_singleton().dispatch_help_request(p_topic_id, "design.inspector.header", ctx);
}

godot::EditorUndoRedoManager *DesignInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return nullptr;
}

bool DesignInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<Style3DResource>(p_object) != nullptr ||
           godot::Object::cast_to<Theme3DResource>(p_object) != nullptr ||
           godot::Object::cast_to<ParametricAssemblyRecipeResource>(p_object) != nullptr ||
           godot::Object::cast_to<ParametricAssemblyNode3D>(p_object) != nullptr ||
           godot::Object::cast_to<BlueprintResource>(p_object) != nullptr ||
           godot::Object::cast_to<FormScaffoldResource>(p_object) != nullptr ||
           godot::Object::cast_to<ProportionRulerGraphResource>(p_object) != nullptr ||
           godot::Object::cast_to<FormScaffoldNode3D>(p_object) != nullptr ||
           godot::Object::cast_to<Container3D>(p_object) != nullptr ||
           godot::Object::cast_to<Socket3D>(p_object) != nullptr ||
           godot::Object::cast_to<SemanticStructure3D>(p_object) != nullptr ||
           godot::Object::cast_to<MetamorphicMutationResource>(p_object) != nullptr;
}

void DesignInspector::_parse_begin(godot::Object *p_object) {
    using namespace godot;
    if (!p_object) {
        return;
    }

    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    // Reuse shared ToolContext/ToolRegistry IdeamUndoRedo across Inspector & 3D Gizmos.
    Ref<IdeamUndoRedo> ur = resolve_shared_undo_redo();
    if (ur.is_null() || ur->get_editor_undo_redo() == nullptr) {
        ur = design::detail::resolve_design_undo_redo();
    }
    if (auto *sc = Object::cast_to<FormScaffoldResource>(p_object)) {
        sc->set_undo_redo(ur);
    } else if (auto *rg = Object::cast_to<ProportionRulerGraphResource>(p_object)) {
        rg->set_undo_redo(ur);
    }

    auto *bar = memnew(HBoxContainer);
    bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(bar, "design.inspector.header");

    auto *header = memnew(Label);
    header->set_text(godot::String("IdeamDesign — ") + p_object->get_class());
    header->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    bar->add_child(header);

    Ref<Resource> open_target;
    if (auto *res = Object::cast_to<Resource>(p_object)) {
        open_target = Ref<Resource>(res);
    } else if (auto *node = Object::cast_to<FormScaffoldNode3D>(p_object)) {
        open_target = node->get_scaffold();
    } else if (auto *prop_c = Object::cast_to<ProportionContainer3D>(p_object)) {
        open_target = prop_c->get_ruler_graph();
    }

    if (open_target.is_valid()) {
        auto *open_btn = memnew(Button);
        open_btn->set_text("Open in DesignComposer");
        open_btn->set_tooltip_text("Author blueprints, Loomis scaffolds, proportion rulers, and 3D themes in DesignComposer.");
        domain_tool::stamp_ui_selector(open_btn, "design.inspector.open_composer_btn");
        open_btn->connect("pressed", Callable(this, "_on_open_in_design_composer").bind(open_target));
        bar->add_child(open_btn);
    }

    auto *help_btn = memnew(Button);
    help_btn->set_text("?");
    help_btn->set_tooltip_text("Open IdeamTutorials help for IdeamDesign");
    domain_tool::stamp_ui_selector(help_btn, "design.inspector.help_btn");
    help_btn->connect("pressed", Callable(this, "_on_help_pressed").bind(StringName(p_object->get_class())));
    bar->add_child(help_btn);

    add_custom_control(bar);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
