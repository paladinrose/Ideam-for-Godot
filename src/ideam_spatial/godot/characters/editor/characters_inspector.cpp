#ifdef TOOLS_ENABLED

#include "godot/characters/editor/characters_inspector.h"

#include "godot/characters/body_plan_resource.h"
#include "godot/characters/character_workflow_orchestrator.h"
#include "godot/characters/data_oriented_characters.h"
#include "godot/characters/loomis_character_3d_resource.h"
#include "godot/characters/loomis_character_node_3d.h"
#include "godot/characters/ui/character_modeler.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

void CharactersInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(
        D_METHOD("_on_open_in_character_modeler", "resource"),
        &CharactersInspector::_on_open_in_character_modeler
    );
    ClassDB::bind_method(
        D_METHOD("_on_help_pressed", "topic_id"),
        &CharactersInspector::_on_help_pressed
    );
}

void CharactersInspector::_on_open_in_character_modeler(const godot::Ref<godot::Resource> &p_resource) {
    if (p_resource.is_valid()) {
        CharacterModeler::open_character_resource(p_resource);
    }
}

void CharactersInspector::_on_help_pressed(const godot::StringName &p_topic_id) {
    godot::Dictionary ctx;
    ctx["plugin"] = "IdeamCharacters";
    ToolRegistry::get_singleton().dispatch_help_request(p_topic_id, "characters.inspector.header", ctx);
}

godot::EditorUndoRedoManager *CharactersInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool CharactersInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) return false;
    return p_object->is_class("BodyPlanResource") ||
           p_object->is_class("LoomisCharacter3DResource") ||
           p_object->is_class("CharacterGalleryBankResource") ||
           p_object->is_class("LoomisCharacterNode3D") ||
           p_object->is_class("CharacterApparelResource") ||
           p_object->is_class("DataOrientedCharacters") ||
           p_object->is_class("CharacterWorkflowOrchestrator");
}

void CharactersInspector::_parse_begin(godot::Object *p_object) {
    using namespace godot;
    if (!p_object) return;

    IdeamEditorInspectorPlugin::_parse_begin(p_object);

    Ref<IdeamUndoRedo> ur = resolve_shared_undo_redo();
    if (auto *bp = Object::cast_to<BodyPlanResource>(p_object)) {
        bp->set_undo_redo(ur);
    } else if (auto *ci = Object::cast_to<LoomisCharacter3DResource>(p_object)) {
        ci->set_undo_redo(ur);
    }

    Ref<Resource> target_res;
    if (auto *wf = Object::cast_to<CharacterWorkflowOrchestrator>(p_object)) {
        target_res = wf->get_character_resource().is_valid()
            ? Ref<Resource>(wf->get_character_resource())
            : Ref<Resource>(wf->get_body_plan());
    } else if (auto *direct_res = Object::cast_to<Resource>(p_object)) {
        target_res = Ref<Resource>(direct_res);
    } else if (auto *char_node = Object::cast_to<LoomisCharacterNode3D>(p_object)) {
        target_res = char_node->get_character_resource();
    } else if (auto *dod_char = Object::cast_to<DataOrientedCharacters>(p_object)) {
        target_res = dod_char->get_active_character();
    }

    auto *bar = memnew(HBoxContainer);
    bar->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    domain_tool::stamp_ui_selector(bar, "characters.inspector.header");

    auto *lbl = memnew(Label);
    lbl->set_text(godot::String("IdeamCharacters (") + p_object->get_class() + godot::String(")"));
    lbl->set_h_size_flags(Control::SIZE_EXPAND_FILL);
    bar->add_child(lbl);

    if (target_res.is_valid()) {
        auto *open_btn = memnew(Button);
        open_btn->set_text("Open in CharacterModeler");
        open_btn->set_tooltip_text("Open in the dual-mode CharacterModeler (Plan Authoring + Character Generator + Pipeline).");
        domain_tool::stamp_ui_selector(open_btn, "characters.inspector.open_modeler_btn");
        open_btn->connect("pressed", Callable(this, "_on_open_in_character_modeler").bind(target_res));
        bar->add_child(open_btn);
    }

    auto *help_btn = memnew(Button);
    help_btn->set_text("?");
    help_btn->set_tooltip_text("Open IdeamTutorials help for IdeamCharacters");
    domain_tool::stamp_ui_selector(help_btn, "characters.inspector.help_btn");
    help_btn->connect("pressed", Callable(this, "_on_help_pressed").bind(StringName(p_object->get_class())));
    bar->add_child(help_btn);

    add_custom_control(bar);
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
