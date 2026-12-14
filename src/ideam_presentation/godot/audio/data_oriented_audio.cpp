#include "godot/audio/data_oriented_audio.h"

#include "core/audio/audio_ops.h"
#include "godot/audio/audio_occluder_mesh_3d.h"
#include "godot/audio/audio_stream_manager.h"
#include "godot/audio/spatial_audio_emitter_3d.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/classes/audio_effect_instance.hpp>
#include <godot_cpp/classes/audio_effect_spectrum_analyzer_instance.hpp>
#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>
#include <cmath>

namespace ideam::godot_ext {

godot::ObjectID DataOrientedAudio::active_singleton_id_;

namespace {

constexpr const char *CINEMATOGRAPHY_QUERY_SERVICE_ID = "ideam.cinematography.query";
constexpr const char *AUDIO_MESH_OCCLUSION_SERVICE_ID = "ideam.audio.mesh_occlusion";

template <typename T_Node>
void gather_audio_nodes(godot::Node *p_root, std::vector<T_Node *> &r_out) {
    if (!p_root) {
        return;
    }
    if (auto *casted = godot::Object::cast_to<T_Node>(p_root)) {
        r_out.push_back(casted);
    }
    const int count = p_root->get_child_count();
    for (int i = 0; i < count; ++i) {
        gather_audio_nodes(p_root->get_child(i), r_out);
    }
}

bool contains_audio_id(const std::vector<godot::ObjectID> &p_vec, godot::ObjectID p_id) noexcept {
    return std::find(p_vec.begin(), p_vec.end(), p_id) != p_vec.end();
}

void erase_audio_id(std::vector<godot::ObjectID> &r_vec, godot::ObjectID p_id) noexcept {
    r_vec.erase(std::remove(r_vec.begin(), r_vec.end(), p_id), r_vec.end());
}

} // namespace

DataOrientedAudio::~DataOrientedAudio() {
    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
}

DataOrientedAudio *DataOrientedAudio::get_active_coordinator() noexcept {
    if (!active_singleton_id_.is_valid()) {
        return nullptr;
    }
    return godot::Object::cast_to<DataOrientedAudio>(godot::ObjectDB::get_instance(active_singleton_id_));
}

godot::PackedFloat32Array DataOrientedAudio::sample_audio_server_fft_peaks(
    const godot::StringName &p_bus_name,
    int32_t p_band_count,
    float p_min_hz,
    float p_max_hz,
    int32_t p_effect_index
) {
    const int32_t bands = std::clamp<int32_t>(p_band_count, 1, 512);
    godot::PackedFloat32Array out;
    out.resize(bands);
    float *w = out.ptrw();
    std::fill(w, w + bands, 0.0f);

    godot::AudioServer *as = godot::AudioServer::get_singleton();
    if (!as) {
        return out;
    }

    int32_t bus_idx = as->get_bus_index(p_bus_name);
    if (bus_idx < 0 || bus_idx >= as->get_bus_count()) {
        bus_idx = 0;
    }
    if (bus_idx >= as->get_bus_count()) {
        return out;
    }

    godot::AudioEffectSpectrumAnalyzerInstance *spec = nullptr;
    const int32_t fx_count = as->get_bus_effect_count(bus_idx);
    if (p_effect_index >= 0 && p_effect_index < fx_count) {
        godot::Ref<godot::AudioEffectInstance> inst = as->get_bus_effect_instance(bus_idx, p_effect_index);
        spec = godot::Object::cast_to<godot::AudioEffectSpectrumAnalyzerInstance>(inst.ptr());
    } else {
        for (int32_t e = 0; e < fx_count; ++e) {
            godot::Ref<godot::AudioEffectInstance> inst = as->get_bus_effect_instance(bus_idx, e);
            if (auto *cand = godot::Object::cast_to<godot::AudioEffectSpectrumAnalyzerInstance>(inst.ptr())) {
                spec = cand;
                break;
            }
        }
    }

    if (spec) {
        for (int32_t b = 0; b < bands; ++b) {
            const float f0 = core::audio_band_edge_hz(static_cast<uint32_t>(b), static_cast<uint32_t>(bands), p_min_hz, p_max_hz, true);
            const float f1 = core::audio_band_edge_hz(static_cast<uint32_t>(b + 1), static_cast<uint32_t>(bands), p_min_hz, p_max_hz, true);
            const godot::Vector2 mag = spec->get_magnitude_for_frequency_range(
                f0, f1, godot::AudioEffectSpectrumAnalyzerInstance::MAGNITUDE_MAX
            );
            w[b] = std::max(mag.x, mag.y);
        }
    } else {
        const float peak_db = 0.5f * (
            as->get_bus_peak_volume_left_db(bus_idx, 0) +
            as->get_bus_peak_volume_right_db(bus_idx, 0)
        );
        const float lin = core::audio_db_to_linear(peak_db);
        std::fill(w, w + bands, lin);
    }
    return out;
}

void DataOrientedAudio::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &DataOrientedAudio::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &DataOrientedAudio::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_listener_node_path", "path"), &DataOrientedAudio::set_listener_node_path);
    ClassDB::bind_method(D_METHOD("get_listener_node_path"), &DataOrientedAudio::get_listener_node_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "listener_node_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "Node3D"),
        "set_listener_node_path",
        "get_listener_node_path"
    );

