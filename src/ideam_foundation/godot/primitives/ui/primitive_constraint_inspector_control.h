#pragma once

/**
 * @file primitive_constraint_inspector_control.h
 * @brief Lean Tier 1 `DomainToolInterface` control inspecting `ConstraintMatrixResource`,
 *        `ParametricModifierSchema`, and `ResponseCatalogResource`.
 */

#include "export.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Lean Tier 1 editor/runtime control for constraint matrices, modifier schemas, and response catalogs.
 */
class IDEAM_FOUNDATION_API PrimitiveConstraintInspectorControl : public godot::VBoxContainer, public DomainToolInterface {
    GDCLASS(PrimitiveConstraintInspectorControl, godot::VBoxContainer)

private:
    godot::Ref<godot::Resource> target_resource_;
    godot::Ref<ToolContext> tool_context_;
    godot::Label *title_label_ = nullptr;
    godot::Label *summary_label_ = nullptr;
    godot::Button *refresh_button_ = nullptr;

    void _ensure_ui();

protected:
    static void _bind_methods();

public:
    PrimitiveConstraintInspectorControl();
    ~PrimitiveConstraintInspectorControl() override = default;

    void bind_domain_asset(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override { return godot::StringName("PrimitiveConstraintInspector"); }
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    void set_target_resource(const godot::Ref<godot::Resource> &p_resource);
    [[nodiscard]] godot::Ref<godot::Resource> get_target_resource() const { return target_resource_; }
    void refresh_view();
    [[nodiscard]] godot::String get_summary_text() const;
};

} // namespace ideam::godot_ext
