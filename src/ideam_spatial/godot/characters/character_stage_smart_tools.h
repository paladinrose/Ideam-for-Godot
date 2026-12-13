#pragma once

/**
 * @file character_stage_smart_tools.h
 * @brief Tier 2/3 Stage `SmartToolBase` components composed by `CharacterWorkflowOrchestrator`
 *        across `design`, `splines`, `surfaces`, `geometry`, `mesh`, and `characters`
 *        (`src/ideam_spatial/godot/characters/`).
 *
 * Components:
 *   - `CharacterScaffoldSmartTool`: Stage 1 (`Scaffolds`) — configures `BodyPlanResource`,
 *     `FormScaffoldResource`, `ProportionRulerGraphResource`, `SplineCageVolumeResource`,
 *     and bilateral symmetry pairs.
 *   - `CharacterTopologySmartTool`: Stage 2 (`Topologies`) — evaluates landmarks, `PartSeamContract`
 *     seams, topological bridge regimes, and `CharactersDOD` (`CHR1`/`CHR2`) quad-loop & morph passes.
 *   - `CharacterFeatureSmartTool`: Stage 3 (`Features`) — applies Layer 3/4 features & detail presets,
 *     `CHR3` apparel refitting (`CharacterApparelResource`), skeleton export plans, and ragdoll descriptors.
 */

#include "export.h"
#include "godot/characters/body_plan_resource.h"
#include "godot/characters/character_apparel_resource.h"
#include "godot/characters/character_gallery_bank_resource.h"
#include "godot/characters/data_oriented_characters.h"
#include "godot/characters/loomis_character_3d_resource.h"
#include "godot/tools/smart/smart_tool_base.h"
#include "godot/tools/smart/smart_tool_profile.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

/**
 * @brief Tier 2/3 SmartTool driving Stage 1 (`Scaffolds`) across `design`, `splines`, and `characters`.
 */
class IDEAM_SPATIAL_API CharacterScaffoldSmartTool : public SmartToolBase {
    GDCLASS(CharacterScaffoldSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    static constexpr const char *TOOL_ID = "CharacterScaffoldSmartTool";

    CharacterScaffoldSmartTool();
    ~CharacterScaffoldSmartTool() override = default;

    /** @brief Creates the default `SmartToolProfile` governing scaffold assembly preferences. */
    [[nodiscard]] static godot::Ref<SmartToolProfile> create_default_profile();

    /**
     * @brief Executes the `Scaffolds` stage against `p_body_plan` using effective preferences from `p_context`.
     * @return Telemetry dictionary containing node, spline-cage, symmetry, ruler, and balance metrics.
     */
    [[nodiscard]] godot::Dictionary execute_stage(
        const godot::Ref<BodyPlanResource> &p_body_plan,
        const godot::Ref<CharacterGalleryBankResource> &p_gallery_bank = godot::Ref<CharacterGalleryBankResource>(),
        const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()
    ) const;
};

/**
 * @brief Tier 2/3 SmartTool driving Stage 2 (`Topologies`) across `surfaces`, `geometry`, `mesh`, and `characters`.
 */
class IDEAM_SPATIAL_API CharacterTopologySmartTool : public SmartToolBase {
    GDCLASS(CharacterTopologySmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    static constexpr const char *TOOL_ID = "CharacterTopologySmartTool";

    CharacterTopologySmartTool();
    ~CharacterTopologySmartTool() override = default;

    /** @brief Creates the default `SmartToolProfile` governing topology LOD, seams, and DOD evaluation. */
    [[nodiscard]] static godot::Ref<SmartToolProfile> create_default_profile();

    /**
     * @brief Executes the `Topologies` stage against `p_character` and optional `p_dod` engine.
     * @return Telemetry dictionary containing LOD, landmark/seam counts, bridge regimes, and built meshes.
     */
    [[nodiscard]] godot::Dictionary execute_stage(
        const godot::Ref<LoomisCharacter3DResource> &p_character,
        const godot::Ref<DataOrientedCharacters> &p_dod = godot::Ref<DataOrientedCharacters>(),
        const godot::Ref<CharacterGalleryBankResource> &p_gallery_bank = godot::Ref<CharacterGalleryBankResource>(),
        const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()
    ) const;
};

/**
 * @brief Tier 2/3 SmartTool driving Stage 3 (`Features`) across `design`, `surfaces`, and `characters`.
 */
class IDEAM_SPATIAL_API CharacterFeatureSmartTool : public SmartToolBase {
    GDCLASS(CharacterFeatureSmartTool, SmartToolBase)

protected:
    static void _bind_methods();

public:
    static constexpr const char *TOOL_ID = "CharacterFeatureSmartTool";

    CharacterFeatureSmartTool();
    ~CharacterFeatureSmartTool() override = default;

    /** @brief Creates the default `SmartToolProfile` governing feature/detail overrides, apparel refit, and rig export. */
    [[nodiscard]] static godot::Ref<SmartToolProfile> create_default_profile();

    /**
     * @brief Executes the `Features` stage against `p_character`, optional `p_apparel`, and `p_dod`.
     * @return Telemetry dictionary containing detail counts, apparel mesh, skeleton bone count, and ragdoll count.
     */
    [[nodiscard]] godot::Dictionary execute_stage(
        const godot::Ref<LoomisCharacter3DResource> &p_character,
        const godot::Ref<CharacterApparelResource> &p_apparel = godot::Ref<CharacterApparelResource>(),
        const godot::Ref<DataOrientedCharacters> &p_dod = godot::Ref<DataOrientedCharacters>(),
        const godot::Ref<CharacterGalleryBankResource> &p_gallery_bank = godot::Ref<CharacterGalleryBankResource>(),
        const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()
    ) const;
};

} // namespace ideam::godot_ext
