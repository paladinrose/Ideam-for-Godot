#include "godot/splines/spline_3d/spline_cage_volume_resource.h"

#include "godot/geometry/geometry_resource.h"
#include "godot/mesh/surface_mesh_upload.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#endif
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

template <typename DstT, typename SrcT>
core::Spline3D<DstT> convert_core_spline(const core::Spline3D<SrcT> &p_src) {
    core::Spline3D<DstT> dst;
    dst.set_default_curve_type(p_src.get_default_curve_type());
    dst.set_default_weight(static_cast<DstT>(p_src.get_default_weight()));
    const auto &pts = p_src.get_points();
    for (size_t i = 0u; i < pts.size(); ++i) {
        const auto &pt = pts[i];
        const core::CurveType ct = (i < p_src.get_section_count())
            ? p_src.get_section_curve_type(i)
            : p_src.get_default_curve_type();
        const DstT w = (i < p_src.get_section_count())
            ? static_cast<DstT>(p_src.get_section_weight(i))
            : static_cast<DstT>(p_src.get_default_weight());
        dst.add_point(
            glm::vec<3, DstT>(static_cast<DstT>(pt.point.x), static_cast<DstT>(pt.point.y), static_cast<DstT>(pt.point.z)),
            ct,
            w
        );
        dst.set_point_handles(
            i,
            glm::vec<3, DstT>(static_cast<DstT>(pt.back_handle.x), static_cast<DstT>(pt.back_handle.y), static_cast<DstT>(pt.back_handle.z)),
            pt.use_back_handle,
            glm::vec<3, DstT>(static_cast<DstT>(pt.fore_handle.x), static_cast<DstT>(pt.fore_handle.y), static_cast<DstT>(pt.fore_handle.z)),
            pt.use_fore_handle
        );
    }
    dst.set_wrap(p_src.get_wrap());
    return dst;
}

} // namespace

void SplineCageVolumeResource::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Spline Cage Volume", "");

    ClassDB::bind_method(D_METHOD("set_meridians", "meridians"), &SplineCageVolumeResource::set_meridians);
    ClassDB::bind_method(D_METHOD("get_meridians"), &SplineCageVolumeResource::get_meridians);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "meridians", PROPERTY_HINT_ARRAY_TYPE, "Spline3DResource"),
        "set_meridians",
        "get_meridians"
    );

    ClassDB::bind_method(D_METHOD("set_latitudes", "latitudes"), &SplineCageVolumeResource::set_latitudes);
    ClassDB::bind_method(D_METHOD("get_latitudes"), &SplineCageVolumeResource::get_latitudes);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "latitudes", PROPERTY_HINT_ARRAY_TYPE, "Spline3DResource"),
        "set_latitudes",
        "get_latitudes"
    );

    ClassDB::bind_method(D_METHOD("set_latitude_v_params", "params"), &SplineCageVolumeResource::set_latitude_v_params);
    ClassDB::bind_method(D_METHOD("get_latitude_v_params"), &SplineCageVolumeResource::get_latitude_v_params);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "latitude_v_params"), "set_latitude_v_params", "get_latitude_v_params");

    ClassDB::bind_method(D_METHOD("set_bilateral_symmetry", "enable"), &SplineCageVolumeResource::set_bilateral_symmetry);
    ClassDB::bind_method(D_METHOD("get_bilateral_symmetry"), &SplineCageVolumeResource::get_bilateral_symmetry);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "bilateral_symmetry"), "set_bilateral_symmetry", "get_bilateral_symmetry");

    ClassDB::bind_method(D_METHOD("set_base_color", "color"), &SplineCageVolumeResource::set_base_color);
    ClassDB::bind_method(D_METHOD("get_base_color"), &SplineCageVolumeResource::get_base_color);
    ADD_PROPERTY(PropertyInfo(Variant::COLOR, "base_color"), "set_base_color", "get_base_color");

    ClassDB::bind_method(D_METHOD("set_undo_redo", "undo_redo"), &SplineCageVolumeResource::set_undo_redo);
    ClassDB::bind_method(D_METHOD("get_undo_redo"), &SplineCageVolumeResource::get_undo_redo);

    ClassDB::bind_method(D_METHOD("get_meridian_count"), &SplineCageVolumeResource::get_meridian_count);
    ClassDB::bind_method(D_METHOD("get_latitude_count"), &SplineCageVolumeResource::get_latitude_count);
    ClassDB::bind_method(D_METHOD("get_total_spline_count"), &SplineCageVolumeResource::get_total_spline_count);
    ClassDB::bind_method(D_METHOD("get_spline_at_slot", "slot_index"), &SplineCageVolumeResource::get_spline_at_slot);
    ClassDB::bind_method(D_METHOD("is_canonical_slot_point", "slot_index", "point_index"), &SplineCageVolumeResource::is_canonical_slot_point);
    ClassDB::bind_method(
        D_METHOD("propagate_slot_point_edit", "slot_index", "point_index", "new_pos", "apply_symmetry"),
        &SplineCageVolumeResource::propagate_slot_point_edit,
        DEFVAL(true)
    );
    ClassDB::bind_method(D_METHOD("rebuild_junction_pins", "tolerance"), &SplineCageVolumeResource::rebuild_junction_pins, DEFVAL(0.001));

    ClassDB::bind_method(D_METHOD("get_snapshot_state"), &SplineCageVolumeResource::get_snapshot_state);
    ClassDB::bind_method(D_METHOD("apply_snapshot_state", "state"), &SplineCageVolumeResource::apply_snapshot_state);
    ClassDB::bind_method(D_METHOD("commit_snapshot_action", "action_name", "before_state", "after_state"), &SplineCageVolumeResource::commit_snapshot_action);

    ClassDB::bind_method(
        D_METHOD("setup_ellipsoid_cage", "half_extents", "egg_taper", "meridians", "latitudes"),
        &SplineCageVolumeResource::setup_ellipsoid_cage,
        DEFVAL(Vector3(0.45f, 0.65f, 0.40f)),
        DEFVAL(0.15),
        DEFVAL(4),
        DEFVAL(1)
    );
    ClassDB::bind_method(D_METHOD("sample_position", "u", "v"), &SplineCageVolumeResource::sample_position);
    ClassDB::bind_method(D_METHOD("sample_frame", "u", "v"), &SplineCageVolumeResource::sample_frame);
    ClassDB::bind_method(D_METHOD("build_array_mesh", "u_subdivs", "v_subdivs"), &SplineCageVolumeResource::build_array_mesh, DEFVAL(16), DEFVAL(12));

    ClassDB::bind_method(D_METHOD("_on_child_spline_changed"), &SplineCageVolumeResource::_on_child_spline_changed);
}

