#pragma once

/**
 * @file domain_tool_interface.h
 * @brief Lightweight Tier 1 (`DomainTool`) interface mixin and metadata helpers.
 *
 * Avoids multiple-inheritance friction with Godot's `GDCLASS` macro by providing:
 * - Non-`Object` `DomainToolInterface` mixin for C++ DomainTool controls requiring an explicit
 *   typed binding contract.
 * - Inline helpers in `domain_tool` for stamping `ideam_ui_selector`, `ideam_help_topic_id`,
 *   and `ideam_semantic_tags` metadata onto any `godot::Control` so tutorials and workspaces
 *   can discover and guide any DomainTool uniformly.
 *
 * @note Thread-safety: Helper functions mutate/read `godot::Control` metadata and `ToolContext`,
 *       so they must be called on the Godot main thread.
 */

#include "godot/tools/tool_context.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Non-`Object` C++ interface mixin implemented by Tier 1 DomainTool controls.
 */
class DomainToolInterface {
public:
    virtual ~DomainToolInterface() = default;

    /**
     * @brief Binds a domain `Resource` and active session `ToolContext` to this control.
     * @param p_asset Target domain resource to inspect/edit.
     * @param p_context Active shared `ToolContext`.
     */
    virtual void bind_domain_asset(
            const godot::Ref<godot::Resource> &p_asset,
            const godot::Ref<ToolContext> &p_context) = 0;

    /** @brief Returns the canonical tool identifier for this DomainTool control. */
    [[nodiscard]] virtual godot::StringName get_domain_tool_id() const { return godot::StringName(); }
    /** @brief Returns the documentation/tutorial topic ID (defaults to `get_domain_tool_id()`). */
    [[nodiscard]] virtual godot::StringName get_domain_help_topic_id() const { return get_domain_tool_id(); }
    /** @brief Returns semantic tags describing this DomainTool's capabilities. */
    [[nodiscard]] virtual godot::PackedStringArray get_domain_semantic_tags() const {
        return godot::PackedStringArray();
    }
};

/**
 * @brief Utility helpers for stamping and querying `DomainTool` metadata on `godot::Control` nodes.
 */
namespace domain_tool {

inline constexpr const char *META_UI_SELECTOR   = "ideam_ui_selector";
inline constexpr const char *META_HELP_TOPIC_ID = "ideam_help_topic_id";
inline constexpr const char *META_SEMANTIC_TAGS = "ideam_semantic_tags";

/**
 * @brief Stamps a stable `ideam_ui_selector` metadata key onto `p_control` for tutorial spotlighting.
 */
inline void stamp_ui_selector(godot::Control *p_control, const godot::String &p_selector) {
    if (p_control && !p_selector.is_empty()) {
        p_control->set_meta(META_UI_SELECTOR, p_selector);
    }
}

/**
 * @brief Attaches an `ideam_help_topic_id` metadata key onto `p_control`.
 */
inline void attach_help_topic(godot::Control *p_control, const godot::StringName &p_topic_id) {
    if (p_control && p_topic_id != godot::StringName()) {
        p_control->set_meta(META_HELP_TOPIC_ID, godot::String(p_topic_id));
    }
}

/**
 * @brief Attaches an `ideam_semantic_tags` array onto `p_control`.
 */
inline void attach_semantic_tags(godot::Control *p_control, const godot::PackedStringArray &p_tags) {
    if (p_control && !p_tags.is_empty()) {
        p_control->set_meta(META_SEMANTIC_TAGS, p_tags);
    }
}

/**
 * @brief Dispatches contextual help for `p_control` through `p_context->request_help()`.
 * @param p_control Target control carrying optional topic/selector metadata (may be `nullptr`).
 * @param p_context Active `ToolContext` routing the help request.
 * @param p_fallback_tool_id Topic ID used when `p_control` lacks `ideam_help_topic_id` metadata.
 * @return `true` if a registered `ToolHelpHandler` consumed the request.
 */
inline bool request_control_help(
        godot::Control *p_control,
        const godot::Ref<ToolContext> &p_context,
        const godot::StringName &p_fallback_tool_id = godot::StringName()) {
    godot::StringName topic_id = p_fallback_tool_id;
    godot::String selector;
    if (p_control) {
        if (p_control->has_meta(META_HELP_TOPIC_ID)) {
            topic_id = godot::StringName(godot::String(p_control->get_meta(META_HELP_TOPIC_ID)));
        }
        if (p_control->has_meta(META_UI_SELECTOR)) {
            selector = godot::String(p_control->get_meta(META_UI_SELECTOR));
        }
    }
    if (p_context.is_valid()) {
        return p_context->request_help(topic_id, selector);
    }
    return false;
}

} // namespace domain_tool

} // namespace ideam::godot_ext
