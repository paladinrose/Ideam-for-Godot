#pragma once

/**
 * @file design_style_3d_resource.h
 * @brief `IdeamDesign` extension of Tier 0 `Style3DResource` adding 3D box-model scale modes,
 *        edge-snap policies, margins, tile density, and `Style3DRulePod` compilation.
 *
 * Keeps base `Style3DResource` and `Theme3DResource` in `ideam_foundation` (`B1.2`)
 * while providing design-domain geometric policies and `Theme3DResource` -> `Style3DRulePod`
 * compilation without circular dependencies.
 *
 * @note Thread-safety: Resource mutations must occur on the Godot main thread.
 */

#include "export.h"
#include "core/design/design_common.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Design-domain `Style3DResource` subclass adding 3D box-model scale/snap/margin policies.
 */
class IDEAM_SPATIAL_API DesignStyle3DResource : public Style3DResource {
    GDCLASS(DesignStyle3DResource, Style3DResource)

private:
    core::DesignScaleMode scale_mode_      = core::DesignScaleMode::UNIFORM_FIT;
    core::EdgeSnapPolicy edge_snap_policy_ = core::EdgeSnapPolicy::SNAP_WATERTIGHT;
    godot::Vector3 margin_override_        = godot::Vector3(0.0f, 0.0f, 0.0f);
    float tile_repeat_density_             = 1.0f;

protected:
    static void _bind_methods();

public:
    DesignStyle3DResource() = default;
    ~DesignStyle3DResource() override = default;

    /** @brief Sets the 3D fitting scale mode (`DesignScaleMode`). */
    void set_scale_mode(int p_mode);
    /** @brief Returns the 3D fitting scale mode (`DesignScaleMode`). */
    [[nodiscard]] int get_scale_mode() const noexcept { return static_cast<int>(scale_mode_); }

    /** @brief Sets the boundary/seam snap policy (`EdgeSnapPolicy`). */
    void set_edge_snap_policy(int p_policy);
    /** @brief Returns the boundary/seam snap policy (`EdgeSnapPolicy`). */
    [[nodiscard]] int get_edge_snap_policy() const noexcept { return static_cast<int>(edge_snap_policy_); }

    /** @brief Sets the 3D box-model margin override in meters. */
    void set_margin_override(const godot::Vector3 &p_margin);
    /** @brief Returns the 3D box-model margin override in meters. */
    [[nodiscard]] godot::Vector3 get_margin_override() const noexcept { return margin_override_; }

    /** @brief Sets tile repeat density along spanned axes (`REPEAT_TILES`). */
    void set_tile_repeat_density(float p_density);
    /** @brief Returns tile repeat density along spanned axes. */
    [[nodiscard]] float get_tile_repeat_density() const noexcept { return tile_repeat_density_; }

    /**
     * @brief Compiles this rule into a 64-byte `Style3DRulePod` with computed specificity.
     * @param p_rule_id Sequential rule identifier preserved in the output POD.
     */
    [[nodiscard]] core::Style3DRulePod to_style_rule_pod(uint32_t p_rule_id = 0u) const;

    /**
     * @brief Commits `scale_mode` through `p_undo_redo` (or `ToolRegistry` editor manager), or applies directly.
     */
    void commit_set_scale_mode(
        int p_mode,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );
};

/**
 * @brief Compiles a Tier 0 `Theme3DResource` cascade rule list into sorted `Style3DRulePod`s
 *        supporting both base `Style3DResource` and `DesignStyle3DResource` entries.
 */
IDEAM_SPATIAL_API void compile_theme_3d_to_pod_rules(
    const Theme3DResource *p_theme,
    std::vector<core::Style3DRulePod> &r_out
);

} // namespace ideam::godot_ext
