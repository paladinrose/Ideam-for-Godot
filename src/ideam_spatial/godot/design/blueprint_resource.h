#pragma once

/**
 * @file blueprint_resource.h
 * @brief `BlueprintResource` and `BlueprintCanvas2D` wrapping `ArchitecturalBlueprintCore`
 *        (`src/ideam_spatial/godot/design/`).
 *
 * @note Thread-safety: Resource and Node2D mutations must occur on the Godot main thread.
 */

#include "export.h"
#include "core/design/blueprint_core.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Multi-layer architectural CAD floorplan resource extruding 2D spaces into 3D layout nodes.
 */
class IDEAM_SPATIAL_API BlueprintResource : public godot::Resource {
    GDCLASS(BlueprintResource, godot::Resource)

public:
    enum LayerIndex {
        LAYER_SPACES                    = 0,
        LAYER_WALLS                     = 1,
        LAYER_FEATURES_AND_APERTURES    = 2,
        LAYER_LABELS_AND_MEASUREMENTS   = 3
    };

    enum FeatureSymbolType {
        SYMBOL_DOOR_SINGLE  = 0,
        SYMBOL_DOOR_DOUBLE  = 1,
        SYMBOL_WINDOW_SASH  = 2,
        SYMBOL_ARCHWAY      = 3,
        SYMBOL_STAIR_RUN    = 4,
        SYMBOL_FIXTURE_PROP = 5
    };

private:
    float section_cut_height_meters_ = 1.2192f;
    godot::TypedArray<godot::Dictionary> serialized_spaces_;
    godot::TypedArray<godot::Dictionary> serialized_features_;
    core::ArchitecturalBlueprintCore core_blueprint_;

    void _sync_core_from_serialized();
    void _sync_serialized_from_core();

protected:
    static void _bind_methods();

public:
    BlueprintResource() = default;
    ~BlueprintResource() override = default;

    /** @brief Sets the horizontal section cut height in meters (default 4 feet = `1.2192m`). */
    void set_section_cut_height_meters(float p_height);
    /** @brief Returns the horizontal section cut height in meters. */
    [[nodiscard]] float get_section_cut_height_meters() const noexcept { return section_cut_height_meters_; }

    /** @brief Replaces serialized space polygons and rebuilds reactive CAD layers. */
    void set_spaces(const godot::TypedArray<godot::Dictionary> &p_spaces);
    /** @brief Returns serialized space polygons. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_spaces() const { return serialized_spaces_; }

    /** @brief Replaces serialized aperture/fixture feature symbols and rebuilds reactive CAD layers. */
    void set_features(const godot::TypedArray<godot::Dictionary> &p_features);
    /** @brief Returns serialized feature symbols. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_features() const { return serialized_features_; }

    /** @brief Commits `section_cut_height_meters` via `p_undo_redo` or `ToolRegistry` undo manager. */
    void commit_set_section_cut_height_meters(
        float p_new_height,
        const godot::Ref<IdeamUndoRedo> &p_undo_redo = godot::Ref<IdeamUndoRedo>()
    );

    /** @brief Appends a closed 2D room polygon and rebuilds reactive walls and annotations. */
    int add_space_polygon(
        const godot::String &p_room_name,
        const godot::PackedVector2Array &p_vertices_2d,
        int p_semantic_role_id = static_cast<int>(core::SEMANTIC_ROLE_ASSEMBLY_ROOM),
        int p_nuclear_seme_mask = 0,
        float p_floor_elevation = 0.0f,
        float p_ceiling_height = 3.0f
    );

    /** @brief Appends an aperture or fixture symbol on the blueprint. */
    int add_feature_symbol(
        int p_symbol_type,
        const godot::Vector2 &p_position_2d,
        float p_width_meters = 0.90f,
        float p_height_meters = 2.10f,
        float p_sill_elevation = 0.0f,
        const godot::String &p_map_key_label = ""
    );

