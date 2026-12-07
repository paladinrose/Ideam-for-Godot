#include "godot/design/bio_containers_3d.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/transform3d.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ideam::godot_ext {

// ============================================================================
// 1. ChainContainer3D
// ============================================================================

void ChainContainer3D::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Chain Spline Layout", "");
    ClassDB::bind_method(D_METHOD("set_spine_spline", "spline"), &ChainContainer3D::set_spine_spline);
    ClassDB::bind_method(D_METHOD("get_spine_spline"), &ChainContainer3D::get_spine_spline);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "spine_spline", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"),
        "set_spine_spline",
        "get_spine_spline"
    );

    ClassDB::bind_method(D_METHOD("set_taper_scale_start", "scale"), &ChainContainer3D::set_taper_scale_start);
    ClassDB::bind_method(D_METHOD("get_taper_scale_start"), &ChainContainer3D::get_taper_scale_start);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "taper_scale_start", PROPERTY_HINT_RANGE, "0.05,5.0,0.01"), "set_taper_scale_start", "get_taper_scale_start");

    ClassDB::bind_method(D_METHOD("set_taper_scale_end", "scale"), &ChainContainer3D::set_taper_scale_end);
    ClassDB::bind_method(D_METHOD("get_taper_scale_end"), &ChainContainer3D::get_taper_scale_end);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "taper_scale_end", PROPERTY_HINT_RANGE, "0.05,5.0,0.01"), "set_taper_scale_end", "get_taper_scale_end");

    ClassDB::bind_method(D_METHOD("set_align_to_tangent", "align"), &ChainContainer3D::set_align_to_tangent);
    ClassDB::bind_method(D_METHOD("get_align_to_tangent"), &ChainContainer3D::get_align_to_tangent);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "align_to_tangent"), "set_align_to_tangent", "get_align_to_tangent");

    ClassDB::bind_method(D_METHOD("set_up_vector", "up"), &ChainContainer3D::set_up_vector);
    ClassDB::bind_method(D_METHOD("get_up_vector"), &ChainContainer3D::get_up_vector);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "up_vector"), "set_up_vector", "get_up_vector");

    ClassDB::bind_method(D_METHOD("_on_spline_changed"), &ChainContainer3D::_on_spline_changed);
}

ChainContainer3D::~ChainContainer3D() {
    if (spine_spline_.is_valid()) {
        const godot::Callable cb(this, "_on_spline_changed");
        if (spine_spline_->is_connected("changed", cb)) spine_spline_->disconnect("changed", cb);
    }
}

void ChainContainer3D::_on_spline_changed() {
    if (get_auto_refit_children()) refit_children_3d();
}

void ChainContainer3D::set_spine_spline(const godot::Ref<Spline3DResource> &p_spline) {
    const godot::Callable cb(this, "_on_spline_changed");
    if (spine_spline_.is_valid() && spine_spline_->is_connected("changed", cb)) spine_spline_->disconnect("changed", cb);
    spine_spline_ = p_spline;
    if (spine_spline_.is_valid() && !spine_spline_->is_connected("changed", cb)) spine_spline_->connect("changed", cb);
    if (get_auto_refit_children()) refit_children_3d();
}

void ChainContainer3D::set_taper_scale_start(real_t p_scale) {
    taper_scale_start_ = std::max(static_cast<real_t>(0.05), p_scale);
    if (get_auto_refit_children()) refit_children_3d();
}

void ChainContainer3D::set_taper_scale_end(real_t p_scale) {
    taper_scale_end_ = std::max(static_cast<real_t>(0.05), p_scale);
    if (get_auto_refit_children()) refit_children_3d();
}

void ChainContainer3D::set_align_to_tangent(bool p_align) {
    align_to_tangent_ = p_align;
    if (get_auto_refit_children()) refit_children_3d();
}

void ChainContainer3D::set_up_vector(const godot::Vector3 &p_up) {
    up_vector_ = p_up.length_squared() > 1e-6f ? p_up.normalized() : godot::Vector3(0.0f, 1.0f, 0.0f);
    if (get_auto_refit_children()) refit_children_3d();
}

void ChainContainer3D::refit_children_3d() {
    const int n = get_child_count();
    if (n <= 0 || spine_spline_.is_null() || spine_spline_->get_point_count() < 2) {
        notify_layout_changed();
        return;
    }

    const godot::TypedArray<godot::Transform3D> frames = spine_spline_->compute_bishop_transforms(
        std::max(4, n),
        up_vector_
    );
    const int64_t fcount = frames.size();

    for (int i = 0; i < n; ++i) {
        auto *child = godot::Object::cast_to<godot::Node3D>(get_child(i));
        if (!child) continue;

        const real_t t = (n > 1) ? (static_cast<real_t>(i) / static_cast<real_t>(n - 1)) : static_cast<real_t>(0.0);
        const real_t s = taper_scale_start_ + (taper_scale_end_ - taper_scale_start_) * t;

        if (align_to_tangent_ && fcount > 0) {
            const int64_t fidx = std::clamp<int64_t>(static_cast<int64_t>(std::round(t * static_cast<real_t>(fcount - 1))), 0, fcount - 1);
            godot::Transform3D xf = frames[fidx];
            xf.basis.scale(godot::Vector3(static_cast<float>(s), static_cast<float>(s), static_cast<float>(s)));
            child->set_transform(xf);
        } else {
            child->set_position(spine_spline_->sample(t, false));
            child->set_scale(godot::Vector3(static_cast<float>(s), static_cast<float>(s), static_cast<float>(s)));
        }
    }
    notify_layout_changed();
}

