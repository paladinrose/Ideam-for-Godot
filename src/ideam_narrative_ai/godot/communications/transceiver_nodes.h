#pragma once

/**
 * @file transceiver_nodes.h
 * @brief `CommunicationTransmitterNode`, `CommunicationReceiverNode`, `CommunicationSpeechBox2D`,
 *        and `CommunicationSpeechBubble3D` (`godot/communications/`).
 *
 * - `CommunicationTransmitterNode`: Encodes speaker propositions and prosody curves into
 *   `LexemePOD` -> `PhonemePOD` articulatory feature streams.
 * - `CommunicationReceiverNode`: Receives noise-degraded streams, decodes against
 *   `LanguageAssetResource` and `AgentMindResource` priors, flags `HONEST_MISREFERENCE`,
 *   and routes output to `CommunicationSpeechBox2D` / `CommunicationSpeechBubble3D`.
 * - `CommunicationSpeechBox2D` (`Control`): 2D presenter driven by soft-hooked
 *   `Spline1DResource` reveal curves, `Spline2DResource` prosody modulation, and
 *   `GameplayAccessibilityOption` closed-caption scaling.
 * - `CommunicationSpeechBubble3D` (`Label3D`): 3D speech-bubble presenter with real
 *   `visible_ratio` substring progression and soft-hooked spline/accessibility support.
 */

#include "export.h"

#include "godot/communications/discourse_resource.h"
#include "godot/games/gameplay/gameplay_accessibility_option.h"
#include "godot/linguistics/lexicon_resource.h"
#include "godot/minds/agent_mind_resource.h"
#include "godot/minds/information_matrix_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>

namespace ideam::godot_ext {

class CommunicationReceiverNode;
class CommunicationSpeechBox2D;
class CommunicationSpeechBubble3D;

/**
 * @brief SceneTree Node encoding speaker utterances, RPG elocution/projection skills,
 *        and `AgentMindResource` state into noisy-channel `SignalPacketPOD` transmissions.
 */
class IDEAM_NARRATIVE_AI_API CommunicationTransmitterNode : public godot::Node {
    GDCLASS(CommunicationTransmitterNode, godot::Node)

private:
    int   transmitter_id_      = 0;
    int   mind_agent_id_       = -1;
    int   active_lect_id_      = 0;
    float elocution_skill_     = 1.0f;  ///< RPG "Speak Clearly" skill multiplier
    float projection_power_db_ = 65.0f; ///< RPG "Project Voice" source dB
    godot::Vector3 world_position_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    godot::String speaker_display_name_ = "Speaker";

    godot::Ref<LanguageAssetResource> language_asset_;
    godot::Ref<AgentMindResource> speaker_mind_;
    godot::Ref<godot::Resource> default_prosody_spline_; ///< Soft hook to `Spline2DResource`

protected:
    static void _bind_methods();

public:
    CommunicationTransmitterNode() = default;
    ~CommunicationTransmitterNode() override = default;

    void set_transmitter_id(int p_id) { transmitter_id_ = p_id; }
    [[nodiscard]] int get_transmitter_id() const noexcept { return transmitter_id_; }

    void set_mind_agent_id(int p_id) { mind_agent_id_ = p_id; }
    [[nodiscard]] int get_mind_agent_id() const noexcept { return mind_agent_id_; }

    void set_active_lect_id(int p_id) { active_lect_id_ = std::max(0, p_id); }
    [[nodiscard]] int get_active_lect_id() const noexcept { return active_lect_id_; }

    void set_elocution_skill(float p_skill) { elocution_skill_ = std::max(0.05f, p_skill); }
    [[nodiscard]] float get_elocution_skill() const noexcept { return elocution_skill_; }

    void set_projection_power_db(float p_db) { projection_power_db_ = p_db; }
    [[nodiscard]] float get_projection_power_db() const noexcept { return projection_power_db_; }

    void set_world_position(const godot::Vector3 &p_pos) { world_position_ = p_pos; }
    [[nodiscard]] godot::Vector3 get_world_position() const noexcept { return world_position_; }

    void set_speaker_display_name(const godot::String &p_name) { speaker_display_name_ = p_name; }
    [[nodiscard]] godot::String get_speaker_display_name() const { return speaker_display_name_; }

    void set_language_asset(const godot::Ref<LanguageAssetResource> &p_asset) { language_asset_ = p_asset; }
    [[nodiscard]] godot::Ref<LanguageAssetResource> get_language_asset() const { return language_asset_; }

