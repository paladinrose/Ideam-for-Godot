#include "godot/design/metamorphic_container_3d.h"

#include "godot/design/bio_containers_3d.h"
#include "godot/design/symmetrical_container_3d.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

inline godot::Vector3 glm3_to_gd(const glm::vec3 &v) noexcept {
    return godot::Vector3(v.x, v.y, v.z);
}

inline glm::vec3 gd_to_glm3(const godot::Vector3 &v) noexcept {
    return glm::vec3(static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z));
}

} // namespace

// ============================================================================
// MetamorphicMutationResource
// ============================================================================

void MetamorphicMutationResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_profile_name", "name"), &MetamorphicMutationResource::set_profile_name);
    ClassDB::bind_method(D_METHOD("get_profile_name"), &MetamorphicMutationResource::get_profile_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "profile_name"), "set_profile_name", "get_profile_name");

    ClassDB::bind_method(D_METHOD("set_global_seed", "seed"), &MetamorphicMutationResource::set_global_seed);
    ClassDB::bind_method(D_METHOD("get_global_seed"), &MetamorphicMutationResource::get_global_seed);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "global_seed"), "set_global_seed", "get_global_seed");

    ClassDB::bind_method(D_METHOD("set_rules_data", "rules"), &MetamorphicMutationResource::set_rules_data);
    ClassDB::bind_method(D_METHOD("get_rules_data"), &MetamorphicMutationResource::get_rules_data);
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "rules_data"), "set_rules_data", "get_rules_data");

    ClassDB::bind_method(D_METHOD("clear_rules"), &MetamorphicMutationResource::clear_rules);
    ClassDB::bind_method(
        D_METHOD(
            "add_rule",
            "rule_name",
            "target_name",
            "op",
            "phase_start",
            "phase_end",
            "intensity",
            "offset_delta",
            "rotation_delta_deg",
            "scale_multiplier",
            "force_break_symmetry"
        ),
        &MetamorphicMutationResource::add_rule,
        DEFVAL(1),
        DEFVAL(static_cast<real_t>(0.0)),
        DEFVAL(static_cast<real_t>(1.0)),
        DEFVAL(static_cast<real_t>(1.0)),
        DEFVAL(Vector3()),
        DEFVAL(Vector3()),
        DEFVAL(Vector3(1.0f, 1.0f, 1.0f)),
        DEFVAL(true)
    );
    ClassDB::bind_method(D_METHOD("get_rule_count"), &MetamorphicMutationResource::get_rule_count);

    ClassDB::bind_method(
        D_METHOD("load_asymmetric_hypertrophy_preset"),
        &MetamorphicMutationResource::load_asymmetric_hypertrophy_preset
    );
    ClassDB::bind_method(
        D_METHOD("load_radial_bloom_preset"),
        &MetamorphicMutationResource::load_radial_bloom_preset
    );
    ClassDB::bind_method(
        D_METHOD("generate_sporadic_preset", "seed"),
        &MetamorphicMutationResource::generate_sporadic_preset,
        DEFVAL(1337)
    );
    ClassDB::bind_method(
        D_METHOD("load_named_preset", "preset_id"),
        &MetamorphicMutationResource::load_named_preset
    );
    ClassDB::bind_method(
        D_METHOD("get_available_presets"),
        &MetamorphicMutationResource::get_available_presets
    );
    ClassDB::bind_method(
        D_METHOD("load_resident_evil_g_stage_preset"),
        &MetamorphicMutationResource::load_resident_evil_g_stage_preset
    );
}

void MetamorphicMutationResource::set_profile_name(const godot::String &p_name) {
    core_.set_profile_name(p_name.utf8().get_data());
    emit_changed();
}

godot::String MetamorphicMutationResource::get_profile_name() const {
    return godot::String::utf8(std::string(core_.get_profile_name()).c_str());
}

void MetamorphicMutationResource::set_global_seed(int p_seed) {
    core_.set_global_seed(static_cast<uint32_t>(std::max(0, p_seed)));
    emit_changed();
}