godot::Dictionary ChainContainer3D::export_layout_params() const {
    godot::Dictionary d = Container3D::export_layout_params();
    d["taper_scale_start"] = static_cast<double>(taper_scale_start_);
    d["taper_scale_end"]   = static_cast<double>(taper_scale_end_);
    d["align_to_tangent"]  = align_to_tangent_;
    d["up_vector"]         = up_vector_;
    return d;
}

void ChainContainer3D::apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) {
    Container3D::apply_mirrored_layout_params(p_params, p_mirror_axis);
    if (p_params.has("taper_scale_start")) taper_scale_start_ = static_cast<real_t>(static_cast<double>(p_params["taper_scale_start"]));
    if (p_params.has("taper_scale_end"))   taper_scale_end_   = static_cast<real_t>(static_cast<double>(p_params["taper_scale_end"]));
    if (p_params.has("align_to_tangent"))  align_to_tangent_  = static_cast<bool>(p_params["align_to_tangent"]);
    if (p_params.has("up_vector")) {
        godot::Vector3 u = p_params["up_vector"];
        if (p_mirror_axis == 0) u.x = -u.x;
        else if (p_mirror_axis == 1) u.y = -u.y;
        else u.z = -u.z;
        up_vector_ = u;
    }
    if (get_auto_refit_children()) refit_children_3d();
}

// ============================================================================
// 2. BranchingContainer3D
// ============================================================================

void BranchingContainer3D::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Branching / Bifurcation Layout", "");
    ClassDB::bind_method(D_METHOD("set_branch_factor", "factor"), &BranchingContainer3D::set_branch_factor);
    ClassDB::bind_method(D_METHOD("get_branch_factor"), &BranchingContainer3D::get_branch_factor);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "branch_factor", PROPERTY_HINT_RANGE, "2,6,1"), "set_branch_factor", "get_branch_factor");

    ClassDB::bind_method(D_METHOD("set_spread_angle_deg", "deg"), &BranchingContainer3D::set_spread_angle_deg);
    ClassDB::bind_method(D_METHOD("get_spread_angle_deg"), &BranchingContainer3D::get_spread_angle_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spread_angle_deg", PROPERTY_HINT_RANGE, "5.0,120.0,1.0"), "set_spread_angle_deg", "get_spread_angle_deg");

    ClassDB::bind_method(D_METHOD("set_length_step", "step"), &BranchingContainer3D::set_length_step);
    ClassDB::bind_method(D_METHOD("get_length_step"), &BranchingContainer3D::get_length_step);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "length_step", PROPERTY_HINT_RANGE, "0.02,5.0,0.01"), "set_length_step", "get_length_step");

    ClassDB::bind_method(D_METHOD("set_length_decay", "decay"), &BranchingContainer3D::set_length_decay);
    ClassDB::bind_method(D_METHOD("get_length_decay"), &BranchingContainer3D::get_length_decay);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "length_decay", PROPERTY_HINT_RANGE, "0.25,1.25,0.01"), "set_length_decay", "get_length_decay");

    ClassDB::bind_method(D_METHOD("set_twist_angle_deg", "deg"), &BranchingContainer3D::set_twist_angle_deg);
    ClassDB::bind_method(D_METHOD("get_twist_angle_deg"), &BranchingContainer3D::get_twist_angle_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "twist_angle_deg", PROPERTY_HINT_RANGE, "-360.0,360.0,0.5"), "set_twist_angle_deg", "get_twist_angle_deg");

    ClassDB::bind_method(D_METHOD("set_mirror_twist_sign", "mirror"), &BranchingContainer3D::set_mirror_twist_sign);
    ClassDB::bind_method(D_METHOD("get_mirror_twist_sign"), &BranchingContainer3D::get_mirror_twist_sign);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "mirror_twist_sign"), "set_mirror_twist_sign", "get_mirror_twist_sign");
}

void BranchingContainer3D::set_branch_factor(int p_factor) {
    branch_factor_ = std::clamp(p_factor, 2, 6);
    if (get_auto_refit_children()) refit_children_3d();
}

void BranchingContainer3D::set_spread_angle_deg(real_t p_deg) {
    spread_angle_deg_ = std::clamp(p_deg, static_cast<real_t>(5.0), static_cast<real_t>(120.0));
    if (get_auto_refit_children()) refit_children_3d();
}

