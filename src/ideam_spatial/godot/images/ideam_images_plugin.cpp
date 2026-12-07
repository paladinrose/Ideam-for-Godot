#ifdef TOOLS_ENABLED

#include "godot/images/ideam_images_plugin.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/images/image_processor_smart_tool.h"
#include "godot/images/ui/image_filter_stack_control.h"
#include "godot/images/ui/image_preview_canvas_control.h"
#include "godot/images/ui/image_processor_workspace.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <initializer_list>
#include <utility>

namespace ideam::godot_ext {

IdeamImagesPlugin *IdeamImagesPlugin::singleton = nullptr;

void IdeamImagesPlugin::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("open_image_processor_workspace"), &IdeamImagesPlugin::open_image_processor_workspace);

    ClassDB::bind_method(D_METHOD("get_plugin_domain_name"), &IdeamImagesPlugin::get_plugin_domain_name);
    ClassDB::bind_method(D_METHOD("is_tasks_handshake_available"), &IdeamImagesPlugin::is_tasks_handshake_available);
    ClassDB::bind_method(D_METHOD("is_materials_handshake_available"), &IdeamImagesPlugin::is_materials_handshake_available);
    ClassDB::bind_method(D_METHOD("is_tutorials_handshake_available"), &IdeamImagesPlugin::is_tutorials_handshake_available);

    ClassDB::bind_static_method(get_class_static(), D_METHOD("undo_redo"), &IdeamImagesPlugin::get_static_undo_redo);
    ClassDB::bind_static_method(get_class_static(), D_METHOD("create_undo_redo_wrapper"), &IdeamImagesPlugin::create_undo_redo_wrapper);
}

IdeamImagesPlugin::IdeamImagesPlugin() {
    if (singleton == nullptr) {
        singleton = this;
    }
}

IdeamImagesPlugin::~IdeamImagesPlugin() {
    if (singleton == this) {
        singleton = nullptr;
    }
}

void IdeamImagesPlugin::_enter_tree() {
    validate_script_templates();

    set_plugin_active("IdeamImages", true);
    register_to_ecosystem("WizardSettings", "IdeamImages", godot::String(IMAGES_SETTINGS_PATH.data()));

    if (godot::EditorUndoRedoManager *ed_ur = get_undo_redo()) {
        ToolServiceHook ur_hook;
        ur_hook.service_id  = godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID);
        ur_hook.provider_id = godot::StringName("IdeamImages");
        ur_hook.priority    = 10;
        ur_hook.service_ptr = ed_ur;
        ToolRegistry::get_singleton().register_service(std::move(ur_hook));
    }

    if (!images_inspector_.is_valid()) {
        images_inspector_.instantiate();
    }
    images_inspector_->set_tool_context(get_or_create_plugin_tool_context());
    add_inspector_plugin(images_inspector_);

    _register_tools_and_workspace();

    add_tool_menu_item(TOOLS_MENU_WORKSPACE_ITEM, godot::Callable(this, "open_image_processor_workspace"));
}

void IdeamImagesPlugin::_exit_tree() {
    remove_tool_menu_item(TOOLS_MENU_WORKSPACE_ITEM);

    _unregister_tools_and_workspace();

    if (images_inspector_.is_valid()) {
        remove_inspector_plugin(images_inspector_);
        images_inspector_.unref();
    }

    set_plugin_active("IdeamImages", false);
    IdeamEditorPlugin::_exit_tree();
}

void IdeamImagesPlugin::open_image_processor_workspace() {
    ImageProcessorWorkspace::get_or_create_shared_workspace();
}

