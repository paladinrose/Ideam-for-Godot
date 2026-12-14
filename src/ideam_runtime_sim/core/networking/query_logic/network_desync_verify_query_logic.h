#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/networking/networking_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/query_logic/query_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace ideam::core {

/**
 * @brief `NetworkDesyncVerifyQueryLogic<T, T_Strategy, T_View>`
 *
 * Compares local state checksums in `target_buffer_id` against `remote_checksum_buffer_id`
 * (or `single_remote_checksum`) and selects diverged (or matching) elements in `r_selection`.
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkDesyncVerifyQueryLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::INT32 | DataType::INT64;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;

    static constexpr bool supports_cull               = true;
    static constexpr bool supports_addition           = true;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Network Desync Checksum Verify";
    static constexpr std::string_view ui_category  = "Networking/Queries";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id          = INVALID_ID;
    uint32_t remote_checksum_buffer_id = INVALID_ID;
    uint32_t single_remote_checksum    = 0u;
    bool use_single_remote             = false;
    bool match_equal                   = false;
    uint8_t reserved_padding[50]       = {0};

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
        add_buf("remote_checksum_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = 0;
            d["hint_string"] = "";
            props.push_back(d);
        };
        add_prop("single_remote_checksum", godot::Variant::INT, 0);
        add_prop("use_single_remote", godot::Variant::BOOL, false);
        add_prop("match_equal", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("remote_checksum_buffer_id")) {
            remote_checksum_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["remote_checksum_buffer_id"]));
        }
        if (p_props.has("single_remote_checksum")) {
            single_remote_checksum = static_cast<uint32_t>(static_cast<int64_t>(p_props["single_remote_checksum"]));
        }
        if (p_props.has("use_single_remote")) {
            use_single_remote = static_cast<bool>(p_props["use_single_remote"]);
        }
        if (p_props.has("match_equal")) {
            match_equal = static_cast<bool>(p_props["match_equal"]);
        }
    }

    template <QueryOp Op, typename T_ActiveView, typename T_ActiveStrategy>
    void execute(
        MemoryBufferSelectionPOD &r_selection,
        const TaskContextPOD &p_ctx,
        const T_ActiveView &p_view
    ) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            const GrantPartPOD *local_part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!local_part || !local_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *remote_part = (!use_single_remote && remote_checksum_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(remote_checksum_buffer_id)
                : nullptr;
            const bool has_remote = (remote_part && remote_part->raw_base_ptr);
            if (!has_remote && !use_single_remote) {
                return;
            }

            const uint32_t local_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), local_part->element_stride);
            int64_t n = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(local_part->capacity_bytes / local_stride)
            );
            uint32_t remote_stride = static_cast<uint32_t>(sizeof(ValueType));
            if (has_remote) {
                remote_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), remote_part->element_stride);
                n = std::min<int64_t>(n, static_cast<int64_t>(remote_part->capacity_bytes / remote_stride));
            }

            for (int64_t i = 0; i < n; ++i) {
                const auto local_val = *reinterpret_cast<const ValueType *>(
                    local_part->raw_base_ptr + static_cast<size_t>(i) * local_stride
                );
                const ValueType remote_val = has_remote
                    ? *reinterpret_cast<const ValueType *>(
                          remote_part->raw_base_ptr + static_cast<size_t>(i) * remote_stride
                      )
                    : static_cast<ValueType>(single_remote_checksum);

                const bool equal   = (local_val == remote_val);
                const bool matched = match_equal ? equal : !equal;
                networking::detail::apply_query_selection_match<Op>(r_selection, p_ctx, target_buffer_id, i, matched);
            }
        }
    }
};

static_assert(sizeof(NetworkDesyncVerifyQueryLogic<>) == 64, "NetworkDesyncVerifyQueryLogic must be 64 bytes!");
static_assert(IsQueryLogic<NetworkDesyncVerifyQueryLogic<>>, "NetworkDesyncVerifyQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core