void MetamorphicMutationResource::set_rules_data(const godot::TypedArray<godot::Dictionary> &p_rules) {
    core_.clear_rules();
    for (int64_t i = 0; i < p_rules.size(); ++i) {
        const godot::Dictionary d = p_rules[i];
        core::MetamorphicRule r{};
        r.rule_name            = godot::String(d.get("rule_name", "Rule")).utf8().get_data();
        r.target_name          = godot::String(d.get("target_name", "*")).utf8().get_data();
        r.op                   = static_cast<core::MetamorphicOp>(std::clamp<int>(int(d.get("op", 1)), 0, 6));
        r.phase_start          = float(d.get("phase_start", 0.0));
        r.phase_end            = float(d.get("phase_end", 1.0));
        r.intensity            = float(d.get("intensity", 1.0));
        r.offset_delta         = gd_to_glm3(d.get("offset_delta", godot::Vector3()));
        r.rotation_delta_deg   = gd_to_glm3(d.get("rotation_delta_deg", godot::Vector3()));
        r.scale_multiplier     = gd_to_glm3(d.get("scale_multiplier", godot::Vector3(1.0f, 1.0f, 1.0f)));
        r.radial_arc_delta_deg = float(d.get("radial_arc_delta_deg", 0.0));
        r.radial_radius_delta  = float(d.get("radial_radius_delta", 0.0));
        r.csg_smooth_k         = float(d.get("csg_smooth_k", 0.12));
        r.branch_generations   = static_cast<uint32_t>(std::max<int>(0, int(d.get("branch_generations", 2))));
        r.seed                 = static_cast<uint32_t>(std::max<int>(0, int(d.get("seed", 1337))));
        r.force_break_symmetry = bool(d.get("force_break_symmetry", true));
        core_.add_rule(r);
    }
    emit_changed();
}

godot::TypedArray<godot::Dictionary> MetamorphicMutationResource::get_rules_data() const {
    godot::TypedArray<godot::Dictionary> out;
    for (const auto &r : core_.rules()) {
        godot::Dictionary d;
        d["rule_name"]            = godot::String::utf8(r.rule_name.c_str());
        d["target_name"]          = godot::String::utf8(r.target_name.c_str());
        d["op"]                   = static_cast<int64_t>(r.op);
        d["phase_start"]          = static_cast<double>(r.phase_start);
        d["phase_end"]            = static_cast<double>(r.phase_end);
        d["intensity"]            = static_cast<double>(r.intensity);
        d["offset_delta"]         = glm3_to_gd(r.offset_delta);
        d["rotation_delta_deg"]   = glm3_to_gd(r.rotation_delta_deg);
        d["scale_multiplier"]     = glm3_to_gd(r.scale_multiplier);
        d["radial_arc_delta_deg"] = static_cast<double>(r.radial_arc_delta_deg);
        d["radial_radius_delta"]  = static_cast<double>(r.radial_radius_delta);
        d["csg_smooth_k"]         = static_cast<double>(r.csg_smooth_k);
        d["branch_generations"]   = static_cast<int64_t>(r.branch_generations);
        d["seed"]                 = static_cast<int64_t>(r.seed);
        d["force_break_symmetry"] = r.force_break_symmetry;
        out.append(d);
    }
    return out;
}

void MetamorphicMutationResource::clear_rules() {
    core_.clear_rules();
    emit_changed();
}

int MetamorphicMutationResource::add_rule(
    const godot::String &p_rule_name,
    const godot::String &p_target_name,
    int p_op,
    real_t p_phase_start,
    real_t p_phase_end,
    real_t p_intensity,
    const godot::Vector3 &p_offset_delta,
    const godot::Vector3 &p_rotation_delta_deg,
    const godot::Vector3 &p_scale_multiplier,
    bool p_force_break_symmetry
) {
    core::MetamorphicRule r{};
    r.rule_name            = p_rule_name.utf8().get_data();
    r.target_name          = p_target_name.utf8().get_data();
    r.op                   = static_cast<core::MetamorphicOp>(std::clamp(p_op, 0, 6));
    r.phase_start          = static_cast<float>(p_phase_start);
    r.phase_end            = static_cast<float>(p_phase_end);
    r.intensity            = static_cast<float>(p_intensity);
    r.offset_delta         = gd_to_glm3(p_offset_delta);
    r.rotation_delta_deg   = gd_to_glm3(p_rotation_delta_deg);
    r.scale_multiplier     = gd_to_glm3(p_scale_multiplier);
    r.force_break_symmetry = p_force_break_symmetry;
    core_.add_rule(r);
    emit_changed();
    return static_cast<int>(core_.rules().size() - 1u);
}

void MetamorphicMutationResource::load_asymmetric_hypertrophy_preset() {
    core_ = core::MetamorphicCore::create_asymmetric_hypertrophy_preset();
    emit_changed();
}

void MetamorphicMutationResource::load_radial_bloom_preset() {
    core_ = core::MetamorphicCore::create_radial_bloom_preset();
    emit_changed();
}

void MetamorphicMutationResource::generate_sporadic_preset(int p_seed) {
    core_ = core::MetamorphicCore::create_sporadic_mutation_preset(static_cast<uint32_t>(std::max(0, p_seed)));
    emit_changed();
}

