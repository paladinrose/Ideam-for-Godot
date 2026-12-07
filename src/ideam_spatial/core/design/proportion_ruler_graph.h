#pragma once

/**
 * @file proportion_ruler_graph.h
 * @brief Relational Proportion Ruler Constraint DAG (`ideam::core::ProportionRulerGraph`).
 *
 * Implements Andrew Loomis's canonical-unit proportion system generalized across
 * body plans (Biped, Quadruped, Avian, Serpentine) and non-character assemblies
 * (Props, Architecture). Changing the root canonical unit cascades through the
 * topological DAG in O(V+E), updating all landmark heights and derived dimensions.
 *
 * @note Layer isolation: Pure C++26 STL with zero `godot_cpp` dependencies.
 */

#include "export.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ideam::core {

/**
 * @brief Canonical root measurement unit for a `ProportionRulerGraph`.
 */
enum class ProportionUnitType : uint8_t {
    HEAD_HEIGHT     = 0, ///< Classic Loomis humanoid head-unit.
    SHOULDER_HEIGHT = 1, ///< Quadruped comparative box unit.
    KEEL_LENGTH     = 2, ///< Avian sternum / keel unit.
    SKULL_LENGTH    = 3, ///< Serpentine / reptile skull unit.
    SEAT_HEIGHT     = 4, ///< Furniture / prop ergonomic unit.
    CUSTOM          = 5
};

/**
 * @brief Standard Andrew Loomis humanoid height canons expressed in head units.
 */
enum class LoomisBipedCanon : uint8_t {
    CHILD_5H      = 0, ///< 5.0 heads tall.
    NORMAL_7_5H   = 1, ///< 7.5 heads tall (Loomis "Normal").
    IDEALISTIC_8H = 2, ///< 8.0 heads tall (Loomis "Idealistic").
    HEROIC_8_5H   = 3, ///< 8.5 heads tall (Loomis "Heroic").
    STYLIZED_4_5H = 4  ///< 4.5 heads tall (Loomis stylized/chibi).
};

/**
 * @brief Single node in a relational `ProportionRulerGraph` constraint DAG.
 */
struct ProportionRulerNode {
    uint32_t id        = 0u;
    uint32_t parent_id = 0xFFFFFFFFu; ///< `0xFFFFFFFFu` = root canonical unit.
    std::string name;
    float ratio          = 1.0f;      ///< Multiplier applied to parent's computed value.
    float bias           = 0.0f;      ///< Additive offset in meters.
    float min_value      = 0.001f;
    float max_value      = 100.0f;
    float computed_value = 0.0f;      ///< Output after `evaluate()`.
    bool is_landmark     = false;     ///< True if drawn as a tick on the Loomis proportion ruler staff.
};

/**
 * @brief Topological constraint DAG driving proportional scaling and anatomical landmarks.
 *
 * @note Thread-safety: Mutating methods are not thread-safe; call `evaluate()` before sharing
 *       for concurrent read-only queries.
 */
class IDEAM_SPATIAL_API ProportionRulerGraph {
private:
    ProportionUnitType unit_type_ = ProportionUnitType::HEAD_HEIGHT;
    std::string canon_name_       = "Loomis Normal (7.5H)";
    float base_unit_meters_       = 0.23f;
    std::vector<ProportionRulerNode> nodes_;

public:
    ProportionRulerGraph() = default;
    ~ProportionRulerGraph() = default;

    /** @brief Clears all nodes from the ruler graph. */
    void clear();

    /** @brief Sets the canonical measurement unit category. */
    void set_unit_type(ProportionUnitType p_type) noexcept { unit_type_ = p_type; }
    /** @brief Returns the canonical measurement unit category. */
    [[nodiscard]] ProportionUnitType get_unit_type() const noexcept { return unit_type_; }

    /** @brief Sets the human-readable canon label. */
    void set_canon_name(std::string_view p_name) { canon_name_ = std::string(p_name); }
    /** @brief Returns the human-readable canon label. */
    [[nodiscard]] std::string_view get_canon_name() const noexcept { return canon_name_; }

