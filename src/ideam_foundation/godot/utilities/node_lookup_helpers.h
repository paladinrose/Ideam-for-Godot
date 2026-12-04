#pragma once

/**
 * @file node_lookup_helpers.h
 * @brief Shared scene-tree node and reflected property lookup helpers for foundation utilities.
 */

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext::detail {

/**
 * @brief Resolves a node relative to `p_root`, treating `"root"` as `p_root` itself.
 * @param p_root Root node to search from.
 * @param p_path Relative node path string, or `"root"` to select `p_root`.
 * @return Resolved node pointer, or `nullptr` if not found.
 */
[[nodiscard]] inline godot::Node *resolve_relative_node(
        godot::Node *p_root,
        const godot::String &p_path) {
    if (!p_root || p_path.is_empty()) {
        return nullptr;
    }
    if (p_path == godot::String("root")) {
        return p_root;
    }
    const godot::NodePath node_path(p_path);
    if (p_root->has_node(node_path)) {
        return p_root->get_node<godot::Node>(node_path);
    }
    return nullptr;
}

/**
 * @brief Checks whether `p_object` exposes a reflected property named `p_property`.
 * @param p_object Target Godot object.
 * @param p_property Property name to test.
 * @return `true` if `p_property` exists in `p_object->get_property_list()`.
 */
[[nodiscard]] inline bool object_has_property(
        const godot::Object *p_object,
        const godot::StringName &p_property) {
    if (!p_object) {
        return false;
    }
    const godot::TypedArray<godot::Dictionary> prop_list = p_object->get_property_list();
    for (int64_t i = 0; i < prop_list.size(); ++i) {
        const godot::Dictionary dict = prop_list[i];
        if (dict.get("name", godot::StringName()) == p_property) {
            return true;
        }
    }
    return false;
}

} // namespace ideam::godot_ext::detail
