#pragma once

/**
 * @file cymatic_mesh_resonance_transform_logic.h
 * @brief 64-byte cache-aligned TransformLogic task struct (`CYM4`) for `IdeamCymatics`.
 *        Displaces 3D mesh vertices along normals and computes nodal intensity from a cymatic field.
 */

#include "core/cymatics/cymatics_solver_core.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = float,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) CymaticMeshResonanceTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts =
        BufferLayoutType::FLAT | BufferLayoutType::AOS | BufferLayoutType::SOA;
    static constexpr DataType required_types = DataType::VECTOR3 | DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "CYM4 Mesh Resonance Displacement";
    static constexpr std::string_view ui_category  = "Cymatics";

    uint32_t target_buffer_id    = INVALID_ID; ///< Primary 3D mesh vertex buffer (Vector3 or float3).
    uint32_t normal_buffer_id    = INVALID_ID;
    uint32_t field_buffer_id     = INVALID_ID;
    uint32_t nodal_out_buffer_id = INVALID_ID;
    uint32_t grid_width          = 32;
    uint32_t grid_height         = 32;
    float cell_size              = 1.0f;
    float displacement_scale     = 0.25f;
    uint8_t reserved_padding[32] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "normal_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "field_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "nodal_out_buffer_id");
        worldgen::detail::append_worldgen_ui_prop(props, "grid_width",         godot::Variant::INT,   static_cast<int64_t>(32));
        worldgen::detail::append_worldgen_ui_prop(props, "grid_height",        godot::Variant::INT,   static_cast<int64_t>(32));
        worldgen::detail::append_worldgen_ui_prop(props, "cell_size",          godot::Variant::FLOAT, 1.0);
        worldgen::detail::append_worldgen_ui_prop(props, "displacement_scale", godot::Variant::FLOAT, 0.25);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return (target_buffer_id != INVALID_ID) ? target_buffer_id : field_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("vertex_buffer_id") && target_buffer_id == INVALID_ID) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["vertex_buffer_id"]));
        }
        if (p_props.has("normal_buffer_id"))    normal_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["normal_buffer_id"]));
        if (p_props.has("field_buffer_id"))     field_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["field_buffer_id"]));
        if (p_props.has("nodal_out_buffer_id")) nodal_out_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["nodal_out_buffer_id"]));
        if (p_props.has("grid_width"))          grid_width          = static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_width"]));
        if (p_props.has("grid_height"))         grid_height         = static_cast<uint32_t>(static_cast<int64_t>(p_props["grid_height"]));
        if (p_props.has("cell_size"))           cell_size           = static_cast<float>(static_cast<double>(p_props["cell_size"]));
        if (p_props.has("displacement_scale"))  displacement_scale  = static_cast<float>(static_cast<double>(p_props["displacement_scale"]));
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)p_view;
        struct Float3 { float x, y, z; };
        size_t vp_cap = 0, fp_cap = 0, np_cap = 0, op_cap = 0;
        Float3 *verts        = worldgen::detail::resolve_worldgen_buffer_ptr<Float3>(p_ctx, target_buffer_id, vp_cap);
        const float *field   = worldgen::detail::resolve_worldgen_buffer_ptr<const float>(p_ctx, field_buffer_id, fp_cap);
        if (!verts || !field || vp_cap == 0u || fp_cap < static_cast<size_t>(grid_width) * grid_height) {
            return;
        }

        const Float3 *normals_ptr = worldgen::detail::resolve_worldgen_buffer_ptr<const Float3>(p_ctx, normal_buffer_id, np_cap);
        float *nodal_ptr          = worldgen::detail::resolve_worldgen_buffer_ptr<float>(p_ctx, nodal_out_buffer_id, op_cap);

        const uint32_t v_count = static_cast<uint32_t>(vp_cap);
        const float *normals   = (normals_ptr && np_cap >= vp_cap) ? reinterpret_cast<const float *>(normals_ptr) : nullptr;
        float *nodal_out       = (nodal_ptr && op_cap >= vp_cap) ? nodal_ptr : nullptr;

        CymaticGridConfigPOD cfg;
        cfg.width     = grid_width;
        cfg.height    = grid_height;
        cfg.cell_size = cell_size;

        CymaticsSolverCore::displace_mesh_resonance(
            reinterpret_cast<float *>(verts),
            normals,
            v_count,
            field,
            cfg,
            displacement_scale,
            nodal_out
        );
    }
};

static_assert(sizeof(CymaticMeshResonanceTransformLogic<>) == 64, "CYM4 must be 64 bytes!");
static_assert(IsTransformLogic<CymaticMeshResonanceTransformLogic<>>, "CYM4 must satisfy IsTransformLogic!");

} // namespace ideam::core
