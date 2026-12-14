#ifdef TOOLS_ENABLED

#include "godot/audio/editor/audio_inspector.h"

#include "godot/audio/audio_occluder_mesh_3d.h"
#include "godot/audio/audio_stream_manager.h"
#include "godot/audio/data_oriented_audio.h"
#include "godot/audio/spatial_audio_emitter_3d.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_ui_helpers.h"

#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/audio_stream_player2d.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void AudioInspector::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("_on_stop_all_players_pressed"), &AudioInspector::_on_stop_all_players_pressed);
    ClassDB::bind_method(D_METHOD("_on_play_emitter_pressed"), &AudioInspector::_on_play_emitter_pressed);
    ClassDB::bind_method(D_METHOD("_on_stop_emitter_pressed"), &AudioInspector::_on_stop_emitter_pressed);
    ClassDB::bind_method(D_METHOD("_on_rebuild_occluder_pressed"), &AudioInspector::_on_rebuild_occluder_pressed);
    ClassDB::bind_method(D_METHOD("_on_capture_spectrum_pressed"), &AudioInspector::_on_capture_spectrum_pressed);
    ClassDB::bind_method(D_METHOD("_on_step_coordinator_pressed"), &AudioInspector::_on_step_coordinator_pressed);
    ClassDB::bind_method(D_METHOD("_on_help_pressed"), &AudioInspector::_on_help_pressed);
}

godot::EditorUndoRedoManager *AudioInspector::get_undo_redo() const {
    if (const ToolServiceHook *hook = ToolRegistry::get_singleton().find_service(
            godot::StringName(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID))) {
        return static_cast<godot::EditorUndoRedoManager *>(hook->service_ptr);
    }
    return IdeamEditorInspectorPlugin::get_undo_redo();
}

bool AudioInspector::_can_handle(godot::Object *p_object) const {
    if (!p_object) {
        return false;
    }
    return godot::Object::cast_to<AudioStreamManager>(p_object) != nullptr ||
           godot::Object::cast_to<SpatialAudioEmitter3D>(p_object) != nullptr ||
           godot::Object::cast_to<AudioOccluderMesh3D>(p_object) != nullptr ||
           godot::Object::cast_to<DataOrientedAudio>(p_object) != nullptr ||
           godot::Object::cast_to<godot::AudioStreamPlayer>(p_object) != nullptr ||
           godot::Object::cast_to<godot::AudioStreamPlayer2D>(p_object) != nullptr ||
           godot::Object::cast_to<godot::AudioStreamPlayer3D>(p_object) != nullptr;
}

