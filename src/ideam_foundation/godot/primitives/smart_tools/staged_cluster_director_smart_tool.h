#pragma once

/**
 * @file staged_cluster_director_smart_tool.h
 * @brief Fluid Tier 3 `SmartToolBase` controller ticking `ElasticCycleResource` and
 *        selecting dial-modulated responses from `ResponseCatalogResource`.
 */

#include "export.h"
#include "godot/primitives/elastic_cycle_resource.h"
#include "godot/primitives/response_catalog_resource.h"
#include "godot/tools/smart/smart_tool_base.h"

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Profile-driven elastic cycle ticker and response selection controller.
 */
class IDEAM_FOUNDATION_API StagedClusterDirectorSmartTool : public SmartToolBase {
    GDCLASS(StagedClusterDirectorSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    StagedClusterDirectorSmartTool();
    ~StagedClusterDirectorSmartTool() override = default;

    [[nodiscard]] godot::Dictionary tick_and_respond(
            const godot::Ref<ElasticCycleResource> &p_cycle,
            const godot::Ref<ResponseCatalogResource> &p_catalog,
            float p_delta,
            float p_stimulus_intensity = 0.0f,
            const godot::StringName &p_stimulus_category = godot::StringName(),
            const godot::StringName &p_archetype = godot::StringName(),
            const godot::Dictionary &p_dial_overrides = godot::Dictionary(),
            int64_t p_seed = 0,
            const godot::Dictionary &p_context_dict = godot::Dictionary(),
            const godot::Ref<ToolContext> &p_tool_context = godot::Ref<ToolContext>()) const;
};

} // namespace ideam::godot_ext
