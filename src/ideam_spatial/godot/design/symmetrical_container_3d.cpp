#include "godot/design/symmetrical_container_3d.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/node_path.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

void SymmetricalContainer3D::_bind_methods() {
    using namespace godot;

    BIND_ENUM_CONSTANT(SYM_MODE_BILATERAL_X);
    BIND_ENUM_CONSTANT(SYM_MODE_BILATERAL_Y);
    BIND_ENUM_CONSTANT(SYM_MODE_BILATERAL_Z);
    BIND_ENUM_CONSTANT(SYM_MODE_RADIAL_N);
    BIND_ENUM_CONSTANT(SYM_MODE_GLIDE_ALTERNATING);
    BIND_ENUM_CONSTANT(SYM_MODE_CENTRAL_INVERSION);

    ADD_GROUP("Biological Symmetry", "");

    ClassDB::bind_method(D_METHOD("set_symmetry_mode", "mode"), &SymmetricalContainer3D::set_symmetry_mode);
    ClassDB::bind_method(D_METHOD("get_symmetry_mode"), &SymmetricalContainer3D::get_symmetry_mode);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "symmetry_mode",
            PROPERTY_HINT_ENUM,
            "Bilateral X (YZ Plane):0,Bilateral Y (XZ Plane):1,Bilateral Z (XY Plane):2,Radial N-Fold:3,Glide Alternating:4,Central Inversion:5"
        ),
        "set_symmetry_mode",
        "get_symmetry_mode"
    );

    ClassDB::bind_method(D_METHOD("set_radial_fold_count", "folds"), &SymmetricalContainer3D::set_radial_fold_count);
    ClassDB::bind_method(D_METHOD("get_radial_fold_count"), &SymmetricalContainer3D::get_radial_fold_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "radial_fold_count", PROPERTY_HINT_RANGE, "2,16,1"), "set_radial_fold_count", "get_radial_fold_count");

    ClassDB::bind_method(D_METHOD("set_glide_offset", "offset"), &SymmetricalContainer3D::set_glide_offset);
    ClassDB::bind_method(D_METHOD("get_glide_offset"), &SymmetricalContainer3D::get_glide_offset);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "glide_offset"), "set_glide_offset", "get_glide_offset");

    ClassDB::bind_method(D_METHOD("set_symmetry_locked", "locked"), &SymmetricalContainer3D::set_symmetry_locked);
    ClassDB::bind_method(D_METHOD("is_symmetry_locked"), &SymmetricalContainer3D::is_symmetry_locked);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "symmetry_locked"), "set_symmetry_locked", "is_symmetry_locked");

    ClassDB::bind_method(D_METHOD("set_clamp_midline_children", "clamp"), &SymmetricalContainer3D::set_clamp_midline_children);
    ClassDB::bind_method(D_METHOD("get_clamp_midline_children"), &SymmetricalContainer3D::get_clamp_midline_children);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "clamp_midline_children"), "set_clamp_midline_children", "get_clamp_midline_children");

    ClassDB::bind_method(D_METHOD("set_pair_registry", "registry"), &SymmetricalContainer3D::set_pair_registry);
    ClassDB::bind_method(D_METHOD("get_pair_registry"), &SymmetricalContainer3D::get_pair_registry);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "pair_registry"), "set_pair_registry", "get_pair_registry");

    ClassDB::bind_method(D_METHOD("register_symmetry_pair", "name_a", "name_b"), &SymmetricalContainer3D::register_symmetry_pair);
    ClassDB::bind_method(D_METHOD("unregister_symmetry_pair", "name"), &SymmetricalContainer3D::unregister_symmetry_pair);
    ClassDB::bind_method(D_METHOD("find_mirror_partner_node", "node"), &SymmetricalContainer3D::find_mirror_partner_node);
    ClassDB::bind_method(D_METHOD("propagate_subtree_edit", "edited_node"), &SymmetricalContainer3D::propagate_subtree_edit);
    ClassDB::bind_method(D_METHOD("sync_all_pairs"), &SymmetricalContainer3D::sync_all_pairs);
    ClassDB::bind_static_method(
        "SymmetricalContainer3D",
        D_METHOD("mirror_transform_right_handed", "xform", "mode", "glide_offset"),
        &SymmetricalContainer3D::mirror_transform_right_handed,
        DEFVAL(Vector3())
    );

    ClassDB::bind_method(
        D_METHOD("_on_descendant_container_layout_changed", "container"),
        &SymmetricalContainer3D::_on_descendant_container_layout_changed
    );

    ADD_SIGNAL(MethodInfo("symmetry_pair_synced", PropertyInfo(Variant::OBJECT, "source"), PropertyInfo(Variant::OBJECT, "partner")));
}

