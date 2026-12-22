#pragma once

/**
 * @file spatial_stratification_metadata_logic.h
 * @brief Byte-sized Tier 0 `MetadataLogic` classifying elements into `StratificationBandPOD`
 *        bands, writing band indices into `partition_ids[]` and focus tiers into `lod_levels[]`.
 *
 * Uses 2 buffers (`target_buffer_id`, `bands_buffer_id`), well inside the 4-buffer `MemoryGrantPOD` budget.
 */

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/primitives/spatial_stratification_core.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief Writes stratification band indices to `partition_ids[]` and focus tiers to `lod_levels[]`.
 */
template <typename T = godot::Vector3>
struct alignas(64) SpatialStratificationMetadataLogic {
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

    static constexpr std::string_view display_name = "Spatial Stratification Bands";
    static constexpr std::string_view ui_category  = "Primitives/Spatial";

    uint32_t target_buffer_id        = INVALID_ID;
    uint32_t bands_buffer_id         = INVALID_ID;
    float    origin_x                = 0.0f;
    float    origin_y                = 0.0f;
    float    origin_z                = 0.0f;
    uint8_t  axis                    = static_cast<uint8_t>(primitives::StratificationAxis::AXIS_Y);
    uint8_t  write_focus_tier_to_lod = 1u;
    uint8_t  reserved_pad[42]        = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_prop = [&](const char *name, godot::Variant::Type type, const char *hint = "") {
            godot::Dictionary d;
            d["name"] = name;
            d["type"] = type;
            if (hint[0] != '\0') d["hint_string"] = hint;
            props.push_back(d);
        };
        add_prop("bands_buffer_id", godot::Variant::INT, "buffer_option");
        add_prop("axis", godot::Variant::INT);
        add_prop("origin_x", godot::Variant::FLOAT);
        add_prop("origin_y", godot::Variant::FLOAT);
        add_prop("origin_z", godot::Variant::FLOAT);
        add_prop("write_focus_tier_to_lod", godot::Variant::BOOL);
        return props;
    }

    [[nodiscard]] constexpr uint32_t get_target_buffer_id() const noexcept { return target_buffer_id; }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id"))        target_buffer_id        = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        if (p_props.has("bands_buffer_id"))         bands_buffer_id         = static_cast<uint32_t>(static_cast<int64_t>(p_props["bands_buffer_id"]));
        if (p_props.has("axis"))                    axis                    = static_cast<uint8_t>(std::clamp<int64_t>(static_cast<int64_t>(p_props["axis"]), 0, 4));
        if (p_props.has("origin_x"))                origin_x                = static_cast<float>(static_cast<double>(p_props["origin_x"]));
        if (p_props.has("origin_y"))                origin_y                = static_cast<float>(static_cast<double>(p_props["origin_y"]));
        if (p_props.has("origin_z"))                origin_z                = static_cast<float>(static_cast<double>(p_props["origin_z"]));
        if (p_props.has("write_focus_tier_to_lod")) write_focus_tier_to_lod = static_cast<bool>(p_props["write_focus_tier_to_lod"]) ? 1u : 0u;
    }

    template <typename T_View, typename T_Strategy>
    void execute(
            MemoryBufferSelectionPOD &r_selection,
            const TaskContextPOD &p_context,
            T_View &p_view) const noexcept {
        const GrantPartPOD *bands_part = p_context.get_grant_part(bands_buffer_id);
        if (!bands_part || !bands_part->raw_base_ptr || bands_part->capacity_bytes < sizeof(primitives::StratificationBandPOD)) {
            return;
        }
        const size_t band_count = bands_part->capacity_bytes / sizeof(primitives::StratificationBandPOD);
        const std::span<const primitives::StratificationBandPOD> bands(
                reinterpret_cast<const primitives::StratificationBandPOD *>(bands_part->raw_base_ptr),
                band_count);

        const float origin[3] = {origin_x, origin_y, origin_z};
        const auto ax = static_cast<primitives::StratificationAxis>(axis);
        const int64_t limit = r_selection.capacity;
        if (limit <= 0) return;

        auto process_idx = [&](int64_t idx) noexcept {
            const godot::Vector3 &pos = p_view[idx];
            const float p[3] = {pos.x, pos.y, pos.z};
            const float coord = primitives::extract_stratification_coord(ax, p, origin, 0.0f);
            const int32_t band = primitives::find_stratification_band_index(bands, coord);
            if (r_selection.partition_ids) {
                r_selection.partition_ids[idx] = static_cast<int64_t>(band);
            }
            if (write_focus_tier_to_lod != 0u && r_selection.lod_levels && band >= 0) {
                r_selection.lod_levels[idx] = bands[static_cast<size_t>(band)].focus_tier;
            }
        };

        r_selection.for_each_selected(
                limit,
                [&](int64_t start, int64_t count) noexcept {
                    for (int64_t i = 0; i < count; ++i) process_idx(start + i);
                },
                process_idx);
    }
};

static_assert(sizeof(SpatialStratificationMetadataLogic<>) == 64);
static_assert(IsMetadataLogic<SpatialStratificationMetadataLogic<>>);

} // namespace ideam::core
