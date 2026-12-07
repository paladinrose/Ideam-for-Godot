#ifdef TOOLS_ENABLED

#include "godot/images/editor/images_inspector.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/images/image_pipeline_step_resource.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/images/ui/image_processor_workspace.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void ImagesInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("_on_open_in_workspace_pressed"), &ImagesInspector::_on_open_in_workspace_pressed);
    ClassDB::bind_method(D_METHOD("_on_export_for_materializer_pressed"), &ImagesInspector::_on_export_for_materializer_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &ImagesInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *ImagesInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool ImagesInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) return false;
    return godot::Object::cast_to<ImageProcessingAssetResource>(p_object) != nullptr ||
           godot::Object::cast_to<ImagePipelineStepResource>(p_object) != nullptr ||
           godot::Object::cast_to<godot::Image>(p_object) != nullptr ||
           godot::Object::cast_to<godot::Texture2D>(p_object) != nullptr;
}

void ImagesInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) return;

    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());
    summary_label_id_  = godot::ObjectID();

    tool_ui::InspectorHeaderSpec spec;
    spec.title                = "IdeamImages — Image Processor";
    spec.header_selector      = "images.inspector.header";
    spec.open_button_text     = "Open in Image Processor";
    spec.open_button_tooltip  = "Open this image or pipeline asset in the Image Processor Workspace";
    spec.open_button_selector = "images.inspector.open_workspace";
    spec.on_open_pressed      = godot::Callable(this, "_on_open_in_workspace_pressed");
    spec.help_tooltip         = "Open IdeamTutorials help for IdeamImages";
    spec.help_button_selector = "images.inspector.help";
    spec.on_help_pressed      = godot::Callable(this, "_on_help_pressed");
    tool_ui::add_inspector_header_bar(this, spec);

    if (auto *asset = godot::Object::cast_to<ImageProcessingAssetResource>(p_object)) {
        godot::VBoxContainer *sec = tool_ui::create_inspector_section(nullptr, "", "images.inspector.summary");
        auto *lbl = memnew(godot::Label);
        lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);
        lbl->set_text(godot::vformat(
            "Steps: %d | Target Slot: %s | Export: %s/%s_*.%s",
            asset->get_steps().size(),
            ImageProcessingAssetResource::get_slot_suffix(asset->get_target_slot()),
            asset->get_export_directory(),
            asset->get_material_set_name(),
            asset->get_export_format()
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this,
            "Export for Materializer",
            "Evaluate pipeline and export Materializer-compatible PBR textures",
            godot::Callable(this, "_on_export_for_materializer_pressed"),
            "images.inspector.export_materializer"
        );
    }
}

void ImagesInspector::_on_open_in_workspace_pressed() {
    if (!current_object_id_.is_valid()) return;
    godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_);
    auto *res = godot::Object::cast_to<godot::Resource>(obj);
    if (!res) return;
    ImageProcessorWorkspace::open_image_asset(godot::Ref<godot::Resource>(res));
}

void ImagesInspector::_on_export_for_materializer_pressed() {
    if (!current_object_id_.is_valid()) return;
    godot::Object *obj = godot::ObjectDB::get_instance(current_object_id_);
    auto *asset = godot::Object::cast_to<ImageProcessingAssetResource>(obj);
    if (!asset) return;

    const godot::Dictionary manifest = asset->export_for_materializer();
    if (summary_label_id_.is_valid()) {
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            if (static_cast<bool>(manifest.get("success", false))) {
                const godot::PackedStringArray saved = manifest.get("saved_files", godot::PackedStringArray());
                lbl->set_text(godot::vformat("Exported %d file(s) to %s", saved.size(), godot::String(manifest.get("export_directory", ""))));
            } else {
                lbl->set_text("Export failed: assign a valid source texture or image path.");
            }
        }
    }
}

void ImagesInspector::_on_help_pressed() {
    if (godot::Ref<ToolContext> ctx = get_tool_context(); ctx.is_valid()) {
        ctx->request_help(godot::StringName("IdeamImages"), "images.inspector.header");
        return;
    }
    ToolRegistry::get_singleton().dispatch_help_request(
        godot::StringName("IdeamImages"),
        "images.inspector.header",
        godot::Dictionary()
    );
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
