#include "godot/tools/tools_registration.h"

#include "godot/tools/agent/agent_tool_bridge.h"
#include "godot/tools/agent/semantic_style_rubric.h"
#include "godot/tools/bridge/bridge_contract.h"
#include "godot/tools/smart/smart_tool_base.h"
#include "godot/tools/smart/smart_tool_profile.h"
#include "godot/tools/tool_context.h"
#include "godot/tools/tool_descriptor.h"
#include "godot/tools/tool_registry.h"
#include "godot/tools/tool_workspace.h"
#include "godot/tools/workflow/semantic_coverage_report.h"
#include "godot/tools/workflow/workflow_orchestrator.h"
#include "godot/tools/workflow/workflow_profile.h"

namespace ideam::godot_ext {

void register_tools_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(ToolDescriptor);
        GDREGISTER_CLASS(ToolContext);
        GDREGISTER_CLASS(ToolWorkspace);
        GDREGISTER_CLASS(BridgeHandoffReceipt);
        GDREGISTER_CLASS(SmartToolProfile);
        GDREGISTER_CLASS(SmartToolBase);
        GDREGISTER_CLASS(WorkflowProfile);
        GDREGISTER_CLASS(SemanticCoverageReport);
        GDREGISTER_CLASS(WorkflowOrchestrator);
        GDREGISTER_CLASS(SemanticStyleRubric);
        GDREGISTER_CLASS(AgentToolBridge);
    }
}

void unregister_tools_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        BridgeContractRegistry::get_singleton().clear();
        ToolRegistry::get_singleton().clear();
    }
}

} // namespace ideam::godot_ext
