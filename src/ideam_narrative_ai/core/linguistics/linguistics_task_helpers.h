#pragma once

/**
 * @file linguistics_task_helpers.h
 * @brief Shared DRY UI property and grant helpers for `ideam_narrative_ai/core/linguistics/`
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

namespace ideam::core::linguistics::detail {

/** @brief Appends an integer `buffer_option` property entry for task inspector UI matrices. */
inline void add_buffer_ui_prop(godot::Array &r_props, const char *p_name) {
    godot::Dictionary d;
    d["name"]        = p_name;
    d["type"]        = godot::Variant::INT;
    d["hint_string"] = "buffer_option";
    r_props.push_back(d);
}

/** @brief Appends a typed scalar/range property entry for task inspector UI matrices. */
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

} // namespace ideam::core::linguistics::detail
