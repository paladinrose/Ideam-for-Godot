#include "godot/images/ui/image_processor_workspace.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/images/ui/image_filter_stack_control.h"
#include "godot/images/ui/image_preview_canvas_control.h"
#include "godot/tools/domain/domain_tool_interface.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

namespace ideam::godot_ext {

uint64_t ImageProcessorWorkspace::shared_instance_id_ = 0ULL;
uint64_t ImageProcessorWorkspace::shared_window_id_   = 0ULL;

void ImageProcessorWorkspace::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_smart_tool", "smart_tool"), &ImageProcessorWorkspace::set_smart_tool);
    ClassDB::bind_method(D_METHOD("get_smart_tool"), &ImageProcessorWorkspace::get_smart_tool);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "smart_tool", PROPERTY_HINT_RESOURCE_TYPE, "ImageProcessorSmartTool"),
        "set_smart_tool",
        "get_smart_tool"
    );

    ClassDB::bind_method(D_METHOD("apply_preset_to_active", "preset_name"), &ImageProcessorWorkspace::apply_preset_to_active);
    ClassDB::bind_method(D_METHOD("export_active_for_materializer"), &ImageProcessorWorkspace::export_active_for_materializer);

    ClassDB::bind_method(D_METHOD("_on_new_pipeline_pressed"), &ImageProcessorWorkspace::_on_new_pipeline_pressed);
    ClassDB::bind_method(D_METHOD("_on_apply_preset_pressed"), &ImageProcessorWorkspace::_on_apply_preset_pressed);
    ClassDB::bind_method(D_METHOD("_on_export_materializer_pressed"), &ImageProcessorWorkspace::_on_export_materializer_pressed);

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("open_image_asset", "resource", "owner"),
        &ImageProcessorWorkspace::open_image_asset,
        DEFVAL(nullptr)
    );

    ADD_SIGNAL(MethodInfo("materializer_set_exported", PropertyInfo(Variant::DICTIONARY, "manifest")));
}

ImageProcessorWorkspace::ImageProcessorWorkspace() {
    set_workspace_id(StringName(WORKSPACE_ID));
    set_help_topic_id(StringName("IdeamImages"));
    set_auto_inspect_active_asset(true);
    smart_tool_.instantiate();
}

ImageProcessorWorkspace::~ImageProcessorWorkspace() {
    if (shared_instance_id_ == get_instance_id()) {
        shared_instance_id_ = 0ULL;
        shared_window_id_   = 0ULL;
    }
}

void ImageProcessorWorkspace::_ready() {
    ToolWorkspace::_ready();

    ensure_sidebar_tab("Pipelines");
    ensure_sidebar_tab("Textures");
    ensure_sidebar_tab("Materializer Sets");

#ifdef TOOLS_ENABLED
    if (tool_context_.is_valid()) {
        if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
                StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
            if (auto *ed_ur = static_cast<EditorUndoRedoManager *>(hook->service_ptr)) {
                tool_context_->set_editor_undo_redo(ed_ur);
            }
        }
    }
#endif
}

void ImageProcessorWorkspace::_populate_command_bar(HBoxContainer *p_custom_actions) {
    if (!p_custom_actions || btn_new_pipeline_ != nullptr) return;

    p_custom_actions->add_child(memnew(VSeparator));

    btn_new_pipeline_ = memnew(Button);
    btn_new_pipeline_->set_text("+ New Pipeline");
    domain_tool::stamp_ui_selector(btn_new_pipeline_, "images.workspace.new_pipeline");
    btn_new_pipeline_->connect("pressed", Callable(this, "_on_new_pipeline_pressed"));
    p_custom_actions->add_child(btn_new_pipeline_);

    preset_opt_ = memnew(OptionButton);
    const PackedStringArray presets = ImageProcessorSmartTool::get_builtin_preset_names();
    for (int64_t i = 0; i < presets.size(); ++i) {
        preset_opt_->add_item(presets[i], static_cast<int32_t>(i));
    }
    domain_tool::stamp_ui_selector(preset_opt_, "images.workspace.preset_select");
    p_custom_actions->add_child(preset_opt_);

    btn_apply_preset_ = memnew(Button);
    btn_apply_preset_->set_text("Apply Preset");
    domain_tool::stamp_ui_selector(btn_apply_preset_, "images.workspace.apply_preset");
    btn_apply_preset_->connect("pressed", Callable(this, "_on_apply_preset_pressed"));
    p_custom_actions->add_child(btn_apply_preset_);

    btn_export_mat_ = memnew(Button);
    btn_export_mat_->set_text("Export to Materializer");
    domain_tool::stamp_ui_selector(btn_export_mat_, "images.workspace.export_materializer");
    btn_export_mat_->connect("pressed", Callable(this, "_on_export_materializer_pressed"));
    p_custom_actions->add_child(btn_export_mat_);
}

