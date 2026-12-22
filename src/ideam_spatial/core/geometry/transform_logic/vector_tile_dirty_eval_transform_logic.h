#pragma once

/**
 * @file vector_tile_dirty_eval_transform_logic.h
 * @brief Range-parallel `TransformLogic` (`<= 4` buffers) evaluating dirty
 *        `VectorTileDescriptorPOD` entries into a `MemoryManagerDOD` `PAGED` RGBA32F buffer.
 */

#include "core/geometry/paged_vector_tile_cache.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief Commits and clears dirty flags on paged vector tile descriptors inside `PAGED` buffers.
 */
template <typename T = uint32_t>
struct alignas(64) VectorTileDirtyEvalTransformLogic {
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

    static constexpr std::string_view display_name = "Paged Vector Tile Dirty Eval";
    static constexpr std::string_view ui_category  = "Geometry/Vector";

    // --- Strictly 64-Byte Cache-Aligned State ---
    uint32_t target_tile_desc_buffer_id = INVALID_ID; // 4B: VectorTileDescriptorPOD[]
    uint32_t paged_rgba_buffer_id       = INVALID_ID; // 4B: PAGED RGBA32F buffer in MemoryManagerDOD
    uint32_t vector_ops_buffer_id       = INVALID_ID; // 4B: Optional packed VectorPathOpPod[]
    uint32_t style_slots_buffer_id      = INVALID_ID; // 4B: Optional packed VectorStyleSlotPOD[]
    uint32_t tile_size_px               = 64u;        // 4B
    uint32_t max_tiles_per_step         = 4u;         // 4B
    uint8_t  reserved_pad[40]           = {0u};       // 40B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *name) {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_tile_desc_buffer_id");
        add_buf("paged_rgba_buffer_id");
        add_buf("vector_ops_buffer_id");
        add_buf("style_slots_buffer_id");
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept {
        return target_tile_desc_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_tile_desc_buffer_id")) target_tile_desc_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_tile_desc_buffer_id"]));
        else if (p_props.has("target_buffer_id"))      target_tile_desc_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("paged_rgba_buffer_id"))       paged_rgba_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["paged_rgba_buffer_id"]));
        if (p_props.has("vector_ops_buffer_id"))       vector_ops_buffer_id       = static_cast<uint32_t>(static_cast<int64_t>(p_props["vector_ops_buffer_id"]));
        if (p_props.has("style_slots_buffer_id"))      style_slots_buffer_id      = static_cast<uint32_t>(static_cast<int64_t>(p_props["style_slots_buffer_id"]));
        if (p_props.has("tile_size_px"))               tile_size_px               = std::max<uint32_t>(4u, static_cast<uint32_t>(static_cast<int64_t>(p_props["tile_size_px"])));
        if (p_props.has("max_tiles_per_step"))         max_tiles_per_step         = std::max<uint32_t>(1u, static_cast<uint32_t>(static_cast<int64_t>(p_props["max_tiles_per_step"])));
    }

    template <typename T_View, typename T_Strategy>
    void execute_range(
        const TaskContextPOD &p_context,
        T_View &p_view,
        int64_t p_start,
        int64_t p_count
    ) const noexcept {
        (void)p_view;
        if (p_count <= 0) {
            return;
        }
        const GrantPartPOD *desc_part = p_context.get_grant_part(target_tile_desc_buffer_id);
        if (!desc_part || !desc_part->raw_base_ptr || desc_part->capacity_bytes < sizeof(VectorTileDescriptorPOD)) {
            return;
        }
        auto *descs = reinterpret_cast<VectorTileDescriptorPOD *>(desc_part->raw_base_ptr);
        const int64_t max_descs = static_cast<int64_t>(desc_part->capacity_bytes / sizeof(VectorTileDescriptorPOD));
        const int64_t end = std::min<int64_t>(p_start + p_count, max_descs);

        uint32_t processed = 0u;
        for (int64_t i = p_start; i < end && processed < max_tiles_per_step; ++i) {
            VectorTileDescriptorPOD &d = descs[i];
            const bool mgr_dirty = p_context.manager && p_context.manager->is_page_dirty(paged_rgba_buffer_id, d.page_index);
            if ((d.flags & TILE_FLAG_DIRTY) == 0u && !mgr_dirty) {
                continue;
            }
            if (p_context.manager) {
                if (p_context.manager->commit_page(paged_rgba_buffer_id, d.page_index, false)) {
                    p_context.manager->mark_page_dirty(paged_rgba_buffer_id, d.page_index, false);
                }
            }
            d.flags &= ~TILE_FLAG_DIRTY;
            ++processed;
        }
    }

    template <typename T_View, typename T_Strategy>
    void execute(const TaskContextPOD &p_context, T_View &p_view) const noexcept {
        const GrantPartPOD *desc_part = p_context.get_grant_part(target_tile_desc_buffer_id);
        if (!desc_part || !desc_part->raw_base_ptr) {
            return;
        }
        const int64_t total = static_cast<int64_t>(desc_part->capacity_bytes / sizeof(VectorTileDescriptorPOD));
        execute_range<T_View, T_Strategy>(p_context, p_view, 0, total);
    }
};

static_assert(sizeof(VectorTileDirtyEvalTransformLogic<>) == 64, "VectorTileDirtyEvalTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<VectorTileDirtyEvalTransformLogic<>>, "VectorTileDirtyEvalTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
