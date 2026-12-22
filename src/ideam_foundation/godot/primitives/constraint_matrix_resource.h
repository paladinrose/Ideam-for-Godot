#pragma once

/**
 * @file constraint_matrix_resource.h
 * @brief Tier 0 Godot `Resource` representing an N-axis categorical intersection grid mapping
 *        cells to required/admitted/rejected tag gates and bounded parameter envelopes.
 *
 * @note Layer: `ideam_foundation/godot/primitives/`.
 * @note Thread-safety: Mutate and query on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable N-axis categorical matrix gating semantic tags and bounded parameter envelopes.
 */
class IDEAM_FOUNDATION_API ConstraintMatrixResource : public godot::Resource {
    GDCLASS(ConstraintMatrixResource, godot::Resource)

private:
    godot::String matrix_name_ = "Default Constraint Matrix";
    godot::Array axes_;
    godot::Dictionary cells_;

protected:
    static void _bind_methods();

public:
    ConstraintMatrixResource() = default;
    ~ConstraintMatrixResource() override = default;

    /** @brief Sets the human-readable matrix label. */
    void set_matrix_name(const godot::String &p_name);
    /** @brief Returns the human-readable matrix label. */
    [[nodiscard]] godot::String get_matrix_name() const { return matrix_name_; }

    /** @brief Replaces the axis definition array (`{ "name": StringName, "values": PackedStringArray }`). */
    void set_axes(const godot::Array &p_axes);
    /** @brief Returns the axis definition array. */
    [[nodiscard]] godot::Array get_axes() const { return axes_; }

    /** @brief Replaces the canonical-key cell rule dictionary. */
    void set_cells(const godot::Dictionary &p_cells);
    /** @brief Returns the canonical-key cell rule dictionary. */
    [[nodiscard]] godot::Dictionary get_cells() const { return cells_; }

    /** @brief Adds or replaces a named axis with its ordered categorical values. */
    void define_axis(const godot::StringName &p_axis_name, const godot::PackedStringArray &p_values);
    /** @brief Removes an axis by name; returns `true` if removed. */
    bool remove_axis(const godot::StringName &p_axis_name);
    /** @brief Returns the number of defined axes. */
    [[nodiscard]] int get_axis_count() const;
    /** @brief Returns ordered axis names. */
    [[nodiscard]] godot::PackedStringArray get_axis_names() const;
    /** @brief Returns allowed values for `p_axis_name`. */
    [[nodiscard]] godot::PackedStringArray get_axis_values(const godot::StringName &p_axis_name) const;

    /** @brief Builds the canonical pipe-delimited lookup key (`"v0|v1|..."`) for coordinates. */
    [[nodiscard]] godot::String make_cell_key(const godot::PackedStringArray &p_coordinates) const;

    /** @brief Configures required, admitted, and rejected tag gates on the specified matrix cell. */
    void set_cell_tag_gates(
            const godot::PackedStringArray &p_coordinates,
            const godot::PackedStringArray &p_required_tags,
            const godot::PackedStringArray &p_admitted_tags,
            const godot::PackedStringArray &p_rejected_tags,
            bool p_strict_admitted = false);

    /** @brief Sets a bounded `(min, default, max)` scalar envelope on the specified matrix cell. */
    void set_cell_parameter_envelope(
            const godot::PackedStringArray &p_coordinates,
            const godot::StringName &p_param_name,
            float p_min_value,
            float p_default_value,
            float p_max_value);

    /** @brief Returns `true` if rules have been authored for `p_coordinates`. */
    [[nodiscard]] bool has_cell(const godot::PackedStringArray &p_coordinates) const;
    /** @brief Returns a copy of the stored cell dictionary for `p_coordinates` (or empty if missing). */
    [[nodiscard]] godot::Dictionary get_cell_data(const godot::PackedStringArray &p_coordinates) const;

    /**
     * @brief Evaluates candidate tags against a cell's tag gates.
     *
     * Undefined cells return `true` (unconstrained by default).
     */
    [[nodiscard]] bool evaluate_tags(
            const godot::PackedStringArray &p_coordinates,
            const godot::PackedStringArray &p_candidate_tags) const;

    /** @brief Returns `true` if `p_param_name` has an envelope defined on `p_coordinates`. */
    [[nodiscard]] bool has_parameter_envelope(
            const godot::PackedStringArray &p_coordinates,
            const godot::StringName &p_param_name) const;

    /** @brief Returns `Vector3(min, default, max)` for `p_param_name`, or `(0, 0, 1)` if undefined. */
    [[nodiscard]] godot::Vector3 get_parameter_envelope(
            const godot::PackedStringArray &p_coordinates,
            const godot::StringName &p_param_name) const;

    /** @brief Clamps `p_value` to the cell's envelope for `p_param_name` (returns `p_value` if undefined). */
    [[nodiscard]] float clamp_parameter(
            const godot::PackedStringArray &p_coordinates,
            const godot::StringName &p_param_name,
            float p_value) const;

    /** @brief Samples a deterministic float within the cell's envelope for `p_param_name`. */
    [[nodiscard]] float sample_parameter(
            const godot::PackedStringArray &p_coordinates,
            const godot::StringName &p_param_name,
            int64_t p_seed) const;

    /** @brief Clears all axes and cells from this matrix. */
    void clear_matrix();
};

} // namespace ideam::godot_ext
