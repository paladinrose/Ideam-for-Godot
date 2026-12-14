#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_materials_plugin.h
 * @brief Editor plugin entry point for `IdeamMaterials` (`IdeamMaterialsPlugin`).
 *
 * Publishes `"ideam.materials.materializer_ingest"`, `"ideam.materials.coordinator"`,
 * and `EditorUndoRedoManager` hooks into `ToolRegistry`, registers `MaterializerWorkspace`
 * and `ToolDescriptor` entries, mounts `MaterialsInspector`, and adds
 * `"Ideam/Materializer Workspace"` to Godot's Tools menu.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/materials/editor/materials_inspector.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamMaterials` workspace, inspector, and `IdeamImages` ingest hook.
 */
class IDEAM_PRESENTATION_API IdeamMaterialsPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamMaterialsPlugin, IdeamEditorPlugin)

private:
    static IdeamMaterialsPlugin *singleton;

    static constexpr std::string_view MATERIALS_SETTINGS_PATH =
        "res://addons/ideam_presentation/resources/project_materials_settings.res";
    static constexpr const char *TOOLS_MENU_WORKSPACE_ITEM    = "Ideam/Materializer Workspace";
    static constexpr const char *MATERIALIZER_INGEST_SERVICE  = "ideam.materials.materializer_ingest";
    static constexpr const char *MATERIALS_COORDINATOR_SERVICE = "ideam.materials.coordinator";

    godot::Ref<MaterialsInspector> materials_inspector_;

    void _register_tools_and_services();
    void _unregister_tools_and_services();

protected:
    static void _bind_methods();

public:
    IdeamMaterialsPlugin();
    ~IdeamMaterialsPlugin() override;

    [[nodiscard]] static IdeamMaterialsPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;

    void open_materializer_workspace();

    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamMaterials"); }
    [[nodiscard]] bool is_images_handshake_available() const { return is_plugin_active("IdeamImages"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
