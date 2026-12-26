#pragma once

/**
 * @file ideam_editor_plugin.h
 * @brief Base `EditorPlugin` for the Ideam editor plugin ecosystem.
 *
 * Centralizes:
 * - Project `res://script_templates/` provisioning with `.gdignore` guarding.
 * - Cross-plugin ecosystem registry (`res://.ideam_registry.cfg`) and active-plugin handshake.
 * - Shared `ToolContext` lifecycle wired to Godot's `EditorUndoRedoManager`.
 * - Trans-environment `IdeamGizmo` adapter registration and 3D GUI input forwarding.
 * - `CONTAINER_SPATIAL_EDITOR_MENU` toolbar mounting with `ObjectID`-safe teardown.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); all calls must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "godot/gizmos/ideam_gizmo.h"
#include "godot/gizmos/ideam_gizmo_backend.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/editor_plugin.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Base class for Ideam editor plugins providing shared context, gizmos, toolbars, and registry APIs.
 */
class IDEAM_FOUNDATION_API IdeamEditorPlugin : public godot::EditorPlugin {
    GDCLASS(IdeamEditorPlugin, godot::EditorPlugin)

private:
    godot::Ref<ToolContext> plugin_tool_context_;
    std::vector<godot::Ref<IdeamEditorGizmoAdapter>> registered_gizmo_adapters_;
    std::vector<uint64_t> registered_spatial_toolbar_ids_;

protected:
    static constexpr std::string_view SCRIPT_TEMPLATE_PATH = "res://script_templates/";
    static constexpr std::string_view GDIGNORE_FILENAME    = ".gdignore";
    static constexpr std::string_view REGISTRY_PATH        = "res://.ideam_registry.cfg";

    static void _bind_methods();

    /**
     * @brief Ensures `res://script_templates/` exists and contains a `.gdignore` marker.
     */
    void validate_script_templates();

    /**
     * @brief Unregisters all `IdeamGizmo` adapters and spatial toolbars owned by this plugin.
     *
     * Automatically invoked in `_exit_tree()`. Subclasses overriding `_exit_tree()` should call
     * `IdeamEditorPlugin::_exit_tree()` or `cleanup_ideam_spatial_registrations()`.
     */
    void cleanup_ideam_spatial_registrations();

public:
    IdeamEditorPlugin() = default;
    ~IdeamEditorPlugin() override = default;

    /** @brief Cleans up registered gizmo adapters and spatial toolbars on tree exit. */
    void _exit_tree() override;

    /** @brief Flushes dirty standalone external Ideam resources when the editor saves the scene/project. */
    void _save_external_data() override;

    // --- Shared Plugin ToolContext ---

    /**
     * @brief Returns the shared `ToolContext`, lazily instantiating it and binding `get_undo_redo()`.
     * @return Shared `Ref<ToolContext>` for this plugin and its gizmos/inspectors.
     */
    [[nodiscard]] godot::Ref<ToolContext> get_or_create_plugin_tool_context();

    // --- Trans-Environment Gizmo & Spatial Toolbar Registration ---