    ClassDB::bind_method(D_METHOD("set_speed_of_sound", "speed"), &DataOrientedAudio::set_speed_of_sound);
    ClassDB::bind_method(D_METHOD("get_speed_of_sound"), &DataOrientedAudio::get_speed_of_sound);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed_of_sound", PROPERTY_HINT_RANGE, "50.0,1500.0,1.0"), "set_speed_of_sound", "get_speed_of_sound");

    ClassDB::bind_method(D_METHOD("set_doppler_scale", "scale"), &DataOrientedAudio::set_doppler_scale);
    ClassDB::bind_method(D_METHOD("get_doppler_scale"), &DataOrientedAudio::get_doppler_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "doppler_scale", PROPERTY_HINT_RANGE, "0.0,4.0,0.05"), "set_doppler_scale", "get_doppler_scale");

    ClassDB::bind_method(D_METHOD("set_occlusion_mode", "mode"), &DataOrientedAudio::set_occlusion_mode);
    ClassDB::bind_method(D_METHOD("get_occlusion_mode"), &DataOrientedAudio::get_occlusion_mode);
    ADD_PROPERTY(
        PropertyInfo(Variant::INT, "occlusion_mode", PROPERTY_HINT_ENUM, "Disabled,Mesh Raycast,Registry Hook"),
        "set_occlusion_mode",
        "get_occlusion_mode"
    );

    ClassDB::bind_method(D_METHOD("set_occlusion_transmission", "transmission"), &DataOrientedAudio::set_occlusion_transmission);
    ClassDB::bind_method(D_METHOD("get_occlusion_transmission"), &DataOrientedAudio::get_occlusion_transmission);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "occlusion_transmission", PROPERTY_HINT_RANGE, "0.05,1.0,0.01"), "set_occlusion_transmission", "get_occlusion_transmission");

    ClassDB::bind_method(D_METHOD("set_max_occlusion_hits", "max_hits"), &DataOrientedAudio::set_max_occlusion_hits);
    ClassDB::bind_method(D_METHOD("get_max_occlusion_hits"), &DataOrientedAudio::get_max_occlusion_hits);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_occlusion_hits", PROPERTY_HINT_RANGE, "1,32,1"), "set_max_occlusion_hits", "get_max_occlusion_hits");

    ClassDB::bind_method(D_METHOD("set_enable_spectrum_capture", "enable"), &DataOrientedAudio::set_enable_spectrum_capture);
    ClassDB::bind_method(D_METHOD("get_enable_spectrum_capture"), &DataOrientedAudio::get_enable_spectrum_capture);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_spectrum_capture"), "set_enable_spectrum_capture", "get_enable_spectrum_capture");

    ClassDB::bind_method(D_METHOD("set_spectrum_bus", "bus"), &DataOrientedAudio::set_spectrum_bus);
    ClassDB::bind_method(D_METHOD("get_spectrum_bus"), &DataOrientedAudio::get_spectrum_bus);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "spectrum_bus"), "set_spectrum_bus", "get_spectrum_bus");

    ClassDB::bind_method(D_METHOD("set_spectrum_effect_index", "index"), &DataOrientedAudio::set_spectrum_effect_index);
    ClassDB::bind_method(D_METHOD("get_spectrum_effect_index"), &DataOrientedAudio::get_spectrum_effect_index);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "spectrum_effect_index", PROPERTY_HINT_RANGE, "-1,16,1"), "set_spectrum_effect_index", "get_spectrum_effect_index");

    ClassDB::bind_method(D_METHOD("set_spectrum_band_count", "band_count"), &DataOrientedAudio::set_spectrum_band_count);
    ClassDB::bind_method(D_METHOD("get_spectrum_band_count"), &DataOrientedAudio::get_spectrum_band_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "spectrum_band_count", PROPERTY_HINT_RANGE, "1,256,1"), "set_spectrum_band_count", "get_spectrum_band_count");

    ClassDB::bind_method(D_METHOD("set_spectrum_min_hz", "min_hz"), &DataOrientedAudio::set_spectrum_min_hz);
    ClassDB::bind_method(D_METHOD("get_spectrum_min_hz"), &DataOrientedAudio::get_spectrum_min_hz);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spectrum_min_hz", PROPERTY_HINT_RANGE, "1.0,2000.0,1.0"), "set_spectrum_min_hz", "get_spectrum_min_hz");

    ClassDB::bind_method(D_METHOD("set_spectrum_max_hz", "max_hz"), &DataOrientedAudio::set_spectrum_max_hz);
    ClassDB::bind_method(D_METHOD("get_spectrum_max_hz"), &DataOrientedAudio::get_spectrum_max_hz);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spectrum_max_hz", PROPERTY_HINT_RANGE, "100.0,22050.0,10.0"), "set_spectrum_max_hz", "get_spectrum_max_hz");

    ClassDB::bind_method(D_METHOD("set_onset_peak_threshold", "threshold"), &DataOrientedAudio::set_onset_peak_threshold);
    ClassDB::bind_method(D_METHOD("get_onset_peak_threshold"), &DataOrientedAudio::get_onset_peak_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "onset_peak_threshold", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_onset_peak_threshold", "get_onset_peak_threshold");

    ClassDB::bind_method(D_METHOD("set_onset_flux_threshold", "threshold"), &DataOrientedAudio::set_onset_flux_threshold);
    ClassDB::bind_method(D_METHOD("get_onset_flux_threshold"), &DataOrientedAudio::get_onset_flux_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "onset_flux_threshold", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_onset_flux_threshold", "get_onset_flux_threshold");

    ClassDB::bind_method(D_METHOD("register_stream_manager", "manager"), &DataOrientedAudio::register_stream_manager);
    ClassDB::bind_method(D_METHOD("unregister_stream_manager", "manager"), &DataOrientedAudio::unregister_stream_manager);
    ClassDB::bind_method(D_METHOD("register_spatial_emitter", "emitter"), &DataOrientedAudio::register_spatial_emitter);
    ClassDB::bind_method(D_METHOD("unregister_spatial_emitter", "emitter"), &DataOrientedAudio::unregister_spatial_emitter);
    ClassDB::bind_method(D_METHOD("register_occluder_mesh", "occluder"), &DataOrientedAudio::register_occluder_mesh);
    ClassDB::bind_method(D_METHOD("unregister_occluder_mesh", "occluder"), &DataOrientedAudio::unregister_occluder_mesh);

    ClassDB::bind_method(D_METHOD("step_batch", "delta"), &DataOrientedAudio::step_batch);
    ClassDB::bind_method(D_METHOD("capture_spectrum_bands"), &DataOrientedAudio::capture_spectrum_bands);
    ClassDB::bind_method(
        D_METHOD("query_fft_peaks", "bus_name", "band_count"),
        &DataOrientedAudio::query_fft_peaks,
        DEFVAL(StringName("Master")),
        DEFVAL(4)
    );
    ClassDB::bind_method(
        D_METHOD("handle_cymatics_playlist_activated", "playlist_id", "track", "crossfade_sec", "zone_priority"),
        &DataOrientedAudio::handle_cymatics_playlist_activated,
        DEFVAL(1.5f),
        DEFVAL(0)
    );
    ClassDB::bind_method(
        D_METHOD("evaluate_mesh_occlusion_segment", "listener", "emitter", "transmission_per_hit", "max_hits"),
        &DataOrientedAudio::evaluate_mesh_occlusion_segment,
        DEFVAL(-1.0f),
        DEFVAL(-1)
    );
    ClassDB::bind_method(
        D_METHOD("evaluate_mesh_occlusion_batch", "listener", "emitters"),
        &DataOrientedAudio::evaluate_mesh_occlusion_batch
    );
    ClassDB::bind_method(D_METHOD("get_spectrum_bands"), &DataOrientedAudio::get_spectrum_bands);
    ClassDB::bind_method(D_METHOD("get_onset_flags"), &DataOrientedAudio::get_onset_flags);
    ClassDB::bind_method(D_METHOD("get_telemetry"), &DataOrientedAudio::get_telemetry);

    ADD_SIGNAL(MethodInfo(
        "onset_transient_detected",
        PropertyInfo(Variant::INT, "band_index"),
        PropertyInfo(Variant::FLOAT, "magnitude"),
        PropertyInfo(Variant::FLOAT, "flux")
    ));
    ADD_SIGNAL(MethodInfo(
        "cymatics_playlist_received",
        PropertyInfo(Variant::STRING_NAME, "playlist_id"),
        PropertyInfo(Variant::OBJECT, "track", PROPERTY_HINT_RESOURCE_TYPE, "AudioStream"),
        PropertyInfo(Variant::FLOAT, "crossfade_seconds"),
        PropertyInfo(Variant::INT, "zone_priority")
    ));

    BIND_ENUM_CONSTANT(OCCLUSION_DISABLED);
    BIND_ENUM_CONSTANT(OCCLUSION_MESH_RAYCAST);
    BIND_ENUM_CONSTANT(OCCLUSION_REGISTRY_HOOK);
}

void DataOrientedAudio::_enter_tree() {
    if (!godot::Engine::get_singleton()->is_editor_hint() || !active_singleton_id_.is_valid()) {
        active_singleton_id_ = godot::ObjectID(get_instance_id());
    }
    has_prev_listener_pos_ = false;
    set_process(auto_process_ && !godot::Engine::get_singleton()->is_editor_hint());
}

void DataOrientedAudio::_exit_tree() {
    if (active_singleton_id_ == godot::ObjectID(get_instance_id())) {
        active_singleton_id_ = godot::ObjectID();
    }
    registered_manager_ids_.clear();
    registered_emitter_ids_.clear();
    registered_occluder_ids_.clear();
    dod_.clear();
}

void DataOrientedAudio::_ready() {
    is_ready_ = true;
    if (godot::Node *parent = get_parent()) {
        std::vector<AudioStreamManager *> managers;
        gather_audio_nodes(parent, managers);
        for (AudioStreamManager *m : managers) {
            register_stream_manager(m);
        }

        std::vector<SpatialAudioEmitter3D *> emitters;
        gather_audio_nodes(parent, emitters);
        for (SpatialAudioEmitter3D *e : emitters) {
            register_spatial_emitter(e);
        }

        std::vector<AudioOccluderMesh3D *> occs;
        gather_audio_nodes(parent, occs);
        for (AudioOccluderMesh3D *o : occs) {
            register_occluder_mesh(o);
        }
    }
}

void DataOrientedAudio::_process(double p_delta) {
    if (!auto_process_ || godot::Engine::get_singleton()->is_editor_hint()) {
        return;
    }
    (void)step_batch(static_cast<float>(p_delta));
}

void DataOrientedAudio::_prune_stale_ids() {
    auto prune = [](std::vector<godot::ObjectID> &r_vec) {
        r_vec.erase(
            std::remove_if(
                r_vec.begin(),
                r_vec.end(),
                [](const godot::ObjectID &p_id) { return godot::ObjectDB::get_instance(p_id) == nullptr; }
            ),
            r_vec.end()
        );
    };
    prune(registered_manager_ids_);
    prune(registered_emitter_ids_);
    prune(registered_occluder_ids_);
}

void DataOrientedAudio::_resolve_listener_pose(
    godot::Vector3 &r_pos,
    godot::Vector3 &r_right,
    godot::Vector3 &r_forward
) const {
    r_pos     = godot::Vector3();
    r_right   = godot::Vector3(1.0f, 0.0f, 0.0f);
    r_forward = godot::Vector3(0.0f, 0.0f, -1.0f);

    if (!listener_node_path_.is_empty() && is_inside_tree()) {
        if (auto *n3 = godot::Object::cast_to<godot::Node3D>(get_node_or_null(listener_node_path_))) {
            const godot::Transform3D xf = n3->get_global_transform();
            r_pos     = xf.origin;
            r_right   = xf.basis.get_column(0).normalized();
            r_forward = (-xf.basis.get_column(2)).normalized();
            return;
        }
    }

    if (const ToolServiceHook *cine = ToolRegistry::get_singleton().find_service(
            godot::StringName(CINEMATOGRAPHY_QUERY_SERVICE_ID))) {
        if (cine->invoke) {
            const godot::Variant pose = cine->invoke(godot::StringName("get_active_pose"), godot::Dictionary());
            if (pose.get_type() == godot::Variant::TRANSFORM3D) {
                const godot::Transform3D xf = pose;
                r_pos     = xf.origin;
                r_right   = xf.basis.get_column(0).normalized();
                r_forward = (-xf.basis.get_column(2)).normalized();
                return;
            }
        }
    }

    if (is_inside_tree()) {
        if (godot::Viewport *vp = get_viewport()) {
            if (godot::Camera3D *cam = vp->get_camera_3d()) {
                const godot::Transform3D xf = cam->get_global_transform();
                r_pos     = xf.origin;
                r_right   = xf.basis.get_column(0).normalized();
                r_forward = (-xf.basis.get_column(2)).normalized();
            }
        }
    }
}

void DataOrientedAudio::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
    if (is_inside_tree()) {
        set_process(auto_process_ && !godot::Engine::get_singleton()->is_editor_hint());
    }
}

