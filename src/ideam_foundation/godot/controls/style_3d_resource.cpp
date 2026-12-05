#include "godot/controls/style_3d_resource.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>
#include <atomic>

namespace ideam::godot_ext {

namespace {

std::atomic<Theme3DResource::SemeMaskExtractorFn> g_seme_mask_extractor{nullptr};

template <typename DirectSetterFn>
void commit_style_property(
    Style3DResource *p_self,
    const godot::Ref<IdeamUndoRedo> &p_undo_redo,
    const char *p_action_name,
    const char *p_setter_name,
    const godot::Variant &p_new_value,
    const godot::Variant &p_old_value,
    DirectSetterFn &&p_direct_setter
) {
    if (p_undo_redo.is_valid()) {
        p_undo_redo->create_action(p_action_name);
        p_undo_redo->add_do_method(p_self, p_setter_name, p_new_value);
        p_undo_redo->add_undo_method(p_self, p_setter_name, p_old_value);
        p_undo_redo->commit_action();
    } else {
        p_direct_setter();
    }
}

} // namespace

// ============================================================================
// Style3DResource
// ============================================================================

void Style3DResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_semantic_role_id", "role_id"), &Style3DResource::set_semantic_role_id);
    ClassDB::bind_method(D_METHOD("get_semantic_role_id"), &Style3DResource::get_semantic_role_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "semantic_role_id"), "set_semantic_role_id", "get_semantic_role_id");

    ClassDB::bind_method(D_METHOD("set_parent_role_selector", "role_id"), &Style3DResource::set_parent_role_selector);
    ClassDB::bind_method(D_METHOD("get_parent_role_selector"), &Style3DResource::get_parent_role_selector);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "parent_role_selector"), "set_parent_role_selector", "get_parent_role_selector");

    ClassDB::bind_method(D_METHOD("set_cascade_layer", "layer"), &Style3DResource::set_cascade_layer);
    ClassDB::bind_method(D_METHOD("get_cascade_layer"), &Style3DResource::get_cascade_layer);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "cascade_layer",
            PROPERTY_HINT_ENUM,
            "ArchetypeDefault:0,BlueprintRoom:1,ThemeEra:2,DamageOrWear:3,DreamSurrealism:4,UserCustomization:5"
        ),
        "set_cascade_layer",
        "get_cascade_layer"
    );

    ClassDB::bind_method(D_METHOD("set_priority", "priority"), &Style3DResource::set_priority);
    ClassDB::bind_method(D_METHOD("get_priority"), &Style3DResource::get_priority);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");

    ClassDB::bind_method(D_METHOD("set_is_important", "important"), &Style3DResource::set_is_important);
    ClassDB::bind_method(D_METHOD("get_is_important"), &Style3DResource::get_is_important);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_important"), "set_is_important", "get_is_important");

    ClassDB::bind_method(D_METHOD("set_target_extents_scale", "scale"), &Style3DResource::set_target_extents_scale);
    ClassDB::bind_method(D_METHOD("get_target_extents_scale"), &Style3DResource::get_target_extents_scale);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "target_extents_scale"), "set_target_extents_scale", "get_target_extents_scale");

    ClassDB::bind_method(D_METHOD("set_mesh_asset", "mesh"), &Style3DResource::set_mesh_asset);
    ClassDB::bind_method(D_METHOD("get_mesh_asset"), &Style3DResource::get_mesh_asset);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "mesh_asset", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"),
        "set_mesh_asset",
        "get_mesh_asset"
    );

    ClassDB::bind_method(D_METHOD("set_material_override", "material"), &Style3DResource::set_material_override);
    ClassDB::bind_method(D_METHOD("get_material_override"), &Style3DResource::get_material_override);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "material_override", PROPERTY_HINT_RESOURCE_TYPE, "Material"),
        "set_material_override",
        "get_material_override"
    );

    ClassDB::bind_method(D_METHOD("set_semantic_tags", "tags"), &Style3DResource::set_semantic_tags);
    ClassDB::bind_method(D_METHOD("get_semantic_tags"), &Style3DResource::get_semantic_tags);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "semantic_tags", PROPERTY_HINT_RESOURCE_TYPE, "Resource"),
        "set_semantic_tags",
        "get_semantic_tags"
    );

    ClassDB::bind_method(D_METHOD("set_nuclear_seme_mask", "mask"), &Style3DResource::set_nuclear_seme_mask);
    ClassDB::bind_method(D_METHOD("get_nuclear_seme_mask"), &Style3DResource::get_nuclear_seme_mask);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "nuclear_seme_mask"), "set_nuclear_seme_mask", "get_nuclear_seme_mask");

    ClassDB::bind_method(D_METHOD("set_peripheral_seme_mask", "mask"), &Style3DResource::set_peripheral_seme_mask);
    ClassDB::bind_method(D_METHOD("get_peripheral_seme_mask"), &Style3DResource::get_peripheral_seme_mask);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "peripheral_seme_mask"), "set_peripheral_seme_mask", "get_peripheral_seme_mask");

    ClassDB::bind_method(
        D_METHOD("commit_set_semantic_role_id", "role_id", "undo_redo"),
        &Style3DResource::commit_set_semantic_role_id,
        DEFVAL(Ref<IdeamUndoRedo>())
    );
    ClassDB::bind_method(
        D_METHOD("commit_set_mesh_asset", "mesh", "undo_redo"),
        &Style3DResource::commit_set_mesh_asset,
        DEFVAL(Ref<IdeamUndoRedo>())
    );
    ClassDB::bind_method(
        D_METHOD("commit_set_material_override", "material", "undo_redo"),
        &Style3DResource::commit_set_material_override,
        DEFVAL(Ref<IdeamUndoRedo>())
    );
}