void SymmetricalContainer3D::_notification(int p_what) {
    switch (p_what) {
        case NOTIFICATION_ENTER_TREE:
        case NOTIFICATION_CHILD_ORDER_CHANGED:
            _connect_descendant_containers(this);
            if (get_auto_refit_children()) {
                refit_children_3d();
            }
            break;
        case NOTIFICATION_EXIT_TREE:
            _disconnect_descendant_containers(this);
            break;
        default:
            break;
    }
}

void SymmetricalContainer3D::_connect_descendant_containers(godot::Node *p_node) {
    if (!p_node) return;
    const int cc = p_node->get_child_count();
    for (int i = 0; i < cc; ++i) {
        godot::Node *c = p_node->get_child(i);
        if (auto *cont = godot::Object::cast_to<Container3D>(c)) {
            const godot::Callable cb = godot::Callable(this, "_on_descendant_container_layout_changed").bind(cont);
            if (!cont->is_connected("container_layout_changed", cb)) {
                cont->connect("container_layout_changed", cb);
            }
        }
        _connect_descendant_containers(c);
    }
}

void SymmetricalContainer3D::_disconnect_descendant_containers(godot::Node *p_node) {
    if (!p_node) return;
    const int cc = p_node->get_child_count();
    for (int i = 0; i < cc; ++i) {
        godot::Node *c = p_node->get_child(i);
        if (auto *cont = godot::Object::cast_to<Container3D>(c)) {
            const godot::Callable cb = godot::Callable(this, "_on_descendant_container_layout_changed").bind(cont);
            if (cont->is_connected("container_layout_changed", cb)) {
                cont->disconnect("container_layout_changed", cb);
            }
        }
        _disconnect_descendant_containers(c);
    }
}

void SymmetricalContainer3D::_on_descendant_container_layout_changed(godot::Object *p_container) {
    if (!symmetry_locked_ || is_syncing_lockstep_) return;
    if (auto *n3d = godot::Object::cast_to<godot::Node3D>(p_container)) {
        propagate_subtree_edit(n3d);
    }
}

godot::String SymmetricalContainer3D::_swap_lr_name(const godot::String &p_name) {
    if (p_name.ends_with("_L")) return p_name.substr(0, p_name.length() - 2) + "_R";
    if (p_name.ends_with("_R")) return p_name.substr(0, p_name.length() - 2) + "_L";
    if (p_name.begins_with("Left"))  return godot::String("Right") + p_name.substr(4);
    if (p_name.begins_with("Right")) return godot::String("Left") + p_name.substr(5);
    if (p_name.contains("_L_")) return p_name.replace("_L_", "_R_");
    if (p_name.contains("_R_")) return p_name.replace("_R_", "_L_");
    return godot::String();
}

godot::Node3D *SymmetricalContainer3D::_find_direct_branch_ancestor(godot::Node *p_node) const {
    godot::Node *cur = p_node;
    while (cur && cur->get_parent() != this) {
        cur = cur->get_parent();
    }
    return (cur && cur->get_parent() == this) ? godot::Object::cast_to<godot::Node3D>(cur) : nullptr;
}

godot::String SymmetricalContainer3D::_resolve_partner_branch_name(const godot::String &p_branch_name) const {
    if (pair_registry_.has(p_branch_name)) {
        return godot::String(pair_registry_[p_branch_name]);
    }
    const godot::Array keys = pair_registry_.keys();
    for (int64_t i = 0; i < keys.size(); ++i) {
        const godot::String k = keys[i];
        if (godot::String(pair_registry_[k]) == p_branch_name) {
            return k;
        }
    }
    return _swap_lr_name(p_branch_name);
}

int SymmetricalContainer3D::get_mirror_axis_index(SymmetryContainerMode p_mode) noexcept {
    switch (p_mode) {
        case SYM_MODE_BILATERAL_Y: return 1;
        case SYM_MODE_BILATERAL_Z: return 2;
        case SYM_MODE_BILATERAL_X:
        case SYM_MODE_GLIDE_ALTERNATING:
        default:                   return 0;
    }
}