SplineCageVolumeResource::SplineCageVolumeResource() {
    setup_ellipsoid_cage();
}

SplineCageVolumeResource::~SplineCageVolumeResource() {
    _disconnect_all();
}

godot::Ref<IdeamUndoRedo> SplineCageVolumeResource::_resolve_undo_redo() const {
    if (undo_redo_.is_null()) {
        undo_redo_.instantiate();
    }
#ifdef TOOLS_ENABLED
    if (godot::Engine::get_singleton() && godot::Engine::get_singleton()->is_editor_hint()) {
        if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)) {
            if (auto *ed_ur = static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr)) {
                undo_redo_->set_editor_undo_redo(ed_ur);
            }
        }
    }
#endif
    return undo_redo_;
}

godot::Ref<IdeamUndoRedo> SplineCageVolumeResource::get_undo_redo() const {
    return _resolve_undo_redo();
}

void SplineCageVolumeResource::_connect_spline(const godot::Ref<Spline3DResource> &p_spline) {
    if (p_spline.is_null()) return;
    const godot::Callable cb(this, "_on_child_spline_changed");
    if (!p_spline->is_connected("changed", cb)) {
        p_spline->connect("changed", cb);
    }
}

void SplineCageVolumeResource::_disconnect_spline(const godot::Ref<Spline3DResource> &p_spline) {
    if (p_spline.is_null()) return;
    const godot::Callable cb(this, "_on_child_spline_changed");
    if (p_spline->is_connected("changed", cb)) {
        p_spline->disconnect("changed", cb);
    }
}

void SplineCageVolumeResource::_disconnect_all() {
    for (int64_t i = 0; i < meridians_.size(); ++i) {
        _disconnect_spline(meridians_[i]);
    }
    for (int64_t i = 0; i < latitudes_.size(); ++i) {
        _disconnect_spline(latitudes_[i]);
    }
}

void SplineCageVolumeResource::_on_child_spline_changed() {
    if (is_propagating_edit_) return;
    core_dirty_ = true;
    emit_changed();
}

