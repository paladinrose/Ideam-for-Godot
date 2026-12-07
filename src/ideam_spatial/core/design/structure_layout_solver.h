#pragma once

/**
 * @file structure_layout_solver.h
 * @brief Pure C++26 1D/2D/3D Container Box-Model, Socket Contact Constraint, CSS 3D Theme Cascade,
 *        and Aperture Host Boolean Cutout Solver (`src/ideam_spatial/core/design/`).
 *
 * @note Layer isolation: Pure C++26 STL/GLM with zero `godot_cpp` dependencies.
 */

#include "export.h"
#include "core/design/design_common.h"

#include <span>
#include <vector>

namespace ideam::core {

/**
 * @brief Solves 3D container layout constraints (`DSG1`), CSS specificity cascades (`DSG2`),
 *        socket-to-socket contact mating, and host-wall aperture boolean cutouts (`DSG3`).
 *
 * @note Thread-safety: Mutating operations are single-threaded per solver instance; static
 *       helpers (`compute_style_specificity`, `sort_style_rules_by_cascade`, `are_sockets_compatible`)
 *       are reentrant.
 */
class IDEAM_SPATIAL_API StructureLayoutSolver {
private:
    std::vector<StructureNodePod> nodes_;
    std::vector<SocketPod> sockets_;
    std::vector<Style3DRulePod> style_rules_;
    std::vector<ApertureCutoutPod> aperture_cutouts_;

public:
    StructureLayoutSolver() = default;
    ~StructureLayoutSolver() = default;

    /** @brief Clears all structure nodes, sockets, style rules, and aperture cutouts. */
    void clear() noexcept;

    /** @brief Appends a structure node and assigns its sequential `node_id`. */
    uint32_t add_structure_node(const StructureNodePod &p_node);
    /** @brief Appends a socket anchor and assigns its sequential `socket_id`. */
    uint32_t add_socket(const SocketPod &p_socket);
    /** @brief Appends a 3D style rule and computes its specificity if unset. */
    uint32_t add_style_rule(const Style3DRulePod &p_rule);
    /** @brief Appends an aperture boolean cutout descriptor. */
    uint32_t add_aperture_cutout(const ApertureCutoutPod &p_cutout);

    /** @brief Returns read-only view of solved/staged structure nodes. */
    [[nodiscard]] const std::vector<StructureNodePod> &nodes() const noexcept { return nodes_; }
    /** @brief Returns mutable reference to structure nodes. */
    [[nodiscard]] std::vector<StructureNodePod> &nodes_mut() noexcept { return nodes_; }

    /** @brief Returns read-only view of sockets. */
    [[nodiscard]] const std::vector<SocketPod> &sockets() const noexcept { return sockets_; }
    /** @brief Returns mutable reference to sockets. */
    [[nodiscard]] std::vector<SocketPod> &sockets_mut() noexcept { return sockets_; }

    /** @brief Returns read-only view of 3D style rules. */
    [[nodiscard]] const std::vector<Style3DRulePod> &style_rules() const noexcept { return style_rules_; }
    /** @brief Returns mutable reference to 3D style rules. */
    [[nodiscard]] std::vector<Style3DRulePod> &style_rules_mut() noexcept { return style_rules_; }

    /** @brief Returns read-only view of aperture cutouts. */
    [[nodiscard]] const std::vector<ApertureCutoutPod> &aperture_cutouts() const noexcept { return aperture_cutouts_; }
    /** @brief Returns mutable reference to aperture cutouts. */
    [[nodiscard]] std::vector<ApertureCutoutPod> &aperture_cutouts_mut() noexcept { return aperture_cutouts_; }

    /** @brief Computes deterministic CSS-like specificity via `compute_style_3d_specificity()`. */
    [[nodiscard]] static uint16_t compute_style_specificity(const Style3DRulePod &p_rule) noexcept;
    /** @brief Sorts `r_rules` in ascending `!important > layer > priority > specificity` order. */
    static void sort_style_rules_by_cascade(std::span<Style3DRulePod> r_rules) noexcept;
    /** @brief Evaluates CSS cascade rules across all staged `nodes_`. */
    void apply_theme_cascade_to_nodes() noexcept;

    /** @brief Runs theme cascade, container box/grid/radial layout, socket contacts, transforms, and cutouts. */
    void solve_layout_constraints();
    /** @brief Snaps mated or auto-compatible male/female socket pairs together. */
    void solve_socket_contacts() noexcept;

    /** @brief Tests compatibility bitmasks, distinct owners, and opposing normals (`dot <= 0.25`). */
    [[nodiscard]] static bool are_sockets_compatible(const SocketPod &p_a, const SocketPod &p_b) noexcept;

    /** @brief Evaluates boolean aperture cutouts against host wall nodes and spawns door hinge sockets. */
    uint32_t evaluate_aperture_cutouts();
};

} // namespace ideam::core
