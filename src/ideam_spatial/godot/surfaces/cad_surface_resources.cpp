#include "godot/surfaces/cad_surface_resources.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

namespace {
constexpr real_t kCadDeg2Rad = static_cast<real_t>(3.14159265358979323846 / 180.0);
} // namespace

// ============================================================================
// 1. LoftSurface3DResource
// ============================================================================

void LoftSurface3DResource::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Loft / Ruled Sections", "");
    ClassDB::bind_method(D_METHOD("set_sections", "sections"), &LoftSurface3DResource::set_sections);
    ClassDB::bind_method(D_METHOD("get_sections"), &LoftSurface3DResource::get_sections);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "sections", PROPERTY_HINT_ARRAY_TYPE, "Spline3DResource"),
        "set_sections",
        "get_sections"
    );

    ClassDB::bind_method(D_METHOD("set_ruled_linear", "ruled"), &LoftSurface3DResource::set_ruled_linear);
    ClassDB::bind_method(D_METHOD("get_ruled_linear"), &LoftSurface3DResource::get_ruled_linear);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "ruled_linear"), "set_ruled_linear", "get_ruled_linear");

    ClassDB::bind_method(D_METHOD("set_closed_v", "closed"), &LoftSurface3DResource::set_closed_v);
    ClassDB::bind_method(D_METHOD("get_closed_v"), &LoftSurface3DResource::get_closed_v);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "closed_v"), "set_closed_v", "get_closed_v");

    ClassDB::bind_method(D_METHOD("setup_default_loft"), &LoftSurface3DResource::setup_default_loft);
    ClassDB::bind_method(D_METHOD("_on_spline_changed"), &LoftSurface3DResource::_on_spline_changed);
}

LoftSurface3DResource::LoftSurface3DResource() {
    setup_default_loft();
}

LoftSurface3DResource::~LoftSurface3DResource() {
    for (int64_t i = 0; i < sections_.size(); ++i) _disconnect_spline(sections_[i]);
}

void LoftSurface3DResource::_connect_spline(const godot::Ref<Spline3DResource> &p_sp) {
    if (p_sp.is_null()) return;
    const godot::Callable cb(this, "_on_spline_changed");
    if (!p_sp->is_connected("changed", cb)) p_sp->connect("changed", cb);
}

void LoftSurface3DResource::_disconnect_spline(const godot::Ref<Spline3DResource> &p_sp) {
    if (p_sp.is_null()) return;
    const godot::Callable cb(this, "_on_spline_changed");
    if (p_sp->is_connected("changed", cb)) p_sp->disconnect("changed", cb);
}

void LoftSurface3DResource::_on_spline_changed() {
    core_dirty_ = true;
    emit_changed();
}

void LoftSurface3DResource::_sync_core() const {
    if (!core_dirty_) return;
    core_loft_.clear();
    core_loft_.set_ruled_linear(ruled_linear_);
    core_loft_.set_closed_v(closed_v_);
    for (int64_t i = 0; i < sections_.size(); ++i) {
        godot::Ref<Spline3DResource> sp = sections_[i];
        if (sp.is_valid() && sp->get_point_count() >= 2) {
            core_loft_.add_section(sp->get_core_spline());
        }
    }
    core_dirty_ = false;
}

bool LoftSurface3DResource::is_patch_valid() const {
    _sync_core();
    return core_loft_.is_valid();
}

core::SurfaceFrame3DPOD<real_t> LoftSurface3DResource::sample_core_frame(real_t p_u, real_t p_v, uint32_t p_patch_id) const {
    _sync_core();
    return core_loft_.sample_frame(p_u, p_v, p_patch_id);
}

core::SurfaceQuadMesh3D<real_t> LoftSurface3DResource::tessellate_core_quad_mesh(int p_lod_level, uint32_t p_patch_id) const {
    _sync_core();
    return core_loft_.tessellate_quad_mesh(
        static_cast<uint32_t>(std::max(2, base_u_divs_)),
        static_cast<uint32_t>(std::max(2, base_v_divs_)),
        static_cast<uint8_t>(std::clamp(p_lod_level, 0, 3)),
        p_patch_id
    );
}

