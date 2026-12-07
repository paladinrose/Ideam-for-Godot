#pragma once

/**
 * @file image_processor_smart_tool.h
 * @brief Tier 3 (`SmartTool`) controller (`ImageProcessorSmartTool`) managing layered
 *        preferences, built-in PBR image-processing presets, and Materializer export handoff.
 *
 * Inherits `SmartToolBase` so Tier 4 workflows can push scoped `WorkflowProfile` overrides
 * onto `ToolContext` without mutating the user's saved `SmartToolProfile`.
 *
 * @note Thread-safety: `ImageProcessorSmartTool` is a `godot::RefCounted` object interacting
 *       with Godot `Resource` profiles and `ToolRegistry`; call on the Godot main thread.
 */

#include "export.h"
#include "godot/images/image_processing_asset_resource.h"
#include "godot/tools/smart/smart_tool_base.h"
#include "godot/tools/smart/smart_tool_profile.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tier 3 `SmartTool` providing presets, layered profile preferences, and Materializer
 *        export dispatch for `ImageProcessingAssetResource`.
 */
class IDEAM_SPATIAL_API ImageProcessorSmartTool : public SmartToolBase {
    GDCLASS(ImageProcessorSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    static constexpr const char *TOOL_ID                     = "ImageProcessorSmartTool";
    static constexpr const char *MATERIALIZER_INGEST_SERVICE_ID = "ideam.materials.materializer_ingest";

    ImageProcessorSmartTool();
    ~ImageProcessorSmartTool() override = default;

    /** @brief Creates the canonical default `SmartToolProfile` for `ImageProcessorSmartTool`. */
    [[nodiscard]] static godot::Ref<SmartToolProfile> create_default_profile();

    /** @brief Returns the list of built-in PBR image-processing preset names. */
    [[nodiscard]] static godot::PackedStringArray get_builtin_preset_names();

    /**
     * @brief Applies a named preset (`get_builtin_preset_names()`) onto `p_asset` using
     *        effective preferences resolved from `p_context`.
     */
    bool apply_preset_to_asset(
        const godot::Ref<ImageProcessingAssetResource> &p_asset,
        const godot::String &p_preset_name,
        const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()
    ) const;

    /**
     * @brief Exports `p_asset` to disk for `IdeamMaterials`'s Materializer and invokes the
     *        optional `ideam.materials.materializer_ingest` service hook when available.
     */
    godot::Dictionary export_asset_to_materializer(
        const godot::Ref<ImageProcessingAssetResource> &p_asset,
        const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()
    ) const;
};

} // namespace ideam::godot_ext
