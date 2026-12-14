#pragma once

#include "core/lighting/lighting_common.h"
#include "core/lighting/lighting_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `LightClusterPartitionMetadataLogic<T, T_Strategy, T_View>`
 *
 * Quantizes world-space light positions into spatial cluster buckets and folds optional
 * LOD tier metadata into `r_selection.partition_ids` for clustered/tiled GPU light dispatch.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) LightClusterPartitionMetadataLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR4;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Light Spatial Cluster Partition Metadata";
    static constexpr std::string_view ui_category  = "Lighting/Metadata";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id    = INVALID_ID; // 4B: Light world position buffer (Vector3 or Vector4)
    uint32_t lod_buffer_id       = INVALID_ID; // 4B: Optional uint32_t / uint8_t LOD tier buffer
    float cell_size              = 8.0f;       // 4B: Cluster voxel side length in meters
    int32_t num_buckets          = 64;         // 4B: Modulo bucket count (0 = full 63-bit hash)
    uint8_t default_lod          = 0u;         // 1B
    uint8_t reserved_padding[47] = {0u};       // 47B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        lighting::detail::add_buffer_ui_prop(props, "target_buffer_id");
        lighting::detail::add_buffer_ui_prop(props, "lod_buffer_id");
        lighting::detail::add_basic_ui_prop(props, "cell_size", godot::Variant::FLOAT, 8.0f);
        lighting::detail::add_basic_ui_prop(props, "num_buckets", godot::Variant::INT, 64);
        lighting::detail::add_basic_ui_prop(props, "default_lod", godot::Variant::INT, 0);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        } else if (p_props.has("buffer_id") && target_buffer_id == INVALID_ID) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }
        if (p_props.has("lod_buffer_id")) {
            lod_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["lod_buffer_id"]));
        }
        if (p_props.has("cell_size")) {
            cell_size = std::max(0.1f, static_cast<float>(p_props["cell_size"]));
        }
        if (p_props.has("num_buckets")) {
            num_buckets = std::max<int32_t>(0, static_cast<int32_t>(p_props["num_buckets"]));
        }
        if (p_props.has("default_lod")) {
            default_lod = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["default_lod"]), 0, 255));
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (std::is_same_v<T, godot::Vector3> || std::is_same_v<T, godot::Vector4>) {
            if (!r_selection.partition_ids || r_selection.capacity <= 0) {
                return;
            }
            const GrantPartPOD *pos_part = lighting::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *lod_part = (lod_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(lod_buffer_id) : nullptr;

            const uint32_t min_elem = std::min<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
            if (min_elem < sizeof(godot::Vector3) && pos_part->element_stride != 0u) {
                return;
            }
            const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
            const int64_t n_elems = std::min<int64_t>(
                (r_selection.element_count > 0) ? r_selection.element_count : r_selection.capacity,
                std::min<int64_t>(r_selection.capacity, static_cast<int64_t>(pos_part->capacity_bytes / stride))
            );

            for (int64_t i = 0; i < n_elems; ++i) {
                godot::Vector3 pos;
                std::memcpy(&pos, pos_part->raw_base_ptr + static_cast<size_t>(i) * stride, sizeof(godot::Vector3));

                uint32_t lod_val = static_cast<uint32_t>(default_lod);
                if (lod_part) {
                    (void)lighting::detail::read_u32_or_bool_elem(*lod_part, i, lod_val);
                } else if (r_selection.lod_levels) {
                    lod_val = static_cast<uint32_t>(r_selection.lod_levels[i]);
                }

                r_selection.partition_ids[i] = compute_light_cluster_key(
                    pos.x, pos.y, pos.z, cell_size, lod_val, num_buckets
                );
            }
        }
    }
};

static_assert(sizeof(LightClusterPartitionMetadataLogic<>) == 64, "LightClusterPartitionMetadataLogic must be exactly 64 bytes!");
static_assert(IsMetadataLogic<LightClusterPartitionMetadataLogic<>>, "LightClusterPartitionMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core