    void set_speaker_mind(const godot::Ref<AgentMindResource> &p_mind) { speaker_mind_ = p_mind; }
    [[nodiscard]] godot::Ref<AgentMindResource> get_speaker_mind() const { return speaker_mind_; }

    void set_default_prosody_spline(const godot::Ref<godot::Resource> &p_spline) { default_prosody_spline_ = p_spline; }
    [[nodiscard]] godot::Ref<godot::Resource> get_default_prosody_spline() const { return default_prosody_spline_; }

    [[nodiscard]] core::TransmitterStatePOD to_pod() const noexcept;

    /**
     * @brief Executes the 6-stage Shannon-Weaver transmission of `p_utterance` through `p_medium`
     *        to `p_receiver`, returning a Dictionary summary of the transmitted & decoded packet.
     */
    godot::Dictionary transmit_utterance(
        const godot::Ref<UtteranceResource> &p_utterance,
        const godot::Ref<CommunicationMediumResource> &p_medium,
        CommunicationReceiverNode *p_receiver,
        int64_t p_random_seed = 1337
    );
};

/**
 * @brief SceneTree Node decoding degraded `SignalPacketPOD` streams against listener skills,
 *        `AgentMindResource` priors, and `InformationMatrixResource` Akashic Tomes.
 */
class IDEAM_NARRATIVE_AI_API CommunicationReceiverNode : public godot::Node {
    GDCLASS(CommunicationReceiverNode, godot::Node)

private:
    int   receiver_id_         = 0;
    int   mind_agent_id_       = -1;
    int   expected_sememe_id_  = -1;
    float listen_skill_        = 1.0f; ///< RPG "Listen" skill multiplier
    float perception_bonus_db_ = 0.0f; ///< RPG "Perception" attribute SNR bonus in dB
    godot::Vector3 world_position_ = godot::Vector3(0.0f, 0.0f, 0.0f);
    bool  auto_speak_tts_      = false;

    godot::Ref<LanguageAssetResource> language_asset_;
    godot::Ref<AgentMindResource> listener_mind_;
    godot::Ref<InformationMatrixResource> akashic_tome_;
    godot::NodePath speech_box_2d_path_;
    godot::NodePath speech_bubble_3d_path_;

    godot::Dictionary last_received_packet_;

protected:
    static void _bind_methods();

public:
    CommunicationReceiverNode() = default;
    ~CommunicationReceiverNode() override = default;

    void set_receiver_id(int p_id) { receiver_id_ = p_id; }
    [[nodiscard]] int get_receiver_id() const noexcept { return receiver_id_; }

    void set_mind_agent_id(int p_id) { mind_agent_id_ = p_id; }
    [[nodiscard]] int get_mind_agent_id() const noexcept { return mind_agent_id_; }

    void set_expected_sememe_id(int p_id) { expected_sememe_id_ = p_id; }
    [[nodiscard]] int get_expected_sememe_id() const noexcept { return expected_sememe_id_; }

    void set_listen_skill(float p_skill) { listen_skill_ = std::max(0.05f, p_skill); }
    [[nodiscard]] float get_listen_skill() const noexcept { return listen_skill_; }

    void set_perception_bonus_db(float p_db) { perception_bonus_db_ = p_db; }
    [[nodiscard]] float get_perception_bonus_db() const noexcept { return perception_bonus_db_; }

    void set_world_position(const godot::Vector3 &p_pos) { world_position_ = p_pos; }
    [[nodiscard]] godot::Vector3 get_world_position() const noexcept { return world_position_; }

    void set_auto_speak_tts(bool p_enable) { auto_speak_tts_ = p_enable; }
    [[nodiscard]] bool get_auto_speak_tts() const noexcept { return auto_speak_tts_; }

    void set_language_asset(const godot::Ref<LanguageAssetResource> &p_asset) { language_asset_ = p_asset; }
    [[nodiscard]] godot::Ref<LanguageAssetResource> get_language_asset() const { return language_asset_; }

    void set_listener_mind(const godot::Ref<AgentMindResource> &p_mind) { listener_mind_ = p_mind; }
    [[nodiscard]] godot::Ref<AgentMindResource> get_listener_mind() const { return listener_mind_; }

