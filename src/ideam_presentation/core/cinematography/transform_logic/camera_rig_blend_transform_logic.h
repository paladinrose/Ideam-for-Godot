#pragma once

#include "core/cinematography/cinematography_common.h"
#include "core/cinematography/cinematography_ops.h"
#include "core/cinematography/cinematography_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `CameraRigBlendTransformLogic<T>`
 *
 * Reduces a contiguous `CameraRigStatePOD` buffer (`BYTE` or `FLOAT32` storage) into a
 * single priority-blended, shake-evaluated, XR-comfort-constrained `CameraRigStatePOD`
 * written into `output_buffer_id` (or slot 0 of `rigs_buffer_id`).
 */
template <typename T = uint8_t>
struct alignas(64) CameraRigBlendTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::BYTE | DataType::FLOAT32;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Camera Rig Priority Blend";
    static constexpr std::string_view ui_category  = "Cinematography/Transform";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t rigs_buffer_id      = INVALID_ID; // 4B: Input CameraRigStatePOD array
    uint32_t output_buffer_id    = INVALID_ID; // 4B: Output CameraRigStatePOD slot
    float time_sec               = 0.0f;       // 4B: Monotonic clock for deterministic shake
    uint8_t xr_active            = 0u;         // 1B: Enforces XRComfortMode when non-zero
    uint8_t reserved_padding[51] = {0u};       // 51B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        cinematography::detail::add_buffer_ui_prop(props, "rigs_buffer_id");
        cinematography::detail::add_buffer_ui_prop(props, "output_buffer_id");
        cinematography::detail::add_basic_ui_prop(props, "time_sec", godot::Variant::FLOAT, 0.0f);
        cinematography::detail::add_basic_ui_prop(props, "xr_active", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return rigs_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("rigs_buffer_id")) {
            rigs_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["rigs_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && rigs_buffer_id == INVALID_ID) {
            rigs_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("output_buffer_id")) {
            output_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["output_buffer_id"]));
        }
        if (p_props.has("time_sec")) {
            time_sec = std::max(0.0f, static_cast<float>(p_props["time_sec"]));
        }
        if (p_props.has("xr_active")) {
            xr_active = static_cast<bool>(p_props["xr_active"]) ? 1u : 0u;
        }
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_ctx, T_View &p_view) const {
        (void)p_view;
        const GrantPartPOD *in_part = cinematography::detail::resolve_primary_grant_part(p_ctx, rigs_buffer_id);
        if (!in_part || !in_part->raw_base_ptr || in_part->capacity_bytes < sizeof(CameraRigStatePOD)) {
            return;
        }
        const size_t rig_count = in_part->capacity_bytes / sizeof(CameraRigStatePOD);
        const auto *rigs = reinterpret_cast<const CameraRigStatePOD *>(in_part->raw_base_ptr);

        CameraRigStatePOD blended{};
        if (!cinematography::blend_camera_rigs_batch(rigs, rig_count, time_sec, xr_active != 0u, blended)) {
            return;
        }

        const GrantPartPOD *out_part = (output_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(output_buffer_id) : in_part;
        if (out_part && out_part->raw_base_ptr && out_part->capacity_bytes >= sizeof(CameraRigStatePOD)) {
            std::memcpy(out_part->raw_base_ptr, &blended, sizeof(CameraRigStatePOD));
        }
    }
};

static_assert(sizeof(CameraRigBlendTransformLogic<>) == 64, "CameraRigBlendTransformLogic must be 64 bytes!");
static_assert(alignof(CameraRigBlendTransformLogic<>) == 64, "CameraRigBlendTransformLogic must be 64-byte aligned!");
static_assert(IsTransformLogic<CameraRigBlendTransformLogic<>>, "CameraRigBlendTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
