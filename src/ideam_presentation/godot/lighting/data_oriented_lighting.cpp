#include "godot/lighting/data_oriented_lighting.h"

#include "core/lighting/query_logic/light_importance_cull_query_logic.h"
#include "core/lighting/transform_logic/light_std430_pack_transform_logic.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/spot_light3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::godot_ext {

godot::ObjectID DataOrientedLighting::active_singleton_id_;

void DataOrientedLighting::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &DataOrientedLighting::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &DataOrientedLighting::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_viewer_camera_path", "path"), &DataOrientedLighting::set_viewer_camera_path);
    ClassDB::bind_method(D_METHOD("get_viewer_camera_path"), &DataOrientedLighting::get_viewer_camera_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "viewer_camera_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Camera3D"),
        "set_viewer_camera_path",
        "get_viewer_camera_path"
    );

    ClassDB::bind_method(D_METHOD("set_max_active_lights", "max_lights"), &DataOrientedLighting::set_max_active_lights);
    ClassDB::bind_method(D_METHOD("get_max_active_lights"), &DataOrientedLighting::get_max_active_lights);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_active_lights", PROPERTY_HINT_RANGE, "0,1024,1"), "set_max_active_lights", "get_max_active_lights");

    ClassDB::bind_method(D_METHOD("set_max_shadow_casters", "max_shadows"), &DataOrientedLighting::set_max_shadow_casters);
    ClassDB::bind_method(D_METHOD("get_max_shadow_casters"), &DataOrientedLighting::get_max_shadow_casters);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_shadow_casters", PROPERTY_HINT_RANGE, "0,128,1"), "set_max_shadow_casters", "get_max_shadow_casters");

    ClassDB::bind_method(D_METHOD("set_shadow_hysteresis_margin", "margin"), &DataOrientedLighting::set_shadow_hysteresis_margin);
    ClassDB::bind_method(D_METHOD("get_shadow_hysteresis_margin"), &DataOrientedLighting::get_shadow_hysteresis_margin);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "shadow_hysteresis_margin", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_shadow_hysteresis_margin", "get_shadow_hysteresis_margin");

    ClassDB::bind_method(D_METHOD("set_fade_begin_distance", "distance"), &DataOrientedLighting::set_fade_begin_distance);
    ClassDB::bind_method(D_METHOD("get_fade_begin_distance"), &DataOrientedLighting::get_fade_begin_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fade_begin_distance", PROPERTY_HINT_RANGE, "1.0,1000.0,0.5,or_greater"), "set_fade_begin_distance", "get_fade_begin_distance");

    ClassDB::bind_method(D_METHOD("set_fade_end_distance", "distance"), &DataOrientedLighting::set_fade_end_distance);
    ClassDB::bind_method(D_METHOD("get_fade_end_distance"), &DataOrientedLighting::get_fade_end_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fade_end_distance", PROPERTY_HINT_RANGE, "1.0,2000.0,0.5,or_greater"), "set_fade_end_distance", "get_fade_end_distance");

    ClassDB::bind_method(D_METHOD("set_min_importance_threshold", "threshold"), &DataOrientedLighting::set_min_importance_threshold);
    ClassDB::bind_method(D_METHOD("get_min_importance_threshold"), &DataOrientedLighting::get_min_importance_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_importance_threshold", PROPERTY_HINT_RANGE, "0.0,1.0,0.001"), "set_min_importance_threshold", "get_min_importance_threshold");

    ClassDB::bind_method(D_METHOD("set_view_cone_weight", "weight"), &DataOrientedLighting::set_view_cone_weight);
    ClassDB::bind_method(D_METHOD("get_view_cone_weight"), &DataOrientedLighting::get_view_cone_weight);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "view_cone_weight", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_view_cone_weight", "get_view_cone_weight");

    ClassDB::bind_method(D_METHOD("set_cluster_cell_size", "cell_size"), &DataOrientedLighting::set_cluster_cell_size);
    ClassDB::bind_method(D_METHOD("get_cluster_cell_size"), &DataOrientedLighting::get_cluster_cell_size);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cluster_cell_size", PROPERTY_HINT_RANGE, "0.5,128.0,0.5"), "set_cluster_cell_size", "get_cluster_cell_size");

    ClassDB::bind_method(D_METHOD("set_enable_gpu_ssbo_sync", "enabled"), &DataOrientedLighting::set_enable_gpu_ssbo_sync);
    ClassDB::bind_method(D_METHOD("get_enable_gpu_ssbo_sync"), &DataOrientedLighting::get_enable_gpu_ssbo_sync);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_gpu_ssbo_sync"), "set_enable_gpu_ssbo_sync", "get_enable_gpu_ssbo_sync");

    ClassDB::bind_method(D_METHOD("set_auto_rebake_probe_grids", "enabled"), &DataOrientedLighting::set_auto_rebake_probe_grids);
    ClassDB::bind_method(D_METHOD("get_auto_rebake_probe_grids"), &DataOrientedLighting::get_auto_rebake_probe_grids);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_rebake_probe_grids"), "set_auto_rebake_probe_grids", "get_auto_rebake_probe_grids");

    ClassDB::bind_method(D_METHOD("register_light_source", "source"), &DataOrientedLighting::register_light_source);
    ClassDB::bind_method(D_METHOD("unregister_light_source", "source"), &DataOrientedLighting::unregister_light_source);
    ClassDB::bind_method(
        D_METHOD("register_light", "light", "priority", "shadow_policy"),
        &DataOrientedLighting::register_light,
        DEFVAL(1.0f),
        DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("unregister_light", "light"), &DataOrientedLighting::unregister_light);
    ClassDB::bind_method(D_METHOD("register_lightmap_swapper", "swapper"), &DataOrientedLighting::register_lightmap_swapper);
    ClassDB::bind_method(D_METHOD("unregister_lightmap_swapper", "swapper"), &DataOrientedLighting::unregister_lightmap_swapper);
    ClassDB::bind_method(D_METHOD("register_probe_grid", "grid"), &DataOrientedLighting::register_probe_grid);
    ClassDB::bind_method(D_METHOD("unregister_probe_grid", "grid"), &DataOrientedLighting::unregister_probe_grid);

    ClassDB::bind_method(D_METHOD("get_registered_light_count"), &DataOrientedLighting::get_registered_light_count);
    ClassDB::bind_method(D_METHOD("step_batch", "delta"), &DataOrientedLighting::step_batch);
    ClassDB::bind_method(D_METHOD("sync_gpu_ssbo"), &DataOrientedLighting::sync_gpu_ssbo);
    ClassDB::bind_method(D_METHOD("get_gpu_light_ssbo_rid"), &DataOrientedLighting::get_gpu_light_ssbo_rid);
    ClassDB::bind_method(D_METHOD("get_packed_gpu_light_count"), &DataOrientedLighting::get_packed_gpu_light_count);
    ClassDB::bind_method(D_METHOD("sample_sh_irradiance", "world_pos", "normal"), &DataOrientedLighting::sample_sh_irradiance);
    ClassDB::bind_method(D_METHOD("get_telemetry"), &DataOrientedLighting::get_telemetry);

    ClassDB::bind_static_method(
        "DataOrientedLighting",
        D_METHOD("evaluate_hero_light_wave", "positions", "energies", "ranges", "group_masks", "viewer_pos", "max_distance", "min_importance"),
        &DataOrientedLighting::evaluate_hero_light_wave,
        DEFVAL(100.0f),
        DEFVAL(0.05f)
    );

    ADD_SIGNAL(MethodInfo(
        "batch_stepped",
        PropertyInfo(Variant::INT, "visible_lights"),
        PropertyInfo(Variant::INT, "shadow_casters"),
        PropertyInfo(Variant::INT, "dirty_writes")
    ));
}

DataOrientedLighting::~DataOrientedLighting() {
    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
    dod_.clear();
}

void DataOrientedLighting::_enter_tree() {
    active_singleton_id_ = godot::ObjectID(get_instance_id());
}

void DataOrientedLighting::_exit_tree() {
    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
    dod_.release_gpu_resources();
}

void DataOrientedLighting::_ready() {
    is_ready_ = true;
}

void DataOrientedLighting::_process(double p_delta) {
    if (auto_process_) {
        (void)step_batch(static_cast<float>(p_delta));
    }
}

DataOrientedLighting *DataOrientedLighting::get_active_coordinator() noexcept {
    if (!active_singleton_id_.is_valid()) {
        return nullptr;
    }
    return godot::Object::cast_to<DataOrientedLighting>(godot::ObjectDB::get_instance(active_singleton_id_));
}

void DataOrientedLighting::_prune_stale_ids() {
    registered_source_ids_.erase(
        std::remove_if(registered_source_ids_.begin(), registered_source_ids_.end(), [](const godot::ObjectID &p_id) {
            return godot::Object::cast_to<LightSource3D>(godot::ObjectDB::get_instance(p_id)) == nullptr;
        }),
        registered_source_ids_.end()
    );
    registered_lights_.erase(
        std::remove_if(registered_lights_.begin(), registered_lights_.end(), [](const StandaloneLightEntry &p_e) {
            return godot::Object::cast_to<godot::Light3D>(godot::ObjectDB::get_instance(p_e.light_id)) == nullptr;
        }),
        registered_lights_.end()
    );
    registered_swapper_ids_.erase(
        std::remove_if(registered_swapper_ids_.begin(), registered_swapper_ids_.end(), [](const godot::ObjectID &p_id) {
            return godot::Object::cast_to<LightmapSwapper>(godot::ObjectDB::get_instance(p_id)) == nullptr;
        }),
        registered_swapper_ids_.end()
    );
    registered_probe_grid_ids_.erase(
        std::remove_if(registered_probe_grid_ids_.begin(), registered_probe_grid_ids_.end(), [](const godot::ObjectID &p_id) {
            return godot::Object::cast_to<LightProbeGrid3D>(godot::ObjectDB::get_instance(p_id)) == nullptr;
        }),
        registered_probe_grid_ids_.end()
    );
}

core::LightBudgetConfigPOD DataOrientedLighting::_build_budget_config() const {
    core::LightBudgetConfigPOD cfg{};
    cfg.fade_begin_distance      = std::max(0.5f, fade_begin_distance_);
    cfg.fade_end_distance        = std::max(cfg.fade_begin_distance + 0.5f, fade_end_distance_);
    cfg.shadow_hysteresis_margin = std::max(0.0f, shadow_hysteresis_margin_);
    cfg.min_importance_threshold = std::max(0.0f, min_importance_threshold_);
    cfg.view_cone_weight         = std::clamp(view_cone_weight_, 0.0f, 1.0f);
    cfg.cluster_cell_size        = std::max(0.5f, cluster_cell_size_);
    cfg.max_active_lights        = static_cast<uint32_t>(std::max<int32_t>(0, max_active_lights_));
    cfg.max_shadow_casters       = static_cast<uint32_t>(std::max<int32_t>(0, max_shadow_casters_));
    cfg.num_cluster_buckets      = 64u;

    godot::Camera3D *cam = nullptr;
    if (is_inside_tree()) {
        if (!viewer_camera_path_.is_empty()) {
            cam = godot::Object::cast_to<godot::Camera3D>(get_node_or_null(viewer_camera_path_));
        }
        if (!cam) {
            if (godot::Viewport *vp = get_viewport()) {
                cam = vp->get_camera_3d();
            }
        }
    }

    if (cam && cam->is_inside_tree()) {
        const godot::Transform3D cam_xf = cam->get_global_transform();
        cfg.viewer_position[0] = cam_xf.origin.x;
        cfg.viewer_position[1] = cam_xf.origin.y;
        cfg.viewer_position[2] = cam_xf.origin.z;
        const godot::Vector3 fwd = -cam_xf.basis.get_column(2).normalized();
        cfg.viewer_forward[0] = fwd.x;
        cfg.viewer_forward[1] = fwd.y;
        cfg.viewer_forward[2] = fwd.z;
    }

    return cfg;
}

void DataOrientedLighting::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
}

void DataOrientedLighting::set_viewer_camera_path(const godot::NodePath &p_path) {
    viewer_camera_path_ = p_path;
}

void DataOrientedLighting::set_max_active_lights(int32_t p_max) {
    max_active_lights_ = std::max<int32_t>(0, p_max);
}

void DataOrientedLighting::set_max_shadow_casters(int32_t p_max) {
    max_shadow_casters_ = std::max<int32_t>(0, p_max);
}

void DataOrientedLighting::set_shadow_hysteresis_margin(float p_margin) {
    shadow_hysteresis_margin_ = std::clamp(p_margin, 0.0f, 2.0f);
}

void DataOrientedLighting::set_fade_begin_distance(float p_dist) {
    fade_begin_distance_ = std::max(0.5f, p_dist);
}

void DataOrientedLighting::set_fade_end_distance(float p_dist) {
    fade_end_distance_ = std::max(fade_begin_distance_ + 0.5f, p_dist);
}

void DataOrientedLighting::set_min_importance_threshold(float p_threshold) {
    min_importance_threshold_ = std::max(0.0f, p_threshold);
}

void DataOrientedLighting::set_view_cone_weight(float p_weight) {
    view_cone_weight_ = std::clamp(p_weight, 0.0f, 1.0f);
}

void DataOrientedLighting::set_cluster_cell_size(float p_size) {
    cluster_cell_size_ = std::max(0.5f, p_size);
}

void DataOrientedLighting::set_enable_gpu_ssbo_sync(bool p_enabled) {
    enable_gpu_ssbo_sync_ = p_enabled;
}

void DataOrientedLighting::set_auto_rebake_probe_grids(bool p_enabled) {
    auto_rebake_probe_grids_ = p_enabled;
}

bool DataOrientedLighting::register_light_source(LightSource3D *p_source) {
    if (!p_source) {
        return false;
    }
    const godot::ObjectID id(p_source->get_instance_id());
    for (const auto &existing : registered_source_ids_) {
        if (existing == id) {
            p_source->set_auto_process(false);
            return false;
        }
    }
    p_source->set_auto_process(false);
    registered_source_ids_.push_back(id);
    return true;
}

void DataOrientedLighting::unregister_light_source(LightSource3D *p_source) {
    if (!p_source) {
        return;
    }
    const godot::ObjectID id(p_source->get_instance_id());
    registered_source_ids_.erase(
        std::remove(registered_source_ids_.begin(), registered_source_ids_.end(), id),
        registered_source_ids_.end()
    );
    p_source->reset_budget_override();
}

bool DataOrientedLighting::register_light(godot::Light3D *p_light, float p_priority, int32_t p_shadow_policy) {
    if (!p_light) {
        return false;
    }
    const godot::ObjectID id(p_light->get_instance_id());
    for (auto &existing : registered_lights_) {
        if (existing.light_id == id) {
            existing.priority      = std::max(0.01f, p_priority);
            existing.shadow_policy = std::clamp(p_shadow_policy, 0, 2);
            return false;
        }
    }
    StandaloneLightEntry entry{};
    entry.light_id         = id;
    entry.base_energy      = p_light->get_param(godot::Light3D::PARAM_ENERGY);
    entry.priority         = std::max(0.01f, p_priority);
    entry.shadow_policy    = std::clamp(p_shadow_policy, 0, 2);
    entry.base_cast_shadow = p_light->has_shadow();
    entry.has_captured     = true;
    registered_lights_.push_back(entry);
    return true;
}

void DataOrientedLighting::unregister_light(godot::Light3D *p_light) {
    if (!p_light) {
        return;
    }
    const godot::ObjectID id(p_light->get_instance_id());
    registered_lights_.erase(
        std::remove_if(registered_lights_.begin(), registered_lights_.end(), [&](const StandaloneLightEntry &p_e) {
            return p_e.light_id == id;
        }),
        registered_lights_.end()
    );
}

bool DataOrientedLighting::register_lightmap_swapper(LightmapSwapper *p_swapper) {
    if (!p_swapper) {
        return false;
    }
    const godot::ObjectID id(p_swapper->get_instance_id());
    for (const auto &existing : registered_swapper_ids_) {
        if (existing == id) {
            p_swapper->set_auto_process(false);
            return false;
        }
    }
    p_swapper->set_auto_process(false);
    registered_swapper_ids_.push_back(id);
    return true;
}

void DataOrientedLighting::unregister_lightmap_swapper(LightmapSwapper *p_swapper) {
    if (!p_swapper) {
        return;
    }
    const godot::ObjectID id(p_swapper->get_instance_id());
    registered_swapper_ids_.erase(
        std::remove(registered_swapper_ids_.begin(), registered_swapper_ids_.end(), id),
        registered_swapper_ids_.end()
    );
}

bool DataOrientedLighting::register_probe_grid(LightProbeGrid3D *p_grid) {
    if (!p_grid) {
        return false;
    }
    const godot::ObjectID id(p_grid->get_instance_id());
    for (const auto &existing : registered_probe_grid_ids_) {
        if (existing == id) {
            return false;
        }
    }
    registered_probe_grid_ids_.push_back(id);
    return true;
}

void DataOrientedLighting::unregister_probe_grid(LightProbeGrid3D *p_grid) {
    if (!p_grid) {
        return;
    }
    const godot::ObjectID id(p_grid->get_instance_id());
    registered_probe_grid_ids_.erase(
        std::remove(registered_probe_grid_ids_.begin(), registered_probe_grid_ids_.end(), id),
        registered_probe_grid_ids_.end()
    );
}

int32_t DataOrientedLighting::get_registered_light_count() {
    _prune_stale_ids();
    return static_cast<int32_t>(registered_source_ids_.size() + registered_lights_.size());
}

int32_t DataOrientedLighting::step_batch(float p_delta) {
    _prune_stale_ids();

    for (const godot::ObjectID &sw_id : registered_swapper_ids_) {
        if (auto *sw = godot::Object::cast_to<LightmapSwapper>(godot::ObjectDB::get_instance(sw_id))) {
            sw->step_transition(p_delta);
        }
    }

    for (const godot::ObjectID &src_id : registered_source_ids_) {
        if (auto *src = godot::Object::cast_to<LightSource3D>(godot::ObjectDB::get_instance(src_id))) {
            src->step_modulation(p_delta);
        }
    }

    const size_t n_sources = registered_source_ids_.size();
    const size_t n_raw     = registered_lights_.size();
    const size_t total     = n_sources + n_raw;

    dod_.resize_lights(total);
    auto &lights = dod_.lights();

    for (size_t i = 0u; i < n_sources; ++i) {
        auto *src = godot::Object::cast_to<LightSource3D>(godot::ObjectDB::get_instance(registered_source_ids_[i]));
        lights[i] = src ? src->build_primary_light_pod(static_cast<uint16_t>(i)) : core::LightInstancePOD{};
    }

    for (size_t j = 0u; j < n_raw; ++j) {
        const size_t slot = n_sources + j;
        auto &entry = registered_lights_[j];
        auto *lt = godot::Object::cast_to<godot::Light3D>(godot::ObjectDB::get_instance(entry.light_id));
        if (!lt) {
            lights[slot] = core::LightInstancePOD{};
            continue;
        }
        if (!entry.has_captured) {
            entry.base_energy      = lt->get_param(godot::Light3D::PARAM_ENERGY);
            entry.base_cast_shadow = lt->has_shadow();
            entry.has_captured     = true;
        }

        core::LightInstancePOD pod{};
        const godot::Vector3 pos = lt->is_inside_tree() ? lt->get_global_position() : lt->get_position();
        pod.position[0] = pos.x;
        pod.position[1] = pos.y;
        pod.position[2] = pos.z;
        if (lt->is_inside_tree()) {
            const godot::Vector3 fwd = -lt->get_global_transform().basis.get_column(2).normalized();
            pod.direction[0] = fwd.x;
            pod.direction[1] = fwd.y;
            pod.direction[2] = fwd.z;
        }
        const godot::Color c = lt->get_color();
        pod.color_rgb[0] = c.r;
        pod.color_rgb[1] = c.g;
        pod.color_rgb[2] = c.b;
        pod.base_energy  = entry.base_energy;
        pod.priority     = entry.priority;
        pod.owner_slot   = static_cast<uint16_t>(slot);
        pod.shadow_policy = static_cast<core::LightShadowPolicy>(entry.shadow_policy);
        pod.flags        = core::light_instance_flags::ENABLED;
        if (entry.base_cast_shadow) {
            pod.flags |= core::light_instance_flags::CAST_SHADOW_REQUESTED;
        }
        if (godot::Object::cast_to<godot::DirectionalLight3D>(lt)) {
            pod.kind  = core::LightKind::DIRECTIONAL;
            pod.range = 1000.0f;
        } else if (godot::Object::cast_to<godot::SpotLight3D>(lt)) {
            pod.kind  = core::LightKind::SPOT;
            pod.range = lt->get_param(godot::Light3D::PARAM_RANGE);
            pod.attenuation = lt->get_param(godot::Light3D::PARAM_ATTENUATION);
            const float deg = lt->get_param(godot::Light3D::PARAM_SPOT_ANGLE);
            pod.spot_angle_cos = std::cos(deg * (core::kLightingPi / 180.0f));
        } else {
            pod.kind  = core::LightKind::OMNI;
            pod.range = lt->get_param(godot::Light3D::PARAM_RANGE);
            pod.attenuation = lt->get_param(godot::Light3D::PARAM_ATTENUATION);
        }
        lights[slot] = pod;
    }

    const core::LightBudgetConfigPOD cfg = _build_budget_config();
    dod_.step_and_budget(p_delta, cfg);

    uint32_t dirty_writes = 0u;
    const auto &results = dod_.results();

    for (size_t i = 0u; i < n_sources && i < results.size(); ++i) {
        if (auto *src = godot::Object::cast_to<LightSource3D>(godot::ObjectDB::get_instance(registered_source_ids_[i]))) {
            const float fade = results[i].fade_factor;
            src->apply_budget_override(fade, results[i].shadow_enabled != 0u, results[i].visible != 0u);
            if (results[i].dirty != 0u) {
                ++dirty_writes;
            }
        }
    }

    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    for (size_t j = 0u; j < n_raw && (n_sources + j) < results.size(); ++j) {
        const size_t slot = n_sources + j;
        const auto &res = results[slot];
        auto *lt = godot::Object::cast_to<godot::Light3D>(godot::ObjectDB::get_instance(registered_lights_[j].light_id));
        if (!lt) {
            continue;
        }
        const bool vis = (res.visible != 0u);
        const bool sh  = (res.shadow_enabled != 0u);
        if (rs && lt->get_base().is_valid()) {
            rs->light_set_param(lt->get_base(), godot::RenderingServer::LIGHT_PARAM_ENERGY, res.effective_energy);
            rs->light_set_shadow(lt->get_base(), sh);
            if (lt->get_instance().is_valid()) {
                rs->instance_set_visible(lt->get_instance(), vis);
            }
        } else {
            lt->set_visible(vis);
            lt->set_param(godot::Light3D::PARAM_ENERGY, res.effective_energy);
            lt->set_shadow(sh);
        }
        if (res.dirty != 0u) {
            ++dirty_writes;
        }
    }

    dod_.record_rid_writes(dirty_writes);

    if (enable_gpu_ssbo_sync_) {
        (void)sync_gpu_ssbo();
    }

    uint32_t total_probes = 0u;
    for (const godot::ObjectID &grid_id : registered_probe_grid_ids_) {
        if (auto *grid = godot::Object::cast_to<LightProbeGrid3D>(godot::ObjectDB::get_instance(grid_id))) {
            if (auto_rebake_probe_grids_) {
                grid->bake_from_dod(dod_);
            }
            total_probes += static_cast<uint32_t>(grid->get_probe_count());
        }
    }
    dod_.set_probe_count_telemetry(total_probes);

    const auto &tel = dod_.get_telemetry();
    emit_signal(
        "batch_stepped",
        static_cast<int32_t>(tel.visible_light_count),
        static_cast<int32_t>(tel.shadow_caster_count),
        static_cast<int32_t>(dirty_writes)
    );
    return static_cast<int32_t>(dirty_writes);
}

bool DataOrientedLighting::sync_gpu_ssbo() {
    const uint32_t packed = dod_.pack_gpu_lights(static_cast<uint32_t>(std::max<int32_t>(1, max_active_lights_)));
    if (packed == 0u) {
        return false;
    }
    return dod_.sync_gpu_light_ssbo();
}

godot::Color DataOrientedLighting::sample_sh_irradiance(
    const godot::Vector3 &p_world_pos,
    const godot::Vector3 &p_normal
) {
    _prune_stale_ids();
    if (registered_probe_grid_ids_.empty()) {
        return godot::Color(0.0f, 0.0f, 0.0f, 1.0f);
    }

    godot::Color best_col(0.0f, 0.0f, 0.0f, 1.0f);
    float best_dist_sq = 1e30f;
    for (const godot::ObjectID &gid : registered_probe_grid_ids_) {
        if (auto *grid = godot::Object::cast_to<LightProbeGrid3D>(godot::ObjectDB::get_instance(gid))) {
            const godot::Vector3 gp = grid->is_inside_tree() ? grid->get_global_position() : grid->get_position();
            const float d2 = gp.distance_squared_to(p_world_pos);
            if (d2 < best_dist_sq) {
                best_dist_sq = d2;
                best_col = grid->sample_irradiance(p_world_pos, p_normal);
            }
        }
    }
    return best_col;
}

godot::Dictionary DataOrientedLighting::get_telemetry() {
    _prune_stale_ids();
    const auto &t = dod_.get_telemetry();
    godot::Dictionary d;
    d["registered_source_count"]     = static_cast<int32_t>(registered_source_ids_.size());
    d["registered_raw_light_count"]  = static_cast<int32_t>(registered_lights_.size());
    d["registered_swapper_count"]    = static_cast<int32_t>(registered_swapper_ids_.size());
    d["registered_probe_grid_count"] = static_cast<int32_t>(registered_probe_grid_ids_.size());
    d["active_light_count"]          = static_cast<int32_t>(t.active_light_count);
    d["visible_light_count"]         = static_cast<int32_t>(t.visible_light_count);
    d["shadow_caster_count"]         = static_cast<int32_t>(t.shadow_caster_count);
    d["culled_light_count"]          = static_cast<int32_t>(t.culled_light_count);
    d["dirty_rid_writes"]            = static_cast<int32_t>(t.dirty_rid_writes);
    d["active_modulator_count"]      = static_cast<int32_t>(t.active_modulator_count);
    d["probe_count"]                 = static_cast<int32_t>(t.probe_count);
    d["gpu_packed_light_count"]      = static_cast<int32_t>(t.gpu_packed_light_count);
    d["frame_counter"]               = static_cast<int32_t>(t.frame_counter);
    d["avg_importance_score"]        = t.avg_importance_score;
    d["total_steps"]                 = static_cast<int64_t>(t.total_steps);
    return d;
}

godot::Dictionary DataOrientedLighting::evaluate_hero_light_wave(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedFloat32Array &p_energies,
    const godot::PackedFloat32Array &p_ranges,
    const godot::PackedInt32Array &p_group_masks,
    const godot::Vector3 &p_viewer_pos,
    float p_max_distance,
    float p_min_importance
) {
    using namespace ideam::core;

    const int64_t n = p_positions.size();
    godot::PackedInt32Array selected;
    godot::PackedByteArray ssbo_bytes;
    godot::Dictionary result;
    if (n <= 0) {
        result["selected_indices"] = selected;
        result["hero_packed_count"] = 0;
        result["packed_ssbo_bytes"] = ssbo_bytes;
        return result;
    }

    std::vector<float> energies(static_cast<size_t>(n), 1.0f);
    std::vector<float> ranges(static_cast<size_t>(n), 10.0f);
    std::vector<uint32_t> masks(static_cast<size_t>(n), 0u);
    for (int64_t i = 0; i < n; ++i) {
        if (i < p_energies.size()) energies[static_cast<size_t>(i)] = p_energies[i];
        if (i < p_ranges.size())   ranges[static_cast<size_t>(i)]   = p_ranges[i];
        if (i < p_group_masks.size()) masks[static_cast<size_t>(i)] = static_cast<uint32_t>(p_group_masks[i]);
    }

    const size_t words = static_cast<size_t>((n + 63) / 64);
    std::vector<uint64_t> bitset(words, 0ULL);

    MemoryGrantPOD q_grant{};
    q_grant.parts[0].buffer_id      = 1u;
    q_grant.parts[0].raw_base_ptr   = reinterpret_cast<uint8_t *>(const_cast<godot::Vector3 *>(p_positions.ptr()));
    q_grant.parts[0].capacity_bytes = static_cast<uint32_t>(n * static_cast<int64_t>(sizeof(godot::Vector3)));
    q_grant.parts[0].element_stride = sizeof(godot::Vector3);
    q_grant.parts[0].access_mode    = BufferAccessMode::READ;

    q_grant.parts[1].buffer_id      = 2u;
    q_grant.parts[1].raw_base_ptr   = reinterpret_cast<uint8_t *>(energies.data());
    q_grant.parts[1].capacity_bytes = static_cast<uint32_t>(energies.size() * sizeof(float));
    q_grant.parts[1].element_stride = sizeof(float);
    q_grant.parts[1].access_mode    = BufferAccessMode::READ;

    q_grant.parts[2].buffer_id      = 3u;
    q_grant.parts[2].raw_base_ptr   = reinterpret_cast<uint8_t *>(ranges.data());
    q_grant.parts[2].capacity_bytes = static_cast<uint32_t>(ranges.size() * sizeof(float));
    q_grant.parts[2].element_stride = sizeof(float);
    q_grant.parts[2].access_mode    = BufferAccessMode::READ;
    q_grant.part_count              = 3u;
    q_grant.active                  = true;

    TaskContextPOD q_ctx{};
    q_ctx.grant = &q_grant;

    MemoryBufferSelectionPOD sel{};
    sel.target_buffer_id = 1u;
    sel.mode             = SelectionMode::DENSE;
    sel.data.bitset      = bitset.data();
    sel.capacity         = n;
    sel.element_count    = 0;
    sel.group_masks      = masks.data();

    LightImportanceCullQueryLogic<godot::Vector3> cull;
    cull.position_buffer_id = 1u;
    cull.energy_buffer_id   = 2u;
    cull.range_buffer_id    = 3u;
    cull.max_distance       = p_max_distance;
    cull.min_importance     = p_min_importance;
    cull.viewer_x           = p_viewer_pos.x;
    cull.viewer_y           = p_viewer_pos.y;
    cull.viewer_z           = p_viewer_pos.z;
    cull.respect_hero_group_mask = 1u;

    SingleElementView<godot::Vector3, FlatStrategy> q_view{};
    cull.execute<QueryOp::ADD, decltype(q_view), FlatStrategy>(sel, q_ctx, q_view);

    for (int64_t i = 0; i < n; ++i) {
        if (sel.is_selected(i)) {
            selected.push_back(static_cast<int32_t>(i));
        }
    }

    std::vector<LightGpuStd430POD> packed(static_cast<size_t>(std::max<int64_t>(1, selected.size())));
    MemoryGrantPOD p_grant{};
    p_grant.parts[0].buffer_id      = 1u;
    p_grant.parts[0].raw_base_ptr   = reinterpret_cast<uint8_t *>(packed.data());
    p_grant.parts[0].capacity_bytes = static_cast<uint32_t>(packed.size() * sizeof(LightGpuStd430POD));
    p_grant.parts[0].element_stride = sizeof(LightGpuStd430POD);
    p_grant.parts[0].access_mode    = BufferAccessMode::WRITE;

    p_grant.parts[1].buffer_id      = 2u;
    p_grant.parts[1].raw_base_ptr   = reinterpret_cast<uint8_t *>(const_cast<godot::Vector3 *>(p_positions.ptr()));
    p_grant.parts[1].capacity_bytes = static_cast<uint32_t>(n * static_cast<int64_t>(sizeof(godot::Vector3)));
    p_grant.parts[1].element_stride = sizeof(godot::Vector3);
    p_grant.parts[1].access_mode    = BufferAccessMode::READ;
    p_grant.parts[1].selection      = sel;
    p_grant.part_count              = 2u;
    p_grant.active                  = true;

    TaskContextPOD p_ctx{};
    p_ctx.grant = &p_grant;

    LightStd430PackTransformLogic<godot::Vector4> packer;
    packer.ssbo_output_buffer_id    = 1u;
    packer.position_range_buffer_id = 2u;
    packer.respect_selection        = 1u;

    SingleElementView<godot::Vector4, FlatStrategy> p_view{};
    packer.execute<decltype(p_view), FlatStrategy>(p_ctx, p_view);

    int hero_packed = 0;
    const size_t packed_count = static_cast<size_t>(selected.size());
    for (size_t i = 0u; i < packed_count; ++i) {
        if ((packed[i].meta_flags[0] & (light_instance_flags::HERO_PRIORITY << 8)) != 0u) {
            ++hero_packed;
        }
    }
    if (packed_count > 0u) {
        ssbo_bytes.resize(static_cast<int64_t>(packed_count * sizeof(LightGpuStd430POD)));
        std::memcpy(ssbo_bytes.ptrw(), packed.data(), static_cast<size_t>(ssbo_bytes.size()));
    }

    result["selected_indices"]  = selected;
    result["hero_packed_count"] = hero_packed;
    result["packed_ssbo_bytes"] = ssbo_bytes;
    return result;
}

} // namespace ideam::godot_ext
