#pragma once

/**
 * @file smart_tool_base.h
 * @brief Tier 3 (`SmartTool`) base helper resolving layered `SmartToolProfile` preferences.
 *
 * Resolves the effective `SmartToolProfile` with strict precedence:
 * 1. Active Tier 4 `WorkflowTool` override pushed onto `ToolContext` (if any)
 * 2. User's saved `SmartToolProfile` (`user_profile_`)
 * 3. Built-in `default_profile_`
 *
 * @note Thread-safety: `SmartToolBase` is a `godot::RefCounted` object interacting with Godot
 *       `Resource` profiles and `ToolContext`; call on the Godot main thread.
 */

#include "export.h"
#include "godot/tools/smart/smart_tool_profile.h"
#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Base class for Tier 3 `SmartTool` controllers with layered profile resolution.
 */
class IDEAM_FOUNDATION_API SmartToolBase : public godot::RefCounted {
    GDCLASS(SmartToolBase, godot::RefCounted)

private:
    godot::StringName tool_id_;
    godot::Ref<SmartToolProfile> default_profile_;
    godot::Ref<SmartToolProfile> user_profile_;

protected:
    static void _bind_methods();

public:
    SmartToolBase() = default;
    ~SmartToolBase() override = default;

    /** @brief Sets the canonical `SmartTool` identifier used when querying `ToolContext` overrides. */
    void set_tool_id(const godot::StringName &p_id) { tool_id_ = p_id; }
    /** @brief Returns the canonical `SmartTool` identifier. */
    [[nodiscard]] godot::StringName get_tool_id() const { return tool_id_; }

    /** @brief Sets the built-in fallback `SmartToolProfile`. */
    void set_default_profile(const godot::Ref<SmartToolProfile> &p_profile) { default_profile_ = p_profile; }
    /** @brief Returns the built-in fallback `SmartToolProfile` (may be null until configured). */
    [[nodiscard]] godot::Ref<SmartToolProfile> get_default_profile() const { return default_profile_; }

    /** @brief Sets the user-customized `SmartToolProfile` layered atop `default_profile`. */
    void set_user_profile(const godot::Ref<SmartToolProfile> &p_profile) { user_profile_ = p_profile; }
    /** @brief Returns the user-customized `SmartToolProfile` (may be null). */
    [[nodiscard]] godot::Ref<SmartToolProfile> get_user_profile() const { return user_profile_; }

    /**
     * @brief Resolves the effective profile by merging workflow overrides > `user_profile` > `default_profile`.
     * @param p_context Optional active `ToolContext` carrying scoped `WorkflowProfile` overrides.
     * @return Merged `SmartToolProfile` reflecting active precedence rules.
     */
    [[nodiscard]] godot::Ref<SmartToolProfile> resolve_effective_profile(
            const godot::Ref<ToolContext> &p_context = godot::Ref<ToolContext>()) const;
};

} // namespace ideam::godot_ext
