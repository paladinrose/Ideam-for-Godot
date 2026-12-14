#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/navigation/navigation_common.h"
#include "core/navigation/navigation_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `NavSpatialCellAndLayerMetadataLogic<T, T_Strategy, T_View>`
 *
 * Hashes contiguous agent positions into `r_selection.partition_ids` using
 * `hash_nav_spatial_cell` and populates `r_selection.group_masks` from a navigation
 * layer mask buffer (or `default_navigation_layers`).
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NavSpatialCellAndLayerMetadataLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR2;

    // --- Explicit Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Navigation Spatial Cell & Layer Metadata";
    static constexpr std::string_view ui_category  = "Navigation/Metadata";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id          = INVALID_ID; ///< 4B: Agent position buffer
    uint32_t layer_buffer_id           = INVALID_ID; ///< 4B: Optional uint32 navigation layers buffer
    uint32_t default_navigation_layers = 1u;         ///< 4B: Fallback layer bitmask
    float spatial_cell_size            = 16.0f;      ///< 4B: Spatial hash cell size (m)
    uint8_t space_mode                 = static_cast<uint8_t>(NavigationSpaceMode::NAV_SPACE_3D_XZ); ///< 1B
    uint8_t write_group_masks          = 1u;         ///< 1B: Non-zero populates r_selection.group_masks
    uint8_t reserved_padding[46]       = {0};        ///< 46B -> Total = 64B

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
        add_buf("layer_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def,
                            int p_hint = 0, const char *p_hint_str = "") {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = p_hint;
            d["hint_string"] = p_hint_str;
            props.push_back(d);
        };
        add_prop("default_navigation_layers", godot::Variant::INT, 1);
        add_prop("spatial_cell_size", godot::Variant::FLOAT, 16.0f);
        add_prop("space_mode", godot::Variant::INT, 0, 2, "3D XZ Plane,2D XY Plane,3D Full");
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
        if (p_props.has("layer_buffer_id")) {
            layer_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["layer_buffer_id"]));
        }
        if (p_props.has("default_navigation_layers")) {
            default_navigation_layers = static_cast<uint32_t>(static_cast<int64_t>(p_props["default_navigation_layers"]));
        }
        if (p_props.has("spatial_cell_size")) {
            spatial_cell_size = std::max(1e-3f, static_cast<float>(p_props["spatial_cell_size"]));
        }
        if (p_props.has("space_mode")) {
            space_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["space_mode"]), 0, 2));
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
            const GrantPartPOD *pos_part = navigation::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr || r_selection.capacity <= 0) {
                return;
            }

            const GrantPartPOD *layer_part = (layer_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(layer_buffer_id)
                : nullptr;
            const bool has_layers = (layer_part && layer_part->raw_base_ptr);

            const uint32_t pos_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), pos_part->element_stride);
            int64_t n_agents = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(pos_part->capacity_bytes / pos_stride)
            );
            if (has_layers) {
                const uint32_t layer_stride = std::max<uint32_t>(sizeof(uint32_t), layer_part->element_stride);
                n_agents = std::min<int64_t>(n_agents, static_cast<int64_t>(layer_part->capacity_bytes / layer_stride));
            }

            const auto mode = static_cast<NavigationSpaceMode>(space_mode);
            for (int64_t i = 0; i < n_agents; ++i) {
                glm::vec3 pos(0.0f);
                if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    const auto *v2 = reinterpret_cast<const godot::Vector2 *>(
                        pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride
                    );
                    pos = glm::vec3(static_cast<float>(v2->x), static_cast<float>(v2->y), 0.0f);
                } else {
                    const auto *v3 = reinterpret_cast<const godot::Vector3 *>(
                        pos_part->raw_base_ptr + static_cast<size_t>(i) * pos_stride
                    );
                    pos = navigation::detail::to_glm_vec3(*v3);
                }

                if (r_selection.partition_ids) {
                    r_selection.partition_ids[i] = hash_nav_spatial_cell(pos, spatial_cell_size, mode);
                }

                if (write_group_masks != 0u && r_selection.group_masks) {
                    if (has_layers) {
                        const uint32_t layer_stride = std::max<uint32_t>(sizeof(uint32_t), layer_part->element_stride);
                        r_selection.group_masks[i] = *reinterpret_cast<const uint32_t *>(
                            layer_part->raw_base_ptr + static_cast<size_t>(i) * layer_stride
                        );
                    } else {
                        r_selection.group_masks[i] = default_navigation_layers;
                    }
                }
            }
        }
    }
};

static_assert(sizeof(NavSpatialCellAndLayerMetadataLogic<>) == 64, "NavSpatialCellAndLayerMetadataLogic must be exactly 64 bytes!");
static_assert(IsMetadataLogic<NavSpatialCellAndLayerMetadataLogic<>>, "NavSpatialCellAndLayerMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core