void Style3DResource::set_semantic_role_id(int p_role_id) {
    semantic_role_id_ = static_cast<uint32_t>(p_role_id);
    emit_changed();
}

void Style3DResource::set_parent_role_selector(int p_role_id) {
    parent_role_selector_ = static_cast<uint32_t>(p_role_id);
    emit_changed();
}

void Style3DResource::set_cascade_layer(int p_layer) {
    cascade_layer_ = static_cast<core::StyleCascadeLayer>(std::clamp(p_layer, 0, 5));
    emit_changed();
}

void Style3DResource::set_priority(int p_priority) {
    priority_ = std::clamp(p_priority, -32768, 32767);
    emit_changed();
}

void Style3DResource::set_is_important(bool p_important) {
    is_important_ = p_important;
    emit_changed();
}

void Style3DResource::set_target_extents_scale(const godot::Vector3 &p_scale) {
    target_extents_scale_ = p_scale;
    emit_changed();
}

void Style3DResource::set_mesh_asset(const godot::Ref<godot::Mesh> &p_mesh) {
    mesh_asset_ = p_mesh;
    emit_changed();
}

void Style3DResource::set_material_override(const godot::Ref<godot::Material> &p_mat) {
    material_override_ = p_mat;
    emit_changed();
}

void Style3DResource::set_semantic_tags(const godot::Ref<godot::Resource> &p_tags) {
    semantic_tags_ = p_tags;
    emit_changed();
}

void Style3DResource::set_nuclear_seme_mask(int p_mask) {
    nuclear_seme_mask_ = static_cast<uint32_t>(p_mask);
    emit_changed();
}

void Style3DResource::set_peripheral_seme_mask(int p_mask) {
    peripheral_seme_mask_ = static_cast<uint32_t>(p_mask);
    emit_changed();
}