void SplineCageVolumeResource::_sync_core() const {
    if (!core_dirty_) return;
    core_cage_.clear();
    core_cage_.set_bilateral_symmetry(bilateral_symmetry_);

    for (int64_t i = 0; i < meridians_.size(); ++i) {
        godot::Ref<Spline3DResource> sp = meridians_[i];
        if (sp.is_valid()) {
            core_cage_.add_meridian(sp->get_core_spline());
        }
    }
    for (int64_t i = 0; i < latitudes_.size(); ++i) {
        godot::Ref<Spline3DResource> sp = latitudes_[i];
        if (sp.is_valid()) {
            const real_t v_param = (i < latitude_v_params_.size())
                ? static_cast<real_t>(latitude_v_params_[i])
                : static_cast<real_t>(i + 1) / static_cast<real_t>(latitudes_.size() + 1);
            core_cage_.add_latitude(sp->get_core_spline(), v_param);
        }
    }
    core_cage_.rebuild_junction_pins();
    core_dirty_ = false;
}

void SplineCageVolumeResource::_pull_from_core_into_resources() {
    is_propagating_edit_ = true;
    _disconnect_all();
    meridians_.clear();
    latitudes_.clear();
    latitude_v_params_.clear();

    for (const auto &m : core_cage_.meridians()) {
        godot::Ref<Spline3DResource> r;
        r.instantiate();
        r->get_core_spline_mut() = m;
        _connect_spline(r);
        meridians_.append(r);
    }
    for (size_t i = 0u; i < core_cage_.latitudes().size(); ++i) {
        godot::Ref<Spline3DResource> r;
        r.instantiate();
        r->get_core_spline_mut() = core_cage_.latitudes()[i];
        _connect_spline(r);
        latitudes_.append(r);
        const float vp = (i < core_cage_.latitude_v_params().size())
            ? static_cast<float>(core_cage_.latitude_v_params()[i])
            : static_cast<float>(i + 1u) / static_cast<float>(core_cage_.latitudes().size() + 1u);
        latitude_v_params_.append(vp);
    }

    bilateral_symmetry_  = core_cage_.get_bilateral_symmetry();
    core_dirty_          = false;
    is_propagating_edit_ = false;
}

const SplineCageVolumeResource::CoreCage &SplineCageVolumeResource::get_core_cage() const {
    _sync_core();
    return core_cage_;
}

void SplineCageVolumeResource::set_from_core_cage(const core::SplineCageVolume3D<float> &p_core) {
    core_cage_.clear();
    core_cage_.set_bilateral_symmetry(p_core.get_bilateral_symmetry());
    for (const auto &m : p_core.meridians()) {
        core_cage_.add_meridian(convert_core_spline<real_t, float>(m));
    }
    for (size_t i = 0u; i < p_core.latitudes().size(); ++i) {
        const real_t vp = (i < p_core.latitude_v_params().size())
            ? static_cast<real_t>(p_core.latitude_v_params()[i])
            : static_cast<real_t>(0.5);
        core_cage_.add_latitude(convert_core_spline<real_t, float>(p_core.latitudes()[i]), vp);
    }
    core_cage_.rebuild_junction_pins();
    _pull_from_core_into_resources();
    emit_changed();
}

core::SplineCageVolume3D<float> SplineCageVolumeResource::to_core_cage_float() const {
    _sync_core();
    core::SplineCageVolume3D<float> out;
    out.set_bilateral_symmetry(core_cage_.get_bilateral_symmetry());
    for (const auto &m : core_cage_.meridians()) {
        out.add_meridian(convert_core_spline<float, real_t>(m));
    }
    for (size_t i = 0u; i < core_cage_.latitudes().size(); ++i) {
        const float vp = (i < core_cage_.latitude_v_params().size())
            ? static_cast<float>(core_cage_.latitude_v_params()[i])
            : 0.5f;
        out.add_latitude(convert_core_spline<float, real_t>(core_cage_.latitudes()[i]), vp);
    }
    out.rebuild_junction_pins();
    return out;
}

void SplineCageVolumeResource::set_meridians(const godot::TypedArray<Spline3DResource> &p_meridians) {
    for (int64_t i = 0; i < meridians_.size(); ++i) _disconnect_spline(meridians_[i]);
    meridians_ = p_meridians;
    for (int64_t i = 0; i < meridians_.size(); ++i) _connect_spline(meridians_[i]);
    core_dirty_ = true;
    emit_changed();
}