    void set_akashic_tome(const godot::Ref<InformationMatrixResource> &p_tome) { akashic_tome_ = p_tome; }
    [[nodiscard]] godot::Ref<InformationMatrixResource> get_akashic_tome() const { return akashic_tome_; }

    void set_speech_box_2d_path(const godot::NodePath &p_path) { speech_box_2d_path_ = p_path; }
    [[nodiscard]] godot::NodePath get_speech_box_2d_path() const { return speech_box_2d_path_; }

    void set_speech_bubble_3d_path(const godot::NodePath &p_path) { speech_bubble_3d_path_ = p_path; }
    [[nodiscard]] godot::NodePath get_speech_bubble_3d_path() const { return speech_bubble_3d_path_; }

    [[nodiscard]] godot::Dictionary get_last_received_packet() const { return last_received_packet_; }
    [[nodiscard]] core::ReceiverStatePOD to_pod() const noexcept;

    /**
     * @brief Processes a decoded utterance result from `CommunicationTransmitterNode`
     *        or `DataOrientedCommunications`, routing text + prosody to bound presenters.
     */
    godot::Dictionary receive_decoded_result(
        const core::DecodedUtteranceResult &p_result,
        const godot::String &p_speaker_name = "Speaker",
        const godot::Ref<UtteranceResource> &p_utterance = godot::Ref<UtteranceResource>()
    );
};

/**
 * @brief Runtime 2D speech-box presenter (`Control`) driven by soft-hooked
 *        `Spline1DResource` reveal curves, `Spline2DResource` prosody font modulation,
 *        and `GameplayAccessibilityOption` closed-caption scaling.
 */
class IDEAM_NARRATIVE_AI_API CommunicationSpeechBox2D : public godot::Control {
    GDCLASS(CommunicationSpeechBox2D, godot::Control)

public:
    enum TextClass : int32_t {
        TEXT_CLASS_LABEL           = 0,
        TEXT_CLASS_RICH_TEXT_LABEL = 1
    };

private:
    int   label_type_             = TEXT_CLASS_LABEL;
    int   main_text_type_         = TEXT_CLASS_RICH_TEXT_LABEL;
    int   interlocutor_id_        = 0;
    float reveal_rate_cps_        = 24.0f; ///< Characters per second
    float visible_ratio_          = 0.0f;
    float elapsed_seconds_        = 0.0f;
    float total_duration_seconds_ = 1.0f;
    bool  is_revealing_           = false;

    godot::String speaker_name_   = "Speaker";
    godot::String full_text_;
    float base_font_size_         = 18.0f;
    float caption_text_scale_     = 1.0f;
    float caption_bg_opacity_     = 0.80f;
    bool  show_speaker_label_     = true;

    godot::Ref<godot::Resource> reveal_curve_;          ///< Soft hook to `Spline1DResource`
    godot::Ref<godot::Resource> active_prosody_spline_; ///< Soft hook to `Spline2DResource`
    godot::Ref<GameplayAccessibilityOption> accessibility_option_;

    godot::Control *speaker_label_node_ = nullptr;
    godot::Control *main_text_node_     = nullptr;

    void _rebuild_speaker_label_node();
    void _rebuild_main_text_node();
    void _apply_text_and_ratio();

protected:
    static void _bind_methods();

public:
    CommunicationSpeechBox2D() = default;
    ~CommunicationSpeechBox2D() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_label_type(int p_type);
    [[nodiscard]] int get_label_type() const noexcept { return label_type_; }

    /** @brief Replaces the main text child node (`Label` or `RichTextLabel`) safely without touching `speaker_label_node_`. */
    void set_main_text_type(int p_type);
    [[nodiscard]] int get_main_text_type() const noexcept { return main_text_type_; }

    void set_interlocutor_id(int p_id) { interlocutor_id_ = p_id; }
    [[nodiscard]] int get_interlocutor_id() const noexcept { return interlocutor_id_; }

    void set_reveal_rate_cps(float p_cps) { reveal_rate_cps_ = std::max(1.0f, p_cps); }
    [[nodiscard]] float get_reveal_rate_cps() const noexcept { return reveal_rate_cps_; }

    void set_visible_ratio(float p_ratio);
    [[nodiscard]] float get_visible_ratio() const noexcept { return visible_ratio_; }

    void set_speaker_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_speaker_name() const { return speaker_name_; }

    void set_full_text(const godot::String &p_text);
    [[nodiscard]] godot::String get_full_text() const { return full_text_; }

