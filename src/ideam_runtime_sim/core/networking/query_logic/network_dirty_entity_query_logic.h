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
 * @brief `NetworkDirtyEntityQueryLogic<T, T_Strategy, T_View>`
 *
 * Filters or selects entity indices whose dirty field mask overlaps `required_mask`
 * (and optionally matches `filter_peer_id` inside `authority_buffer_id`).
 */
template <
    typename T = uint32_t,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkDirtyEntityQueryLogic {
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

    static constexpr std::string_view display_name = "Network Dirty Entity Query";
    static constexpr std::string_view ui_category  = "Networking/Queries";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id    = INVALID_ID;
    uint32_t authority_buffer_id = INVALID_ID;
    int32_t filter_peer_id       = 0;
    uint32_t required_mask       = 0xFFFFFFFFu;
    bool invert_match            = false;
    uint8_t reserved_padding[47] = {0};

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
        add_buf("authority_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = 0;
            d["hint_string"] = "";
            props.push_back(d);
        };
        add_prop("filter_peer_id", godot::Variant::INT, 0);
        add_prop("required_mask", godot::Variant::INT, static_cast<int64_t>(0xFFFFFFFFu));
        add_prop("invert_match", godot::Variant::BOOL, false);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("authority_buffer_id")) {
            authority_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["authority_buffer_id"]));
        }
        if (p_props.has("filter_peer_id")) {
            filter_peer_id = static_cast<int32_t>(static_cast<int64_t>(p_props["filter_peer_id"]));
        }
        if (p_props.has("required_mask")) {
            required_mask = static_cast<uint32_t>(static_cast<int64_t>(p_props["required_mask"]));
        }
        if (p_props.has("invert_match")) {
            invert_match = static_cast<bool>(p_props["invert_match"]);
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
            const GrantPartPOD *mask_part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            if (!mask_part || !mask_part->raw_base_ptr) {
                return;
            }
            const GrantPartPOD *auth_part = (authority_buffer_id != INVALID_ID && filter_peer_id > 0)
                ? p_ctx.get_grant_part(authority_buffer_id)
                : nullptr;
            const bool has_auth = (auth_part && auth_part->raw_base_ptr);

            const uint32_t mask_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), mask_part->element_stride);
            int64_t n = std::min<int64_t>(
                r_selection.capacity,
                static_cast<int64_t>(mask_part->capacity_bytes / mask_stride)
            );
            uint32_t auth_stride = sizeof(int32_t);
            if (has_auth) {
                auth_stride = std::max<uint32_t>(sizeof(int32_t), auth_part->element_stride);
                n = std::min<int64_t>(n, static_cast<int64_t>(auth_part->capacity_bytes / auth_stride));
            }

            for (int64_t i = 0; i < n; ++i) {
                const uint32_t m = static_cast<uint32_t>(
                    *reinterpret_cast<const ValueType *>(mask_part->raw_base_ptr + static_cast<size_t>(i) * mask_stride)
                );
                bool matched = (m & required_mask) != 0u;
                if (matched && has_auth) {
                    const int32_t peer = *reinterpret_cast<const int32_t *>(
                        auth_part->raw_base_ptr + static_cast<size_t>(i) * auth_stride
                    );
                    matched = (peer == filter_peer_id);
                }
                if (invert_match) {
                    matched = !matched;
                }
                networking::detail::apply_query_selection_match<Op>(r_selection, p_ctx, target_buffer_id, i, matched);
            }
        }
    }
};

static_assert(sizeof(NetworkDirtyEntityQueryLogic<>) == 64, "NetworkDirtyEntityQueryLogic must be 64 bytes!");
static_assert(IsQueryLogic<NetworkDirtyEntityQueryLogic<>>, "NetworkDirtyEntityQueryLogic must satisfy IsQueryLogic!");

} // namespace ideam::core