Control *ImageProcessorWorkspace::_create_domain_control_for_asset(const Ref<Resource> &p_asset) {
    if (!p_asset.is_valid()) return nullptr;

    if (Object::cast_to<ImageProcessingAssetResource>(p_asset.ptr()) != nullptr) {
        auto *ctrl = memnew(ImageFilterStackControl);
        ctrl->bind_domain_asset(p_asset, tool_context_);
        return ctrl;
    }
    if (Object::cast_to<Texture2D>(p_asset.ptr()) != nullptr ||
        Object::cast_to<Image>(p_asset.ptr()) != nullptr) {
        auto *ctrl = memnew(ImagePreviewCanvasControl);
        ctrl->bind_domain_asset(p_asset, tool_context_);
        return ctrl;
    }

    return ToolWorkspace::_create_domain_control_for_asset(p_asset);
}

void ImageProcessorWorkspace::set_smart_tool(const Ref<ImageProcessorSmartTool> &p_tool) {
    smart_tool_ = p_tool;
    if (smart_tool_.is_null()) {
        smart_tool_.instantiate();
    }
}

bool ImageProcessorWorkspace::apply_preset_to_active(const String &p_preset_name) {
    if (smart_tool_.is_null()) {
        smart_tool_.instantiate();
    }

    Ref<ImageProcessingAssetResource> target;
    if (active_asset_.is_valid()) {
        if (auto *proc = Object::cast_to<ImageProcessingAssetResource>(active_asset_.ptr())) {
            target = Ref<ImageProcessingAssetResource>(proc);
        }
    }
    if (target.is_null()) {
        target.instantiate();
        target->set_asset_name(p_preset_name);
        if (active_asset_.is_valid()) {
            if (auto *tex = Object::cast_to<Texture2D>(active_asset_.ptr())) {
                target->set_source_texture(Ref<Texture2D>(tex));
            }
        }
        open_asset(target, "Pipelines");
    }

    const bool applied = smart_tool_->apply_preset_to_asset(target, p_preset_name, tool_context_);
    if (applied && tool_context_.is_valid()) {
        tool_context_->mark_asset_dirty(target, true);
    }
    return applied;
}

Dictionary ImageProcessorWorkspace::export_active_for_materializer() {
    Dictionary empty;
    empty["success"] = false;
    if (active_asset_.is_null()) {
        return empty;
    }

    auto *proc = Object::cast_to<ImageProcessingAssetResource>(active_asset_.ptr());
    if (!proc) {
        return empty;
    }
    if (smart_tool_.is_null()) {
        smart_tool_.instantiate();
    }
    const Dictionary manifest = smart_tool_->export_asset_to_materializer(
        Ref<ImageProcessingAssetResource>(proc),
        tool_context_
    );
    if (static_cast<bool>(manifest.get("success", false))) {
        emit_signal("materializer_set_exported", manifest);
    }
    return manifest;
}

void ImageProcessorWorkspace::_on_new_pipeline_pressed() {
    Ref<ImageProcessingAssetResource> asset;
    asset.instantiate();
    asset->set_asset_name("Image Pipeline");
    open_asset(asset, "Pipelines");
}

void ImageProcessorWorkspace::_on_apply_preset_pressed() {
    if (!preset_opt_ || preset_opt_->get_item_count() <= 0) return;
    const int32_t sel = preset_opt_->get_selected();
    if (sel < 0) return;
    apply_preset_to_active(preset_opt_->get_item_text(sel));
}

void ImageProcessorWorkspace::_on_export_materializer_pressed() {
    export_active_for_materializer();
}

ImageProcessorWorkspace *ImageProcessorWorkspace::get_or_create_shared_workspace(Control *p_owner) {
    if (p_owner) {
        for (int i = 0; i < p_owner->get_child_count(); ++i) {
            if (auto *existing = Object::cast_to<ImageProcessorWorkspace>(p_owner->get_child(i))) {
                return existing;
            }
        }
        auto *embedded = memnew(ImageProcessorWorkspace);
        p_owner->add_child(embedded);
        return embedded;
    }

    auto *existing_inst = (shared_instance_id_ != 0ULL)
        ? Object::cast_to<ImageProcessorWorkspace>(ObjectDB::get_instance(shared_instance_id_))
        : nullptr;
    auto *existing_win = (shared_window_id_ != 0ULL)
        ? Object::cast_to<Window>(ObjectDB::get_instance(shared_window_id_))
        : nullptr;

    if (existing_inst && existing_win) {
        tool_ui::focus_or_popup_window(existing_win);
        return existing_inst;
    }

    auto *inst = memnew(ImageProcessorWorkspace);
    Window *win = ToolWorkspace::create_workspace_window(
        inst,
        "Ideam Image Processor Workspace",
        Vector2i(1180, 740)
    );
    shared_instance_id_ = inst ? inst->get_instance_id() : 0ULL;
    shared_window_id_   = win ? win->get_instance_id() : 0ULL;
    return inst;
}

void ImageProcessorWorkspace::open_image_asset(const Ref<Resource> &p_resource, Control *p_owner) {
    if (ImageProcessorWorkspace *ws = get_or_create_shared_workspace(p_owner)) {
        if (p_resource.is_valid()) {
            ws->open_asset(p_resource);
        }
    }
}

} // namespace ideam::godot_ext