bool MetamorphicMutationResource::load_named_preset(const godot::String &p_preset_id) {
    if (p_preset_id == "asymmetric_hypertrophy") {
        load_asymmetric_hypertrophy_preset();
        return true;
    }
    if (p_preset_id == "radial_bloom") {
        load_radial_bloom_preset();
        return true;
    }
    if (p_preset_id == "sporadic") {
        generate_sporadic_preset(static_cast<int>(core_.get_global_seed()));
        return true;
    }

    const godot::CharString cs = p_preset_id.utf8();
    core::MetamorphicCore loaded;
    if (cs.get_data() && core::MetamorphicCore::try_create_preset(cs.get_data(), loaded)) {
        core_ = std::move(loaded);
        emit_changed();
        return true;
    }
    return false;
}

godot::PackedStringArray MetamorphicMutationResource::get_available_presets() const {
    godot::PackedStringArray out;
    out.append("asymmetric_hypertrophy");
    out.append("radial_bloom");
    out.append("sporadic");
    for (const std::string &id : core::MetamorphicCore::list_registered_presets()) {
        out.append(godot::String::utf8(id.c_str()));
    }
    return out;
}

void MetamorphicMutationResource::load_resident_evil_g_stage_preset() {
    core::MetamorphicCore loaded;
    if (core::MetamorphicCore::try_create_preset("resident_evil_g_stage", loaded)) {
        core_ = std::move(loaded);
    } else {
        core_ = core::MetamorphicCore::create_asymmetric_hypertrophy_preset();
    }
    emit_changed();
}

// ============================================================================
// MetamorphicContainer3D
// ============================================================================

void MetamorphicContainer3D::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Metamorphic Mutation", "");

    ClassDB::bind_method(D_METHOD("set_mutation_profile", "profile"), &MetamorphicContainer3D::set_mutation_profile);
    ClassDB::bind_method(D_METHOD("get_mutation_profile"), &MetamorphicContainer3D::get_mutation_profile);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "mutation_profile", PROPERTY_HINT_RESOURCE_TYPE, "MetamorphicMutationResource"),
        "set_mutation_profile",
        "get_mutation_profile"
    );

    ClassDB::bind_method(D_METHOD("set_mutation_phase", "phase"), &MetamorphicContainer3D::set_mutation_phase);
    ClassDB::bind_method(D_METHOD("get_mutation_phase"), &MetamorphicContainer3D::get_mutation_phase);
    ADD_PROPERTY(
        PropertyInfo(Variant::FLOAT, "mutation_phase", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"),
        "set_mutation_phase",
        "get_mutation_phase"
    );

    ClassDB::bind_method(D_METHOD("set_sporadic_seed", "seed"), &MetamorphicContainer3D::set_sporadic_seed);
    ClassDB::bind_method(D_METHOD("get_sporadic_seed"), &MetamorphicContainer3D::get_sporadic_seed);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "sporadic_seed"), "set_sporadic_seed", "get_sporadic_seed");

    ClassDB::bind_method(D_METHOD("set_auto_unlock_symmetry", "unlock"), &MetamorphicContainer3D::set_auto_unlock_symmetry);
    ClassDB::bind_method(D_METHOD("get_auto_unlock_symmetry"), &MetamorphicContainer3D::get_auto_unlock_symmetry);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_unlock_symmetry"), "set_auto_unlock_symmetry", "get_auto_unlock_symmetry");

    ClassDB::bind_method(D_METHOD("capture_baseline"), &MetamorphicContainer3D::capture_baseline);
    ClassDB::bind_method(D_METHOD("reset_to_baseline"), &MetamorphicContainer3D::reset_to_baseline);
    ClassDB::bind_method(
        D_METHOD("apply_to_scaffold_resource", "target_scaffold", "baseline_scaffold"),
        &MetamorphicContainer3D::apply_to_scaffold_resource
    );
    ClassDB::bind_method(D_METHOD("_on_profile_changed"), &MetamorphicContainer3D::_on_profile_changed);

    ADD_SIGNAL(MethodInfo("mutation_phase_changed", PropertyInfo(Variant::FLOAT, "phase")));
}

MetamorphicContainer3D::~MetamorphicContainer3D() {
    if (mutation_profile_.is_valid()) {
        const godot::Callable cb(this, "_on_profile_changed");
        if (mutation_profile_->is_connected("changed", cb)) {
            mutation_profile_->disconnect("changed", cb);
        }
    }
}

void MetamorphicContainer3D::_on_profile_changed() {
    if (get_auto_refit_children()) {
        refit_children_3d();
    }
}

