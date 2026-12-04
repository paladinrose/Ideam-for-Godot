#pragma once

/**
 * @file node_retargeter.h
 * @brief Declarative Resource that binds source nodes onto reflected properties of destination nodes.
 *
 * @note Thread-safety: Scene-tree property mutation must execute on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Stores parallel node-path mappings that assign source nodes to destination node properties.
 */
class IDEAM_FOUNDATION_API NodeRetargeter : public godot::Resource {
    GDCLASS(NodeRetargeter, godot::Resource)

private:
    godot::TypedArray<godot::String> source_targets_;
    godot::TypedArray<godot::String> destinations_;
    godot::TypedArray<godot::String> destination_retarget_properties_;

protected:
    static void _bind_methods();

public:
    NodeRetargeter()           = default;
    ~NodeRetargeter() override = default;

    /**
     * @brief Sets the array of source node paths (relative to `source_root`, or `"root"`).
     */
    void set_source_targets(const godot::TypedArray<godot::String> &p_targets);

    /**
     * @brief Returns the configured source node paths.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_source_targets() const;

    /**
     * @brief Sets the array of destination node paths (relative to `destination_root`, or `"root"`).
     */
    void set_destinations(const godot::TypedArray<godot::String> &p_destinations);

    /**
     * @brief Returns the configured destination node paths.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_destinations() const;

    /**
     * @brief Sets the destination property names that receive the resolved source node references.
     */
    void set_destination_retarget_properties(const godot::TypedArray<godot::String> &p_properties);

    /**
     * @brief Returns the configured destination property names.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_destination_retarget_properties() const;

    /**
     * @brief Appends a new retarget mapping entry.
     * @param p_source Relative path under `source_root` (or `"root"`).
     * @param p_destination Relative path under `destination_root` (or `"root"`).
     * @param p_destination_property Reflected property name on the destination node.
     */
    void add_retarget(
            const godot::String &p_source,
            const godot::String &p_destination,
            const godot::String &p_destination_property);

    /**
     * @brief Removes the mapping entry at index `p_id` if in range.
     * @param p_id Zero-based entry index.
     */
    void remove_retarget_at(int p_id);

    /**
     * @brief Applies all valid retarget mappings between `p_source_root` and `p_destination_root`.
     * @param p_source_root Root node used to resolve `source_targets`.
     * @param p_destination_root Root node used to resolve `destinations`.
     */
    void retarget(godot::Node *p_source_root, godot::Node *p_destination_root);

    /**
     * @brief Clears destination properties that currently point to their mapped source node.
     * @param p_source_root Root node used to resolve `source_targets`.
     * @param p_destination_root Root node used to resolve `destinations`.
     */
    void clear_set_targets(godot::Node *p_source_root, godot::Node *p_destination_root);
};

} // namespace ideam::godot_ext
