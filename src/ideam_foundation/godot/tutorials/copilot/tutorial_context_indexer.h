#pragma once

/**
 * @file tutorial_context_indexer.h
 * @brief Co-Pilot Layer indexer aggregating active plugins, 5-tier tool schemas, and tutorials.
 *
 * Indexes active Ideam ecosystem plugins from `res://.ideam_registry.cfg`, tool catalog
 * schemas from `ToolRegistry::export_tool_catalog_schema()`, and registered `TutorialResource`
 * entries resolved by tutorial ID or help topic ID.
 *
 * @note Thread-safety: Queries `ToolRegistry` and Godot `ConfigFile`; call on the main thread.
 */

#include "export.h"
#include "godot/tools/tool_registry.h"
#include "godot/tutorials/resources/tutorial_resource.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Maintains searchable tutorial registrations and builds live ecosystem context snapshots.
 */
class IDEAM_FOUNDATION_API TutorialContextIndexer : public godot::RefCounted {
    GDCLASS(TutorialContextIndexer, godot::RefCounted)

private:
    std::vector<godot::Ref<TutorialResource>> tutorials_;

protected:
    static void _bind_methods();

public:
    TutorialContextIndexer() = default;
    ~TutorialContextIndexer() override = default;

    /** @brief Registers or replaces a `TutorialResource` keyed by `tutorial_id`. */
    void register_tutorial(const godot::Ref<TutorialResource> &p_tutorial);
    /** @brief Unregisters any tutorial matching `p_tutorial_id`. */
    void unregister_tutorial(const godot::StringName &p_tutorial_id);
    /** @brief Clears all registered tutorials from the indexer. */
    void clear_tutorials();

    /** @brief Finds a registered `TutorialResource` by exact `tutorial_id`, or returns null. */
    [[nodiscard]] godot::Ref<TutorialResource> find_tutorial_by_id(const godot::StringName &p_tutorial_id) const;

    /** @brief Finds a registered `TutorialResource` matching `p_help_topic_id` or `tutorial_id`. */
    [[nodiscard]] godot::Ref<TutorialResource> find_tutorial_for_help_topic(
            const godot::StringName &p_help_topic_id) const;

    /** @brief Reads active Ideam plugin names from `res://.ideam_registry.cfg`. */
    [[nodiscard]] godot::PackedStringArray get_active_ecosystem_plugins() const;

    /** @brief Builds a JSON-friendly dictionary summarizing active plugins, tools, and tutorials. */
    [[nodiscard]] godot::Dictionary build_context_snapshot() const;
};

} // namespace ideam::godot_ext
