#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/networking/networking_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief `NetworkInterestPartitionMetadataLogic<T, T_Strategy, T_View>`
 *
 * Hashes entity positions into `r_selection.partition_ids` for spatial network
 * relevancy bucketing and writes interest group bitmasks into `r_selection.group_masks`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkInterestPartitionMetadataLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR2;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Network Spatial Interest Partition";
    static constexpr std::string_view ui_category  = "Networking/Metadata";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id        = INVALID_ID;
    uint32_t interest_mask_buffer_id = INVALID_ID;
    uint32_t default_interest_mask   = 0xFFFFFFFFu;
    float cell_size                  = 32.0f;
    uint8_t write_group_masks        = 1u;
    uint8_t reserved_padding[47]     = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;

        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_buffer_id");
        add_buf("interest_mask_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = 0;
            d["hint_string"] = "";
            props.push_back(d);
        };
        add_prop("default_interest_mask", godot::Variant::INT, static_cast<int64_t>(0xFFFFFFFFu));
        add_prop("cell_size", godot::Variant::FLOAT, 32.0f);
        add_prop("write_group_masks", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("interest_mask_buffer_id")) {
            interest_mask_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["interest_mask_buffer_id"]));
        }
        if (p_props.has("default_interest_mask")) {
            default_interest_mask = static_cast<uint32_t>(static_cast<int64_t>(p_props["default_interest_mask"]));
        }
        if (p_props.has("cell_size")) {
            cell_size = std::max(1e-3f, static_cast<float>(p_props["cell_size"]));
        }
        if (p_props.has("write_group_masks")) {
            write_group_masks = static_cast<bool>(p_props["write_group_masks"]) ? 1u : 0u;
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            const GrantPartPOD *pos_part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr || r_selection.capacity <= 0) {
                return;
            }

            const GrantPartPOD *mask_part = (interest_mask_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(interest_mask_buffer_id)
                : nullptr;
            const bool has_masks = (mask_part && mask_part->raw_base_ptr);

            const uint32_t pos_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), pos_part->element_stride);
            int64_t n = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(pos_part->capacity_bytes / pos_stride)
            );
            uint32_t mask_stride = sizeof(uint32_t);
            if (has_masks) {
                mask_stride = std::max<uint32_t>(sizeof(uint32_t), mask_part->element_stride);
                n = std::min<int64_t>(n, static_cast<int64_t>(mask_part->capacity_bytes / mask_stride));
            }

            for (int64_t i = 0; i < n; ++i) {
                godot::Vector3 pos;
                if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    const auto *v2 = reinterpret_cast<const godot::Vector2 *>(
                        pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride
                    );
                    pos = godot::Vector3(v2->x, v2->y, 0.0f);
                } else {
                    pos = *reinterpret_cast<const godot::Vector3 *>(
                        pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride
                    );
                }

                if (r_selection.partition_ids) {
                    r_selection.partition_ids[i] = networking::detail::hash_spatial_interest_cell(pos, cell_size);
                }

                if (write_group_masks != 0u && r_selection.group_masks) {
                    r_selection.group_masks[i] = has_masks
                        ? *reinterpret_cast<const uint32_t *>(mask_part->raw_base_ptr + static_cast<size_t>(i) * mask_stride)
                        : default_interest_mask;
                }
            }
        }
    }
};

static_assert(sizeof(NetworkInterestPartitionMetadataLogic<>) == 64, "NetworkInterestPartitionMetadataLogic must be 64 bytes!");
static_assert(IsMetadataLogic<NetworkInterestPartitionMetadataLogic<>>, "NetworkInterestPartitionMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core
