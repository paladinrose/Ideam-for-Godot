#pragma once

/**
 * @file streaming_cell_hash_partition_metadata_logic.h
 * @brief 64-byte cache-aligned MetadataLogic (`WS1`) for `IdeamWorldStreaming`.
 *
 * Rebuilds the open-addressed power-of-two `StreamingHashBucketPOD` table mapping
 * `StreamingKeyPOD::cell_id` -> `cell_slot` in O(N) time.
 */

#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"
#include "core/world_streaming/world_streaming_kernel_common.h"
#include "core/worldgen_task_helpers.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) StreamingCellHashPartitionMetadataLogic {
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

    static constexpr std::string_view display_name = "WS1 Cell Spatial/Key Hash Partition";
    static constexpr std::string_view ui_category  = "WorldStreaming";

    uint32_t target_buffer_id     = INVALID_ID; ///< `CELL_RECORD_POD` (`StreamingCellRecordPOD`)
    uint32_t metadata_buffer_id   = INVALID_ID; ///< `HASH_BUCKET_POD` (`StreamingHashBucketPOD`)
    uint32_t config_buffer_id     = INVALID_ID; ///< `CONFIG_POD` (`WorldStreamingKernelConfigPOD`)
    uint8_t  reserved_padding[52] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        worldgen::detail::append_worldgen_buffer_prop(props, "target_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "metadata_buffer_id");
        worldgen::detail::append_worldgen_buffer_prop(props, "config_buffer_id");
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))   target_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("metadata_buffer_id")) metadata_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["metadata_buffer_id"]));
        if (p_props.has("config_buffer_id"))   config_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["config_buffer_id"]));
    }

    template <typename T_ActiveView>
    inline void configure_view(T_ActiveView &p_view, const TaskContextPOD &p_ctx) const noexcept {
        (void)p_view;
        (void)p_ctx;
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(MemoryBufferSelectionPOD &r_selection, const TaskContextPOD &p_ctx, T_ActiveView &p_view) const noexcept {
        (void)r_selection;
        (void)p_view;
        size_t cell_cap = 0, bucket_cap = 0, cfg_cap = 0;
        const auto *cells = worldgen::detail::resolve_worldgen_buffer_ptr<const StreamingCellRecordPOD>(p_ctx, target_buffer_id, cell_cap);
        auto *buckets     = worldgen::detail::resolve_worldgen_buffer_ptr<StreamingHashBucketPOD>(p_ctx, metadata_buffer_id, bucket_cap);
        auto *configs     = worldgen::detail::resolve_worldgen_buffer_ptr<WorldStreamingKernelConfigPOD>(p_ctx, config_buffer_id, cfg_cap);

        if (!cells || cell_cap == 0u || !buckets || bucket_cap < 2u) {
            return;
        }

        // Largest power-of-two <= bucket_cap
        uint32_t pow2_cap = 1u;
        while ((pow2_cap << 1u) <= static_cast<uint32_t>(bucket_cap)) {
            pow2_cap <<= 1u;
        }
        const uint32_t mask = pow2_cap - 1u;

        for (uint32_t i = 0u; i < pow2_cap; ++i) {
            buckets[i] = StreamingHashBucketPOD{};
        }

        uint32_t active_count = 0u;
        const uint32_t n_cells = static_cast<uint32_t>(cell_cap);
        for (uint32_t slot = 0u; slot < n_cells; ++slot) {
            const StreamingCellRecordPOD &rec = cells[slot];
            if ((rec.cell_flags & WS_CELL_FLAG_ACTIVE) == 0u) {
                continue;
            }
            ++active_count;
            uint32_t idx = static_cast<uint32_t>(ws_hash_cell_id(rec.key.cell_id)) & mask;
            for (uint32_t probe = 0u; probe < pow2_cap; ++probe) {
                StreamingHashBucketPOD &b = buckets[idx];
                if (b.occupied == 0u || b.cell_id == rec.key.cell_id) {
                    b.cell_id   = rec.key.cell_id;
                    b.cell_slot = slot;
                    b.occupied  = 1u;
                    break;
                }
                idx = (idx + 1u) & mask;
            }
        }

        if (configs && cfg_cap > 0u) {
            configs[0].active_cell_count = active_count;
            configs[0].hash_bucket_mask  = mask;
        }
    }
};

static_assert(sizeof(StreamingCellHashPartitionMetadataLogic<>) == 64, "StreamingCellHashPartitionMetadataLogic must be 64 bytes!");
static_assert(IsMetadataLogic<StreamingCellHashPartitionMetadataLogic<>>, "StreamingCellHashPartitionMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core
