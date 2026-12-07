#pragma once

/**
 * @file aperture_host_cutout_bridge_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic task struct (`DSG3`) for `IdeamDesign`.
 *
 * Evaluates boolean cutouts on host `SEMANTIC_ROLE_SURFACE_WALL*` nodes wherever a
 * `SEMANTIC_ROLE_APERTURE*` (`Door`, `Window`, `Archway`) node is placed, populating
 * `ApertureCutoutPod` records and spawning `PHYSICS_BIND_HINGE_JOINT_3D` sockets for doors.
 */

#include "core/design/design_task_helpers.h"
#include "core/design/structure_layout_solver.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief `ApertureHostCutoutBridgeTransformLogic<T, T_Strategy, T_View>`
 *
 * @note Alignment: `alignas(64)`, 64 bytes (`sizeof == 64`).
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) ApertureHostCutoutBridgeTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types =
        DataType::BYTE | DataType::INT32 | DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Design Aperture Host Wall Cutout Bridge";
    static constexpr std::string_view ui_category  = "Design";

    uint32_t target_buffer_id          = INVALID_ID; ///< `STRUCTURE_NODE_POD` (`StructureNodePod`)
    uint32_t socket_buffer_id          = INVALID_ID; ///< `SOCKET_POD` (`SocketPod`)
    uint32_t aperture_cutout_buffer_id = INVALID_ID; ///< `APERTURE_CUTOUT_POD` (`ApertureCutoutPod`)
    uint32_t spawn_door_hinge_sockets  = 1u;
    uint8_t  reserved_padding[48]      = {0};

    /** @brief Returns property descriptors exposed to the task-graph authoring UI. */
    static godot::Array get_ui_properties() {
        godot::Array props;
        design::detail::append_design_ui_prop(props, "target_buffer_id",          godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        design::detail::append_design_ui_prop(props, "socket_buffer_id",          godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        design::detail::append_design_ui_prop(props, "aperture_cutout_buffer_id", godot::Variant::INT, static_cast<int64_t>(INVALID_ID));
        design::detail::append_design_ui_prop(props, "spawn_door_hinge_sockets",  godot::Variant::INT, static_cast<int64_t>(1));
        return props;
    }

    /** @brief Returns the primary target buffer ID for task grant binding. */
    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    /** @brief Applies serialized task properties from `p_props`. */
    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))          target_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("socket_buffer_id"))          socket_buffer_id          = static_cast<uint32_t>(static_cast<int64_t>(p_props["socket_buffer_id"]));
        if (p_props.has("aperture_cutout_buffer_id")) aperture_cutout_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["aperture_cutout_buffer_id"]));
        if (p_props.has("spawn_door_hinge_sockets"))  spawn_door_hinge_sockets  = static_cast<uint32_t>(static_cast<int64_t>(p_props["spawn_door_hinge_sockets"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    /** @brief Evaluates aperture cutouts in place over raw DOD spans. */
    static uint32_t evaluate_cutouts_in_place(
        StructureNodePod *r_nodes,
        uint32_t p_n_nodes,
        SocketPod *r_sockets,
        uint32_t p_n_sockets,
        ApertureCutoutPod *r_cutouts,
        uint32_t p_n_cutouts
    ) noexcept {
        if (!r_nodes || p_n_nodes == 0u) return 0u;

        StructureLayoutSolver solver;
        for (uint32_t i = 0; i < p_n_nodes; ++i) {
            solver.add_structure_node(r_nodes[i]);
        }
        if (r_sockets) {
            for (uint32_t i = 0; i < p_n_sockets; ++i) {
                solver.add_socket(r_sockets[i]);
            }
        }

        const uint32_t count = solver.evaluate_aperture_cutouts();

        const auto &solved_nodes = solver.nodes();
        for (uint32_t i = 0; i < p_n_nodes && i < solved_nodes.size(); ++i) {
            r_nodes[i] = solved_nodes[i];
        }
        if (r_sockets) {
            const auto &solved_sockets = solver.sockets();
            for (uint32_t i = 0; i < p_n_sockets && i < solved_sockets.size(); ++i) {
                r_sockets[i] = solved_sockets[i];
            }
        }
        if (r_cutouts) {
            const auto &cutouts = solver.aperture_cutouts();
            for (uint32_t i = 0; i < p_n_cutouts && i < cutouts.size(); ++i) {
                r_cutouts[i] = cutouts[i];
            }
        }
        return count;
    }

    /** @brief Executes aperture host wall cutout resolution across granted DOD buffers. */
    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        size_t node_cap = 0, sock_cap = 0, cut_cap = 0;
        auto *nodes   = design::detail::resolve_design_buffer_ptr<StructureNodePod>(p_ctx, target_buffer_id, node_cap);
        auto *sockets = design::detail::resolve_design_buffer_ptr<SocketPod>(p_ctx, socket_buffer_id, sock_cap);
        auto *cutouts = design::detail::resolve_design_buffer_ptr<ApertureCutoutPod>(p_ctx, aperture_cutout_buffer_id, cut_cap);

        evaluate_cutouts_in_place(
            nodes, static_cast<uint32_t>(node_cap),
            sockets, static_cast<uint32_t>(sock_cap),
            cutouts, static_cast<uint32_t>(cut_cap)
        );
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_transform(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }
};

static_assert(sizeof(ApertureHostCutoutBridgeTransformLogic<>) == 64, "ApertureHostCutoutBridgeTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<ApertureHostCutoutBridgeTransformLogic<>>, "ApertureHostCutoutBridgeTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