void MetamorphicContainer3D::set_mutation_profile(const godot::Ref<MetamorphicMutationResource> &p_profile) {
    const godot::Callable cb(this, "_on_profile_changed");
    if (mutation_profile_.is_valid() && mutation_profile_->is_connected("changed", cb)) {
        mutation_profile_->disconnect("changed", cb);
    }
    mutation_profile_ = p_profile;
    if (mutation_profile_.is_valid() && !mutation_profile_->is_connected("changed", cb)) {
        mutation_profile_->connect("changed", cb);
    }
    if (get_auto_refit_children()) {
        refit_children_3d();
    }
}

void MetamorphicContainer3D::set_mutation_phase(real_t p_phase) {
    mutation_phase_ = std::clamp<real_t>(p_phase, static_cast<real_t>(0.0), static_cast<real_t>(1.0));
    if (get_auto_refit_children()) {
        refit_children_3d();
    }
    emit_signal("mutation_phase_changed", mutation_phase_);
}

void MetamorphicContainer3D::set_sporadic_seed(int p_seed) {
    sporadic_seed_ = std::max(0, p_seed);
    if (mutation_profile_.is_valid()) {
        mutation_profile_->set_global_seed(sporadic_seed_);
    }
    if (get_auto_refit_children()) {
        refit_children_3d();
    }
}

void MetamorphicContainer3D::set_auto_unlock_symmetry(bool p_unlock) {
    auto_unlock_symmetry_ = p_unlock;
    if (get_auto_refit_children()) {
        refit_children_3d();
    }
}

void MetamorphicContainer3D::_capture_subtree_baseline(godot::Node *p_root) {
    if (!p_root) return;
    const int n = p_root->get_child_count();
    for (int i = 0; i < n; ++i) {
        godot::Node *ch = p_root->get_child(i);
        if (!ch) continue;
        const uint64_t id = ch->get_instance_id();
        if (auto *n3d = godot::Object::cast_to<godot::Node3D>(ch)) {
            baseline_transforms_[id] = n3d->get_transform();
        }
        if (auto *sym = godot::Object::cast_to<SymmetricalContainer3D>(ch)) {
            baseline_symmetry_locks_[id] = sym->is_symmetry_locked();
        }
        if (auto *cont = godot::Object::cast_to<Container3D>(ch)) {
            baseline_container_params_[id] = cont->export_layout_params();
        }
        _capture_subtree_baseline(ch);
    }
}

void MetamorphicContainer3D::capture_baseline() {
    baseline_transforms_.clear();
    baseline_container_params_.clear();
    baseline_symmetry_locks_.clear();
    _capture_subtree_baseline(this);
    baseline_captured_ = true;
}

void MetamorphicContainer3D::reset_to_baseline() {
    if (!baseline_captured_) return;
    std::vector<godot::Node *> stack;
    stack.push_back(this);
    while (!stack.empty()) {
        godot::Node *cur = stack.back();
        stack.pop_back();
        for (int i = 0; i < cur->get_child_count(); ++i) {
            godot::Node *ch = cur->get_child(i);
            if (!ch) continue;
            const uint64_t id = ch->get_instance_id();
            if (auto *sym = godot::Object::cast_to<SymmetricalContainer3D>(ch)) {
                if (baseline_symmetry_locks_.has(id)) {
                    sym->set_symmetry_locked(baseline_symmetry_locks_[id]);
                }
            }
            if (auto *n3d = godot::Object::cast_to<godot::Node3D>(ch)) {
                if (baseline_transforms_.has(id)) {
                    n3d->set_transform(baseline_transforms_[id]);
                }
            }
            if (auto *rad = godot::Object::cast_to<RadialContainer3D>(ch)) {
                if (baseline_container_params_.has(id)) {
                    const godot::Dictionary &d = baseline_container_params_[id];
                    if (d.has("radius")) rad->set_radius(static_cast<real_t>(double(d["radius"])));
                    if (d.has("arc_angle_degrees")) rad->set_arc_angle_degrees(static_cast<real_t>(double(d["arc_angle_degrees"])));
                }
            }
            stack.push_back(ch);
        }
    }
}