    /**
     * @brief Wraps `p_gizmo` in an `IdeamEditorGizmoAdapter` and registers it with the 3D editor.
     * @param p_gizmo Gizmo instance to register (no-op if null or already registered).
     */
    void register_ideam_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo);

    /**
     * @brief Unregisters the `IdeamEditorGizmoAdapter` associated with `p_gizmo`.
     * @param p_gizmo Gizmo instance to remove.
     */
    void unregister_ideam_gizmo(const godot::Ref<IdeamGizmo> &p_gizmo);

    /**
     * @brief Mounts `p_toolbar` inside `CONTAINER_SPATIAL_EDITOR_MENU` and tracks its `ObjectID`.
     * @param p_toolbar Control to mount in the 3D viewport toolbar (no-op if null or already mounted).
     */
    void register_spatial_toolbar(godot::Control *p_toolbar);

    /**
     * @brief Removes `p_toolbar` from `CONTAINER_SPATIAL_EDITOR_MENU` without freeing it.
     * @param p_toolbar Previously mounted toolbar control.
     */
    void unregister_spatial_toolbar(godot::Control *p_toolbar);

    /**
     * @brief Forwards 3D editor GUI input across all registered `IdeamEditorGizmoAdapter`s.
     * @param p_camera Active 3D viewport camera.
     * @param p_event Incoming input event.
     * @param p_selected_node Currently selected `Node3D` in the editor scene.
     * @return `EditorPlugin::AfterGUIInput` status (`AFTER_GUI_INPUT_PASS` if unhandled).
     */
    int32_t forward_gizmos_3d_gui_input(
            godot::Camera3D *p_camera,
            const godot::Ref<godot::InputEvent> &p_event,
            godot::Node3D *p_selected_node);

    // --- Plugin Lifecycle & Lateral Handshake ---

    /**
     * @brief Records whether `p_plugin_name` is active in the ecosystem registry.
     * @param p_plugin_name Unique plugin identifier (no-op if empty).
     * @param p_active Active state to persist.
     */
    void set_plugin_active(const godot::String &p_plugin_name, bool p_active);

    /**
     * @brief Queries whether `p_plugin_name` is currently marked active in the ecosystem registry.
     * @param p_plugin_name Unique plugin identifier.
     * @return `true` if active, `false` otherwise or if empty.
     */
    [[nodiscard]] bool is_plugin_active(const godot::String &p_plugin_name) const;

    /**
     * @brief Lists all plugin names marked active (`true`) in the `[ActivePlugins]` registry section.
     * @return Array of active plugin identifiers.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_active_plugins() const;

    // --- Universal Ecosystem Registry API ---

    /**
     * @brief Persists a key-value entry in `res://.ideam_registry.cfg`.
     * @param p_section ConfigFile section name (no-op if empty).
     * @param p_key ConfigFile key name (no-op if empty).
     * @param p_value Variant value to store.
     */
    void register_to_ecosystem(
            const godot::String &p_section,
            const godot::String &p_key,
            const godot::Variant &p_value);

    /**
     * @brief Removes a key from `res://.ideam_registry.cfg` if present.
     * @param p_section ConfigFile section name.
     * @param p_key ConfigFile key name.
     */
    void unregister_from_ecosystem(const godot::String &p_section, const godot::String &p_key);

    /**
     * @brief Reads a value from `res://.ideam_registry.cfg`, returning `p_default` if absent.
     * @param p_section ConfigFile section name.
     * @param p_key ConfigFile key name.
     * @param p_default Fallback value when the file, section, or key does not exist.
     * @return Stored `Variant` value or `p_default`.
     */
    [[nodiscard]] godot::Variant get_from_ecosystem(
            const godot::String &p_section,
            const godot::String &p_key,
            const godot::Variant &p_default = godot::Variant()) const;

    /**
     * @brief Returns all keys defined under `p_section` in `res://.ideam_registry.cfg`.
     * @param p_section ConfigFile section name.
     * @return Array of key strings.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_ecosystem_keys(const godot::String &p_section) const;

    /**
     * @brief Returns all key-value pairs under `p_section` in `res://.ideam_registry.cfg`.
     * @param p_section ConfigFile section name.
     * @return Dictionary mapping each key to its stored `Variant`.
     */
    [[nodiscard]] godot::Dictionary get_ecosystem_section(const godot::String &p_section) const;

    // --- Project Tools Ecosystem Helpers ---

    /**
     * @brief Registers a Project Tools setup wizard manifest path for `p_plugin_name`.
     * @param p_plugin_name Plugin identifier.
     * @param p_manifest_path Resource path to the wizard manifest.
     */
    void register_wizard_manifest(const godot::String &p_plugin_name, const godot::String &p_manifest_path);

    /**
     * @brief Provisions and registers a script template under `res://script_templates/<p_base_class>/`.
     * @param p_base_class Target Godot/Ideam base class folder name.
     * @param p_template_name Template filename (`.gd` appended automatically if omitted).
     * @param p_source_path Optional source script path copied when the destination file does not yet exist.
     * @return `true` if the template entry was registered; `false` if required names are empty.
     */
    bool register_script_template(
            const godot::String &p_base_class,
            const godot::String &p_template_name,
            const godot::String &p_source_path);
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