void BranchingContainer3D::set_length_step(real_t p_step) {
    length_step_ = std::max(static_cast<real_t>(0.02), p_step);
    if (get_auto_refit_children()) refit_children_3d();
}

void BranchingContainer3D::set_length_decay(real_t p_decay) {
    length_decay_ = std::clamp(p_decay, static_cast<real_t>(0.25), static_cast<real_t>(1.25));
    if (get_auto_refit_children()) refit_children_3d();
}

void BranchingContainer3D::set_twist_angle_deg(real_t p_deg) {
    twist_angle_deg_ = p_deg;
    if (get_auto_refit_children()) refit_children_3d();
}

void BranchingContainer3D::set_mirror_twist_sign(bool p_mirror) {
    mirror_twist_sign_ = p_mirror;
    if (get_auto_refit_children()) refit_children_3d();
}

void BranchingContainer3D::refit_children_3d() {
    const int n = get_child_count();
    if (n <= 0) {
        notify_layout_changed();
        return;
    }

    struct BranchNode {
        godot::Vector3 origin;
        godot::Basis basis;
        float scale = 1.0f;
    };

    std::vector<BranchNode> placed;
    placed.reserve(static_cast<size_t>(n));

    const float spread_rad = static_cast<float>(spread_angle_deg_) * (static_cast<float>(godot::Math::TAU) / 360.0f);
    const float twist_sign = mirror_twist_sign_ ? -1.0f : 1.0f;
    const float twist_rad  = twist_sign * static_cast<float>(twist_angle_deg_) * (static_cast<float>(godot::Math::TAU) / 360.0f);
    const int bf           = std::max(2, branch_factor_);

    for (int i = 0; i < n; ++i) {
        auto *child = godot::Object::cast_to<godot::Node3D>(get_child(i));
        if (!child) continue;

        BranchNode bn{};
        if (placed.empty()) {
            bn.origin = godot::Vector3(0.0f, 0.0f, 0.0f);
            bn.basis  = godot::Basis();
            bn.scale  = 1.0f;
        } else {
            const size_t parent_idx = static_cast<size_t>((static_cast<int>(placed.size()) - 1) / bf);
            const int sibling_slot  = (static_cast<int>(placed.size()) - 1) % bf;
            const BranchNode &parent = placed[parent_idx];

            const float step_len = static_cast<float>(length_step_) * parent.scale;
            const float azim     = (static_cast<float>(godot::Math::TAU) * static_cast<float>(sibling_slot)) / static_cast<float>(bf) +
                                   twist_rad * static_cast<float>(parent_idx + 1u);

            const godot::Basis local_rot = godot::Basis(godot::Vector3(0.0f, 1.0f, 0.0f), azim) *
                                           godot::Basis(godot::Vector3(0.0f, 0.0f, 1.0f), spread_rad);
            bn.basis  = parent.basis * local_rot;
            bn.origin = parent.origin + parent.basis.get_column(1).normalized() * step_len;
            bn.scale  = parent.scale * static_cast<float>(length_decay_);
        }

        godot::Basis scaled_b = bn.basis;
        scaled_b.scale(godot::Vector3(bn.scale, bn.scale, bn.scale));
        child->set_transform(godot::Transform3D(scaled_b, bn.origin));
        placed.push_back(bn);
    }

    notify_layout_changed();
}

godot::Dictionary BranchingContainer3D::export_layout_params() const {
    godot::Dictionary d = Container3D::export_layout_params();
    d["branch_factor"]     = static_cast<int64_t>(branch_factor_);
    d["spread_angle_deg"]  = static_cast<double>(spread_angle_deg_);
    d["length_step"]       = static_cast<double>(length_step_);
    d["length_decay"]      = static_cast<double>(length_decay_);
    d["twist_angle_deg"]   = static_cast<double>(twist_angle_deg_);
    d["mirror_twist_sign"] = mirror_twist_sign_;
    return d;
}

void BranchingContainer3D::apply_mirrored_layout_params(const godot::Dictionary &p_params, int p_mirror_axis) {
    Container3D::apply_mirrored_layout_params(p_params, p_mirror_axis);
    if (p_params.has("branch_factor"))    branch_factor_    = std::clamp(static_cast<int>(static_cast<int64_t>(p_params["branch_factor"])), 2, 6);
    if (p_params.has("spread_angle_deg")) spread_angle_deg_ = static_cast<real_t>(static_cast<double>(p_params["spread_angle_deg"]));
    if (p_params.has("length_step"))      length_step_      = static_cast<real_t>(static_cast<double>(p_params["length_step"]));
    if (p_params.has("length_decay"))     length_decay_     = static_cast<real_t>(static_cast<double>(p_params["length_decay"]));
    if (p_params.has("twist_angle_deg"))  twist_angle_deg_  = static_cast<real_t>(static_cast<double>(p_params["twist_angle_deg"]));
    if (p_params.has("mirror_twist_sign")) mirror_twist_sign_ = !static_cast<bool>(p_params["mirror_twist_sign"]);
    if (get_auto_refit_children()) refit_children_3d();
}

} // namespace ideam::godot_ext
