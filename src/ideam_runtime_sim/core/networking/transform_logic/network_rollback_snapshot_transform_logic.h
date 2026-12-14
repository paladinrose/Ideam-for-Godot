#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/networking/networking_determinism.h"
#include "core/networking/networking_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief `NetworkRollbackSnapshotTransformLogic<T, T_Strategy, T_View>`
 *
 * Captures (`operation_mode == 0`) or restores (`operation_mode == 1`) DOD state elements
 * between `target_buffer_id` and `snapshot_buffer_id`, optionally emitting an IEEE CRC-32
 * digest into `checksum_out_buffer_id`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkRollbackSnapshotTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::ANY_NUMERIC | DataType::GODOT_VECTOR_TYPES;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Network Rollback Snapshot Capture/Restore";
    static constexpr std::string_view ui_category  = "Networking/Rollback";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id       = INVALID_ID;
    uint32_t snapshot_buffer_id     = INVALID_ID;
    uint32_t checksum_out_buffer_id = INVALID_ID;
    uint32_t operation_mode         = 0u; // 0 = Capture, 1 = Restore, 2 = Digest Only
    bool canonicalize_floats        = true;
    uint8_t reserved_padding[47]    = {0};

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
        add_buf("snapshot_buffer_id");
        add_buf("checksum_out_buffer_id");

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
        add_prop("operation_mode", godot::Variant::INT, 0, 2, "Capture Snapshot,Restore Snapshot,Digest Only");
        add_prop("canonicalize_floats", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("snapshot_buffer_id")) {
            snapshot_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["snapshot_buffer_id"]));
        }
        if (p_props.has("checksum_out_buffer_id")) {
            checksum_out_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["checksum_out_buffer_id"]));
        }
        if (p_props.has("operation_mode")) {
            operation_mode = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["operation_mode"]), 0, 2));
        }
        if (p_props.has("canonicalize_floats")) {
            canonicalize_floats = static_cast<bool>(p_props["canonicalize_floats"]);
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_range(
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view,
        int64_t p_start,
        int64_t p_count
    ) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            if (p_count <= 0) {
                return;
            }
            const GrantPartPOD *live_part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!live_part || !live_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *snap_part = (snapshot_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(snapshot_buffer_id) : nullptr;
            const GrantPartPOD *csum_part = (checksum_out_buffer_id != INVALID_ID) ? p_ctx.get_grant_part(checksum_out_buffer_id) : nullptr;

            const uint32_t live_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), live_part->element_stride);
            int64_t total = static_cast<int64_t>(live_part->capacity_bytes / live_stride);
            uint32_t snap_stride = live_stride;
            if (snap_part && snap_part->raw_base_ptr) {
                snap_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), snap_part->element_stride);
                total = std::min<int64_t>(total, static_cast<int64_t>(snap_part->capacity_bytes / snap_stride));
            } else if (operation_mode != 2u) {
                return;
            }

            const int64_t start = std::max<int64_t>(0, p_start);
            const int64_t end   = std::min<int64_t>(total, p_start + p_count);
            uint32_t running_crc = 0u;

            for (int64_t i = start; i < end; ++i) {
                auto *live_ptr = reinterpret_cast<ValueType *>(live_part->raw_base_ptr + static_cast<size_t>(i) * live_stride);
                if (operation_mode == 0u) {
                    auto *snap_ptr = reinterpret_cast<ValueType *>(snap_part->raw_base_ptr + static_cast<size_t>(i) * snap_stride);
                    *snap_ptr = *live_ptr;
                } else if (operation_mode == 1u) {
                    const auto *snap_ptr = reinterpret_cast<const ValueType *>(snap_part->raw_base_ptr + static_cast<size_t>(i) * snap_stride);
                    *live_ptr = *snap_ptr;
                }
                if (csum_part && csum_part->raw_base_ptr) {
                    ValueType v = *live_ptr;
                    if (canonicalize_floats) {
                        if constexpr (std::is_same_v<ValueType, float>) {
                            v = networking::canonicalize_float32(v);
                        } else if constexpr (std::is_same_v<ValueType, double>) {
                            v = networking::canonicalize_float64(v);
                        }
                    }
                    running_crc = crc32_ieee(
                        std::span<const uint8_t>(reinterpret_cast<const uint8_t *>(&v), sizeof(ValueType)),
                        running_crc
                    );
                }
            }

            if (csum_part && csum_part->raw_base_ptr && csum_part->capacity_bytes >= sizeof(uint32_t)) {
                *reinterpret_cast<uint32_t *>(csum_part->raw_base_ptr) = running_crc;
            }
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        const GrantPartPOD *part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
        if (!part) {
            return;
        }
        execute_range<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view, 0, part->selection.element_count);
    }
};

static_assert(sizeof(NetworkRollbackSnapshotTransformLogic<>) == 64, "NetworkRollbackSnapshotTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<NetworkRollbackSnapshotTransformLogic<>>, "NetworkRollbackSnapshotTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
