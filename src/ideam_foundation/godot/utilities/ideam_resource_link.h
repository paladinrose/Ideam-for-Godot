#pragma once

/**
 * @file ideam_resource_link.h
 * @brief Cycle-safe, trans-environment resource link (`IdeamResourceLink`) resolving via
 *        weak `ObjectID`, `IdeamResourceRegistry` `stable_id`, Godot `uid://`, and `fallback_path`.
 *
 * Designed to eliminate circular `Ref<Resource>` serialization errors and refcount leaks across
 * Godot Editor `.tres`, Runtime on-the-fly resources, and JSON save/load pipelines.
 *
 * @note Thread-safety: Mutate and resolve on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Non-owning, serialization-safe link targeting any `godot::Resource` across Editor, Runtime, and JSON.
 */
class IDEAM_FOUNDATION_API IdeamResourceLink : public godot::Resource {
    GDCLASS(IdeamResourceLink, godot::Resource)

private:
    godot::String resource_uid;
    uint64_t stable_id = 0u;
    godot::String fallback_path;
    godot::StringName expected_class;
    godot::String display_name;

    // Transient weak handle to live ObjectDB instance (NEVER a strong Ref<Resource>).
    mutable uint64_t cached_object_id_ = 0u;

protected:
    static void _bind_methods();

public:
    IdeamResourceLink() = default;
    ~IdeamResourceLink() override = default;

    void set_resource_uid(const godot::String &p_uid);
    [[nodiscard]] godot::String get_resource_uid() const { return resource_uid; }

    void set_stable_id(int64_t p_id);
    [[nodiscard]] int64_t get_stable_id() const { return static_cast<int64_t>(stable_id); }
    [[nodiscard]] godot::String get_stable_id_hex() const;

    void set_fallback_path(const godot::String &p_path);
    [[nodiscard]] godot::String get_fallback_path() const { return fallback_path; }

    void set_expected_class(const godot::StringName &p_class);
    [[nodiscard]] godot::StringName get_expected_class() const { return expected_class; }

    void set_display_name(const godot::String &p_name);
    [[nodiscard]] godot::String get_display_name() const { return display_name; }

    /**
     * @brief Binds this link to `p_resource` without retaining a strong `Ref<Resource>`.
     */
    void bind_resource(
            const godot::Ref<godot::Resource> &p_resource,
            const godot::StringName &p_expected_class = godot::StringName());

    /**
     * @brief Clears target identifiers while preserving `expected_class`.
     */
    void clear_link();

    /**
     * @brief Returns `true` when no UID, stable ID, path, or cached object ID is bound.
     */
    [[nodiscard]] bool is_empty() const;

    /**
     * @brief Resolves the target resource (ObjectDB -> IdeamResourceRegistry -> UID -> fallback path).
     */
    [[nodiscard]] godot::Ref<godot::Resource> resolve() const;

    /**
     * @brief Typed C++ helper resolving and casting to `Ref<T>`.
     */
    template <typename T>
    [[nodiscard]] godot::Ref<T> resolve_as() const {
        return godot::Ref<T>(resolve());
    }

    /**
     * @brief Returns `true` if `p_resource` corresponds to this link by identity, stable ID, UID, or path.
     */
    [[nodiscard]] bool matches_resource(const godot::Ref<godot::Resource> &p_resource) const;

    /**
     * @brief Returns the short badge label shown in UI (`uid://...` or `#0x...`).
     */
    [[nodiscard]] godot::String get_badge_text() const;

    /**
     * @brief Returns `true` when this link carries a disk `uid://` or `fallback_path` vs. runtime-only ID.
     */
    [[nodiscard]] bool is_disk_backed() const;

    /**
     * @brief Serializes link fields to a plain JSON-compatible `Dictionary`.
     */
    [[nodiscard]] godot::Dictionary to_dictionary() const;

    /**
     * @brief Constructs an `IdeamResourceLink` from a `Dictionary` produced by `to_dictionary()`.
     */
    static godot::Ref<IdeamResourceLink> from_dictionary(const godot::Dictionary &p_dict);

    /**
     * @brief Creates a new `IdeamResourceLink` bound to `p_resource`.
     */
    static godot::Ref<IdeamResourceLink> from_resource(
            const godot::Ref<godot::Resource> &p_resource,
            const godot::StringName &p_expected_class = godot::StringName());

    /**
     * @brief Script-accessible helper registering `p_resource` into `IdeamResourceRegistry`.
     */
    static int64_t register_runtime_resource(
            const godot::Ref<godot::Resource> &p_resource,
            int64_t p_preferred_id = 0);

    /**
     * @brief Script-accessible helper listing live registered resources matching `p_expected_class`.
     */
    static godot::TypedArray<godot::Resource> list_runtime_resources(
            const godot::StringName &p_expected_class = godot::StringName());
};

} // namespace ideam::godot_ext