void DataOrientedAudio::set_listener_node_path(const godot::NodePath &p_path) {
    listener_node_path_ = p_path;
}

void DataOrientedAudio::set_speed_of_sound(float p_speed) {
    speed_of_sound_ = std::max(50.0f, p_speed);
}

void DataOrientedAudio::set_doppler_scale(float p_scale) {
    doppler_scale_ = std::max(0.0f, p_scale);
}

void DataOrientedAudio::set_occlusion_mode(int32_t p_mode) {
    occlusion_mode_ = std::clamp<int32_t>(p_mode, OCCLUSION_DISABLED, OCCLUSION_REGISTRY_HOOK);
}

void DataOrientedAudio::set_occlusion_transmission(float p_tx) {
    occlusion_transmission_ = std::clamp(p_tx, 0.05f, 1.0f);
}

void DataOrientedAudio::set_max_occlusion_hits(int32_t p_hits) {
    max_occlusion_hits_ = std::clamp<int32_t>(p_hits, 1, 32);
}

void DataOrientedAudio::set_enable_spectrum_capture(bool p_enable) {
    enable_spectrum_capture_ = p_enable;
}

void DataOrientedAudio::set_spectrum_bus(const godot::StringName &p_bus) {
    spectrum_bus_ = p_bus;
}

