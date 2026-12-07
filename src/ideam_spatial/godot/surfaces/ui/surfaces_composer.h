#pragma once

/**
 * @file surfaces_composer.h
 * @brief Context-aware `ToolWorkspace` window (`SurfacesComposer`) hosting parametric surface
 *        patches (`NurbsPatch3DResource`, `CoonsPatch3DResource`, `LoftSurface3DResource`,
 *        `RevolveSurface3DResource`, `BirailSweepSurface3DResource`) and multi-patch
 *        `SurfaceNetworkResource` assets.
 *
 * Uses `ObjectID`-safe singleton window lookup and resolves editor `EditorUndoRedoManager`
 * hooks through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)` with zero
 * dependency on `ideam_surfaces_plugin.h`.
 *
 * @note Thread-safety: UI workspace inheriting `ToolWorkspace`; all calls must run on the main thread.
 */

#include "export.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/resource.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Tier 2 `ToolWorkspace` composer hosting `SurfacePatchControl` editors and creation actions.
 */
class IDEAM_SPATIAL_API SurfacesComposer : public ToolWorkspace {
    GDCLASS(SurfacesComposer, ToolWorkspace)

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    godot::Button *btn_new_nurbs_   = nullptr;
    godot::Button *btn_new_coons_   = nullptr;
    godot::Button *btn_new_network_ = nullptr;
    godot::Button *btn_new_loft_    = nullptr;
    godot::Button *btn_new_revolve_ = nullptr;
    godot::Button *btn_new_birail_  = nullptr;

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;
    godot::Control *_create_domain_control_for_asset(const godot::Ref<godot::Resource> &p_asset) override;

public:
    static constexpr const char *WORKSPACE_ID = "SurfacesComposer";

    SurfacesComposer();
    ~SurfacesComposer() override;

    void _ready() override;

    void _on_new_nurbs_pressed();
    void _on_new_coons_pressed();
    void _on_new_network_pressed();
    void _on_new_loft_pressed();
    void _on_new_revolve_pressed();
    void _on_new_birail_pressed();

    static SurfacesComposer *get_or_create_shared_composer(godot::Control *p_owner = nullptr);
    static void open_surface_resource(
        const godot::Ref<godot::Resource> &p_resource,
        godot::Control *p_owner = nullptr
    );
};

} // namespace ideam::godot_ext