    /** @brief Sets the root base unit length in meters (clamped to `[0.01, 50.0]`). */
    void set_base_unit_meters(float p_meters) noexcept;
    /** @brief Returns the root base unit length in meters. */
    [[nodiscard]] float get_base_unit_meters() const noexcept { return base_unit_meters_; }

    /**
     * @brief Appends a relational ruler node.
     * @param p_name Symbolic node identifier.
     * @param p_parent_id Parent node index, or `0xFFFFFFFFu` to bind directly to `base_unit_meters_`.
     * @param p_ratio Multiplier applied to parent's computed value.
     * @param p_bias Additive offset in meters.
     * @param p_is_landmark Whether this node renders as a tick on the Loomis ruler staff.
     * @param p_min_val Minimum clamped output in meters.
     * @param p_max_val Maximum clamped output in meters.
     * @return Newly assigned node index.
     */
    uint32_t add_node(
        std::string_view p_name,
        uint32_t p_parent_id,
        float p_ratio,
        float p_bias = 0.0f,
        bool p_is_landmark = false,
        float p_min_val = 0.001f,
        float p_max_val = 100.0f
    );

    /** @brief Finds a node index by name, or returns `0xFFFFFFFFu` if not found. */
    [[nodiscard]] uint32_t find_node_id(std::string_view p_name) const noexcept;
    /** @brief Returns a read-only pointer to node `p_id`, or `nullptr` if out of range. */
    [[nodiscard]] const ProportionRulerNode *get_node(uint32_t p_id) const noexcept;
    /** @brief Returns a mutable pointer to node `p_id`, or `nullptr` if out of range. */
    [[nodiscard]] ProportionRulerNode *get_node_mut(uint32_t p_id) noexcept;
    /** @brief Returns all nodes in the graph. */
    [[nodiscard]] const std::vector<ProportionRulerNode> &nodes() const noexcept { return nodes_; }

    /** @brief Updates node `p_id`'s parent multiplier. */
    bool set_node_ratio(uint32_t p_id, float p_ratio) noexcept;
    /** @brief Updates node `p_id`'s additive bias in meters. */
    bool set_node_bias(uint32_t p_id, float p_bias) noexcept;
    /** @brief Sets whether node `p_id` is marked as a visual ruler landmark. */
    bool set_node_landmark(uint32_t p_id, bool p_is_landmark) noexcept;
    /** @brief Removes node `p_id` and reindexes remaining parent links. */
    bool remove_node(uint32_t p_id);

    /**
     * @brief Evaluates the constraint DAG in topological order (cycle-safe).
     * @return `true` if the graph is acyclic and all nodes evaluated cleanly.
     */
    bool evaluate();

    /** @brief Returns the last evaluated value for node `p_id`, or `p_fallback` if invalid. */
    [[nodiscard]] float get_value(uint32_t p_id, float p_fallback = 0.0f) const noexcept;
    /** @brief Looks up a node by name and returns its last evaluated value, or `p_fallback`. */
    [[nodiscard]] float get_value_by_name(std::string_view p_name, float p_fallback = 0.0f) const noexcept;

    /** @brief Creates a canonical Andrew Loomis humanoid proportion graph. */
    [[nodiscard]] static ProportionRulerGraph create_loomis_biped_canon(
        LoomisBipedCanon p_preset = LoomisBipedCanon::NORMAL_7_5H,
        float p_head_height_m = 0.23f
    );

    /** @brief Creates a canonical Loomis quadruped proportion graph keyed to shoulder height. */
    [[nodiscard]] static ProportionRulerGraph create_loomis_quadruped_canon(
        float p_shoulder_height_m = 0.80f
    );

    /** @brief Creates a canonical avian proportion graph keyed to sternum/keel length. */
    [[nodiscard]] static ProportionRulerGraph create_loomis_avian_canon(
        float p_keel_length_m = 0.22f
    );

    /** @brief Creates a canonical serpentine proportion graph keyed to skull length. */
    [[nodiscard]] static ProportionRulerGraph create_loomis_serpentine_canon(
        float p_skull_length_m = 0.14f
    );

    /** @brief Creates an ergonomic chair prop proportion graph keyed to seat height. */
    [[nodiscard]] static ProportionRulerGraph create_prop_chair_canon(
        float p_seat_height_m = 0.45f
    );
};

} // namespace ideam::core