void AudioInspector::_parse_begin(godot::Object *p_object) {
    if (!p_object) {
        return;
    }

    IdeamEditorInspectorPlugin::_parse_begin(p_object);
    current_object_id_ = godot::ObjectID(p_object->get_instance_id());
    summary_label_id_  = godot::ObjectID();

    tool_ui::InspectorHeaderSpec spec;
    spec.title                = "IdeamAudio";
    spec.header_selector      = "audio.inspector.header";
    spec.help_tooltip         = "Open IdeamTutorials help for IdeamAudio";
    spec.help_button_selector = "audio.inspector.help";
    spec.on_help_pressed      = godot::Callable(this, "_on_help_pressed");
    tool_ui::add_inspector_header_bar(this, spec);

    godot::VBoxContainer *sec = tool_ui::create_inspector_section(nullptr, "", "audio.inspector.summary");
    auto *lbl = memnew(godot::Label);
    lbl->set_autowrap_mode(godot::TextServer::AUTOWRAP_WORD_SMART);

    if (auto *mgr = godot::Object::cast_to<AudioStreamManager>(p_object)) {
        const godot::Dictionary counts = mgr->get_active_player_counts();
        lbl->set_text(godot::vformat(
            "AudioStreamManager — Playlists: %d | Active 1D/2D/3D: %d/%d/%d | Fades: %d",
            mgr->get_audio_playlists().size(),
            static_cast<int32_t>(counts.get("playing_stream", 0)),
            static_cast<int32_t>(counts.get("playing_stream_2d", 0)),
            static_cast<int32_t>(counts.get("playing_stream_3d", 0)),
            static_cast<int32_t>(counts.get("active_fades", 0))
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this, "Stop All Pooled Players", "Stop all active pooled audio players",
            godot::Callable(this, "_on_stop_all_players_pressed"), "audio.inspector.stop_all"
        );
        return;
    }

    if (auto *em = godot::Object::cast_to<SpatialAudioEmitter3D>(p_object)) {
        const godot::Dictionary ev = em->get_last_eval();
        lbl->set_text(godot::vformat(
            "SpatialAudioEmitter3D — Playing: %s | Dist: %.2fm | Gain: %.1f dB | LPF: %.0f Hz",
            em->is_playing() ? "Yes" : "No",
            static_cast<float>(ev.get("distance", 0.0f)),
            static_cast<float>(ev.get("gain_db", 0.0f)),
            static_cast<float>(ev.get("lpf_hz", 20000.0f))
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this, "Play Emitter", "Preview spatial audio emitter",
            godot::Callable(this, "_on_play_emitter_pressed"), "audio.inspector.play_emitter"
        );
        tool_ui::add_inspector_action_button(
            this, "Stop Emitter", "Stop spatial audio emitter",
            godot::Callable(this, "_on_stop_emitter_pressed"), "audio.inspector.stop_emitter"
        );
        return;
    }

    if (auto *occ = godot::Object::cast_to<AudioOccluderMesh3D>(p_object)) {
        lbl->set_text(godot::vformat(
            "AudioOccluderMesh3D — Triangles: %d | Tx/Hit: %.2f | Enabled: %s",
            occ->get_triangle_count(),
            occ->get_transmission_per_hit(),
            occ->is_enabled() ? "Yes" : "No"
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this, "Rebuild Occluder Triangles", "Re-extract world-space acoustic occlusion mesh",
            godot::Callable(this, "_on_rebuild_occluder_pressed"), "audio.inspector.rebuild_occluder"
        );
        return;
    }

    if (auto *da = godot::Object::cast_to<DataOrientedAudio>(p_object)) {
        const godot::Dictionary tel = da->get_telemetry();
        lbl->set_text(godot::vformat(
            "DataOrientedAudio — Emitters: %d | Occluders: %d (%d tris) | Bands: %d",
            static_cast<int32_t>(tel.get("registered_emitters", 0)),
            static_cast<int32_t>(tel.get("occluder_mesh_count", 0)),
            static_cast<int32_t>(tel.get("occluder_triangle_count", 0)),
            static_cast<int32_t>(tel.get("spectrum_bands_captured", 0))
        ));
        sec->add_child(lbl);
        summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
        add_custom_control(sec);

        tool_ui::add_inspector_action_button(
            this, "Capture Spectrum Bands", "Sample AudioServer FFT bands and detect onsets",
            godot::Callable(this, "_on_capture_spectrum_pressed"), "audio.inspector.capture_spectrum"
        );
        tool_ui::add_inspector_action_button(
            this, "Step Audio Coordinator", "Run one DOD spatial + fade + spectrum batch step",
            godot::Callable(this, "_on_step_coordinator_pressed"), "audio.inspector.step"
        );
        return;
    }

    lbl->set_text("Godot AudioStreamPlayer — Use DataOrientedAudio or AudioStreamManager for DOD pooling, occlusion, and FFT hooks.");
    sec->add_child(lbl);
    summary_label_id_ = godot::ObjectID(lbl->get_instance_id());
    add_custom_control(sec);
}

void AudioInspector::_on_stop_all_players_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *mgr = godot::Object::cast_to<AudioStreamManager>(godot::ObjectDB::get_instance(current_object_id_))) {
        mgr->stop_all_players();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text("Stopped all pooled audio players.");
        }
    }
}

void AudioInspector::_on_play_emitter_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<SpatialAudioEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        em->play(0.0f);
    }
}

void AudioInspector::_on_stop_emitter_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *em = godot::Object::cast_to<SpatialAudioEmitter3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        em->stop();
    }
}

void AudioInspector::_on_rebuild_occluder_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *occ = godot::Object::cast_to<AudioOccluderMesh3D>(godot::ObjectDB::get_instance(current_object_id_))) {
        const int32_t tris = occ->rebuild_occluder_geometry();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("Rebuilt acoustic occluder (%d triangles).", tris));
        }
    }
}

void AudioInspector::_on_capture_spectrum_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *da = godot::Object::cast_to<DataOrientedAudio>(godot::ObjectDB::get_instance(current_object_id_))) {
        const godot::PackedFloat32Array bands = da->capture_spectrum_bands();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat("Captured %d spectrum bands.", static_cast<int32_t>(bands.size())));
        }
    }
}

void AudioInspector::_on_step_coordinator_pressed() {
    if (!current_object_id_.is_valid()) return;
    if (auto *da = godot::Object::cast_to<DataOrientedAudio>(godot::ObjectDB::get_instance(current_object_id_))) {
        const int32_t stepped = da->step_batch(0.016f);
        const godot::Dictionary tel = da->get_telemetry();
        if (auto *lbl = godot::Object::cast_to<godot::Label>(godot::ObjectDB::get_instance(summary_label_id_))) {
            lbl->set_text(godot::vformat(
                "Stepped (%d) — Emitters: %d | Fades: %d | Onsets: %d",
                stepped,
                static_cast<int32_t>(tel.get("spatial_emitters_evaluated", 0)),
                static_cast<int32_t>(tel.get("active_fade_tracks", 0)),
                static_cast<int32_t>(tel.get("onset_transients_detected", 0))
            ));
        }
    }
}

void AudioInspector::_on_help_pressed() {
    ToolRegistry::get_singleton().dispatch_help_request(
        godot::StringName("IdeamAudio"),
        "audio.inspector",
        godot::Dictionary()
    );
}

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