void DataOrientedAudio::set_spectrum_effect_index(int32_t p_idx) {
    spectrum_effect_index_ = std::max<int32_t>(-1, p_idx);
}

void DataOrientedAudio::set_spectrum_band_count(int32_t p_count) {
    spectrum_band_count_ = std::clamp<int32_t>(p_count, 1, 256);
}

void DataOrientedAudio::set_spectrum_min_hz(float p_hz) {
    spectrum_min_hz_ = std::max(1.0f, p_hz);
}

void DataOrientedAudio::set_spectrum_max_hz(float p_hz) {
    spectrum_max_hz_ = std::max(spectrum_min_hz_ + 1.0f, p_hz);
}

void DataOrientedAudio::set_onset_peak_threshold(float p_thresh) {
    onset_peak_threshold_ = std::clamp(p_thresh, 0.0f, 1.0f);
}

void DataOrientedAudio::set_onset_flux_threshold(float p_thresh) {
    onset_flux_threshold_ = std::clamp(p_thresh, 0.0f, 1.0f);
}

bool DataOrientedAudio::register_stream_manager(AudioStreamManager *p_mgr) {
    if (!p_mgr) return false;
    const godot::ObjectID id(p_mgr->get_instance_id());
    if (contains_audio_id(registered_manager_ids_, id)) return false;
    registered_manager_ids_.push_back(id);
    p_mgr->set_auto_process_fades(false);
    return true;
}