void MetamorphicContainer3D::_apply_deltas_to_subtree(
    godot::Node *p_root,
    const std::vector<core::EvaluatedMetamorphicNodeDelta> &p_deltas,
    bool p_any_sym_broken
) {
    if (!p_root) return;
    const int n = p_root->get_child_count();
    for (int i = 0; i < n; ++i) {
        godot::Node *ch = p_root->get_child(i);
        if (!ch) continue;
        const uint64_t id = ch->get_instance_id();

        if (auto *sym = godot::Object::cast_to<SymmetricalContainer3D>(ch)) {
            if (auto_unlock_symmetry_) {
                const bool base_lock = baseline_symmetry_locks_.has(id) ? baseline_symmetry_locks_[id] : true;
                sym->set_symmetry_locked(p_any_sym_broken ? false : base_lock);
            }
        }

        const std::string cname(godot::String(ch->get_name()).utf8().get_data());
        for (const auto &d : p_deltas) {
            const bool matches = (d.target_name == "*") ||
                                 (d.target_name == cname) ||
                                 (cname == d.target_name + "_Socket") ||
                                 (cname == d.target_name + "_Radial");
            if (!matches) continue;

            if (auto *n3d = godot::Object::cast_to<godot::Node3D>(ch)) {
                const godot::Transform3D base_xf = baseline_transforms_.has(id)
                    ? baseline_transforms_[id]
                    : n3d->get_transform();
                const godot::Vector3 base_pos   = base_xf.origin;
                const godot::Vector3 base_scale = base_xf.basis.get_scale();
                const godot::Basis rot_delta    = godot::Basis::from_euler(godot::Vector3(
                    godot::Math::deg_to_rad(static_cast<real_t>(d.rotation_delta_deg.x)),
                    godot::Math::deg_to_rad(static_cast<real_t>(d.rotation_delta_deg.y)),
                    godot::Math::deg_to_rad(static_cast<real_t>(d.rotation_delta_deg.z))
                ));
                const godot::Vector3 new_scale(
                    base_scale.x * static_cast<real_t>(d.scale_factor.x),
                    base_scale.y * static_cast<real_t>(d.scale_factor.y),
                    base_scale.z * static_cast<real_t>(d.scale_factor.z)
                );
                godot::Basis new_basis = base_xf.basis.orthonormalized() * rot_delta;
                new_basis.scale_local(new_scale);
                n3d->set_transform(godot::Transform3D(new_basis, base_pos + glm3_to_gd(d.offset_delta)));
            }

            if (auto *rad = godot::Object::cast_to<RadialContainer3D>(ch)) {
                if (d.promote_radial && baseline_container_params_.has(id)) {
                    const godot::Dictionary &bp = baseline_container_params_[id];
                    const real_t base_r   = bp.has("radius") ? static_cast<real_t>(double(bp["radius"])) : rad->get_radius();
                    const real_t base_arc = bp.has("arc_angle_degrees")
                        ? static_cast<real_t>(double(bp["arc_angle_degrees"]))
                        : rad->get_arc_angle_degrees();
                    rad->set_radius(std::max<real_t>(static_cast<real_t>(0.01), base_r + static_cast<real_t>(d.radial_radius_delta)));
                    rad->set_arc_angle_degrees(std::clamp<real_t>(
                        base_arc + static_cast<real_t>(d.radial_arc_delta_deg),
                        static_cast<real_t>(1.0),
                        static_cast<real_t>(360.0)
                    ));
                }
            }
        }

        _apply_deltas_to_subtree(ch, p_deltas, p_any_sym_broken);
    }
}

void MetamorphicContainer3D::apply_to_scaffold_resource(
    const godot::Ref<FormScaffoldResource> &p_target,
    const godot::Ref<FormScaffoldResource> &p_baseline
) const {
    if (p_target.is_null() || p_baseline.is_null() || mutation_profile_.is_null()) return;
    core::MetamorphicCore eval_core = mutation_profile_->get_core();
    eval_core.set_mutation_phase(static_cast<float>(mutation_phase_));
    eval_core.set_global_seed(static_cast<uint32_t>(std::max(0, sporadic_seed_)));
    eval_core.apply_to_scaffold(p_target->get_core_scaffold_mut(), p_baseline->get_core_scaffold());
    p_target->emit_changed();
}

void MetamorphicContainer3D::refit_children_3d() {
    if (!baseline_captured_) {
        capture_baseline();
    }
    reset_to_baseline();

    if (mutation_profile_.is_null() || mutation_phase_ <= static_cast<real_t>(1e-5)) {
        notify_layout_changed();
        return;
    }

    core::MetamorphicCore eval_core = mutation_profile_->get_core();
    eval_core.set_mutation_phase(static_cast<float>(mutation_phase_));
    eval_core.set_global_seed(static_cast<uint32_t>(std::max(0, sporadic_seed_)));

    const auto deltas = eval_core.evaluate_deltas();
    const bool any_sym_broken = eval_core.breaks_bilateral_symmetry();
    _apply_deltas_to_subtree(this, deltas, any_sym_broken);
    notify_layout_changed();
}

} // namespace ideam::godot_ext
