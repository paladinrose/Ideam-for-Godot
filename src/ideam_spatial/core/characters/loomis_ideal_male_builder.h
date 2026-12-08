#pragma once

/**
 * @file loomis_ideal_male_builder.h
 * @brief Flagship 8-Head Andrew Loomis Ideal Male BodyPlan Builder (`LoomisIdealMaleBuilder`)
 *        and preset registry hooks in `src/ideam_spatial/core/characters/`.
 *
 * Also provides `register_character_metamorphic_presets()` and
 * `unregister_character_metamorphic_presets()` to register `"resident_evil_g_stage"` with
 * `MetamorphicCore` without `core/design/` needing any include dependency on `core/characters/`.
 *
 * @note Layer isolation: Pure C++26 STL/GLM with zero `godot_cpp` dependencies.
 */

#include "export.h"
#include "core/characters/character_layered_stack.h"
#include "core/design/metamorphic_core.h"

namespace ideam::core {

/**
 * @brief Flagship 8-head Andrew Loomis ideal male scaffold, body plan, and mutation preset builder.
 */
class IDEAM_SPATIAL_API LoomisIdealMaleBuilder {
public:
    /** @brief Builds the flagship 8-head Ideal Male `FormScaffoldCore` (default `head_height = 0.225 m`). */
    [[nodiscard]] static FormScaffoldCore create_ideal_male_8h_scaffold(float p_head_height_m = 0.225f);

    /** @brief Builds the complete `Loomis_Ideal_Male_8H` `BodyPlanCore`. */
    [[nodiscard]] static BodyPlanCore create_ideal_male_8h_body_plan(float p_head_height_m = 0.225f);

    /** @brief Builds the 3-stage Resident Evil G-Stage `MetamorphicCore` mutation profile. */
    [[nodiscard]] static MetamorphicCore create_resident_evil_g_stage_mutation_preset();
};

/**
 * @brief Registers character-domain metamorphic presets into `MetamorphicCore`'s factory registry.
 */
IDEAM_SPATIAL_API void register_character_metamorphic_presets();

/**
 * @brief Unregisters character-domain metamorphic presets on module teardown.
 */
IDEAM_SPATIAL_API void unregister_character_metamorphic_presets();

} // namespace ideam::core