void DataOrientedAudio::unregister_stream_manager(AudioStreamManager *p_mgr) {
    if (!p_mgr) return;
    erase_audio_id(registered_manager_ids_, godot::ObjectID(p_mgr->get_instance_id()));
}

bool DataOrientedAudio::register_spatial_emitter(SpatialAudioEmitter3D *p_emitter) {
    if (!p_emitter) return false;
    const godot::ObjectID id(p_emitter->get_instance_id());
    if (contains_audio_id(registered_emitter_ids_, id)) return false;
    registered_emitter_ids_.push_back(id);
    return true;
}

void DataOrientedAudio::unregister_spatial_emitter(SpatialAudioEmitter3D *p_emitter) {
    if (!p_emitter) return;
    erase_audio_id(registered_emitter_ids_, godot::ObjectID(p_emitter->get_instance_id()));
}

bool DataOrientedAudio::register_occluder_mesh(AudioOccluderMesh3D *p_occ) {
    if (!p_occ) return false;
    const godot::ObjectID id(p_occ->get_instance_id());
    if (contains_audio_id(registered_occluder_ids_, id)) return false;
    registered_occluder_ids_.push_back(id);
    return true;
}

void DataOrientedAudio::unregister_occluder_mesh(AudioOccluderMesh3D *p_occ) {
    if (!p_occ) return;
    const uint64_t raw_id = static_cast<uint64_t>(p_occ->get_instance_id());
    erase_audio_id(registered_occluder_ids_, godot::ObjectID(raw_id));
    dod_.remove_occluder_mesh(raw_id);
}

