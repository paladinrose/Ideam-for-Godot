#pragma once

/**
 * @file theme_registry.h
 * @brief Persistent Godot `Resource` storing discovered 2D `Theme` resource paths.
 *
 * @note Thread-safety: Resource mutations and `ResourceLoader`/`ResourceSaver` calls must occur on the main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Persistent catalog of 2D Godot `Theme` resource paths used by `ThemeSelector`.
 */
class IDEAM_FOUNDATION_API ThemeRegistry : public godot::Resource {
    GDCLASS(ThemeRegistry, godot::Resource)

private:
    godot::TypedArray<godot::String> theme_paths_;

protected:
    static void _bind_methods();

public:
    ThemeRegistry() = default;
    ~ThemeRegistry() override = default;

    /** @brief Replaces the list of registered `Theme` resource paths. */
    void set_theme_paths(const godot::TypedArray<godot::String> &p_paths);
    /** @brief Returns the registered `Theme` resource paths. */
    [[nodiscard]] godot::TypedArray<godot::String> get_theme_paths() const;

    /** @brief Appends `p_path` if non-empty and not already present in `theme_paths`. */
    void add_theme_path(const godot::String &p_path);

    /**
     * @brief Loads a `ThemeRegistry` from `p_registry_path`, or instantiates a fresh registry if absent.
     * @param p_registry_path Godot resource path (e.g., `res://...`).
     * @return Loaded or newly instantiated `ThemeRegistry`.
     */
    [[nodiscard]] static godot::Ref<ThemeRegistry> load_registry(const godot::String &p_registry_path);

    /**
     * @brief Saves this registry to `p_registry_path` via `ResourceSaver`.
     * @param p_registry_path Destination Godot resource path.
     */
    void save_registry(const godot::String &p_registry_path);
};

} // namespace ideam::godot_ext