void SplineCageVolumeResource::set_latitudes(const godot::TypedArray<Spline3DResource> &p_latitudes) {
    for (int64_t i = 0; i < latitudes_.size(); ++i) _disconnect_spline(latitudes_[i]);
    latitudes_ = p_latitudes;
    for (int64_t i = 0; i < latitudes_.size(); ++i) _connect_spline(latitudes_[i]);
    core_dirty_ = true;
    emit_changed();
}

void SplineCageVolumeResource::set_latitude_v_params(const godot::PackedFloat32Array &p_params) {
    latitude_v_params_ = p_params;
    core_dirty_ = true;
    emit_changed();
}

void SplineCageVolumeResource::set_bilateral_symmetry(bool p_enable) {
    bilateral_symmetry_ = p_enable;
    core_cage_.set_bilateral_symmetry(p_enable);
    emit_changed();
}

void SplineCageVolumeResource::set_base_color(const godot::Color &p_color) {
    base_color_ = p_color;
    emit_changed();
}

godot::Ref<Spline3DResource> SplineCageVolumeResource::get_spline_at_slot(int p_slot_index) const {
    const int m_count = get_meridian_count();
    if (p_slot_index >= 0 && p_slot_index < m_count) {
        return meridians_[p_slot_index];
    }
    const int l_idx = p_slot_index - m_count;
    if (l_idx >= 0 && l_idx < get_latitude_count()) {
        return latitudes_[l_idx];
    }
    return godot::Ref<Spline3DResource>();
}

bool SplineCageVolumeResource::is_canonical_slot_point(int p_slot_index, int p_point_index) const {
    if (p_slot_index < 0 || p_point_index < 0) return false;
    _sync_core();
    const int m_count = get_meridian_count();
    core::CageSplinePointRef ref{};
    if (p_slot_index < m_count) {
        ref.family       = core::CageSplineFamily::MERIDIAN;
        ref.spline_index = static_cast<uint32_t>(p_slot_index);
    } else {
        ref.family       = core::CageSplineFamily::LATITUDE;
        ref.spline_index = static_cast<uint32_t>(p_slot_index - m_count);
    }
    ref.point_index = static_cast<uint32_t>(p_point_index);
    return core_cage_.is_canonical_point(ref);
}

void SplineCageVolumeResource::propagate_slot_point_edit(
    int p_slot_index,
    int p_point_index,
    const godot::Vector3 &p_new_pos,
    bool p_apply_symmetry
) {
    if (p_slot_index < 0 || p_point_index < 0) return;
    _sync_core();

    const int m_count = get_meridian_count();
    core::CageSplinePointRef ref{};
    if (p_slot_index < m_count) {
        ref.family       = core::CageSplineFamily::MERIDIAN;
        ref.spline_index = static_cast<uint32_t>(p_slot_index);
    } else {
        ref.family       = core::CageSplineFamily::LATITUDE;
        ref.spline_index = static_cast<uint32_t>(p_slot_index - m_count);
    }
    ref.point_index = static_cast<uint32_t>(p_point_index);

    core_cage_.propagate_point_edit(
        ref,
        CoreCage::Vec3(static_cast<real_t>(p_new_pos.x), static_cast<real_t>(p_new_pos.y), static_cast<real_t>(p_new_pos.z)),
        p_apply_symmetry
    );

    is_propagating_edit_ = true;
    for (int64_t m = 0; m < meridians_.size() && m < static_cast<int64_t>(core_cage_.meridians().size()); ++m) {
        godot::Ref<Spline3DResource> sp = meridians_[m];
        if (sp.is_valid()) {
            sp->get_core_spline_mut() = core_cage_.meridians()[static_cast<size_t>(m)];
        }
    }
    for (int64_t l = 0; l < latitudes_.size() && l < static_cast<int64_t>(core_cage_.latitudes().size()); ++l) {
        godot::Ref<Spline3DResource> sp = latitudes_[l];
        if (sp.is_valid()) {
            sp->get_core_spline_mut() = core_cage_.latitudes()[static_cast<size_t>(l)];
        }
    }
    is_propagating_edit_ = false;
    emit_changed();
}

void SplineCageVolumeResource::rebuild_junction_pins(real_t p_tolerance) {
    _sync_core();
    core_cage_.rebuild_junction_pins(p_tolerance);
}

