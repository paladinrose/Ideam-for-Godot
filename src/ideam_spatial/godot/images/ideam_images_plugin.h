#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_images_plugin.h
 * @brief Editor plugin entry point for `IdeamImages` (`IdeamImagesPlugin`).
 *
 * Publishes `EditorUndoRedoManager` and `"ideam.images.processor"` hooks into `ToolRegistry`,
 * registers `ImageProcessorWorkspace`, `ImageFilterStackControl`, `ImagePreviewCanvasControl`,
 * and `ImageProcessorSmartTool` descriptors/launchers, mounts `ImagesInspector`, and exposes
 * `"Ideam/Image Processor Workspace"` in Godot's Tools menu.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/images/editor/images_inspector.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamImages` inspector, Tier 3 workspace, and SmartTool descriptors.
 */
class IDEAM_SPATIAL_API IdeamImagesPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamImagesPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamImagesPlugin *singleton;

    static constexpr std::string_view IMAGES_SETTINGS_PATH =
        "res://addons/ideam_spatial/resources/project_images_settings.res";
    static constexpr const char *TOOLS_MENU_WORKSPACE_ITEM   = "Ideam/Image Processor Workspace";
    static constexpr const char *IMAGES_PROCESSOR_SERVICE_ID = "ideam.images.processor";

    godot::Ref<ImagesInspector> images_inspector_;

    void _register_tools_and_workspace();
    void _unregister_tools_and_workspace();

public:
    IdeamImagesPlugin();
    ~IdeamImagesPlugin() override;

    [[nodiscard]] static IdeamImagesPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    void open_image_processor_workspace();

    // --- Cross-Plugin Core & Lateral Handshakes ---
    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamImages"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
    [[nodiscard]] bool is_materials_handshake_available() const { return is_plugin_active("IdeamMaterials"); }
    [[nodiscard]] bool is_tutorials_handshake_available() const { return is_plugin_active("IdeamTutorials"); }

    // --- Static Undo / Redo API ---
    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
