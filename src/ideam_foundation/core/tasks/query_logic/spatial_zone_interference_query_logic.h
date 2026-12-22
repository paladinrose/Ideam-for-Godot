#pragma once

/**
 * @file spatial_zone_interference_query_logic.h
 * @brief Byte-sized Tier 0 `QueryLogic` filtering selections against `SpatialZonePOD` reservations.
 *
 * Uses 2 buffers (`target_buffer_id`, `zones_buffer_id`), well inside the 4-buffer `MemoryGrantPOD` budget.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/spatial_zone_core.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief Filters selection elements reserved by active `SpatialZonePOD` volumes (`CULL` removes, `ADD` marks).
 */
template <typename T = godot::Vector3>
struct alignas(64) SpatialZoneInterferenceQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::RANDOM_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr bool supports_cull     = true;
    static constexpr bool supports_addition = true;

    static constexpr std::string_view display_name = "Spatial Zone Interference";
    static constexpr std::string_view ui_category  = "Primitives/Spatial";

    uint32_t target_buffer_id   = INVALID_ID;
    uint32_t zones_buffer_id    = INVALID_ID;
    uint32_t channel_mask       = primitives::kSpatialChannelExclusion;
    int32_t  requester_priority = 0;
    uint32_t ignore_zone_id     = 0u;
    uint8_t  reserved_pad[44]   = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *name, godot::Variant::Type type, const char *hint = "") {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = type;
            if (hint[0] != '\0') d["hint_string"] = hint;
            props.push_back(d);
        };
        add_prop("zones_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("channel_mask", godot::Variant::INT);
        add_prop("requester_priority", godot::Variant::INT);
        add_prop("ignore_zone_id", godot::Variant::INT);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))   target_buffer_id   = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("zones_buffer_id"))    zones_buffer_id    = static_cast<uint32_t>(static_cast<int64_t>(p_props["zones_buffer_id"]));
        if (p_props.has("channel_mask"))       channel_mask       = static_cast<uint32_t>(static_cast<int64_t>(p_props["channel_mask"]));
        if (p_props.has("requester_priority")) requester_priority = static_cast<int32_t>(static_cast<int64_t>(p_props["requester_priority"]));
        if (p_props.has("ignore_zone_id"))     ignore_zone_id     = static_cast<uint32_t>(static_cast<int64_t>(p_props["ignore_zone_id"]));
    }

    template <QueryOp Op, typename T_View, typename T_Strategy>
    void execute(
            MemoryBufferSelectionPOD &r_selection,
            const TaskContextPOD &p_context,
            const T_View &p_view) const noexcept {
        const GrantPartPOD *zones_part = p_context.get_grant_part(zones_buffer_id);
        if (!zones_part || !zones_part->raw_base_ptr || zones_part->capacity_bytes < sizeof(primitives::SpatialZonePOD)) {
            return;
        }
        const size_t zone_count = zones_part->capacity_bytes / sizeof(primitives::SpatialZonePOD);
        const std::span<const primitives::SpatialZonePOD> zones(
                reinterpret_cast<const primitives::SpatialZonePOD *>(zones_part->raw_base_ptr),
                zone_count);

        const int64_t limit = r_selection.capacity;
        if (limit <= 0 || !p_view.is_valid()) {
            return;
        }

        if (r_selection.mode == SelectionMode::DENSE && r_selection.data.bitset) {
            for (int64_t i = 0; i < limit; ++i) {
                const godot::Vector3 &pos = p_view[i];
                const bool reserved = primitives::is_point_reserved_in_zones(
                        zones, pos.x, pos.y, pos.z, channel_mask, requester_priority, ignore_zone_id);
                const uint64_t word_idx = static_cast<uint64_t>(i >> 6);
                const uint64_t bit = 1ULL << (i & 63);
                if constexpr (Op == QueryOp::CULL) {
                    if (reserved && (r_selection.data.bitset[word_idx] & bit) != 0ULL) {
                        r_selection.data.bitset[word_idx] &= ~bit;
                        if (r_selection.element_count > 0) --r_selection.element_count;
                    }
                } else if constexpr (Op == QueryOp::ADD) {
                    if (reserved && (r_selection.data.bitset[word_idx] & bit) == 0ULL) {
                        r_selection.data.bitset[word_idx] |= bit;
                        ++r_selection.element_count;
                    }
                }
            }
        } else if (r_selection.mode == SelectionMode::SPARSE && r_selection.data.indices) {
            if constexpr (Op == QueryOp::CULL) {
                int64_t write_idx = 0;
                for (int64_t k = 0; k < r_selection.element_count; ++k) {
                    const int64_t idx = r_selection.data.indices[k];
                    if (idx < 0 || idx >= limit) continue;
                    const godot::Vector3 &pos = p_view[idx];
                    if (!primitives::is_point_reserved_in_zones(
                                zones, pos.x, pos.y, pos.z, channel_mask, requester_priority, ignore_zone_id)) {
                        r_selection.data.indices[write_idx++] = idx;
                    }
                }
                r_selection.element_count = write_idx;
            }
        }
    }
};

static_assert(sizeof(SpatialZoneInterferenceQueryLogic<>) == 64);
static_assert(IsQueryLogic<SpatialZoneInterferenceQueryLogic<>>);

} // namespace ideam::core
