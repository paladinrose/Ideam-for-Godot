#pragma once

/**
 * @file audio_task_helpers.h
 * @brief Shared DRY grant-resolution and UI property helpers for `ideam_presentation/core/audio/`
 *        task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/i_native_task.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <cstdint>

namespace ideam::core::audio::detail {

[[nodiscard]] inline const GrantPartPOD *resolve_primary_grant_part(
    const TaskContextPOD &p_ctx,
    uint32_t p_buf_id
) noexcept {
    if (p_buf_id != INVALID_ID) {
        return p_ctx.get_grant_part(p_buf_id);
    }
    if (p_ctx.grant && p_ctx.grant->part_count > 0) {
        return &p_ctx.grant->parts[0];
    }
    return nullptr;
}

inline void add_buffer_ui_prop(godot::Array &r_props, const char *p_name) {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = godot::Variant::INT;
    d["hint_string"] = "buffer_option";
    r_props.push_back(d);
}

inline void add_basic_ui_prop(
    godot::Array &r_props,
    const char *p_name,
    godot::Variant::Type p_type,
    const godot::Variant &p_default,
    int p_hint = 0,
    const char *p_hint_string = ""
) {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = static_cast<int>(p_type);
    d["default"]     = p_default;
    d["hint"]        = p_hint;
    d["hint_string"] = p_hint_string;
    r_props.push_back(d);
}

} // namespace ideam::core::audio::detail
