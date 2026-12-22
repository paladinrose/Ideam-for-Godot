#pragma once

/**
 * @file parametric_modifier_schema.h
 * @brief Tier 0 Godot `Resource` defining named boolean flags, bounded scalar dials, and
 *        stepped integer modifiers with hybrid schema + typed dictionary handshake.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate and invoke bound methods on the Godot main thread;
 *       the compiled `ModifierFieldPOD` vector is safe for lock-free worker reads.
 */

#include "export.h"
#include "core/primitives/parametric_modifier_core.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Serializable schema and validated dictionary handshake for project-wide or local modifier dials.
 */
class IDEAM_FOUNDATION_API ParametricModifierSchema : public godot::Resource {
    GDCLASS(ParametricModifierSchema, godot::Resource)

public:
    enum FieldKind : int32_t {
        FIELD_BOOL   = 0, ///< Binary boolean flag.
        FIELD_SCALAR = 1, ///< Continuous bounded floating-point dial.
        FIELD_INT    = 2  ///< Discrete bounded integer dial.
    };

    enum ModifierScope : int32_t {
        SCOPE_PROJECT_GLOBAL = 0, ///< Project-wide baseline dial.
        SCOPE_LOCAL_OVERRIDE = 1  ///< Local scene/cluster/entity override dial.
    };

private:
    godot::String schema_name_ = "Default Modifier Schema";
    int default_scope_ = SCOPE_PROJECT_GLOBAL;
    godot::Array fields_;
    godot::Dictionary active_values_;

    [[nodiscard]] int _find_field_index(const godot::StringName &p_name) const;
    [[nodiscard]] ideam::core::primitives::ModifierFieldPOD _field_dict_to_pod(const godot::Dictionary &p_dict) const;
    [[nodiscard]] godot::Variant _coerce_field_value(const godot::Dictionary &p_field, const godot::Variant &p_raw) const;

protected:
    static void _bind_methods();

public:
    ParametricModifierSchema() = default;
    ~ParametricModifierSchema() override = default;

    /** @brief Sets the human-readable schema label. */
    void set_schema_name(const godot::String &p_name);
    /** @brief Returns the human-readable schema label. */
    [[nodiscard]] godot::String get_schema_name() const { return schema_name_; }

    /** @brief Sets the default resolution scope for newly defined fields. */
    void set_default_scope(int p_scope);
    /** @brief Returns the default resolution scope. */
    [[nodiscard]] int get_default_scope() const { return default_scope_; }

    /** @brief Replaces the field definition array. */
    void set_fields(const godot::Array &p_fields);
    /** @brief Returns the field definition array. */
    [[nodiscard]] godot::Array get_fields() const { return fields_; }

    /** @brief Replaces active modifier values, sanitizing them against `fields`. */
    void set_active_values(const godot::Dictionary &p_values);
    /** @brief Returns the current sanitized active modifier dictionary. */
    [[nodiscard]] godot::Dictionary get_active_values() const { return active_values_; }

    /** @brief Defines or updates a named boolean flag. */
    void define_bool_flag(
            const godot::StringName &p_name,
            bool p_default_value = false,
            int p_scope = SCOPE_PROJECT_GLOBAL,
            const godot::String &p_description = godot::String());

    /** @brief Defines or updates a named bounded floating-point scalar dial. */
    void define_scalar_dial(
            const godot::StringName &p_name,
            float p_min_value = 0.0f,
            float p_default_value = 0.5f,
            float p_max_value = 1.0f,
            float p_step = 0.0f,
            int p_scope = SCOPE_PROJECT_GLOBAL,
            const godot::String &p_description = godot::String());

    /** @brief Defines or updates a named bounded integer dial. */
    void define_int_dial(
            const godot::StringName &p_name,
            int p_min_value = 0,
            int p_default_value = 0,
            int p_max_value = 10,
            int p_scope = SCOPE_PROJECT_GLOBAL,
            const godot::String &p_description = godot::String());

    /** @brief Removes a field definition by name; returns `true` if removed. */
    bool remove_field(const godot::StringName &p_name);
    /** @brief Returns `true` if `p_name` is defined in this schema. */
    [[nodiscard]] bool has_field(const godot::StringName &p_name) const;
    /** @brief Returns the number of defined fields. */
    [[nodiscard]] int get_field_count() const;
    /** @brief Returns ordered field names. */
    [[nodiscard]] godot::PackedStringArray get_field_names() const;
    /** @brief Returns a copy of the field definition dictionary for `p_name`. */
    [[nodiscard]] godot::Dictionary get_field_definition(const godot::StringName &p_name) const;

    /** @brief Returns a new dictionary populated with every field's default value. */
    [[nodiscard]] godot::Dictionary build_default_dictionary() const;
    /** @brief Returns a full dictionary matching the schema with `p_overrides` coerced/clamped. */
    [[nodiscard]] godot::Dictionary validate_and_coerce(const godot::Dictionary &p_overrides) const;
    /** @brief Layers `p_local_overrides` over `p_base_values` and returns a sanitized dictionary. */
    [[nodiscard]] godot::Dictionary merge_overrides(
            const godot::Dictionary &p_base_values,
            const godot::Dictionary &p_local_overrides) const;

    /** @brief Sets a boolean flag value in `active_values`. */
    void set_bool_value(const godot::StringName &p_name, bool p_value);
    /** @brief Reads a boolean flag value from `active_values` (falling back to field default). */
    [[nodiscard]] bool get_bool_value(const godot::StringName &p_name) const;

    /** @brief Sets a scalar/integer dial value in `active_values` (clamped and snapped). */
    void set_scalar_value(const godot::StringName &p_name, float p_value);
    /** @brief Reads a scalar/integer dial value from `active_values` (falling back to field default). */
    [[nodiscard]] float get_scalar_value(const godot::StringName &p_name) const;

    /** @brief Returns ordered field values normalized into `[0.0, 1.0]` (`active_values` when `p_values` is empty). */
    [[nodiscard]] godot::PackedFloat32Array get_normalized_dial_vector(
            const godot::Dictionary &p_values = godot::Dictionary()) const;

    /** @brief Removes all field definitions and clears `active_values`. */
    void clear_schema();

    /** @brief Compiles field definitions into a pure C++26 `ModifierFieldPOD` vector. */
    [[nodiscard]] std::vector<ideam::core::primitives::ModifierFieldPOD> compile_pods() const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::ParametricModifierSchema::FieldKind);
VARIANT_ENUM_CAST(ideam::godot_ext::ParametricModifierSchema::ModifierScope);
