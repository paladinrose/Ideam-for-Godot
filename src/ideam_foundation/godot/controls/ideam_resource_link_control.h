#pragma once

/**
 * @file ideam_resource_link_control.h
 * @brief Trans-environment (Editor + Runtime) UI widget for inspecting, dragging/dropping,
 *        and picking `IdeamResourceLink` targets without creating circular `Ref`s.
 *
 * @note Thread-safety: Mutates Godot Control/Window nodes; use on the Godot main thread only.
 */

#include "export.h"
#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Visually distinct, drag-and-drop & picker-enabled widget for an `IdeamResourceLink`.
 */
class IDEAM_FOUNDATION_API IdeamResourceLinkControl : public godot::PanelContainer {
    GDCLASS(IdeamResourceLinkControl, godot::PanelContainer)

private:
    godot::Ref<IdeamResourceLink> link_;
    godot::StringName expected_class_;
    godot::PackedStringArray allowed_classes_;
    bool read_only_ = false;

    godot::HBoxContainer *row_           = nullptr;
    godot::Button *name_button_          = nullptr;
    godot::Label *id_label_              = nullptr;
    godot::Button *browse_button_        = nullptr;
    godot::Button *clear_button_         = nullptr;
    godot::Ref<godot::StyleBoxFlat> card_style_;

    uint64_t asset_picker_id_ = 0u;

    void _ensure_ui();
    void _refresh_display();
    void _open_picker();
    void _apply_picked_resource(const godot::Ref<godot::Resource> &p_res);
    [[nodiscard]] bool _matches_allowed_class(const godot::Ref<godot::Resource> &p_res) const;
    godot::Ref<godot::Resource> _extract_drop_resource(const godot::Variant &p_data) const;

    bool _on_forwarded_can_drop(const godot::Vector2 &p_at_position, const godot::Variant &p_data) const;
    void _on_forwarded_drop(const godot::Vector2 &p_at_position, const godot::Variant &p_data);
    void _on_browse_pressed();
    void _on_clear_pressed();
    void _on_asset_selected(const godot::Dictionary &p_result);
    void _cleanup_dialogs();

protected:
    static void _bind_methods();

public:
    IdeamResourceLinkControl() = default;
    ~IdeamResourceLinkControl() override;

    void _ready() override;
    void _exit_tree() override;

    bool _can_drop_data(const godot::Vector2 &p_at_position, const godot::Variant &p_data) const override;
    void _drop_data(const godot::Vector2 &p_at_position, const godot::Variant &p_data) override;

    /** @brief Binds the displayed `IdeamResourceLink` (may be null to represent an empty slot). */
    void set_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_link() const { return link_; }

    /** @brief Sets the target resource class filter enforced on drops and file/runtime pickers. */
    void set_expected_class(const godot::StringName &p_expected_class);
    [[nodiscard]] godot::StringName get_expected_class() const { return expected_class_; }

    /** @brief Optional list of accepted resource classes (overrides `expected_class` filter when non-empty). */
    void set_allowed_classes(const godot::PackedStringArray &p_classes);
    [[nodiscard]] godot::PackedStringArray get_allowed_classes() const { return allowed_classes_; }

    /** @brief Enables or disables user editing (drag/drop, browse, clear). */
    void set_read_only(bool p_read_only);
    [[nodiscard]] bool is_read_only() const { return read_only_; }
};

} // namespace ideam::godot_ext
