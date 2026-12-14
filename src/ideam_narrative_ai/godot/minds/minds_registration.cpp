#include "godot/minds/minds_registration.h"

#include "core/minds/mind_common.h"
#include "godot/minds/agent_mind_resource.h"
#include "godot/minds/data_oriented_mind.h"
#include "godot/minds/information_matrix_resource.h"
#include "godot/minds/mind_agent_node.h"
#include "godot/minds/mind_task_host.h"
#include "godot/minds/minds_task_registration.h"
#include "godot/tools/tool_registry.h"

#ifdef TOOLS_ENABLED
#include "godot/minds/ideam_minds_plugin.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <utility>

namespace ideam::godot_ext {

namespace {

constexpr const char *RUNTIME_MINDS_PROVIDER = "IdeamMindsRuntime";
constexpr const char *MINDS_QUERY_SERVICE_ID = "ideam.minds.query";

} // namespace

void register_minds_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(InformationMatrixResource);
        GDREGISTER_CLASS(AgentMindResource);
        GDREGISTER_CLASS(MindAgentNode);
        GDREGISTER_CLASS(DataOrientedMind);
        GDREGISTER_CLASS(MindTaskHost);

        register_minds_task_domain();

        ToolServiceHook query_hook;
        query_hook.service_id  = godot::StringName(MINDS_QUERY_SERVICE_ID);
        query_hook.provider_id = godot::StringName(RUNTIME_MINDS_PROVIDER);
        query_hook.priority    = 50;
        query_hook.service_ptr = nullptr;
        query_hook.invoke      = [](const godot::StringName &p_action, const godot::Dictionary &p_args) -> godot::Variant {
            if (p_action == godot::StringName("is_syllogism_form_valid")) {
                const int figure     = static_cast<int>(static_cast<int64_t>(p_args.get("figure", 0)));
                const int major_q    = static_cast<int>(static_cast<int64_t>(p_args.get("major_q", 0)));
                const int minor_q    = static_cast<int>(static_cast<int64_t>(p_args.get("minor_q", 0)));
                const int concl_q    = static_cast<int>(static_cast<int64_t>(p_args.get("conclusion_q", 0)));
                return core::is_syllogism_valid(
                    static_cast<core::SyllogisticFigure>(figure & 0x03),
                    static_cast<core::LogicalQuantifier>(major_q & 0x03),
                    static_cast<core::LogicalQuantifier>(minor_q & 0x03),
                    static_cast<core::LogicalQuantifier>(concl_q & 0x03)
                );
            }
            if (p_action == godot::StringName("classify_stimulus_priority")) {
                const bool is_new      = static_cast<bool>(p_args.get("is_new", false));
                const bool has_changed = static_cast<bool>(p_args.get("has_changed", false));
                const int valence      = static_cast<int>(static_cast<int64_t>(p_args.get("valence", 0)));
                return static_cast<int>(core::classify_stimulus_priority(
                    is_new,
                    has_changed,
                    static_cast<core::StimulusValence>(valence & 0x03)
                ));
            }
            if (p_action == godot::StringName("get_domain_name")) {
                return godot::String(core::MINDS_TASK_DOMAIN_NAME);
            }
            return godot::Variant();
        };
        ToolRegistry::get_singleton().register_service(std::move(query_hook));
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        GDREGISTER_CLASS(IdeamMindsPlugin);
        godot::EditorPlugins::add_by_type<IdeamMindsPlugin>();
    }
#endif
}

void unregister_minds_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        ToolRegistry::get_singleton().unregister_provider_services(godot::StringName(RUNTIME_MINDS_PROVIDER));
        unregister_minds_task_domain();
    }

#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        godot::EditorPlugins::remove_by_type<IdeamMindsPlugin>();
    }
#endif
}

} // namespace ideam::godot_ext
