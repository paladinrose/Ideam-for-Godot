#pragma once

/**
 * @file sdf_delta_compact_transform_logic.h
 * @brief Tier 3 range-friendly `TransformLogic` (`<= 4` buffers) compacting dirty
 *        `SDFInstructionPOD` delta slices from entities flagged with
 *        `render_tier_flags::DIRTY_SDF_DELTA` in `MemoryBufferSelectionPOD::group_masks[]`.
 */

#include "core/geometry/sdf_ir.h"
#include "core/memory/memory_common.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/render_tier_contract.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ideam::core {

/**
 * @brief Compacts per-instance dirty CSG delta ops into one contiguous SSBO staging slice.
 */
template <typename T = uint32_t>
struct alignas(64) SDFDeltaCompactTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::BYTE | DataType::INT32 | DataType::FLOAT32;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "SDF Dirty Delta SSBO Compact";
    static constexpr std::string_view ui_category  = "Geometry/SDF";

    // --- Strictly 64-Byte Cache-Aligned State ---
    uint32_t target_compacted_ssbo_buffer_id = INVALID_ID; // 4B: Output compacted SDFInstructionPOD[]
    uint32_t source_slice_headers_buffer_id  = INVALID_ID; // 4B: Input SDFOpSliceHeaderPOD[]
    uint32_t source_delta_ops_buffer_id      = INVALID_ID; // 4B: Input SDFInstructionPOD[]
    uint32_t output_slice_headers_buffer_id  = INVALID_ID; // 4B: Output SDFOpSliceHeaderPOD[]
    uint32_t out_compacted_op_count          = 0u;         // 4B (unused in const execute; telemetry via header)
    uint8_t  clear_dirty_flag                = 1u;         // 1B
    uint8_t  compact_all_when_no_mask        = 1u;         // 1B
    uint8_t  reserved_pad[42]                = {0u};       // 42B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *name) {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_compacted_ssbo_buffer_id");
        add_buf("source_slice_headers_buffer_id");
        add_buf("source_delta_ops_buffer_id");
        add_buf("output_slice_headers_buffer_id");
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return target_compacted_ssbo_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_compacted_ssbo_buffer_id")) target_compacted_ssbo_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_compacted_ssbo_buffer_id"]));
        else if (p_props.has("target_buffer_id"))           target_compacted_ssbo_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("source_slice_headers_buffer_id"))  source_slice_headers_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["source_slice_headers_buffer_id"]));
        if (p_props.has("source_delta_ops_buffer_id"))      source_delta_ops_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["source_delta_ops_buffer_id"]));
        if (p_props.has("output_slice_headers_buffer_id"))  output_slice_headers_buffer_id  = static_cast<uint32_t>(static_cast<int64_t>(p_props["output_slice_headers_buffer_id"]));
        if (p_props.has("clear_dirty_flag"))                clear_dirty_flag                = static_cast<bool>(p_props["clear_dirty_flag"]) ? 1u : 0u;
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        (void)p_view;
        const GrantPartPOD *out_ops_part = p_context.get_grant_part(target_compacted_ssbo_buffer_id);
        const GrantPartPOD *in_hdr_part  = p_context.get_grant_part(source_slice_headers_buffer_id);
        const GrantPartPOD *in_ops_part  = p_context.get_grant_part(source_delta_ops_buffer_id);
        const GrantPartPOD *out_hdr_part = p_context.get_grant_part(output_slice_headers_buffer_id);
        if (!out_ops_part || !out_ops_part->raw_base_ptr || !in_hdr_part || !in_hdr_part->raw_base_ptr || !in_ops_part || !in_ops_part->raw_base_ptr) {
            return;
        }

        const auto *in_hdrs = reinterpret_cast<const SDFOpSliceHeaderPOD *>(in_hdr_part->raw_base_ptr);
        const size_t n_hdrs = in_hdr_part->capacity_bytes / sizeof(SDFOpSliceHeaderPOD);
        const auto *in_ops  = reinterpret_cast<const SDFInstructionPOD *>(in_ops_part->raw_base_ptr);
        const size_t n_in   = in_ops_part->capacity_bytes / sizeof(SDFInstructionPOD);

        auto *out_ops      = reinterpret_cast<SDFInstructionPOD *>(out_ops_part->raw_base_ptr);
        const size_t n_out = out_ops_part->capacity_bytes / sizeof(SDFInstructionPOD);
        auto *out_hdrs     = (out_hdr_part && out_hdr_part->raw_base_ptr)
            ? reinterpret_cast<SDFOpSliceHeaderPOD *>(out_hdr_part->raw_base_ptr)
            : nullptr;
        const size_t n_out_hdrs = out_hdr_part ? (out_hdr_part->capacity_bytes / sizeof(SDFOpSliceHeaderPOD)) : 0u;

        uint32_t *masks = in_hdr_part->selection.group_masks;
        const int64_t mask_cap = in_hdr_part->selection.capacity;

        size_t cursor = 0u;
        for (size_t i = 0u; i < n_hdrs; ++i) {
            const SDFOpSliceHeaderPOD &src = in_hdrs[i];
            const bool is_dirty = masks && static_cast<int64_t>(i) < mask_cap
                ? ((masks[i] & render_tier_flags::DIRTY_SDF_DELTA) != 0u)
                : (compact_all_when_no_mask != 0u && (src.flags & kSDFSliceFlagDirtyDelta) != 0u);

            SDFOpSliceHeaderPOD dst_hdr = src;
            dst_hdr.delta_op_offset = static_cast<uint32_t>(cursor);
            dst_hdr.delta_op_count  = 0u;
            dst_hdr.flags &= ~kSDFSliceFlagDirtyDelta;

            if (is_dirty && src.delta_op_count > 0u) {
                const size_t src_off = std::min<size_t>(src.delta_op_offset, n_in);
                const size_t avail   = n_in - src_off;
                const size_t room    = (cursor < n_out) ? (n_out - cursor) : 0u;
                const size_t copy_n  = std::min({static_cast<size_t>(src.delta_op_count), avail, room});
                if (copy_n > 0u) {
                    std::memcpy(out_ops + cursor, in_ops + src_off, copy_n * sizeof(SDFInstructionPOD));
                    cursor += copy_n;
                    dst_hdr.delta_op_count = static_cast<uint32_t>(copy_n);
                    dst_hdr.flags |= kSDFSliceFlagDirtyDelta;
                }
                if (clear_dirty_flag != 0u && masks && static_cast<int64_t>(i) < mask_cap) {
                    masks[i] &= ~render_tier_flags::DIRTY_SDF_DELTA;
                }
            }
            if (out_hdrs && i < n_out_hdrs) {
                out_hdrs[i] = dst_hdr;
            }
        }
    }
};

static_assert(sizeof(SDFDeltaCompactTransformLogic<>) == 64, "SDFDeltaCompactTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<SDFDeltaCompactTransformLogic<>>, "SDFDeltaCompactTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
