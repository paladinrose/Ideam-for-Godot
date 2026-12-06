#pragma once

/**
 * @file ideam_gizmo_style_resolver.h
 * @brief Cycle-free diegetic 3D gizmo style resolver querying Tier 0 `Theme3DResource`.
 *
 * Evaluates `ToolContext::get_active_theme_3d()` (`Theme3DResource::resolve_cascaded_style()`)
 * using `core::SEMANTIC_ROLE_GIZMO_BASE` role IDs and `GizmoStateFlags`, enabling zero-C++
 * reskinning of gizmos across Editor and Runtime contexts with zero upward `design` coupling.
 *
 * @note Thread-safety: Caches Godot `StandardMaterial3D` and `Mesh` resources and connects
 *       to `ToolContext` signals; call only on the Godot main thread.
 */

#include "export.h"
#include "godot/gizmos/ideam_gizmo_draw_list.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/variant/color.hpp>

#include <cstdint>
#include <unordered_map>

namespace ideam::godot_ext {

/**
 * @brief Resolved visual styling attributes for a gizmo line, mesh, or handle command.
 */
struct ResolvedGizmoStyle {
    godot::Color color = godot::Color(0.95f, 0.85f, 0.30f, 0.95f);
    godot::Ref<godot::Material> material;
    godot::Ref<godot::Mesh> handle_mesh;
    real_t handle_scale           = static_cast<real_t>(1.0);
    GizmoDepthTestMode depth_test = DEPTH_TEST_OVERLAY;
};

/**
 * @brief Resolves semantic gizmo roles and interaction state flags into materials and meshes.
 */
class IDEAM_FOUNDATION_API IdeamGizmoStyleResolver : public godot::RefCounted {
    GDCLASS(IdeamGizmoStyleResolver, godot::RefCounted)

private:
    godot::Ref<ToolContext> tool_context_;
    mutable std::unordered_map<uint64_t, godot::Ref<godot::StandardMaterial3D>> material_cache_;
    mutable std::unordered_map<int32_t, godot::Ref<godot::Mesh>> default_shape_cache_;

    static int _semantic_role_to_design_role_id(GizmoSemanticRole p_role) noexcept;
    static godot::Color _default_color_for_role(GizmoSemanticRole p_role) noexcept;
    static godot::Color _apply_state_tint(const godot::Color &p_base, uint32_t p_state_flags) noexcept;
    godot::Ref<godot::Mesh> _get_default_mesh_for_shape(GizmoHandleShapeHint p_shape) const;
    void _on_theme_3d_changed(const godot::Ref<Theme3DResource> &p_theme_3d);

protected:
    static void _bind_methods();

public:
    IdeamGizmoStyleResolver() = default;
    ~IdeamGizmoStyleResolver() override;

    /** @brief Binds `p_context`, listens for `theme_3d_changed`, and invalidates cached styles. */
    void set_tool_context(const godot::Ref<ToolContext> &p_context);
    /** @brief Returns the active `ToolContext`. */
    [[nodiscard]] godot::Ref<ToolContext> get_tool_context() const { return tool_context_; }

    /** @brief Clears cached fallback `StandardMaterial3D` instances. */
    void clear_cache();

    /**
     * @brief Resolves color, material, handle mesh, and scale for a semantic gizmo command.
     * @param p_role Semantic role identifier.
     * @param p_state_flags Bitmask of `GizmoStateFlags`.
     * @param p_shape Fallback geometric shape when no `Theme3DResource` mesh override exists.
     * @param p_depth_test Overlay vs. diegetic depth-tested rendering mode.
     * @return Resolved visual styling bundle.
     */
    [[nodiscard]] ResolvedGizmoStyle resolve_style(
            GizmoSemanticRole p_role,
            uint32_t p_state_flags          = GIZMO_STATE_NONE,
            GizmoHandleShapeHint p_shape    = HANDLE_SHAPE_SPHERE,
            GizmoDepthTestMode p_depth_test = DEPTH_TEST_OVERLAY) const;

    /**
     * @brief Resolves the final state-tinted color for `p_role` and `p_state_flags`.
     */
    [[nodiscard]] godot::Color resolve_color(
            GizmoSemanticRole p_role,
            uint32_t p_state_flags = GIZMO_STATE_NONE) const;
};

} // namespace ideam::godot_ext
