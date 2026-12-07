#pragma once

/**
 * @file blueprint_core.h
 * @brief Pure C++26 Multi-Layer CAD Architectural Floorplan Kernel (`src/ideam_spatial/core/design/`).
 *
 * Represents architectural floorplans across 4 linked reactive CAD layers with automatic
 * line-weight rules and a color-blind-safe (Okabe-Ito) palette table:
 *   1. `LAYER_SPACES` (`0`): Room/courtyard polygons, thin line weight (`1.25px`).
 *   2. `LAYER_WALLS` (`1`): Automatically classifies wall segments at a 4-foot (`1.2192m`)
 *      section cut into Exterior Heavy (`3.5px`, `0.30m`) vs. Interior Partition (`2.2px`, `0.15m`).
 *   3. `LAYER_FEATURES_AND_APERTURES` (`2`): Door, Window, Archway, Stair, and Fixture symbols
 *      synced to a central Map Key (`BlueprintMapKeyEntryPOD`) and emitting `ApertureCutoutPod`s.
 *   4. `LAYER_LABELS_AND_MEASUREMENTS` (`3`): Live dimensional annotations (`length`, `area_sq_meters`).
 *
 * @note Layer isolation: Pure C++26 STL/GLM with zero `godot_cpp` dependencies.
 */

#include "export.h"
#include "core/design/structure_layout_solver.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ideam::core {

/**
 * @brief Architectural CAD floorplan layer index.
 */
enum class BlueprintLayerType : uint8_t {
    LAYER_SPACES                    = 0,
    LAYER_WALLS                     = 1,
    LAYER_FEATURES_AND_APERTURES    = 2,
    LAYER_LABELS_AND_MEASUREMENTS   = 3,
    COUNT                           = 4
};

/**
 * @brief Architectural aperture or fixture symbol category on `LAYER_FEATURES_AND_APERTURES`.
 */
enum class BlueprintFeatureSymbolType : uint8_t {
    SYMBOL_DOOR_SINGLE  = 0,
    SYMBOL_DOOR_DOUBLE  = 1,
    SYMBOL_WINDOW_SASH  = 2,
    SYMBOL_ARCHWAY      = 3,
    SYMBOL_STAIR_RUN    = 4,
    SYMBOL_FIXTURE_PROP = 5
};

/**
 * @brief Color-blind-safe (Okabe-Ito) RGBA color and automatic CAD stroke weight per layer.
 *
 * @note Alignment: `alignas(16)`, trivially copyable, 32 bytes.
 */
struct alignas(16) BlueprintLayerVisualStylePOD {
    glm::vec4 color_rgba         = glm::vec4(0.0f, 0.45f, 0.70f, 1.0f); ///< 16B (0..16)
    float     stroke_weight_px   = 1.5f;                                  ///< 4B (16..20)
    float     section_cut_height = 1.2192f;                               ///< 4B (20..24): 4-foot section cut
    uint8_t   reserved[8]        = {};                                    ///< 8B (24..32) -> 32B total
};
static_assert(std::is_trivially_copyable_v<BlueprintLayerVisualStylePOD>, "BlueprintLayerVisualStylePOD must be trivially copyable.");
static_assert(sizeof(BlueprintLayerVisualStylePOD) == 32, "BlueprintLayerVisualStylePOD must be 32 bytes.");

/**
 * @brief Closed 2D room/courtyard polygon on `LAYER_SPACES`.
 */
struct BlueprintSpacePolygonPOD {
    uint32_t               space_id          = 0;
    uint32_t               semantic_role_id  = SEMANTIC_ROLE_ASSEMBLY_ROOM;
    uint32_t               nuclear_seme_mask = 0u;
    std::string            room_name;
    std::vector<glm::vec2> vertices_2d;      ///< Closed CCW 2D polygon in meters `(X, Z)`.
    float                  floor_elevation   = 0.0f;
    float                  ceiling_height    = 3.0f;
    float                  computed_area_sqm = 0.0f;
};

