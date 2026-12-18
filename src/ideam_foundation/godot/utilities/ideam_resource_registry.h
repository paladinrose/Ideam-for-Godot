#pragma once

/**
 * @file ideam_resource_registry.h
 * @brief Thread-safe, non-owning identity and property-link-type registry for trans-environment IdeamResourceLink resolution.
 *
 * Maps stable 64-bit identifiers (stored on target resources via `"_ideam_stable_id"` object metadata)
 * to weak Godot `ObjectID`s so runtime-spawned and JSON-deserialized resources resolve without
 * strong `Ref<Resource>` reference cycles.
 *
 * @note Thread-safety: Internal maps are guarded by a mutex; Godot `ObjectDB` and `Resource`
 *       mutations must occur on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Central registry for weak runtime resource identity (`_ideam_stable_id`) and typed link metadata.
 */
class IDEAM_FOUNDATION_API IdeamResourceRegistry {
public:
    static constexpr const char *STABLE_ID_META_KEY = "_ideam_stable_id";
    static constexpr const char *LEGACY_STABLE_ID_META_KEY = "ideam_stable_id";

    /**
     * @brief Formats a masked 53-bit stable ID as a canonical `"0x..."` hex string (or empty if `0`).
     */
    [[nodiscard]] static godot::String format_stable_id_hex(uint64_t p_stable_id);

    /**
     * @brief Parses a `Variant` (`INT` or `"0x..."` / decimal `STRING`) into a masked 53-bit stable ID (or `0`).
     */
    [[nodiscard]] static uint64_t parse_stable_id_variant(const godot::Variant &p_value);

    /**
     * @brief Reads `_ideam_stable_id` (falling back to legacy `ideam_stable_id`) from `p_resource`, or returns `0`.
     */
    [[nodiscard]] static uint64_t read_stable_id_meta(const godot::Resource *p_resource);

    /**
     * @brief Ensures `p_resource` has a non-zero `"_ideam_stable_id"` metadata entry and registers its `ObjectID`.
     * @param p_resource Target resource pointer (no-op returning 0 if null).
     * @param p_preferred_id Optional explicit ID (used when restoring from JSON/save files).
     * @return Assigned or existing non-zero stable ID, or `0` on null input.
     */
    static uint64_t ensure_stable_id(godot::Resource *p_resource, uint64_t p_preferred_id = 0u);

    /**
     * @brief Convenience wrapper accepting a `Ref<Resource>`.
     */
    static uint64_t register_resource(const godot::Ref<godot::Resource> &p_resource, uint64_t p_preferred_id = 0u);

    /**
     * @brief Removes `p_stable_id` from the weak live-object lookup table.
     */
    static void unregister_id(uint64_t p_stable_id);

    /**
     * @brief Resolves a live `Resource` by `p_stable_id` via `ObjectDB`, lazily pruning dead entries.
     */
    [[nodiscard]] static godot::Ref<godot::Resource> find_by_id(uint64_t p_stable_id);

    /**
     * @brief Returns all currently live registered resources matching `p_expected_class` (or all if empty).
     */
    [[nodiscard]] static godot::TypedArray<godot::Resource> list_live_resources(
            const godot::StringName &p_expected_class = godot::StringName());

    /**
     * @brief Registers the expected target class for an `IdeamResourceLink` (or array) property.
     */
    static void register_property_link_type(
            const godot::StringName &p_owner_class,
            const godot::StringName &p_property_name,
            const godot::StringName &p_expected_class);

    /**
     * @brief Resolves the expected target class for `p_owner_class::p_property_name`, walking parent classes.
     */
    [[nodiscard]] static godot::StringName get_property_link_type(
            const godot::StringName &p_owner_class,
            const godot::StringName &p_property_name);

    /**
     * @brief Clears all registry state during module teardown.
     */
    static void clear();
};

} // namespace ideam::godot_ext