godot::Transform3D SymmetricalContainer3D::mirror_transform_right_handed(
    const godot::Transform3D &p_xform,
    SymmetryContainerMode p_mode,
    const godot::Vector3 &p_glide_offset
) {
    godot::Vector3 pos   = p_xform.origin;
    godot::Vector3 euler = p_xform.basis.get_euler();
    godot::Vector3 scale = p_xform.basis.get_scale();
    scale = godot::Vector3(std::abs(scale.x), std::abs(scale.y), std::abs(scale.z));

    switch (p_mode) {
        case SYM_MODE_BILATERAL_X:
            pos.x   = -pos.x;
            euler.y = -euler.y;
            euler.z = -euler.z;
            break;
        case SYM_MODE_BILATERAL_Y:
            pos.y   = -pos.y;
            euler.x = -euler.x;
            euler.z = -euler.z;
            break;
        case SYM_MODE_BILATERAL_Z:
            pos.z   = -pos.z;
            euler.x = -euler.x;
            euler.y = -euler.y;
            break;
        case SYM_MODE_GLIDE_ALTERNATING:
            pos.x   = -pos.x;
            pos    += p_glide_offset;
            euler.y = -euler.y;
            euler.z = -euler.z;
            break;
        case SYM_MODE_CENTRAL_INVERSION:
            pos     = -pos;
            euler.y = euler.y + static_cast<real_t>(godot::Math::PI);
            break;
        case SYM_MODE_RADIAL_N:
        default:
            break;
    }

    godot::Basis out_basis = godot::Basis::from_euler(euler);
    out_basis.scale(scale);
    return godot::Transform3D(out_basis, pos);
}

godot::Node3D *SymmetricalContainer3D::find_mirror_partner_node(godot::Node3D *p_node) const {
    if (!p_node || p_node == this) return nullptr;
    godot::Node3D *branch = _find_direct_branch_ancestor(p_node);
    if (!branch) return nullptr;

    const godot::String partner_branch_name = _resolve_partner_branch_name(branch->get_name());
    if (partner_branch_name.is_empty()) return nullptr;

    godot::Node *partner_branch = get_node_or_null(godot::NodePath(partner_branch_name));
    if (!partner_branch) return nullptr;

    if (p_node == branch) {
        return godot::Object::cast_to<godot::Node3D>(partner_branch);
    }

    const godot::NodePath rel_path = branch->get_path_to(p_node);
    if (godot::Node *direct = partner_branch->get_node_or_null(rel_path)) {
        return godot::Object::cast_to<godot::Node3D>(direct);
    }

    godot::Node *cur = partner_branch;
    for (int i = 0; i < rel_path.get_name_count() && cur; ++i) {
        const godot::String seg = rel_path.get_name(i);
        godot::Node *next = cur->get_node_or_null(godot::NodePath(seg));
        if (!next) {
            const godot::String swapped = _swap_lr_name(seg);
            if (!swapped.is_empty()) {
                next = cur->get_node_or_null(godot::NodePath(swapped));
            }
        }
        cur = next;
    }
    return godot::Object::cast_to<godot::Node3D>(cur);
}

bool SymmetricalContainer3D::propagate_subtree_edit(godot::Node3D *p_edited_node) {
    if (!symmetry_locked_ || is_syncing_lockstep_ || !p_edited_node || p_edited_node == this) {
        return false;
    }

    godot::Node3D *partner = find_mirror_partner_node(p_edited_node);
    if (!partner) {
        if (clamp_midline_children_ && p_edited_node->get_parent() == this) {
            godot::Vector3 pos = p_edited_node->get_position();
            if (symmetry_mode_ == SYM_MODE_BILATERAL_X) pos.x = 0.0f;
            else if (symmetry_mode_ == SYM_MODE_BILATERAL_Y) pos.y = 0.0f;
            else if (symmetry_mode_ == SYM_MODE_BILATERAL_Z) pos.z = 0.0f;
            p_edited_node->set_position(pos);
        }
        return false;
    }

    is_syncing_lockstep_ = true;

    const godot::Transform3D mirrored_xf = mirror_transform_right_handed(
        p_edited_node->get_transform(),
        symmetry_mode_,
        glide_offset_
    );
    partner->set_transform(mirrored_xf);

    auto *src_cont = godot::Object::cast_to<Container3D>(p_edited_node);
    auto *dst_cont = godot::Object::cast_to<Container3D>(partner);
    if (src_cont && dst_cont) {
        dst_cont->apply_mirrored_layout_params(
            src_cont->export_layout_params(),
            get_mirror_axis_index(symmetry_mode_)
        );
    }

    is_syncing_lockstep_ = false;
    emit_signal("symmetry_pair_synced", p_edited_node, partner);
    return true;
}

