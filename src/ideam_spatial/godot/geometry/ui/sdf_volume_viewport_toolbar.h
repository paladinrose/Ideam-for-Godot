#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file sdf_volume_viewport_toolbar.h
 * @brief Blender / Womp-style 3D viewport toolbar mounted in `CONTAINER_SPATIAL_EDITOR_MENU`
 *        when an `SDFVolumeNode3D` is selected.
 */

#include "export.h"
#include "godot/geometry/sdf_volume_node_3d.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/menu_button.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief 3D editor viewport toolbar controlling `SDFVolumeNode3D` mode, quick-add layers,
 *        combine/smooth/brush parameters, representation view, slice overlay, and baking.
 */
class IDEAM_SPATIAL_API SDFVolumeViewportToolbar : public godot::HBoxContainer {
    GDCLASS(SDFVolumeViewportToolbar, godot::HBoxContainer)

private:
    enum BakeActionId : int32_t {
        BAKE_MESH             = 0,
        BAKE_COLLIDER_CONCAVE = 1,
        BAKE_COLLIDER_CONVEX  = 2,
        BAKE_IMPOSTOR         = 3,
        BAKE_DELTAS_TO_BASE   = 4,
        CLEAR_DELTAS          = 5
    };

    godot::Ref<ToolContext> tool_context_;
    uint64_t target_volume_id_ = 0u;
    godot::StringName active_mode_id_{"select"};
    bool ui_built_ = false;
    bool syncing_  = false;

    godot::Button *select_btn_         = nullptr;
    godot::Button *carve_btn_          = nullptr;
    godot::Button *add_btn_            = nullptr;
    godot::OptionButton *combine_opt_  = nullptr;
    godot::SpinBox *smooth_k_spin_     = nullptr;
    godot::SpinBox *brush_radius_spin_ = nullptr;
    godot::OptionButton *view_opt_     = nullptr;
    godot::Button *slice_btn_          = nullptr;

    void _ensure_ui();
    void _sync_from_volume();
    [[nodiscard]] SDFVolumeNode3D *_get_volume() const;
    [[nodiscard]] godot::Ref<SDFFieldResource> _ensure_field(SDFVolumeNode3D *p_vol);

    void _on_mode_pressed(const godot::StringName &p_mode);
    void _on_quick_add(int p_kind);
    void _on_more_id_pressed(int p_id);
    void _on_view_selected(int p_idx);
    void _on_slice_toggled(bool p_pressed);
    void _on_bake_id_pressed(int p_id);

protected:
    static void _bind_methods();

public:
    SDFVolumeViewportToolbar();
    ~SDFVolumeViewportToolbar() override = default;

    void _ready() override;

    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    void bind_volume(godot::Object *p_volume);
    [[nodiscard]] godot::StringName get_active_mode() const { return active_mode_id_; }
    void set_active_mode(const godot::StringName &p_mode);

    [[nodiscard]] float get_smooth_k() const;
    [[nodiscard]] float get_brush_radius() const;
    [[nodiscard]] int get_selected_combine() const;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
