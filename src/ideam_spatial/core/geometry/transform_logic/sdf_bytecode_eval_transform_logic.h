#pragma once

/**
 * @file sdf_bytecode_eval_transform_logic.h
 * @brief Range-parallel `TransformLogic` evaluating an `SDFOpSliceHeaderPOD` + `SDFInstructionPOD[]`
 *        stream into a 2D (`depth == 1`) or 3D (`depth > 1`) row-major `float` distance buffer.
 *
 * Strictly obeys the `<= 4` buffers grant budget (`target_buffer_id`, `instruction_buffer_id`,
 * `payload_buffer_id`) and implements `execute_range()` for `WorkerThreadPool` slicing.
 */

#include "core/geometry/sdf_ir.h"
#include "core/memory/memory_common.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief Evaluates compiled SDF bytecode slices into a flat 2D or 3D float32 signed distance grid.
 */
template <typename T = float>
struct alignas(64) SDFBytecodeEvalTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "SDF Bytecode Field Eval";
    static constexpr std::string_view ui_category  = "Geometry/SDF";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id      = INVALID_ID; // 4B: Output float32 distance grid
    uint32_t instruction_buffer_id = INVALID_ID; // 4B: [SDFOpSliceHeaderPOD | SDFInstructionPOD...]
    uint32_t payload_buffer_id     = INVALID_ID; // 4B: Optional SDFPayloadVec4POD[]
    uint32_t width                 = 32u;        // 4B
    uint32_t height                = 32u;        // 4B
    uint32_t depth                 = 1u;         // 4B
    float    min_x                 = -1.0f;      // 4B
    float    min_y                 = -1.0f;      // 4B
    float    min_z                 = -1.0f;      // 4B
    float    max_x                 = 1.0f;       // 4B
    float    max_y                 = 1.0f;       // 4B
    float    max_z                 = 1.0f;       // 4B
    uint8_t  reserved_pad[16]      = {0};        // 16B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"] = p_name;
            d["type"] = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_buffer_id");
        add_buf("instruction_buffer_id");
        add_buf("payload_buffer_id");
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))      target_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("instruction_buffer_id")) instruction_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["instruction_buffer_id"]));
        if (p_props.has("payload_buffer_id"))     payload_buffer_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["payload_buffer_id"]));
        if (p_props.has("width"))                 width                 = std::max<uint32_t>(1u, static_cast<uint32_t>(static_cast<int64_t>(p_props["width"])));
        if (p_props.has("height"))                height                = std::max<uint32_t>(1u, static_cast<uint32_t>(static_cast<int64_t>(p_props["height"])));
        if (p_props.has("depth"))                 depth                 = std::max<uint32_t>(1u, static_cast<uint32_t>(static_cast<int64_t>(p_props["depth"])));
        if (p_props.has("min_x"))                 min_x                 = static_cast<float>(static_cast<double>(p_props["min_x"]));
        if (p_props.has("min_y"))                 min_y                 = static_cast<float>(static_cast<double>(p_props["min_y"]));
        if (p_props.has("min_z"))                 min_z                 = static_cast<float>(static_cast<double>(p_props["min_z"]));
        if (p_props.has("max_x"))                 max_x                 = static_cast<float>(static_cast<double>(p_props["max_x"]));
        if (p_props.has("max_y"))                 max_y                 = static_cast<float>(static_cast<double>(p_props["max_y"]));
        if (p_props.has("max_z"))                 max_z                 = static_cast<float>(static_cast<double>(p_props["max_z"]));
    }

    template <typename T_View, typename T_Strategy>
    void execute_range(
        const TaskContextPOD &p_context,
        T_View &p_view,
        int64_t p_start,
        int64_t p_count
    ) const noexcept {
        if (p_count <= 0 || width == 0u || height == 0u || depth == 0u) {
            return;
        }
        const GrantPartPOD *inst_part = p_context.get_grant_part(instruction_buffer_id);
        if (!inst_part || !inst_part->raw_base_ptr || inst_part->capacity_bytes < sizeof(SDFOpSliceHeaderPOD)) {
            return;
        }

        const auto &hdr = *reinterpret_cast<const SDFOpSliceHeaderPOD *>(inst_part->raw_base_ptr);
        const size_t avail_ops = (inst_part->capacity_bytes - sizeof(SDFOpSliceHeaderPOD)) / sizeof(SDFInstructionPOD);
        const auto *ops_base = reinterpret_cast<const SDFInstructionPOD *>(inst_part->raw_base_ptr + sizeof(SDFOpSliceHeaderPOD));

        const size_t b_off = std::min<size_t>(hdr.base_op_offset, avail_ops);
        const size_t b_cnt = std::min<size_t>(hdr.base_op_count, avail_ops - b_off);
        const size_t d_off = std::min<size_t>(hdr.delta_op_offset, avail_ops);
        const size_t d_cnt = std::min<size_t>(hdr.delta_op_count, avail_ops - d_off);

        const std::span<const SDFInstructionPOD> base_ops(ops_base + b_off, b_cnt);
        const std::span<const SDFInstructionPOD> delta_ops(ops_base + d_off, d_cnt);

        std::span<const SDFPayloadVec4POD> payloads;
        if (const GrantPartPOD *pay_part = p_context.get_grant_part(payload_buffer_id)) {
            if (pay_part->raw_base_ptr && pay_part->capacity_bytes >= sizeof(SDFPayloadVec4POD)) {
                payloads = std::span<const SDFPayloadVec4POD>(
                    reinterpret_cast<const SDFPayloadVec4POD *>(pay_part->raw_base_ptr),
                    pay_part->capacity_bytes / sizeof(SDFPayloadVec4POD)
                );
            }
        }

        const bool is_2d = (hdr.flags & kSDFSliceFlag2D) != 0u || (depth <= 1u);
        const float dx = (width > 1u) ? (max_x - min_x) / static_cast<float>(width - 1u) : 0.0f;
        const float dy = (height > 1u) ? (max_y - min_y) / static_cast<float>(height - 1u) : 0.0f;
        const float dz = (depth > 1u) ? (max_z - min_z) / static_cast<float>(depth - 1u) : 0.0f;
        const uint64_t slice = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);

        const int64_t end = p_start + p_count;
        for (int64_t i = p_start; i < end; ++i) {
            const uint64_t idx = static_cast<uint64_t>(i);
            const uint32_t z = static_cast<uint32_t>(idx / slice);
            const uint64_t rem = idx - static_cast<uint64_t>(z) * slice;
            const uint32_t y = static_cast<uint32_t>(rem / width);
            const uint32_t x = static_cast<uint32_t>(rem % width);
            const float px = min_x + static_cast<float>(x) * dx;
            const float py = min_y + static_cast<float>(y) * dy;
            const float pz = min_z + static_cast<float>(z) * dz;

            if (is_2d) {
                p_view[i] = static_cast<T>(evaluate_sdf_slices_2d(glm::vec2(px, py), base_ops, delta_ops, payloads).distance);
            } else {
                p_view[i] = static_cast<T>(evaluate_sdf_slices_3d(glm::vec3(px, py, pz), base_ops, delta_ops, payloads).distance);
            }
        }
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        const GrantPartPOD *out_part = p_context.get_grant_part(target_buffer_id);
        if (!out_part || !out_part->raw_base_ptr) {
            return;
        }
        const int64_t total = std::min<int64_t>(
            out_part->selection.capacity,
            static_cast<int64_t>(width) * static_cast<int64_t>(height) * static_cast<int64_t>(depth)
        );
        execute_range<T_View, T_Strategy>(p_context, p_view, 0, total);
    }
};

static_assert(sizeof(SDFBytecodeEvalTransformLogic<>) == 64, "SDFBytecodeEvalTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<SDFBytecodeEvalTransformLogic<>>, "SDFBytecodeEvalTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