    void set_reveal_curve(const godot::Ref<godot::Resource> &p_curve) { reveal_curve_ = p_curve; }
    [[nodiscard]] godot::Ref<godot::Resource> get_reveal_curve() const { return reveal_curve_; }

    void set_active_prosody_spline(const godot::Ref<godot::Resource> &p_spline) { active_prosody_spline_ = p_spline; }
    [[nodiscard]] godot::Ref<godot::Resource> get_active_prosody_spline() const { return active_prosody_spline_; }

    void set_accessibility_option(const godot::Ref<GameplayAccessibilityOption> &p_opt);
    [[nodiscard]] godot::Ref<GameplayAccessibilityOption> get_accessibility_option() const { return accessibility_option_; }

    // --- Presentation Lifecycle ---
    void open_dialogue_box();
    void close_dialogue_box();
    void display_utterance(
        const godot::String &p_speaker,
        const godot::String &p_decoded_text,
        float p_rate_cps = 24.0f,
        const godot::Ref<godot::Resource> &p_prosody = godot::Ref<godot::Resource>()
    );
    void update_dialogue(float p_normalized_progress);
    void stop_dialogue();
    void complete_dialogue();
    void fast_track_dialogue();
};

/**
 * @brief Runtime 3D speech-bubble presenter (`Label3D`) supporting substring `visible_ratio`
 *        progression, soft-hooked `Spline1DResource`/`Spline2DResource` modulation, and
 *        `GameplayAccessibilityOption` closed-caption scaling.
 */
class IDEAM_NARRATIVE_AI_API CommunicationSpeechBubble3D : public godot::Label3D {
    GDCLASS(CommunicationSpeechBubble3D, godot::Label3D)

private:
    godot::String speaker_name_;
    godot::String full_text_;
    float visible_ratio_          = 1.0f;
    float reveal_rate_cps_        = 24.0f;
    float elapsed_seconds_        = 0.0f;
    float total_duration_seconds_ = 1.0f;
    float base_pixel_size_        = 0.005f;
    float caption_text_scale_     = 1.0f;
    bool  show_speaker_label_     = true;
    bool  is_revealing_           = false;
    int   interlocutor_id_        = 0;

    godot::Ref<godot::Resource> reveal_curve_;          ///< Soft hook to `Spline1DResource`
    godot::Ref<godot::Resource> active_prosody_spline_; ///< Soft hook to `Spline2DResource`
    godot::Ref<GameplayAccessibilityOption> accessibility_option_;

protected:
    static void _bind_methods();

public:
    CommunicationSpeechBubble3D() = default;
    ~CommunicationSpeechBubble3D() override = default;

    void _process(double p_delta) override;

    void set_speaker_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_speaker_name() const { return speaker_name_; }

    void set_full_text(const godot::String &p_text);
    [[nodiscard]] godot::String get_full_text() const { return full_text_; }

    void set_visible_ratio(float p_ratio);
    [[nodiscard]] float get_visible_ratio() const noexcept { return visible_ratio_; }

    void set_reveal_rate_cps(float p_cps) { reveal_rate_cps_ = std::max(1.0f, p_cps); }
    [[nodiscard]] float get_reveal_rate_cps() const noexcept { return reveal_rate_cps_; }

    void set_reveal_curve(const godot::Ref<godot::Resource> &p_curve) { reveal_curve_ = p_curve; }
    [[nodiscard]] godot::Ref<godot::Resource> get_reveal_curve() const { return reveal_curve_; }

    void set_active_prosody_spline(const godot::Ref<godot::Resource> &p_spline) { active_prosody_spline_ = p_spline; }
    [[nodiscard]] godot::Ref<godot::Resource> get_active_prosody_spline() const { return active_prosody_spline_; }

    void set_accessibility_option(const godot::Ref<GameplayAccessibilityOption> &p_opt);
    [[nodiscard]] godot::Ref<GameplayAccessibilityOption> get_accessibility_option() const { return accessibility_option_; }

    void update_visible_ratio();
    void display_utterance(
        const godot::String &p_speaker,
        const godot::String &p_decoded_text,
        float p_rate_cps = 24.0f,
        const godot::Ref<godot::Resource> &p_prosody = godot::Ref<godot::Resource>()
    );
    void fast_track_dialogue();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::CommunicationSpeechBox2D::TextClass);