void LoftSurface3DResource::set_sections(const godot::TypedArray<Spline3DResource> &p_sections) {
    for (int64_t i = 0; i < sections_.size(); ++i) _disconnect_spline(sections_[i]);
    sections_ = p_sections;
    for (int64_t i = 0; i < sections_.size(); ++i) _connect_spline(sections_[i]);
    core_dirty_ = true;
    emit_changed();
}

void LoftSurface3DResource::set_ruled_linear(bool p_ruled) {
    ruled_linear_ = p_ruled;
    core_dirty_   = true;
    emit_changed();
}

void LoftSurface3DResource::set_closed_v(bool p_closed) {
    closed_v_   = p_closed;
    core_dirty_ = true;
    emit_changed();
}

void LoftSurface3DResource::setup_default_loft() {
    for (int64_t i = 0; i < sections_.size(); ++i) _disconnect_spline(sections_[i]);
    sections_.clear();

    const float ys[3]   = {-0.6f, 0.0f, 0.6f};
    const float rads[3] = {0.45f, 0.62f, 0.32f};
    for (int k = 0; k < 3; ++k) {
        godot::Ref<Spline3DResource> ring;
        ring.instantiate();
        ring->setup_circle_xz(rads[k], 8);
        for (int i = 0; i < ring->get_point_count(); ++i) {
            godot::Vector3 p = ring->get_point_position(i);
            p.y = ys[k];
            ring->set_point_position(i, p);
        }
        _connect_spline(ring);
        sections_.append(ring);
    }
    core_dirty_ = true;
    emit_changed();
}

// ============================================================================
// 2. RevolveSurface3DResource
// ============================================================================

void RevolveSurface3DResource::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Revolve / Lathe", "");
    ClassDB::bind_method(D_METHOD("set_profile_spline", "spline"), &RevolveSurface3DResource::set_profile_spline);
    ClassDB::bind_method(D_METHOD("get_profile_spline"), &RevolveSurface3DResource::get_profile_spline);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "profile_spline", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"),
        "set_profile_spline",
        "get_profile_spline"
    );

    ClassDB::bind_method(D_METHOD("set_axis_origin", "origin"), &RevolveSurface3DResource::set_axis_origin);
    ClassDB::bind_method(D_METHOD("get_axis_origin"), &RevolveSurface3DResource::get_axis_origin);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "axis_origin"), "set_axis_origin", "get_axis_origin");

    ClassDB::bind_method(D_METHOD("set_axis_direction", "direction"), &RevolveSurface3DResource::set_axis_direction);
    ClassDB::bind_method(D_METHOD("get_axis_direction"), &RevolveSurface3DResource::get_axis_direction);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "axis_direction"), "set_axis_direction", "get_axis_direction");

    ClassDB::bind_method(D_METHOD("set_start_angle_deg", "deg"), &RevolveSurface3DResource::set_start_angle_deg);
    ClassDB::bind_method(D_METHOD("get_start_angle_deg"), &RevolveSurface3DResource::get_start_angle_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "start_angle_deg", PROPERTY_HINT_RANGE, "-360.0,360.0,1.0"), "set_start_angle_deg", "get_start_angle_deg");

    ClassDB::bind_method(D_METHOD("set_sweep_angle_deg", "deg"), &RevolveSurface3DResource::set_sweep_angle_deg);
    ClassDB::bind_method(D_METHOD("get_sweep_angle_deg"), &RevolveSurface3DResource::get_sweep_angle_deg);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "sweep_angle_deg", PROPERTY_HINT_RANGE, "5.0,1440.0,1.0"), "set_sweep_angle_deg", "get_sweep_angle_deg");

    ClassDB::bind_method(D_METHOD("set_helical_pitch", "pitch"), &RevolveSurface3DResource::set_helical_pitch);
    ClassDB::bind_method(D_METHOD("get_helical_pitch"), &RevolveSurface3DResource::get_helical_pitch);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "helical_pitch", PROPERTY_HINT_RANGE, "-10.0,10.0,0.01"), "set_helical_pitch", "get_helical_pitch");

    ClassDB::bind_method(D_METHOD("setup_default_vase_profile"), &RevolveSurface3DResource::setup_default_vase_profile);
    ClassDB::bind_method(D_METHOD("_on_spline_changed"), &RevolveSurface3DResource::_on_spline_changed);
}

