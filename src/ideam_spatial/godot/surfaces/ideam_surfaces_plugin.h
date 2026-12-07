#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file ideam_surfaces_plugin.h
 * @brief Editor plugin entry point for `IdeamSurfaces` (`IdeamSurfacesPlugin`).
 *
 * Publishes `EditorUndoRedoManager` to `ToolRegistry`, registers `SurfacesComposer`,
 * `SurfacePatchControl` control factories across all surface patch & network classes,
 * mounts `SurfacesInspector`, `SurfacePatchGizmo`, and the 3D `IdeamSpatialToolbar`, and
 * publishes `ToolDescriptor` metadata for `IdeamTutorials` and agent discovery.
 *
 * @note Thread-safety: EditorPlugin lifecycle and UI callbacks run on the Godot editor main thread.
 */

#include "export.h"
#include "godot/editor/ideam_editor_plugin.h"
#include "godot/gizmos/ideam_spatial_toolbar.h"
#include "godot/surfaces/editor/surfaces_inspector.h"
#include "godot/surfaces/surface_mesh_node_3d.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <string_view>

namespace ideam::godot_ext {

/**
 * @brief Godot `EditorPlugin` managing `IdeamSurfaces` inspectors, gizmos, and composer tools.
 */
class IDEAM_SPATIAL_API IdeamSurfacesPlugin : public IdeamEditorPlugin {
    GDCLASS(IdeamSurfacesPlugin, IdeamEditorPlugin)

protected:
    static void _bind_methods();

private:
    static IdeamSurfacesPlugin *singleton;

    static constexpr std::string_view SURFACES_SETTINGS_PATH =
        "res://addons/ideam_spatial/resources/project_surfaces_settings.res";
    static constexpr const char *TOOLS_MENU_COMPOSER_ITEM = "Ideam/Surfaces Composer";

    godot::Ref<SurfacesInspector> surfaces_inspector_;
    godot::Ref<SurfacePatchGizmo> surface_patch_gizmo_;
    IdeamSpatialToolbar *spatial_toolbar_ = nullptr;
    uint64_t selected_surface_id_         = 0u;
    void _on_surface_mode_changed(const godot::StringName &p_mode_id);

    void _register_tools_and_workspace();
    void _unregister_tools_and_workspace();

public:
    IdeamSurfacesPlugin();
    ~IdeamSurfacesPlugin() override;

    [[nodiscard]] static IdeamSurfacesPlugin *get_singleton() noexcept { return singleton; }

    void _enter_tree() override;
    void _exit_tree() override;
    bool _handles(godot::Object *p_object) const override;
    void _edit(godot::Object *p_object) override;
    void _make_visible(bool p_visible) override;

    void open_surfaces_composer();

    // --- Cross-Plugin Core & Lateral Handshakes ---
    [[nodiscard]] godot::StringName get_plugin_domain_name() const { return godot::StringName("IdeamSurfaces"); }
    [[nodiscard]] bool is_splines_handshake_available() const { return is_plugin_active("IdeamSplines"); }
    [[nodiscard]] bool is_geometry_handshake_available() const { return is_plugin_active("IdeamGeometry"); }
    [[nodiscard]] bool is_design_handshake_available() const { return is_plugin_active("IdeamDesign"); }
    [[nodiscard]] bool is_characters_handshake_available() const { return is_plugin_active("IdeamCharacters"); }
    [[nodiscard]] bool is_tutorials_handshake_available() const { return is_plugin_active("IdeamTutorials"); }
    [[nodiscard]] bool is_tasks_handshake_available() const { return is_plugin_active("IdeamTasks"); }

    // --- Static Undo / Redo API ---
    static godot::EditorUndoRedoManager *get_static_undo_redo();
    static godot::Ref<IdeamUndoRedo> create_undo_redo_wrapper();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
