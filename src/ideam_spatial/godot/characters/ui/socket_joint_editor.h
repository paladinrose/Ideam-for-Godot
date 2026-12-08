#pragma once

/**
 * @file socket_joint_editor.h
 * @brief Joints & Sockets Authoring Panel (`SocketJointEditor`, `godot::VBoxContainer`)
 *        in `src/ideam_spatial/godot/characters/ui/`.
 *
 * Configures each scaffold volume's embedded `SocketPod` physics binding mode,
 * primary joint axis, and angular limits (lower/upper degrees), and previews
 * ragdoll collider readiness via `SplineColliderBuilder::build_ragdoll_from_scaffold()`.
 */

#include "export.h"
#include "godot/characters/body_plan_resource.h"

#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tier 1 domain tool panel for editing socket joint physics bindings and angular limits.
 */
class IDEAM_SPATIAL_API SocketJointEditor : public godot::VBoxContainer {
    GDCLASS(SocketJointEditor, godot::VBoxContainer)

private:
    godot::Ref<BodyPlanResource> body_plan_;
    int selected_node_id_ = -1;
    bool updating_ui_     = false;
    bool ui_built_        = false;

    godot::ItemList *node_list_       = nullptr;
    godot::OptionButton *mode_opt_    = nullptr;
    godot::OptionButton *axis_opt_    = nullptr;
    godot::SpinBox *lower_deg_spin_   = nullptr;
    godot::SpinBox *upper_deg_spin_   = nullptr;
    godot::Label *summary_lbl_        = nullptr;

    void _build_ui();
    void _sync_fields_from_selection();
    void _apply_fields_to_scaffold();

    void _on_node_selected(int p_index);
    void _on_option_changed(int p_idx);
    void _on_limit_changed(double p_val);
    void _on_plan_changed();

protected:
    static void _bind_methods();

public:
    SocketJointEditor();
    ~SocketJointEditor() override = default;

    void _ready() override;

    void set_body_plan(const godot::Ref<BodyPlanResource> &p_plan);
    [[nodiscard]] godot::Ref<BodyPlanResource> get_body_plan() const { return body_plan_; }

    void refresh_ui();
};

} // namespace ideam::godot_ext