RevolveSurface3DResource::RevolveSurface3DResource() {
    base_u_divs_ = 24;
    setup_default_vase_profile();
}

RevolveSurface3DResource::~RevolveSurface3DResource() {
    if (profile_spline_.is_valid()) {
        const godot::Callable cb(this, "_on_spline_changed");
        if (profile_spline_->is_connected("changed", cb)) profile_spline_->disconnect("changed", cb);
    }
}

void RevolveSurface3DResource::_on_spline_changed() {
    core_dirty_ = true;
    emit_changed();
}

void RevolveSurface3DResource::_sync_core() const {
    if (!core_dirty_) return;
    if (profile_spline_.is_valid()) {
        core_revolve_.set_profile(profile_spline_->get_core_spline());
    } else {
        core_revolve_.set_profile(core::Spline3D<real_t>{});
    }
    core_revolve_.set_axis(_to_glm(axis_origin_), _to_glm(axis_direction_));
    core_revolve_.set_angles_rad(start_angle_deg_ * kCadDeg2Rad, sweep_angle_deg_ * kCadDeg2Rad);
    core_revolve_.set_helical_pitch(helical_pitch_);
    core_dirty_ = false;
}

bool RevolveSurface3DResource::is_patch_valid() const {
    _sync_core();
    return core_revolve_.is_valid();
}

core::SurfaceFrame3DPOD<real_t> RevolveSurface3DResource::sample_core_frame(real_t p_u, real_t p_v, uint32_t p_patch_id) const {
    _sync_core();
    return core_revolve_.sample_frame(p_u, p_v, p_patch_id);
}

core::SurfaceQuadMesh3D<real_t> RevolveSurface3DResource::tessellate_core_quad_mesh(int p_lod_level, uint32_t p_patch_id) const {
    _sync_core();
    return core_revolve_.tessellate_quad_mesh(
        static_cast<uint32_t>(std::max(4, base_u_divs_)),
        static_cast<uint32_t>(std::max(2, base_v_divs_)),
        static_cast<uint8_t>(std::clamp(p_lod_level, 0, 3)),
        p_patch_id
    );
}

void RevolveSurface3DResource::set_profile_spline(const godot::Ref<Spline3DResource> &p_spline) {
    const godot::Callable cb(this, "_on_spline_changed");
    if (profile_spline_.is_valid() && profile_spline_->is_connected("changed", cb)) profile_spline_->disconnect("changed", cb);
    profile_spline_ = p_spline;
    if (profile_spline_.is_valid() && !profile_spline_->is_connected("changed", cb)) profile_spline_->connect("changed", cb);
    core_dirty_ = true;
    emit_changed();
}

void RevolveSurface3DResource::set_axis_origin(const godot::Vector3 &p_origin) {
    axis_origin_ = p_origin;
    core_dirty_  = true;
    emit_changed();
}

void RevolveSurface3DResource::set_axis_direction(const godot::Vector3 &p_dir) {
    axis_direction_ = p_dir;
    core_dirty_     = true;
    emit_changed();
}

void RevolveSurface3DResource::set_start_angle_deg(real_t p_deg) {
    start_angle_deg_ = p_deg;
    core_dirty_      = true;
    emit_changed();
}

void RevolveSurface3DResource::set_sweep_angle_deg(real_t p_deg) {
    sweep_angle_deg_ = std::clamp(p_deg, static_cast<real_t>(5.0), static_cast<real_t>(1440.0));
    core_dirty_      = true;
    emit_changed();
}

