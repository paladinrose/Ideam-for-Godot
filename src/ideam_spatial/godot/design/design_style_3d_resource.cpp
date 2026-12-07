#include "godot/design/design_style_3d_resource.h"

#include "core/design/structure_layout_solver.h"
#include "godot/design/design_undo_helper.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] core::Style3DRulePod style_resource_to_rule_pod(
    const Style3DResource *p_style,
    uint32_t p_rule_id
) {
    core::Style3DRulePod pod{};
    if (!p_style) {
        return pod;
    }

    const core::Style3DCascadeKeyPod key = p_style->to_cascade_key_pod(p_rule_id);
    pod.rule_id                       = key.rule_id;
    pod.semantic_role_selector        = key.semantic_role_selector;
    pod.parent_role_selector          = key.parent_role_selector;
    pod.required_nuclear_seme_mask    = key.required_nuclear_seme_mask;
    pod.required_peripheral_seme_mask = key.required_peripheral_seme_mask;
    pod.priority                      = key.priority;
    pod.layer                         = key.layer;
    pod.is_important                  = key.is_important;

    if (const godot::Ref<godot::Resource> tags = p_style->get_semantic_tags(); tags.is_valid()) {
        uint32_t tag_nuc = 0u;
        uint32_t tag_per = 0u;
        Theme3DResource::extract_semantic_tag_masks(tags.ptr(), tag_nuc, tag_per);
        pod.required_nuclear_seme_mask    |= tag_nuc;
        pod.required_peripheral_seme_mask |= tag_per;
    }

    const godot::Ref<godot::Mesh> mesh = p_style->get_mesh_asset();
    const godot::Ref<godot::Material> mat = p_style->get_material_override();
    pod.mesh_asset_id     = mesh.is_valid() ? static_cast<uint32_t>(mesh->get_instance_id()) : 0u;
    pod.material_asset_id = mat.is_valid() ? static_cast<uint32_t>(mat->get_instance_id()) : 0u;

    const godot::Vector3 scl = p_style->get_target_extents_scale();
    pod.target_extents_scale = glm::vec3(scl.x, scl.y, scl.z);
    pod.specificity          = core::StructureLayoutSolver::compute_style_specificity(pod);
    return pod;
}

} // namespace

void DesignStyle3DResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_scale_mode", "scale_mode"), &DesignStyle3DResource::set_scale_mode);
    ClassDB::bind_method(D_METHOD("get_scale_mode"), &DesignStyle3DResource::get_scale_mode);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "scale_mode",
            PROPERTY_HINT_ENUM,
            "Uniform Fit,Stretch Middle,Repeat Tiles,Spline Loft Deform,Proportional Axis"
        ),
        "set_scale_mode",
        "get_scale_mode"
    );

    ClassDB::bind_method(D_METHOD("set_edge_snap_policy", "policy"), &DesignStyle3DResource::set_edge_snap_policy);
    ClassDB::bind_method(D_METHOD("get_edge_snap_policy"), &DesignStyle3DResource::get_edge_snap_policy);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "edge_snap_policy",
            PROPERTY_HINT_ENUM,
            "None,Watertight,Miter Corner,Socket Anchor,Surface Normal Drape"
        ),
        "set_edge_snap_policy",
        "get_edge_snap_policy"
    );

    ClassDB::bind_method(D_METHOD("set_margin_override", "margin"), &DesignStyle3DResource::set_margin_override);
    ClassDB::bind_method(D_METHOD("get_margin_override"), &DesignStyle3DResource::get_margin_override);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "margin_override"), "set_margin_override", "get_margin_override");

    ClassDB::bind_method(D_METHOD("set_tile_repeat_density", "density"), &DesignStyle3DResource::set_tile_repeat_density);
    ClassDB::bind_method(D_METHOD("get_tile_repeat_density"), &DesignStyle3DResource::get_tile_repeat_density);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "tile_repeat_density", PROPERTY_HINT_RANGE, "0.05,64.0,0.05"),
        "set_tile_repeat_density",
        "get_tile_repeat_density"
    );

    ClassDB::bind_method(
        D_METHOD("commit_set_scale_mode", "scale_mode", "undo_redo"),
        &DesignStyle3DResource::commit_set_scale_mode,
        DEFVAL(Ref<IdeamUndoRedo>())
    );
}

void DesignStyle3DResource::set_scale_mode(int p_mode) {
    scale_mode_ = static_cast<core::DesignScaleMode>(std::clamp(p_mode, 0, 4));
    emit_changed();
}

void DesignStyle3DResource::set_edge_snap_policy(int p_policy) {
    edge_snap_policy_ = static_cast<core::EdgeSnapPolicy>(std::clamp(p_policy, 0, 4));
    emit_changed();
}

void DesignStyle3DResource::set_margin_override(const godot::Vector3 &p_margin) {
    margin_override_ = p_margin;
    emit_changed();
}

void DesignStyle3DResource::set_tile_repeat_density(float p_density) {
    tile_repeat_density_ = std::max(0.05f, p_density);
    emit_changed();
}

core::Style3DRulePod DesignStyle3DResource::to_style_rule_pod(uint32_t p_rule_id) const {
    core::Style3DRulePod pod = style_resource_to_rule_pod(this, p_rule_id);
    pod.margin_override     = glm::vec3(margin_override_.x, margin_override_.y, margin_override_.z);
    pod.tile_repeat_density = tile_repeat_density_;
    pod.scale_mode          = scale_mode_;
    pod.edge_snap_policy    = edge_snap_policy_;
    return pod;
}

void DesignStyle3DResource::commit_set_scale_mode(
    int p_mode,
    const godot::Ref<IdeamUndoRedo> &p_undo_redo
) {
    godot::Ref<IdeamUndoRedo> ur = design::detail::resolve_design_undo_redo(p_undo_redo);
    if (ur.is_valid()) {
        const int old_val = static_cast<int>(scale_mode_);
        ur->create_action("Set Style3D Scale Mode");
        ur->add_do_method(this, "set_scale_mode", p_mode);
        ur->add_undo_method(this, "set_scale_mode", old_val);
        ur->commit_action();
    } else {
        set_scale_mode(p_mode);
    }
}

void compile_theme_3d_to_pod_rules(
    const Theme3DResource *p_theme,
    std::vector<core::Style3DRulePod> &r_out
) {
    r_out.clear();
    if (!p_theme) {
        return;
    }

    const godot::TypedArray<Style3DResource> rules = p_theme->get_cascade_rules();
    r_out.reserve(static_cast<size_t>(rules.size()));
    for (int i = 0; i < rules.size(); ++i) {
        const godot::Ref<Style3DResource> style = rules[i];
        if (style.is_null()) {
            continue;
        }
        if (const auto *design_style = godot::Object::cast_to<DesignStyle3DResource>(style.ptr())) {
            r_out.push_back(design_style->to_style_rule_pod(static_cast<uint32_t>(i)));
        } else {
            r_out.push_back(style_resource_to_rule_pod(style.ptr(), static_cast<uint32_t>(i)));
        }
    }
    core::StructureLayoutSolver::sort_style_rules_by_cascade(r_out);
}

} // namespace ideam::godot_ext
