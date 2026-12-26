#pragma once

/**
 * @file octahedral_impostor_editor_control.h
 * @brief Interactive click-drag octahedral turntable preview and side-by-side sheet baker UI
 *        (`DomainToolInterface`) for `OctahedralImpostorAtlas`.
 */

#include "export.h"
#include "godot/controls/ideam_asset_picker.h"
#include "godot/mesh/octahedral_impostor_atlas.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/texture_rect.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Click-drag 3D turntable widget sampling the exact octahedral atlas cell for the orbited angle.
 */
class IDEAM_SPATIAL_API OctahedralImpostorTurntablePreview : public godot::Control {
    GDCLASS(OctahedralImpostorTurntablePreview, godot::Control)

public:
    enum PreviewChannel : int32_t {
        CHANNEL_ALBEDO       = 0,
        CHANNEL_NORMAL_DEPTH = 1
    };

private:
    godot::Ref<OctahedralImpostorAtlas> atlas_;
    float yaw_deg_       = 35.0f;
    float pitch_deg_     = 25.0f;
    int preview_channel_ = CHANNEL_ALBEDO;
    bool dragging_       = false;

    void _on_atlas_changed();

protected:
    static void _bind_methods();

public:
    OctahedralImpostorTurntablePreview();
    ~OctahedralImpostorTurntablePreview() override;

    void _draw() override;
    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    void set_atlas(const godot::Ref<OctahedralImpostorAtlas> &p_atlas);
    [[nodiscard]] godot::Ref<OctahedralImpostorAtlas> get_atlas() const { return atlas_; }

    void set_yaw_deg(float p_yaw_deg);
    [[nodiscard]] float get_yaw_deg() const noexcept { return yaw_deg_; }

    void set_pitch_deg(float p_pitch_deg);
    [[nodiscard]] float get_pitch_deg() const noexcept { return pitch_deg_; }

    void set_preview_channel(int p_channel);
    [[nodiscard]] int get_preview_channel() const noexcept { return preview_channel_; }

    void reset_view();
    [[nodiscard]] godot::Vector3 get_view_direction() const;
};

/**
 * @brief Tier 1 `DomainToolInterface` visual inspector for baking and previewing `OctahedralImpostorAtlas`.
 */
class IDEAM_SPATIAL_API OctahedralImpostorEditorControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(OctahedralImpostorEditorControl, godot::VBoxContainer)

private:
    godot::Ref<OctahedralImpostorAtlas> atlas_;
    godot::Ref<ToolContext> tool_context_;
    bool ui_built_ = false;

    godot::Label *status_label_                        = nullptr;
    godot::Button *bake_btn_                           = nullptr;
    godot::Button *save_res_btn_                       = nullptr;
    godot::Button *albedo_btn_                         = nullptr;
    godot::Button *normal_btn_                         = nullptr;
    uint64_t asset_picker_id_                          = 0u;
    OctahedralImpostorTurntablePreview *turntable_     = nullptr;
    godot::TextureRect *albedo_sheet_rect_             = nullptr;
    godot::TextureRect *normal_sheet_rect_             = nullptr;

    void _ensure_ui();
    void _connect_atlas_signals();
    void _disconnect_atlas_signals();
    void _on_atlas_changed();
    void _on_bake_pressed();
    void _on_save_res_pressed();
    void _on_save_res_file_selected(const godot::String &p_path);
    void _on_picker_asset_selected(const godot::Dictionary &p_result);
    void _cleanup_picker();
    void _on_channel_pressed(int p_channel);
    void _on_reset_pressed();

protected:
    static void _bind_methods();

public:
    OctahedralImpostorEditorControl();
    ~OctahedralImpostorEditorControl() override;

    void _ready() override;
    void _exit_tree() override;

    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override { return godot::StringName("OctahedralImpostorEditor"); }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_atlas(const godot::Ref<OctahedralImpostorAtlas> &p_atlas);
    [[nodiscard]] godot::Ref<OctahedralImpostorAtlas> get_atlas() const { return atlas_; }

    bool bake_now();
    void refresh_view();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::OctahedralImpostorTurntablePreview::PreviewChannel);