void RevolveSurface3DResource::set_helical_pitch(real_t p_pitch) {
    helical_pitch_ = p_pitch;
    core_dirty_    = true;
    emit_changed();
}

void RevolveSurface3DResource::setup_default_vase_profile() {
    godot::Ref<Spline3DResource> prof;
    prof.instantiate();
    prof->clear();
    prof->set_default_curve_type(CURVE_CATMULL_ROM);
    prof->add_point(godot::Vector3(0.28f, -0.60f, 0.0f), CURVE_CATMULL_ROM);
    prof->add_point(godot::Vector3(0.46f, -0.15f, 0.0f), CURVE_CATMULL_ROM);
    prof->add_point(godot::Vector3(0.24f,  0.30f, 0.0f), CURVE_CATMULL_ROM);
    prof->add_point(godot::Vector3(0.34f,  0.60f, 0.0f), CURVE_CATMULL_ROM);
    set_profile_spline(prof);
}

// ============================================================================
// 3. BirailSweepSurface3DResource
// ============================================================================

void BirailSweepSurface3DResource::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Birail Sweep (Sweep2)", "");
    ClassDB::bind_method(D_METHOD("set_rail_a", "rail"), &BirailSweepSurface3DResource::set_rail_a);
    ClassDB::bind_method(D_METHOD("get_rail_a"), &BirailSweepSurface3DResource::get_rail_a);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "rail_a", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"), "set_rail_a", "get_rail_a");

    ClassDB::bind_method(D_METHOD("set_rail_b", "rail"), &BirailSweepSurface3DResource::set_rail_b);
    ClassDB::bind_method(D_METHOD("get_rail_b"), &BirailSweepSurface3DResource::get_rail_b);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "rail_b", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"), "set_rail_b", "get_rail_b");

    ClassDB::bind_method(D_METHOD("set_profile_spline", "profile"), &BirailSweepSurface3DResource::set_profile_spline);
    ClassDB::bind_method(D_METHOD("get_profile_spline"), &BirailSweepSurface3DResource::get_profile_spline);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "profile_spline", PROPERTY_HINT_RESOURCE_TYPE, "Spline3DResource"), "set_profile_spline", "get_profile_spline");

    ClassDB::bind_method(D_METHOD("set_maintain_height_scale", "scale"), &BirailSweepSurface3DResource::set_maintain_height_scale);
    ClassDB::bind_method(D_METHOD("get_maintain_height_scale"), &BirailSweepSurface3DResource::get_maintain_height_scale);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "maintain_height_scale"), "set_maintain_height_scale", "get_maintain_height_scale");

    ClassDB::bind_method(D_METHOD("setup_default_arch_ribbon"), &BirailSweepSurface3DResource::setup_default_arch_ribbon);
    ClassDB::bind_method(D_METHOD("_on_spline_changed"), &BirailSweepSurface3DResource::_on_spline_changed);
}

BirailSweepSurface3DResource::BirailSweepSurface3DResource() {
    setup_default_arch_ribbon();
}

BirailSweepSurface3DResource::~BirailSweepSurface3DResource() {
    _disconnect_spline(rail_a_);
    _disconnect_spline(rail_b_);
    _disconnect_spline(profile_spline_);
}

void BirailSweepSurface3DResource::_connect_spline(const godot::Ref<Spline3DResource> &p_sp) {
    if (p_sp.is_null()) return;
    const godot::Callable cb(this, "_on_spline_changed");
    if (!p_sp->is_connected("changed", cb)) p_sp->connect("changed", cb);
}

void BirailSweepSurface3DResource::_disconnect_spline(const godot::Ref<Spline3DResource> &p_sp) {
    if (p_sp.is_null()) return;
    const godot::Callable cb(this, "_on_spline_changed");
    if (p_sp->is_connected("changed", cb)) p_sp->disconnect("changed", cb);
}

void BirailSweepSurface3DResource::_on_spline_changed() {
    core_dirty_ = true;
    emit_changed();
}