int32_t DataOrientedAudio::step_batch(float p_delta) {
    _prune_stale_ids();
    const float dt = std::max(0.0f, p_delta);

    // 1. Update listener pose & velocity
    godot::Vector3 l_pos;
    godot::Vector3 l_right;
    godot::Vector3 l_fwd;
    _resolve_listener_pose(l_pos, l_right, l_fwd);

    godot::Vector3 l_vel;
    if (has_prev_listener_pos_ && dt > 1e-5f) {
        l_vel = (l_pos - prev_listener_pos_) / dt;
    }
    prev_listener_pos_     = l_pos;
    has_prev_listener_pos_ = true;

    core::AudioListenerStatePOD listener{};
    listener.position[0]    = static_cast<float>(l_pos.x);
    listener.position[1]    = static_cast<float>(l_pos.y);
    listener.position[2]    = static_cast<float>(l_pos.z);
    listener.velocity[0]    = static_cast<float>(l_vel.x);
    listener.velocity[1]    = static_cast<float>(l_vel.y);
    listener.velocity[2]    = static_cast<float>(l_vel.z);
    listener.right[0]       = static_cast<float>(l_right.x);
    listener.right[1]       = static_cast<float>(l_right.y);
    listener.right[2]       = static_cast<float>(l_right.z);
    listener.forward[0]     = static_cast<float>(l_fwd.x);
    listener.forward[1]     = static_cast<float>(l_fwd.y);
    listener.forward[2]     = static_cast<float>(l_fwd.z);
    listener.speed_of_sound = speed_of_sound_;
    listener.doppler_scale  = doppler_scale_;
    dod_.set_listener(listener);

    // 2. Step pooled AudioStreamManager fades & collect voice counts
    uint32_t total_1d      = 0u;
    uint32_t total_2d      = 0u;
    uint32_t total_3d      = 0u;
    uint32_t total_fades   = 0u;
    uint32_t total_complex = 0u;

    for (const godot::ObjectID &id : registered_manager_ids_) {
        if (auto *mgr = godot::Object::cast_to<AudioStreamManager>(godot::ObjectDB::get_instance(id))) {
            total_fades += static_cast<uint32_t>(mgr->step_fades(dt));
            const godot::Dictionary counts = mgr->get_active_player_counts();
            total_1d      += static_cast<uint32_t>(counts.get("playing_stream", 0));
            total_2d      += static_cast<uint32_t>(counts.get("playing_stream_2d", 0));
            total_3d      += static_cast<uint32_t>(counts.get("playing_stream_3d", 0));
            total_complex += mgr->get_active_complex_count();
        }
    }

    // 3. Stage spatial emitters + evaluate occlusion + evaluate batch
    std::vector<SpatialAudioEmitter3D *> staged_emitters;
    auto &inputs = dod_.emitter_inputs_mut();
    inputs.clear();
    staged_emitters.reserve(registered_emitter_ids_.size());
    inputs.reserve(registered_emitter_ids_.size());

    for (const godot::ObjectID &id : registered_emitter_ids_) {
        if (auto *em = godot::Object::cast_to<SpatialAudioEmitter3D>(godot::ObjectDB::get_instance(id))) {
            staged_emitters.push_back(em);
            inputs.push_back(em->build_emitter_state(dt));
        }
    }

    std::vector<uint32_t> occ_hits(inputs.size(), 0u);
    if (!inputs.empty() && occlusion_mode_ != OCCLUSION_DISABLED) {
        if (occlusion_mode_ == OCCLUSION_REGISTRY_HOOK) {
            if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
                    godot::StringName(AUDIO_MESH_OCCLUSION_SERVICE_ID))) {
                if (hook->invoke) {
                    godot::PackedVector3Array positions;
                    positions.resize(static_cast<int64_t>(inputs.size()));
                    godot::Vector3 *pw = positions.ptrw();
                    for (size_t i = 0; i < inputs.size(); ++i) {
                        pw[i] = godot::Vector3(inputs[i].position[0], inputs[i].position[1], inputs[i].position[2]);
                    }
                    godot::Dictionary args;
                    args["listener"]             = l_pos;
                    args["emitters"]             = positions;
                    args["transmission_per_hit"] = occlusion_transmission_;
                    args["max_hits"]             = max_occlusion_hits_;
                    const godot::Variant res = hook->invoke(godot::StringName("evaluate_batch"), args);
                    if (res.get_type() == godot::Variant::PACKED_FLOAT32_ARRAY) {
                        const godot::PackedFloat32Array txs = res;
                        const size_t n = std::min<size_t>(inputs.size(), static_cast<size_t>(txs.size()));
                        for (size_t i = 0; i < n; ++i) {
                            const float tx = std::clamp(txs[static_cast<int64_t>(i)], 0.01f, 1.0f);
                            inputs[i].occlusion_transmission = tx;
                            inputs[i].occlusion_lpf_hz       = std::clamp(800.0f + 19200.0f * tx, 600.0f, 20000.0f);
                            if (tx < 0.999f) {
                                occ_hits[i] = 1u;
                            }
                        }
                    }
                }
            }
        } else if (dod_.get_occluder_count() > 0u) {
            for (size_t i = 0; i < inputs.size(); ++i) {
                if ((inputs[i].flags & core::audio_emitter_flags::OCCLUSION_ENABLED) == 0u) {
                    continue;
                }
                dod_.evaluate_occlusion_segment(
                    listener.position,
                    inputs[i].position,
                    occlusion_transmission_,
                    static_cast<uint32_t>(max_occlusion_hits_),
                    occ_hits[i],
                    inputs[i].occlusion_transmission,
                    inputs[i].occlusion_lpf_hz
                );
            }
        }
    }

    dod_.evaluate_spatial_batch();
    const auto &outputs = dod_.emitter_outputs();
    for (size_t i = 0; i < staged_emitters.size() && i < outputs.size(); ++i) {
        core::AudioSpatialEvalPOD eval = outputs[i];
        eval.occluded_hits = occ_hits[i];
        staged_emitters[i]->apply_spatial_eval(eval);
    }

    // 4. Spectrum & onset capture
    if (enable_spectrum_capture_) {
        (void)capture_spectrum_bands();
    }

    auto &tel = dod_.telemetry_mut();
    tel.active_stream_players      = total_1d;
    tel.active_stream_players_2d   = total_2d;
    tel.active_stream_players_3d   = total_3d;
    tel.active_fade_tracks         = total_fades;
    tel.active_complex_playbacks   = total_complex;
    tel.spatial_emitters_evaluated = static_cast<uint32_t>(staged_emitters.size());
    tel.occluder_mesh_count        = dod_.get_occluder_count();
    tel.occluder_triangle_count    = dod_.get_total_occluder_triangles();

    return static_cast<int32_t>(staged_emitters.size() + total_fades);
}

