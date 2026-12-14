#pragma once

#include "core/cinematography/cinematography_common.h"
#include "core/cinematography/cinematography_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/metadata_logic/metadata_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `CameraDepthBandPartitionMetadataLogic<T, T_Strategy, T_View>`
 *
 * Projects world-space positions along the active camera forward vector and partitions
 * them into linear or logarithmic depth bands (`r_selection.partition_ids`) for
 * layered rendering, portal/skybox sorting, and HLOD depth bucketing.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) CameraDepthBandPartitionMetadataLogic {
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

    static constexpr std::string_view display_name = "Camera Depth Band Partition Metadata";
    static constexpr std::string_view ui_category  = "Cinematography/Metadata";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id    = INVALID_ID;              // 4B
    float camera_origin[3]       = {0.0f, 0.0f, 0.0f};      // 12B -> 16B
    float camera_forward[3]      = {0.0f, 0.0f, -1.0f};     // 12B -> 28B
    float near_plane             = 0.05f;                   // 4B -> 32B
    float far_plane              = 4000.0f;                 // 4B
    int32_t num_bands            = 16;                      // 4B
    uint8_t logarithmic          = 1u;                      // 1B
    uint8_t reserved_padding[23] = {0u};                    // 23B -> Total = 64B

    static godot::Array get_ui_properties() {
        godot::Array props;
        cinematography::detail::add_buffer_ui_prop(props, "target_buffer_id");
        cinematography::detail::add_basic_ui_prop(props, "camera_origin", godot::Variant::VECTOR3, godot::Vector3());
        cinematography::detail::add_basic_ui_prop(props, "camera_forward", godot::Variant::VECTOR3, godot::Vector3(0.0f, 0.0f, -1.0f));
        cinematography::detail::add_basic_ui_prop(props, "near_plane", godot::Variant::FLOAT, 0.05f);
        cinematography::detail::add_basic_ui_prop(props, "far_plane", godot::Variant::FLOAT, 4000.0f);
        cinematography::detail::add_basic_ui_prop(props, "num_bands", godot::Variant::INT, 16);
        cinematography::detail::add_basic_ui_prop(props, "logarithmic", godot::Variant::BOOL, true);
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
        if (p_props.has("camera_origin")) {
            const godot::Vector3 o = p_props["camera_origin"];
            camera_origin[0] = o.x; camera_origin[1] = o.y; camera_origin[2] = o.z;
        }
        if (p_props.has("camera_forward")) {
            godot::Vector3 f = p_props["camera_forward"];
            if (f.length_squared() > 1e-8f) {
                f.normalize();
            } else {
                f = godot::Vector3(0.0f, 0.0f, -1.0f);
            }
            camera_forward[0] = f.x; camera_forward[1] = f.y; camera_forward[2] = f.z;
        }
        if (p_props.has("near_plane")) {
            near_plane = std::max(0.001f, static_cast<float>(p_props["near_plane"]));
        }
        if (p_props.has("far_plane")) {
            far_plane = std::max(near_plane + 0.1f, static_cast<float>(p_props["far_plane"]));
        }
        if (p_props.has("num_bands")) {
            num_bands = std::clamp<int32_t>(static_cast<int32_t>(p_props["num_bands"]), 1, 1024);
        }
        if (p_props.has("logarithmic")) {
            logarithmic = static_cast<bool>(p_props["logarithmic"]) ? 1u : 0u;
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
            const GrantPartPOD *pos_part = cinematography::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!pos_part || !pos_part->raw_base_ptr) {
                return;
            }
            const uint32_t stride = std::max<uint32_t>(sizeof(godot::Vector3), pos_part->element_stride);
            const int64_t n_elems = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(pos_part->capacity_bytes / stride)
            );
            const float inv_log_ratio = (logarithmic != 0u)
                ? (1.0f / std::max(1e-5f, std::log(far_plane / std::max(0.001f, near_plane))))
                : 0.0f;
            const float inv_span = 1.0f / std::max(1e-5f, far_plane - near_plane);

            for (int64_t i = 0; i < n_elems; ++i) {
                godot::Vector3 pos;
                std::memcpy(&pos, pos_part->raw_base_ptr + static_cast<size_t>(i) * stride, sizeof(godot::Vector3));
                const float depth =
                    (pos.x - camera_origin[0]) * camera_forward[0] +
                    (pos.y - camera_origin[1]) * camera_forward[1] +
                    (pos.z - camera_origin[2]) * camera_forward[2];

                if (depth < near_plane) {
                    r_selection.partition_ids[i] = 0;
                    continue;
                }
                float norm = 0.0f;
                if (logarithmic != 0u) {
                    norm = std::log(std::clamp(depth, near_plane, far_plane) / near_plane) * inv_log_ratio;
                } else {
                    norm = (std::clamp(depth, near_plane, far_plane) - near_plane) * inv_span;
                }
                const int32_t band = std::clamp<int32_t>(
                    static_cast<int32_t>(norm * static_cast<float>(num_bands)),
                    0,
                    num_bands - 1
                );
                r_selection.partition_ids[i] = static_cast<uint64_t>(band);
            }
        }
    }
};

static_assert(sizeof(CameraDepthBandPartitionMetadataLogic<>) == 64, "CameraDepthBandPartitionMetadataLogic must be 64 bytes!");
static_assert(alignof(CameraDepthBandPartitionMetadataLogic<>) == 64, "CameraDepthBandPartitionMetadataLogic must be 64-byte aligned!");
static_assert(IsMetadataLogic<CameraDepthBandPartitionMetadataLogic<>>, "CameraDepthBandPartitionMetadataLogic must satisfy IsMetadataLogic!");

} // namespace ideam::core
