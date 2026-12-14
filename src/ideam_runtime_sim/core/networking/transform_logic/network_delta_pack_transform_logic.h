#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/networking/networking_common.h"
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
 * @brief `NetworkDeltaPackTransformLogic<T, T_Strategy, T_View>`
 *
 * Packs selected (optionally dirty-filtered) elements from `target_buffer_id` into
 * canonical quantized little-endian wire packets inside `output_byte_buffer_id`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkDeltaPackTransformLogic {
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

    static constexpr std::string_view display_name = "Network Quantized Delta Pack";
    static constexpr std::string_view ui_category  = "Networking/Wire";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id      = INVALID_ID;
    uint32_t output_byte_buffer_id = INVALID_ID;
    uint32_t dirty_mask_buffer_id  = INVALID_ID;
    float min_value                = -1000.0f;
    float max_value                = 1000.0f;
    uint32_t tick                  = 0u;
    uint8_t quantization_mode      = static_cast<uint8_t>(WireQuantizationMode::QUANTIZED_U16);
    bool canonicalize_floats       = true;
    bool append_crc32              = true;
    uint8_t reserved_padding[37]   = {0};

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
        add_buf("output_byte_buffer_id");
        add_buf("dirty_mask_buffer_id");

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
        add_prop("quantization_mode", godot::Variant::INT, 2, 2,
                 "Raw IEEE LE,Quantized U8,Quantized U16,Quantized U32,Half Float 16");
        add_prop("min_value", godot::Variant::FLOAT, -1000.0f);
        add_prop("max_value", godot::Variant::FLOAT, 1000.0f);
        add_prop("tick", godot::Variant::INT, 0);
        add_prop("canonicalize_floats", godot::Variant::BOOL, true);
        add_prop("append_crc32", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("output_byte_buffer_id")) {
            output_byte_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["output_byte_buffer_id"]));
        }
        if (p_props.has("dirty_mask_buffer_id")) {
            dirty_mask_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["dirty_mask_buffer_id"]));
        }
        if (p_props.has("quantization_mode")) {
            quantization_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["quantization_mode"]), 0, 9));
        }
        if (p_props.has("min_value")) {
            min_value = static_cast<float>(p_props["min_value"]);
        }
        if (p_props.has("max_value")) {
            max_value = static_cast<float>(p_props["max_value"]);
        }
        if (p_props.has("tick")) {
            tick = static_cast<uint32_t>(static_cast<int64_t>(p_props["tick"]));
        }
        if (p_props.has("canonicalize_floats")) {
            canonicalize_floats = static_cast<bool>(p_props["canonicalize_floats"]);
        }
        if (p_props.has("append_crc32")) {
            append_crc32 = static_cast<bool>(p_props["append_crc32"]);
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
        (void)p_start;
        (void)p_count;
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            const GrantPartPOD *src_part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            const GrantPartPOD *out_part = p_ctx.get_grant_part(output_byte_buffer_id);
            if (!src_part || !src_part->raw_base_ptr || !out_part || !out_part->raw_base_ptr) {
                return;
            }
            if (out_part->capacity_bytes <= NETWORK_WIRE_HEADER_BYTES + 4u) {
                return;
            }

            const GrantPartPOD *mask_part = (dirty_mask_buffer_id != INVALID_ID)
                ? p_ctx.get_grant_part(dirty_mask_buffer_id)
                : nullptr;
            const bool has_mask = (mask_part && mask_part->raw_base_ptr);

            const uint32_t src_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), src_part->element_stride);
            const int64_t n = std::min<int64_t>(
                src_part->selection.element_count,
                static_cast<int64_t>(src_part->capacity_bytes / src_stride)
            );
            const uint32_t mask_stride = has_mask ? std::max<uint32_t>(sizeof(uint32_t), mask_part->element_stride) : 4u;

            const size_t crc_reserve = append_crc32 ? sizeof(uint32_t) : 0u;
            std::span<uint8_t> out_span(out_part->raw_base_ptr, out_part->capacity_bytes);
            BitStreamWriter bs(out_span.subspan(NETWORK_WIRE_HEADER_BYTES, out_span.size() - NETWORK_WIRE_HEADER_BYTES - crc_reserve));

            const auto qmode = static_cast<WireQuantizationMode>(quantization_mode);
            auto pack_float = [&](float v) -> bool {
                const float cf = canonicalize_floats ? networking::canonicalize_float32(v) : v;
                if (qmode == WireQuantizationMode::QUANTIZED_U8) {
                    return bs.write_bits(quantize_float_unsigned(cf, min_value, max_value, 8u), 8u);
                }
                if (qmode == WireQuantizationMode::QUANTIZED_U16) {
                    return bs.write_bits(quantize_float_unsigned(cf, min_value, max_value, 16u), 16u);
                }
                if (qmode == WireQuantizationMode::HALF_FLOAT_16) {
                    return bs.write_bits(float32_to_half16(cf), 16u);
                }
                return bs.write_float32(cf);
            };

            uint16_t packed_count = 0u;
            for (int64_t i = 0; i < n; ++i) {
                if (!networking::detail::is_index_selected(src_part->selection, i)) {
                    continue;
                }
                if (has_mask) {
                    const uint32_t m = *reinterpret_cast<const uint32_t *>(mask_part->raw_base_ptr + static_cast<size_t>(i) * mask_stride);
                    if (m == 0u) {
                        continue;
                    }
                }
                if (!bs.write_bits(static_cast<uint64_t>(i), 32u)) {
                    break;
                }
                const auto &val = *reinterpret_cast<const ValueType *>(src_part->raw_base_ptr + static_cast<size_t>(i) * src_stride);
                bool ok = true;
                if constexpr (std::is_same_v<ValueType, float>) {
                    ok = pack_float(val);
                } else if constexpr (std::is_same_v<ValueType, double>) {
                    ok = bs.write_float64(canonicalize_floats ? networking::canonicalize_float64(val) : val);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    ok = pack_float(static_cast<float>(val.x)) && pack_float(static_cast<float>(val.y));
                } else if constexpr (std::is_same_v<ValueType, godot::Vector3>) {
                    ok = pack_float(static_cast<float>(val.x)) && pack_float(static_cast<float>(val.y)) && pack_float(static_cast<float>(val.z));
                } else if constexpr (std::is_same_v<ValueType, godot::Vector4>) {
                    ok = pack_float(static_cast<float>(val.x)) && pack_float(static_cast<float>(val.y)) &&
                         pack_float(static_cast<float>(val.z)) && pack_float(static_cast<float>(val.w));
                } else if constexpr (std::is_same_v<ValueType, int32_t>) {
                    ok = bs.write_zigzag_i64(val);
                } else {
                    ok = bs.write_varint_u64(static_cast<uint64_t>(val));
                }
                if (!ok) {
                    break;
                }
                ++packed_count;
            }

            NetworkPacketHeaderPOD hdr{};
            hdr.magic         = NETWORK_WIRE_MAGIC;
            hdr.packet_type   = static_cast<uint8_t>(NetworkPacketType::SNAPSHOT_DELTA);
            hdr.tick          = tick;
            hdr.schema_hash   = static_cast<uint64_t>(sizeof(ValueType)) ^ (static_cast<uint64_t>(quantization_mode) << 8);
            hdr.flags         = NET_PKT_BITPACKED | (append_crc32 ? NET_PKT_HAS_CRC32 : 0u);
            hdr.entity_count  = packed_count;
            hdr.payload_bytes = static_cast<uint32_t>(bs.bytes_written());

            BinaryPodWriter hw(out_span.first(NETWORK_WIRE_HEADER_BYTES));
            if (write_packet_header(hw, hdr) && append_crc32) {
                const size_t body_end = NETWORK_WIRE_HEADER_BYTES + hdr.payload_bytes;
                const uint32_t crc = crc32_ieee(out_span.first(body_end));
                BinaryPodWriter cw(out_span.subspan(body_end, sizeof(uint32_t)));
                (void)cw.write_scalar<uint32_t>(crc);
            }
        }
    }
};

static_assert(sizeof(NetworkDeltaPackTransformLogic<>) == 64, "NetworkDeltaPackTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<NetworkDeltaPackTransformLogic<>>, "NetworkDeltaPackTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
