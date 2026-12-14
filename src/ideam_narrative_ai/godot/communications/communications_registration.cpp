#include "godot/communications/communications_registration.h"

#include "core/communications/communications_common.h"
#include "core/communications/noisy_channel_transceiver.h"
#include "godot/communications/communication_medium_resource.h"
#include "godot/communications/communications_task_host.h"
#include "godot/communications/communications_task_registration.h"
#include "godot/communications/data_oriented_communications.h"
#include "godot/communications/discourse_resource.h"
#include "godot/communications/transceiver_nodes.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include "godot/communications/editor/communications_inspector.h"
#include "godot/communications/ideam_communications_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

#include <utility>

namespace ideam::godot_ext {

namespace {

constexpr const char *RUNTIME_COMM_PROVIDER      = "IdeamCommunicationsRuntime";
constexpr const char *COMM_QUERY_SERVICE_ID      = "ideam.communications.query";

} // namespace

void register_communications_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(CommunicationMediumResource);
        GDREGISTER_CLASS(UtteranceResource);
        GDREGISTER_CLASS(SSMLParser);
        GDREGISTER_CLASS(DiscourseResource);
        GDREGISTER_CLASS(CommunicationTransmitterNode);
        GDREGISTER_CLASS(CommunicationReceiverNode);
        GDREGISTER_CLASS(CommunicationSpeechBox2D);
        GDREGISTER_CLASS(CommunicationSpeechBubble3D);
        GDREGISTER_CLASS(DataOrientedCommunications);
        GDREGISTER_CLASS(CommunicationsTaskHost);

        register_communications_task_domain();

        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(COMM_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_COMM_PROVIDER);
        query_hook.priority    = 50;
        query_hook.service_ptr = nullptr;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("compute_effective_snr_db")) {
                core::TransmitterStatePOD tx{};
                tx.projection_power_db    = static_cast<float>(static_cast<double>(p_args.get("projection_power_db", 65.0)));
                tx.elocution_encode_skill = static_cast<float>(static_cast<double>(p_args.get("elocution_skill", 1.0)));

                core::TransmissionMediumPOD med{};
                med.ambient_noise_db               = static_cast<float>(static_cast<double>(p_args.get("ambient_noise_db", 50.0)));
                med.attenuation_db_per_m           = static_cast<float>(static_cast<double>(p_args.get("attenuation_db_per_m", 0.6)));
                med.occlusion_damping_db           = static_cast<float>(static_cast<double>(p_args.get("occlusion_damping_db", 0.0)));
                med.reverb_intelligibility_penalty = static_cast<uint8_t>(static_cast<int64_t>(p_args.get("reverb_penalty", 0)));

                core::ReceiverStatePOD rx{};
                rx.pos_x               = static_cast<float>(static_cast<double>(p_args.get("distance_m", 5.0)));
                rx.listen_decode_skill = static_cast<float>(static_cast<double>(p_args.get("listen_skill", 1.0)));
                rx.perception_bonus_db = static_cast<float>(static_cast<double>(p_args.get("perception_bonus_db", 0.0)));

                const float vol_gain = static_cast<float>(static_cast<double>(p_args.get("prosody_volume_gain", 1.0)));
                return core::NoisyChannelTransceiver::compute_effective_snr_db(tx, med, rx, vol_gain);
            }
            if (p_action == godot::StringName("classify_noise_tier")) {
                const float snr_db = static_cast<float>(static_cast<double>(p_args.get("effective_snr_db", 20.0)));
                return static_cast<int>(core::NoisyChannelTransceiver::classify_noise_tier(snr_db));
            }
            if (p_action == godot::StringName("get_domain_name")) {
                return godot::String(core::COMMUNICATIONS_TASK_DOMAIN_NAME);
            }
            return godot::Variant();
        };
        ToolRegistry::get_singleton().register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(CommunicationsInspector);
        GDREGISTER_CLASS(IdeamCommunicationsPlugin);
        godot::EditorPlugins::add_by_type<IdeamCommunicationsPlugin>();
    }
#endif
}

void unregister_communications_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_COMM_PROVIDER));
        unregister_communications_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamCommunicationsPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