godot::Dictionary SplineCageVolumeResource::get_snapshot_state() const {
    godot::Dictionary state;
    godot::Array m_snaps;
    for (int64_t i = 0; i < meridians_.size(); ++i) {
        godot::Ref<Spline3DResource> sp = meridians_[i];
        m_snaps.append(sp.is_valid() ? sp->get_snapshot_state() : godot::Dictionary());
    }
    godot::Array l_snaps;
    for (int64_t i = 0; i < latitudes_.size(); ++i) {
        godot::Ref<Spline3DResource> sp = latitudes_[i];
        l_snaps.append(sp.is_valid() ? sp->get_snapshot_state() : godot::Dictionary());
    }
    state["meridians"]          = m_snaps;
    state["latitudes"]          = l_snaps;
    state["latitude_v_params"]  = latitude_v_params_;
    state["bilateral_symmetry"] = bilateral_symmetry_;
    return state;
}

void SplineCageVolumeResource::apply_snapshot_state(const godot::Dictionary &p_state) {
    is_propagating_edit_ = true;
    if (p_state.has("meridians")) {
        const godot::Array m_snaps = p_state["meridians"];
        for (int64_t i = 0; i < m_snaps.size() && i < meridians_.size(); ++i) {
            godot::Ref<Spline3DResource> sp = meridians_[i];
            if (sp.is_valid()) {
                sp->apply_snapshot_state(m_snaps[i]);
            }
        }
    }
    if (p_state.has("latitudes")) {
        const godot::Array l_snaps = p_state["latitudes"];
        for (int64_t i = 0; i < l_snaps.size() && i < latitudes_.size(); ++i) {
            godot::Ref<Spline3DResource> sp = latitudes_[i];
            if (sp.is_valid()) {
                sp->apply_snapshot_state(l_snaps[i]);
            }
        }
    }
    if (p_state.has("latitude_v_params")) {
        latitude_v_params_ = p_state["latitude_v_params"];
    }
    if (p_state.has("bilateral_symmetry")) {
        bilateral_symmetry_ = static_cast<bool>(p_state["bilateral_symmetry"]);
    }
    is_propagating_edit_ = false;
    core_dirty_ = true;
    emit_changed();
}

void SplineCageVolumeResource::commit_snapshot_action(
    const godot::String &p_action_name,
    const godot::Dictionary &p_before_state,
    const godot::Dictionary &p_after_state
) {
    godot::Ref<IdeamUndoRedo> ur = _resolve_undo_redo();
    ur->create_action(p_action_name, godot::UndoRedo::MERGE_DISABLE, this);
    ur->add_do_method(this, "apply_snapshot_state", p_after_state);
    ur->add_undo_method(this, "apply_snapshot_state", p_before_state);
    ur->commit_action(true);
}

void SplineCageVolumeResource::setup_ellipsoid_cage(
    const godot::Vector3 &p_half_extents,
    real_t p_egg_taper,
    int p_meridians,
    int p_latitudes
) {
    core_cage_.setup_ellipsoid_cage(
        CoreCage::Vec3(
            static_cast<real_t>(p_half_extents.x),
            static_cast<real_t>(p_half_extents.y),
            static_cast<real_t>(p_half_extents.z)
        ),
        p_egg_taper,
        static_cast<uint32_t>(std::max(2, p_meridians)),
        static_cast<uint32_t>(std::max(0, p_latitudes))
    );
    _pull_from_core_into_resources();
    emit_changed();
}

godot::Vector3 SplineCageVolumeResource::sample_position(real_t p_u, real_t p_v) const {
    _sync_core();
    const auto p = core_cage_.sample_position(p_u, p_v);
    return godot::Vector3(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z));
}

godot::Transform3D SplineCageVolumeResource::sample_frame(real_t p_u, real_t p_v) const {
    _sync_core();
    const auto f = core_cage_.sample_frame(p_u, p_v, 0u);
    return SurfaceMeshUpload::frame_to_transform(f);
}

godot::Ref<godot::ArrayMesh> SplineCageVolumeResource::build_array_mesh(int p_u_subdivs, int p_v_subdivs) const {
    _sync_core();
    const auto qmesh = core_cage_.tessellate_quad_mesh(
        static_cast<uint32_t>(std::clamp(p_u_subdivs, 4, 64)),
        static_cast<uint32_t>(std::clamp(p_v_subdivs, 4, 64)),
        0u
    );

    SurfaceMeshUploadConfig cfg{};
    cfg.base_color        = base_color_;
    cfg.use_vertex_colors = false;
    return SurfaceMeshUpload::build_array_mesh(qmesh, cfg);
}

} // namespace ideam::godot_ext