void SymmetricalContainer3D::sync_all_pairs() {
    if (!symmetry_locked_ || is_syncing_lockstep_) return;

    if (symmetry_mode_ == SYM_MODE_RADIAL_N) {
        refit_children_3d();
        return;
    }

    godot::HashMap<uint64_t, bool> visited;
    const int cc = get_child_count();
    for (int i = 0; i < cc; ++i) {
        auto *child = godot::Object::cast_to<godot::Node3D>(get_child(i));
        if (!child || visited.has(child->get_instance_id())) continue;

        godot::Node3D *partner = find_mirror_partner_node(child);
        if (partner) {
            visited[child->get_instance_id()]   = true;
            visited[partner->get_instance_id()] = true;
            propagate_subtree_edit(child);
        } else if (clamp_midline_children_) {
            propagate_subtree_edit(child);
        }
    }
}

void SymmetricalContainer3D::refit_children_3d() {
    if (!symmetry_locked_ || is_syncing_lockstep_) return;

    if (symmetry_mode_ == SYM_MODE_RADIAL_N) {
        const int n = get_child_count();
        if (n <= 0) return;
        const int folds = std::max(2, radial_fold_count_);
        const float step_rad = static_cast<float>(godot::Math::TAU) / static_cast<float>(folds);
        const float radius   = std::max(0.01f, static_cast<float>(get_cell_spacing().x));

        is_syncing_lockstep_ = true;
        for (int i = 0; i < n; ++i) {
            if (auto *child = godot::Object::cast_to<godot::Node3D>(get_child(i))) {
                const float angle = step_rad * static_cast<float>(i % folds);
                const int ring    = i / folds;
                child->set_position(godot::Vector3(
                    std::cos(angle) * radius,
                    static_cast<float>(ring) * get_cell_spacing().y,
                    std::sin(angle) * radius
                ));
                child->set_rotation(godot::Vector3(0.0f, -angle, 0.0f));
            }
        }
        is_syncing_lockstep_ = false;
        notify_layout_changed();
        return;
    }

    sync_all_pairs();
    notify_layout_changed();
}

void SymmetricalContainer3D::set_symmetry_mode(SymmetryContainerMode p_mode) {
    symmetry_mode_ = p_mode;
    if (get_auto_refit_children()) refit_children_3d();
}

void SymmetricalContainer3D::set_radial_fold_count(int p_folds) {
    radial_fold_count_ = std::clamp(p_folds, 2, 16);
    if (get_auto_refit_children()) refit_children_3d();
}

void SymmetricalContainer3D::set_glide_offset(const godot::Vector3 &p_offset) {
    glide_offset_ = p_offset;
    if (get_auto_refit_children()) refit_children_3d();
}

void SymmetricalContainer3D::set_symmetry_locked(bool p_locked) {
    symmetry_locked_ = p_locked;
    if (symmetry_locked_ && get_auto_refit_children()) {
        refit_children_3d();
    }
}

void SymmetricalContainer3D::set_clamp_midline_children(bool p_clamp) {
    clamp_midline_children_ = p_clamp;
    if (get_auto_refit_children()) refit_children_3d();
}

void SymmetricalContainer3D::set_pair_registry(const godot::Dictionary &p_reg) {
    pair_registry_ = p_reg;
    if (get_auto_refit_children()) refit_children_3d();
}

void SymmetricalContainer3D::register_symmetry_pair(const godot::String &p_name_a, const godot::String &p_name_b) {
    if (p_name_a.is_empty() || p_name_b.is_empty() || p_name_a == p_name_b) return;
    pair_registry_[p_name_a] = p_name_b;
    if (get_auto_refit_children()) sync_all_pairs();
}

void SymmetricalContainer3D::unregister_symmetry_pair(const godot::String &p_name) {
    pair_registry_.erase(p_name);
}

godot::Dictionary SymmetricalContainer3D::export_layout_params() const {
    godot::Dictionary d = Container3D::export_layout_params();
    d["symmetry_mode"]     = static_cast<int64_t>(symmetry_mode_);
    d["radial_fold_count"] = static_cast<int64_t>(radial_fold_count_);
    d["glide_offset"]      = glide_offset_;
    return d;
}

void SymmetricalContainer3D::apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) {
    Container3D::apply_mirrored_layout_params(p_params, p_mirror_axis);
    if (p_params.has("radial_fold_count")) {
        radial_fold_count_ = std::clamp(static_cast<int>(static_cast<int64_t>(p_params["radial_fold_count"])), 2, 16);
    }
    if (p_params.has("glide_offset")) {
        godot::Vector3 go = p_params["glide_offset"];
        if (p_mirror_axis == 0) go.x = -go.x;
        else if (p_mirror_axis == 1) go.y = -go.y;
        else go.z = -go.z;
        glide_offset_ = go;
    }
    if (get_auto_refit_children()) refit_children_3d();
}

} // namespace ideam::godot_ext