void IdeamImagesPlugin::_register_tools_and_workspace() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ImageProcessorWorkspace::WORKSPACE_ID);
    const godot::StringName plugin_id("IdeamImages");

    // 1. Register ImageProcessorWorkspace BridgeLauncher.
    reg.register_workspace_launcher({
        ws_id,
        "Image Processor Workspace",
        [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
            if (ImageProcessorWorkspace *ws = ImageProcessorWorkspace::get_or_create_shared_workspace()) {
                if (p_ctx.is_valid()) ws->set_tool_context(p_ctx);
                if (p_asset.is_valid()) ws->open_asset(p_asset);
            }
        }
    });

    // 2. Register Tier 1 DomainTool Control Factories.
    auto make_stack_ctrl = [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
        auto *ctrl = memnew(ImageFilterStackControl);
        ctrl->bind_domain_asset(p_asset, p_ctx);
        return ctrl;
    };
    auto rebind_stack_ctrl = [](godot::Control *p_ctrl, const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
        if (auto *fsc = godot::Object::cast_to<ImageFilterStackControl>(p_ctrl)) {
            fsc->bind_domain_asset(p_asset, p_ctx);
        }
    };

    auto make_preview_ctrl = [](const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) -> godot::Control * {
        auto *ctrl = memnew(ImagePreviewCanvasControl);
        ctrl->bind_domain_asset(p_asset, p_ctx);
        return ctrl;
    };
    auto rebind_preview_ctrl = [](godot::Control *p_ctrl, const godot::Ref<godot::Resource> &p_asset, const godot::Ref<ToolContext> &p_ctx) {
        if (auto *pcc = godot::Object::cast_to<ImagePreviewCanvasControl>(p_ctrl)) {
            pcc->bind_domain_asset(p_asset, p_ctx);
        }
    };

    DomainToolDescriptor stack_desc;
    stack_desc.workspace_id   = ws_id;
    stack_desc.resource_class = godot::StringName("ImageProcessingAssetResource");
    stack_desc.sidebar_tab    = "Pipelines";
    stack_desc.display_label  = "Image Pipeline";
    stack_desc.default_policy = UPDATE_ON_COMMIT;
    stack_desc.create_control = make_stack_ctrl;
    stack_desc.bind_control   = rebind_stack_ctrl;
    stack_desc.plugin_id      = plugin_id;
    reg.register_control(std::move(stack_desc));

    DomainToolDescriptor tex_desc;
    tex_desc.workspace_id   = ws_id;
    tex_desc.resource_class = godot::StringName("Texture2D");
    tex_desc.sidebar_tab    = "Textures";
    tex_desc.display_label  = "Texture2D";
    tex_desc.default_policy = UPDATE_ON_COMMIT;
    tex_desc.create_control = make_preview_ctrl;
    tex_desc.bind_control   = rebind_preview_ctrl;
    tex_desc.plugin_id      = plugin_id;
    reg.register_control(std::move(tex_desc));

    DomainToolDescriptor img_desc;
    img_desc.workspace_id   = ws_id;
    img_desc.resource_class = godot::StringName("Image");
    img_desc.sidebar_tab    = "Textures";
    img_desc.display_label  = "Image";
    img_desc.default_policy = UPDATE_ON_COMMIT;
    img_desc.create_control = make_preview_ctrl;
    img_desc.bind_control   = rebind_preview_ctrl;
    img_desc.plugin_id      = plugin_id;
    reg.register_control(std::move(img_desc));

    // 3. Register ToolDescriptor Catalog Entries.
    auto add_desc = [&](const char *p_id, ToolTier p_tier, const char *p_name, const char *p_desc,
                        std::initializer_list<const char *> p_classes, std::initializer_list<const char *> p_tags) {
        godot::Ref<ToolDescriptor> d;
        d.instantiate();
        d->set_tool_id(godot::StringName(p_id));
        d->set_tier(p_tier);
        d->set_plugin_id(plugin_id);
        d->set_display_name(p_name);
        d->set_description(p_desc);
        godot::PackedStringArray cls;
        for (const char *c : p_classes) cls.append(c);
        d->set_handled_classes(cls);
        godot::PackedStringArray tgs;
        for (const char *t : p_tags) tgs.append(t);
        d->set_semantic_tags(tgs);
        d->set_help_topic_id(godot::StringName("IdeamImages"));
        reg.register_tool_descriptor(d);
    };

    add_desc("ImagePreviewCanvasControl", TOOL_TIER_DOMAIN, "Image Preview & Histogram Canvas",
             "Channel isolator (RGBA/R/G/B/A/Luma/Sobel), 2x2 seamless tile preview, source comparison, and 256-bin luminance histogram.",
             {"ImageProcessingAssetResource", "Texture2D", "Image"},
             {"images", "preview", "histogram", "tile_seam", "sobel"});

    add_desc("ImageFilterStackControl", TOOL_TIER_DOMAIN, "Image Filter Stack Editor",
             "Non-destructive DOD image pipeline stack editor with dynamic step parameters and Materializer PBR export.",
             {"ImageProcessingAssetResource"},
             {"images", "filter_stack", "pbr", "materializer"});

    add_desc("ImageProcessorSmartTool", TOOL_TIER_SMART, "Image Processor SmartTool",
             "Layered preference SmartTool providing built-in PBR image presets and Materializer manifest export handoff.",
             {"ImageProcessingAssetResource"},
             {"images", "smart_tool", "presets", "pbr", "materializer"});

    add_desc("ImageProcessorWorkspace", TOOL_TIER_SMART, "Image Processor Workspace",
             "Tier 3 3-pane ToolWorkspace hosting ImageFilterStackControl, ImagePreviewCanvasControl, presets, and Materializer export.",
             {"ImageProcessingAssetResource", "Texture2D", "Image"},
             {"images", "workspace", "pbr", "materializer"});

    // 4. Register neutral service hook for cross-pack access (e.g. IdeamMaterials Materializer).
    ToolServiceHook proc_hook;
    proc_hook.service_id  = godot::StringName(IMAGES_PROCESSOR_SERVICE_ID);
    proc_hook.provider_id = plugin_id;
    proc_hook.priority    = 10;
    proc_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
        if (p_action == godot::StringName("open_asset")) {
            godot::Ref<godot::Resource> asset = p_args.get("asset", godot::Variant());
            ImageProcessorWorkspace::open_image_asset(asset);
            return asset.is_valid();
        }
        if (p_action == godot::StringName("export_materializer")) {
            godot::Ref<godot::Resource> asset_res = p_args.get("asset", godot::Variant());
            auto *asset = asset_res.is_valid() ? godot::Object::cast_to<ImageProcessingAssetResource>(asset_res.ptr()) : nullptr;
            if (!asset) return godot::Dictionary();
            const godot::String dir_override = p_args.get("export_directory", "");
            return asset->export_for_materializer(dir_override);
        }
        return godot::Variant();
    };
    reg.register_service(std::move(proc_hook));
}

void IdeamImagesPlugin::_unregister_tools_and_workspace() {
    auto &reg = ToolRegistry::get_singleton();
    const godot::StringName ws_id(ImageProcessorWorkspace::WORKSPACE_ID);
    reg.unregister_workspace_controls(ws_id);
    reg.unregister_workspace_launcher(ws_id);
    reg.unregister_all_for_plugin(godot::StringName("IdeamImages"));
}

godot::EditorUndoRedoManager *IdeamImagesPlugin::get_static_undo_redo() {
    if (singleton) {
        return singleton->get_undo_redo();
    }
    return nullptr;
}

godot::Ref<IdeamUndoRedo> IdeamImagesPlugin::create_undo_redo_wrapper() {
    godot::Ref<IdeamUndoRedo> ur;
    ur.instantiate();
    if (auto *editor_ur = get_static_undo_redo()) {
        ur->set_editor_undo_redo(editor_ur);
    }
    return ur;
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