    /** @brief Appends a sample rectangular room polygon for rapid prototyping. */
    void populate_sample_room();
    /** @brief Clears all spaces, walls, features, and annotations. */
    void clear_blueprint();
    /** @brief Recomputes walls, map-key counts, and area labels from spaces and features. */
    void rebuild_reactive_layers();

    /** @brief Returns the number of authored space polygons. */
    [[nodiscard]] int get_space_count() const noexcept;
    /** @brief Returns the number of derived exterior and interior wall segments. */
    [[nodiscard]] int get_wall_count() const noexcept;
    /** @brief Returns the number of authored feature/aperture symbols. */
    [[nodiscard]] int get_feature_count() const noexcept;
    /** @brief Returns the number of derived dimensional annotations. */
    [[nodiscard]] int get_annotation_count() const noexcept;

    /** @brief Returns Okabe-Ito color, stroke weight, and section cut metadata for `p_layer_index`. */
    [[nodiscard]] godot::Dictionary get_layer_style_info(int p_layer_index, bool p_is_exterior_wall = true) const;
    /** @brief Returns summary entries for the blueprint feature Map Key legend. */
    [[nodiscard]] godot::Array get_map_key_summary() const;
    /** @brief Extrudes the blueprint into a `StructureLayoutSolver` and returns node/socket/cutout counts. */
    [[nodiscard]] godot::Dictionary extrude_to_3d_layout_summary() const;

    /** @brief Returns read-only reference to the underlying `ArchitecturalBlueprintCore`. */
    [[nodiscard]] const core::ArchitecturalBlueprintCore &get_core_blueprint() const noexcept { return core_blueprint_; }
    /** @brief Returns mutable reference to the underlying `ArchitecturalBlueprintCore`. */
    [[nodiscard]] core::ArchitecturalBlueprintCore &get_core_blueprint_mut() noexcept { return core_blueprint_; }
};

/**
 * @brief `Node2D` renderer drawing a `BlueprintResource` with per-layer visibility toggles.
 */
class IDEAM_SPATIAL_API BlueprintCanvas2D : public godot::Node2D {
    GDCLASS(BlueprintCanvas2D, godot::Node2D)

private:
    godot::Ref<BlueprintResource> blueprint_;
    float pixels_per_meter_      = 32.0f;
    uint32_t visible_layer_mask_ = 0x0Fu;

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    BlueprintCanvas2D() = default;
    ~BlueprintCanvas2D() override = default;

    /** @brief Binds the `BlueprintResource` rendered by this canvas. */
    void set_blueprint(const godot::Ref<BlueprintResource> &p_blueprint);
    /** @brief Returns the bound `BlueprintResource`. */
    [[nodiscard]] godot::Ref<BlueprintResource> get_blueprint() const { return blueprint_; }

    /** @brief Sets the 2D drawing scale in pixels per meter (`>= 1.0`). */
    void set_pixels_per_meter(float p_ppm);
    /** @brief Returns the 2D drawing scale in pixels per meter. */
    [[nodiscard]] float get_pixels_per_meter() const noexcept { return pixels_per_meter_; }

    /** @brief Sets the 4-bit layer visibility bitmask (`LAYER_SPACES..LAYER_LABELS_AND_MEASUREMENTS`). */
    void set_visible_layer_mask(int p_mask);
    /** @brief Returns the 4-bit layer visibility bitmask. */
    [[nodiscard]] int get_visible_layer_mask() const noexcept { return static_cast<int>(visible_layer_mask_); }

    /** @brief Toggles visibility of a single CAD layer (`0..3`). */
    void set_layer_visible(int p_layer_index, bool p_visible);
    /** @brief Returns `true` if CAD layer `p_layer_index` (`0..3`) is visible. */
    [[nodiscard]] bool is_layer_visible(int p_layer_index) const noexcept;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::BlueprintResource::LayerIndex);
VARIANT_ENUM_CAST(ideam::godot_ext::BlueprintResource::FeatureSymbolType);