/**
 * @brief Classified exterior or interior partition wall segment on `LAYER_WALLS`.
 *
 * @note Alignment: `alignas(16)`, trivially copyable, 48 bytes.
 */
struct alignas(16) BlueprintWallSegmentPOD {
    uint32_t  wall_id          = 0;           ///< 4B (0..4)
    uint32_t  space_a_id       = 0xFFFFFFFFu; ///< 4B (4..8)
    uint32_t  space_b_id       = 0xFFFFFFFFu; ///< 4B (8..12): `0xFFFFFFFFu` if exterior wall.
    float     thickness_meters = 0.30f;       ///< 4B (12..16)
    glm::vec2 start_2d         = glm::vec2(0.0f); ///< 8B (16..24)
    glm::vec2 end_2d           = glm::vec2(0.0f); ///< 8B (24..32)
    float     height_meters    = 3.0f;        ///< 4B (32..36)
    float     stroke_weight_px = 3.5f;        ///< 4B (36..40)
    uint8_t   is_exterior      = 1u;          ///< 1B (40)
    uint8_t   reserved[7]      = {};          ///< 7B (41..48) -> 48B total
};
static_assert(std::is_trivially_copyable_v<BlueprintWallSegmentPOD>, "BlueprintWallSegmentPOD must be trivially copyable.");
static_assert(sizeof(BlueprintWallSegmentPOD) == 48, "BlueprintWallSegmentPOD must be 48 bytes.");

/**
 * @brief Door/window/archway/fixture placement on `LAYER_FEATURES_AND_APERTURES`.
 *
 * @note Alignment: `alignas(16)`, trivially copyable, 48 bytes.
 */
struct alignas(16) BlueprintFeatureSymbolPOD {
    uint32_t                   feature_id      = 0;           ///< 4B (0..4)
    uint32_t                   host_wall_id    = 0xFFFFFFFFu; ///< 4B (4..8)
    uint32_t                   map_key_code    = 0;           ///< 4B (8..12)
    float                      width_meters    = 0.90f;       ///< 4B (12..16)
    glm::vec2                  position_2d     = glm::vec2(0.0f); ///< 8B (16..24)
    float                      height_meters   = 2.10f;       ///< 4B (24..28)
    float                      sill_elevation  = 0.0f;        ///< 4B (28..32)
    BlueprintFeatureSymbolType symbol_type     = BlueprintFeatureSymbolType::SYMBOL_DOOR_SINGLE; ///< 1B (32)
    uint8_t                    reserved[15]    = {};          ///< 15B (33..48) -> 48B total
};
static_assert(std::is_trivially_copyable_v<BlueprintFeatureSymbolPOD>, "BlueprintFeatureSymbolPOD must be trivially copyable.");
static_assert(sizeof(BlueprintFeatureSymbolPOD) == 48, "BlueprintFeatureSymbolPOD must be 48 bytes.");

/**
 * @brief Legend / Map Key entry summarizing counts per aperture symbol type.
 */
struct BlueprintMapKeyEntryPOD {
    uint32_t                   map_key_code   = 0;
    BlueprintFeatureSymbolType symbol_type    = BlueprintFeatureSymbolType::SYMBOL_DOOR_SINGLE;
    std::string                symbol_label;
    uint32_t                   instance_count = 0;
};

/**
 * @brief Dimensional label and area measurement on `LAYER_LABELS_AND_MEASUREMENTS`.
 */
struct BlueprintMeasurementAnnotationPOD {
    uint32_t    annotation_id = 0;
    uint32_t    target_id     = 0;
    glm::vec2   anchor_2d     = glm::vec2(0.0f);
    float       measured_val  = 0.0f;
    std::string label_text;
};

/**
 * @brief Multi-layer reactive CAD blueprint kernel extruding 2D floorplans into 3D `StructureLayoutSolver` nodes.
 */