core::Style3DCascadeKeyPod Style3DResource::to_cascade_key_pod(uint32_t p_rule_id) const {
    uint32_t tag_nuclear = 0u;
    uint32_t tag_peripheral = 0u;
    Theme3DResource::extract_semantic_tag_masks(semantic_tags_.ptr(), tag_nuclear, tag_peripheral);

    core::Style3DCascadeKeyPod pod{};
    pod.rule_id = p_rule_id;
    pod.semantic_role_selector = semantic_role_id_;
    pod.parent_role_selector = parent_role_selector_;
    pod.required_nuclear_seme_mask = nuclear_seme_mask_ | tag_nuclear;
    pod.required_peripheral_seme_mask = peripheral_seme_mask_ | tag_peripheral;
    pod.priority = static_cast<int16_t>(std::clamp(priority_, -32768, 32767));
    pod.layer = cascade_layer_;
    pod.is_important = is_important_ ? 1u : 0u;
    pod.specificity = core::compute_style_3d_specificity(
        pod.semantic_role_selector,
        pod.parent_role_selector,
        pod.required_nuclear_seme_mask,
        pod.required_peripheral_seme_mask
    );
    return pod;
}

bool Style3DResource::matches_candidate(
    uint32_t p_candidate_role_id,
    uint32_t p_parent_role_id,
    uint32_t p_candidate_nuclear_mask,
    uint32_t p_candidate_peripheral_mask,
    const godot::Ref<godot::Resource> &p_candidate_tags
) const {
    (void)p_candidate_tags;
    const core::Style3DCascadeKeyPod pod = to_cascade_key_pod(0u);
    return core::style_cascade_matches(
        pod,
        p_candidate_role_id,
        p_parent_role_id,
        p_candidate_nuclear_mask,
        p_candidate_peripheral_mask
    );
}

void Style3DResource::commit_set_semantic_role_id(int p_role_id, const godot::Ref<IdeamUndoRedo> &p_undo_redo) {
    const int old_val = static_cast<int>(semantic_role_id_);
    commit_style_property(
        this,
        p_undo_redo,
        "Set Style3D Semantic Role",
        "set_semantic_role_id",
        p_role_id,
        old_val,
        [&]() { set_semantic_role_id(p_role_id); }
    );
}

void Style3DResource::commit_set_mesh_asset(
    const godot::Ref<godot::Mesh> &p_mesh,
    const godot::Ref<IdeamUndoRedo> &p_undo_redo
) {
    const godot::Ref<godot::Mesh> old_mesh = mesh_asset_;
    commit_style_property(
        this,
        p_undo_redo,
        "Set Style3D Mesh Asset",
        "set_mesh_asset",
        p_mesh,
        old_mesh,
        [&]() { set_mesh_asset(p_mesh); }
    );
}

void Style3DResource::commit_set_material_override(
    const godot::Ref<godot::Material> &p_mat,
    const godot::Ref<IdeamUndoRedo> &p_undo_redo
) {
    const godot::Ref<godot::Material> old_mat = material_override_;
    commit_style_property(
        this,
        p_undo_redo,
        "Set Style3D Material Override",
        "set_material_override",
        p_mat,
        old_mat,
        [&]() { set_material_override(p_mat); }
    );
}

// ============================================================================
// Theme3DResource
// ============================================================================

void Theme3DResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_default_layer", "layer"), &Theme3DResource::set_default_layer);
    ClassDB::bind_method(D_METHOD("get_default_layer"), &Theme3DResource::get_default_layer);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "default_layer",
            PROPERTY_HINT_ENUM,
            "ArchetypeDefault:0,BlueprintRoom:1,ThemeEra:2,DamageOrWear:3,DreamSurrealism:4,UserCustomization:5"
        ),
        "set_default_layer",
        "get_default_layer"
    );

    ClassDB::bind_method(D_METHOD("set_cascade_rules", "rules"), &Theme3DResource::set_cascade_rules);
    ClassDB::bind_method(D_METHOD("get_cascade_rules"), &Theme3DResource::get_cascade_rules);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "cascade_rules", PROPERTY_HINT_ARRAY_TYPE, "Style3DResource"),
        "set_cascade_rules",
        "get_cascade_rules"
    );

    ClassDB::bind_method(D_METHOD("add_style_rule", "style"), &Theme3DResource::add_style_rule);
    ClassDB::bind_method(D_METHOD("clear_style_rules"), &Theme3DResource::clear_style_rules);
    ClassDB::bind_method(D_METHOD("set_style_for_role", "semantic_role_id", "style"), &Theme3DResource::set_style_for_role);
    ClassDB::bind_method(D_METHOD("get_style_for_role", "semantic_role_id"), &Theme3DResource::get_style_for_role);
    ClassDB::bind_method(
        D_METHOD("resolve_cascaded_style", "candidate_role_id", "parent_role_id", "candidate_tags"),
        &Theme3DResource::resolve_cascaded_style,
        DEFVAL(0),
        DEFVAL(Ref<Resource>())
    );
}