godot::PackedFloat32Array DataOrientedAudio::capture_spectrum_bands() {
    core::AudioSpectrumConfigPOD cfg = dod_.get_spectrum_config();
    cfg.min_frequency_hz     = spectrum_min_hz_;
    cfg.max_frequency_hz     = spectrum_max_hz_;
    cfg.num_bands            = static_cast<uint32_t>(spectrum_band_count_);
    cfg.peak_threshold       = onset_peak_threshold_;
    cfg.onset_flux_threshold = onset_flux_threshold_;
    dod_.set_spectrum_config(cfg);

    const godot::PackedFloat32Array raw = sample_audio_server_fft_peaks(
        spectrum_bus_, spectrum_band_count_, spectrum_min_hz_, spectrum_max_hz_, spectrum_effect_index_
    );
    const uint32_t onsets = dod_.update_spectrum_and_onsets(raw.ptr(), static_cast<size_t>(raw.size()));

    auto &tel = dod_.telemetry_mut();
    tel.spectrum_bands_captured   = static_cast<uint32_t>(raw.size());
    tel.onset_transients_detected = onsets;

    if (onsets > 0u) {
        const auto &bands  = dod_.spectrum_bands();
        const auto &envs   = dod_.spectrum_envelopes();
        const auto &flags  = dod_.spectrum_onsets();
        for (size_t i = 0; i < flags.size(); ++i) {
            if (flags[i] != 0u) {
                const float mag  = bands[i];
                const float flux = (i < envs.size()) ? (mag - envs[i]) : mag;
                emit_signal("onset_transient_detected", static_cast<int32_t>(i), mag, flux);
            }
        }
    }

    return get_spectrum_bands();
}

godot::PackedFloat32Array DataOrientedAudio::query_fft_peaks(
    const godot::StringName &p_bus_name,
    int32_t p_band_count
) {
    dod_.telemetry_mut().cymatics_bridge_queries++;
    return sample_audio_server_fft_peaks(
        p_bus_name, p_band_count, spectrum_min_hz_, spectrum_max_hz_, spectrum_effect_index_
    );
}

bool DataOrientedAudio::handle_cymatics_playlist_activated(
    const godot::StringName &p_playlist_id,
    const godot::Ref<godot::AudioStream> &p_track,
    float p_crossfade_sec,
    int32_t p_zone_priority
) {
    dod_.telemetry_mut().cymatics_playlist_events++;
    emit_signal("cymatics_playlist_received", p_playlist_id, p_track, p_crossfade_sec, p_zone_priority);

    bool handled = false;
    for (const godot::ObjectID &id : registered_manager_ids_) {
        if (auto *mgr = godot::Object::cast_to<AudioStreamManager>(godot::ObjectDB::get_instance(id))) {
            const int32_t pid = mgr->crossfade_music_track(p_playlist_id, p_track, p_crossfade_sec, p_zone_priority);
            if (pid >= 0 || p_track.is_null()) {
                handled = true;
            }
        }
    }
    return handled;
}