class IDEAM_SPATIAL_API ArchitecturalBlueprintCore {
private:
    static constexpr float FOUR_FOOT_SECTION_CUT_METERS = 1.2192f;

    std::vector<BlueprintSpacePolygonPOD> spaces_;
    std::vector<BlueprintWallSegmentPOD> walls_;
    std::vector<BlueprintFeatureSymbolPOD> features_;
    std::vector<BlueprintMapKeyEntryPOD> map_key_;
    std::vector<BlueprintMeasurementAnnotationPOD> annotations_;

    [[nodiscard]] static float compute_polygon_area_2d(std::span<const glm::vec2> p_verts) noexcept;
    [[nodiscard]] static bool are_segments_collinear_shared(
        const glm::vec2 &p_a0,
        const glm::vec2 &p_a1,
        const glm::vec2 &p_b0,
        const glm::vec2 &p_b1,
        float p_tol = 0.05f
    ) noexcept;

public:
    ArchitecturalBlueprintCore() = default;
    ~ArchitecturalBlueprintCore() = default;

    /** @brief Clears all spaces, walls, features, map-key entries, and annotations. */
    void clear() noexcept;

    /** @brief Returns the Okabe-Ito color and stroke weight for `p_layer`. */
    [[nodiscard]] static BlueprintLayerVisualStylePOD get_layer_visual_style(
        BlueprintLayerType p_layer,
        bool p_is_exterior_wall = true
    ) noexcept;

    /** @brief Appends a closed 2D room polygon and rebuilds reactive wall and label layers. */
    uint32_t add_space_polygon(
        std::string_view p_room_name,
        std::span<const glm::vec2> p_vertices_2d,
        uint32_t p_semantic_role_id = SEMANTIC_ROLE_ASSEMBLY_ROOM,
        uint32_t p_nuclear_seme_mask = 0u,
        float p_floor_elevation = 0.0f,
        float p_ceiling_height = 3.0f
    );

    /** @brief Appends a door/window/archway/fixture symbol and updates map-key counts. */
    uint32_t add_feature_symbol(
        BlueprintFeatureSymbolType p_type,
        const glm::vec2 &p_position_2d,
        float p_width_meters = 0.90f,
        float p_height_meters = 2.10f,
        float p_sill_elevation = 0.0f,
        std::string_view p_map_key_label = {}
    );

    /**
     * @brief Rebuilds `LAYER_WALLS`, `LAYER_FEATURES_AND_APERTURES` Map Key counts, and
     *        `LAYER_LABELS_AND_MEASUREMENTS` reactively from `spaces_` and `features_`.
     */
    void rebuild_reactive_layers();

    /**
     * @brief Extrudes the 4-layer CAD floorplan into 3D `StructureNodePod` rooms, floors,
     *        walls, and `ApertureCutoutPod` boolean cutouts inside `r_solver`.
     */
    void extrude_to_structure_layout(StructureLayoutSolver &r_solver) const;

    /** @brief Returns all authored 2D space polygons. */
    [[nodiscard]] const std::vector<BlueprintSpacePolygonPOD> &spaces() const noexcept { return spaces_; }
    /** @brief Returns all derived exterior and interior wall segments. */
    [[nodiscard]] const std::vector<BlueprintWallSegmentPOD> &walls() const noexcept { return walls_; }
    /** @brief Returns all authored aperture/fixture feature symbols. */
    [[nodiscard]] const std::vector<BlueprintFeatureSymbolPOD> &features() const noexcept { return features_; }
    /** @brief Returns the derived feature map-key legend entries. */
    [[nodiscard]] const std::vector<BlueprintMapKeyEntryPOD> &map_key() const noexcept { return map_key_; }
    /** @brief Returns all derived area and dimension annotations. */
    [[nodiscard]] const std::vector<BlueprintMeasurementAnnotationPOD> &annotations() const noexcept {
        return annotations_;
    }
};

} // namespace ideam::core