void BirailSweepSurface3DResource::_sync_core() const {
    if (!core_dirty_) return;
    if (rail_a_.is_valid() && rail_b_.is_valid()) {
        core_birail_.set_rails(rail_a_->get_core_spline(), rail_b_->get_core_spline());
    }
    if (profile_spline_.is_valid()) {
        core_birail_.set_profile(profile_spline_->get_core_spline());
    }
    core_birail_.set_maintain_height_scale(maintain_height_scale_);
    core_dirty_ = false;
}

bool BirailSweepSurface3DResource::is_patch_valid() const {
    _sync_core();
    return core_birail_.is_valid();
}

core::SurfaceFrame3DPOD<real_t> BirailSweepSurface3DResource::sample_core_frame(real_t p_u, real_t p_v, uint32_t p_patch_id) const {
    _sync_core();
    return core_birail_.sample_frame(p_u, p_v, p_patch_id);
}

core::SurfaceQuadMesh3D<real_t> BirailSweepSurface3DResource::tessellate_core_quad_mesh(int p_lod_level, uint32_t p_patch_id) const {
    _sync_core();
    return core_birail_.tessellate_quad_mesh(
        static_cast<uint32_t>(std::max(2, base_u_divs_)),
        static_cast<uint32_t>(std::max(2, base_v_divs_)),
        static_cast<uint8_t>(std::clamp(p_lod_level, 0, 3)),
        p_patch_id
    );
}

void BirailSweepSurface3DResource::set_rail_a(const godot::Ref<Spline3DResource> &p_rail) {
    _disconnect_spline(rail_a_);
    rail_a_ = p_rail;
    _connect_spline(rail_a_);
    core_dirty_ = true;
    emit_changed();
}

void BirailSweepSurface3DResource::set_rail_b(const godot::Ref<Spline3DResource> &p_rail) {
    _disconnect_spline(rail_b_);
    rail_b_ = p_rail;
    _connect_spline(rail_b_);
    core_dirty_ = true;
    emit_changed();
}

void BirailSweepSurface3DResource::set_profile_spline(const godot::Ref<Spline3DResource> &p_profile) {
    _disconnect_spline(profile_spline_);
    profile_spline_ = p_profile;
    _connect_spline(profile_spline_);
    core_dirty_ = true;
    emit_changed();
}

void BirailSweepSurface3DResource::set_maintain_height_scale(bool p_scale) {
    maintain_height_scale_ = p_scale;
    core_dirty_            = true;
    emit_changed();
}

void BirailSweepSurface3DResource::setup_default_arch_ribbon() {
    godot::Ref<Spline3DResource> ra;
    ra.instantiate();
    ra->clear();
    ra->add_point(godot::Vector3(-0.6f, 0.0f, -1.0f), CURVE_CATMULL_ROM);
    ra->add_point(godot::Vector3(-0.9f, 0.3f,  0.0f), CURVE_CATMULL_ROM);
    ra->add_point(godot::Vector3(-0.5f, 0.0f,  1.0f), CURVE_CATMULL_ROM);

    godot::Ref<Spline3DResource> rb;
    rb.instantiate();
    rb->clear();
    rb->add_point(godot::Vector3(0.6f, 0.0f, -1.0f), CURVE_CATMULL_ROM);
    rb->add_point(godot::Vector3(0.9f, 0.3f,  0.0f), CURVE_CATMULL_ROM);
    rb->add_point(godot::Vector3(0.5f, 0.0f,  1.0f), CURVE_CATMULL_ROM);

    godot::Ref<Spline3DResource> prof;
    prof.instantiate();
    prof->clear();
    prof->add_point(godot::Vector3(0.0f, 0.0f, 0.0f), CURVE_CATMULL_ROM);
    prof->add_point(godot::Vector3(0.5f, 0.25f, 0.0f), CURVE_CATMULL_ROM);
    prof->add_point(godot::Vector3(1.0f, 0.0f, 0.0f), CURVE_CATMULL_ROM);

    set_rail_a(ra);
    set_rail_b(rb);
    set_profile_spline(prof);
}

} // namespace ideam::godot_ext