void Theme3DResource::register_semantic_tag_extractor(SemeMaskExtractorFn p_fn) noexcept {
    g_seme_mask_extractor.store(p_fn, std::memory_order_release);
}

void Theme3DResource::extract_semantic_tag_masks(
    const godot::Resource *p_tags,
    uint32_t &r_nuclear_lo32,
    uint32_t &r_peripheral_lo32
) {
    r_nuclear_lo32 = 0u;
    r_peripheral_lo32 = 0u;
    if (!p_tags) {
        return;
    }
    const SemeMaskExtractorFn fn = g_seme_mask_extractor.load(std::memory_order_acquire);
    if (fn) {
        (void)fn(p_tags, r_nuclear_lo32, r_peripheral_lo32);
    }
}

void Theme3DResource::set_default_layer(int p_layer) {
    default_layer_ = std::clamp(p_layer, 0, 5);
    emit_changed();
}

void Theme3DResource::set_cascade_rules(const godot::TypedArray<Style3DResource> &p_rules) {
    cascade_rules_ = p_rules;
    emit_changed();
}

void Theme3DResource::add_style_rule(const godot::Ref<Style3DResource> &p_style) {
    if (p_style.is_null()) {
        return;
    }
    cascade_rules_.push_back(p_style);
    role_to_style_map_[p_style->get_semantic_role_id()] = p_style;
    emit_changed();
}

void Theme3DResource::clear_style_rules() {
    cascade_rules_.clear();
    role_to_style_map_.clear();
    emit_changed();
}

void Theme3DResource::set_style_for_role(int p_semantic_role_id, const godot::Ref<Style3DResource> &p_style) {
    role_to_style_map_[p_semantic_role_id] = p_style;
    if (p_style.is_valid()) {
        p_style->set_semantic_role_id(p_semantic_role_id);
        if (!cascade_rules_.has(p_style)) {
            cascade_rules_.push_back(p_style);
        }
    }
    emit_changed();
}

godot::Ref<Style3DResource> Theme3DResource::get_style_for_role(int p_semantic_role_id) const {
    if (role_to_style_map_.has(p_semantic_role_id)) {
        return role_to_style_map_[p_semantic_role_id];
    }
    return resolve_cascaded_style(p_semantic_role_id);
}

godot::Ref<Style3DResource> Theme3DResource::resolve_cascaded_style(
    int p_candidate_role_id,
    int p_parent_role_id,
    const godot::Ref<godot::Resource> &p_candidate_tags
) const {
    uint32_t cand_nuc = 0u;
    uint32_t cand_per = 0u;
    extract_semantic_tag_masks(p_candidate_tags.ptr(), cand_nuc, cand_per);

    const uint32_t candidate_role = static_cast<uint32_t>(p_candidate_role_id);
    const uint32_t parent_role = static_cast<uint32_t>(p_parent_role_id);

    godot::Ref<Style3DResource> winning_style;
    core::Style3DCascadeKeyPod winning_pod{};
    bool has_winner = false;

    for (int i = 0; i < cascade_rules_.size(); ++i) {
        const godot::Ref<Style3DResource> style = cascade_rules_[i];
        if (style.is_null()) {
            continue;
        }
        if (!style->matches_candidate(candidate_role, parent_role, cand_nuc, cand_per, p_candidate_tags)) {
            continue;
        }

        const core::Style3DCascadeKeyPod pod = style->to_cascade_key_pod(static_cast<uint32_t>(i));
        if (!has_winner || core::style_cascade_beats(pod, winning_pod)) {
            winning_style = style;
            winning_pod = pod;
            has_winner = true;
        }
    }

    return winning_style;
}

} // namespace ideam::godot_ext