godot::Dictionary DataOrientedAudio::evaluate_mesh_occlusion_segment(
    const godot::Vector3 &p_listener,
    const godot::Vector3 &p_emitter,
    float p_transmission_per_hit,
    int32_t p_max_hits
) const {
    const float l[3] = {static_cast<float>(p_listener.x), static_cast<float>(p_listener.y), static_cast<float>(p_listener.z)};
    const float e[3] = {static_cast<float>(p_emitter.x), static_cast<float>(p_emitter.y), static_cast<float>(p_emitter.z)};
    const float tx_override = (p_transmission_per_hit > 0.0f) ? p_transmission_per_hit : occlusion_transmission_;
    const uint32_t hit_cap  = (p_max_hits > 0) ? static_cast<uint32_t>(p_max_hits) : static_cast<uint32_t>(max_occlusion_hits_);

    uint32_t hits = 0u;
    float tx      = 1.0f;
    float lpf_hz  = 20000.0f;
    dod_.evaluate_occlusion_segment(l, e, tx_override, hit_cap, hits, tx, lpf_hz);

    godot::Dictionary d;
    d["hit_count"]    = hits;
    d["transmission"] = tx;
    d["lpf_hz"]       = lpf_hz;
    return d;
}

godot::PackedFloat32Array DataOrientedAudio::evaluate_mesh_occlusion_batch(
    const godot::Vector3 &p_listener,
    const godot::PackedVector3Array &p_emitters
) const {
    godot::PackedFloat32Array out;
    const int64_t n = p_emitters.size();
    out.resize(n);
    if (n <= 0) {
        return out;
    }

    const float l[3] = {static_cast<float>(p_listener.x), static_cast<float>(p_listener.y), static_cast<float>(p_listener.z)};
    std::vector<float> pos_xyz3(static_cast<size_t>(n) * 3u);
    for (int64_t i = 0; i < n; ++i) {
        const godot::Vector3 &v = p_emitters[i];
        pos_xyz3[static_cast<size_t>(i) * 3u + 0u] = static_cast<float>(v.x);
        pos_xyz3[static_cast<size_t>(i) * 3u + 1u] = static_cast<float>(v.y);
        pos_xyz3[static_cast<size_t>(i) * 3u + 2u] = static_cast<float>(v.z);
    }

    dod_.evaluate_occlusion_batch(
        l,
        pos_xyz3.data(),
        static_cast<size_t>(n),
        occlusion_transmission_,
        static_cast<uint32_t>(max_occlusion_hits_),
        nullptr,
        out.ptrw(),
        nullptr
    );
    return out;
}

godot::PackedFloat32Array DataOrientedAudio::get_spectrum_bands() const {
    const auto &bands = dod_.spectrum_bands();
    godot::PackedFloat32Array out;
    out.resize(static_cast<int64_t>(bands.size()));
    if (!bands.empty()) {
        std::copy(bands.begin(), bands.end(), out.ptrw());
    }
    return out;
}

godot::PackedByteArray DataOrientedAudio::get_onset_flags() const {
    const auto &flags = dod_.spectrum_onsets();
    godot::PackedByteArray out;
    out.resize(static_cast<int64_t>(flags.size()));
    if (!flags.empty()) {
        std::copy(flags.begin(), flags.end(), out.ptrw());
    }
    return out;
}

godot::Dictionary DataOrientedAudio::get_telemetry() {
    _prune_stale_ids();
    const auto &t = dod_.get_telemetry();
    godot::Dictionary d;
    d["registered_managers"]        = static_cast<uint32_t>(registered_manager_ids_.size());
    d["registered_emitters"]        = static_cast<uint32_t>(registered_emitter_ids_.size());
    d["registered_occluders"]       = static_cast<uint32_t>(registered_occluder_ids_.size());
    d["active_stream_players"]      = t.active_stream_players;
    d["active_stream_players_2d"]   = t.active_stream_players_2d;
    d["active_stream_players_3d"]   = t.active_stream_players_3d;
    d["active_fade_tracks"]         = t.active_fade_tracks;
    d["active_complex_playbacks"]   = t.active_complex_playbacks;
    d["spatial_emitters_evaluated"] = t.spatial_emitters_evaluated;
    d["occluder_mesh_count"]        = t.occluder_mesh_count;
    d["occluder_triangle_count"]    = t.occluder_triangle_count;
    d["spectrum_bands_captured"]    = t.spectrum_bands_captured;
    d["onset_transients_detected"]  = t.onset_transients_detected;
    d["cymatics_bridge_queries"]    = t.cymatics_bridge_queries;
    d["cymatics_playlist_events"]   = t.cymatics_playlist_events;
    return d;
}

} // namespace ideam::godot_ext
